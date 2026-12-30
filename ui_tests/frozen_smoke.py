"""Smoke-test an actual packaged local launcher on an OS runner."""
import os
from pathlib import Path
import signal
import socket
import subprocess
import sys
import time
import urllib.request
from urllib.error import HTTPError

def main():
    executable = str(Path(sys.argv[1]).resolve())
    with socket.socket() as sock:
        sock.bind(("127.0.0.1", 0))
        port = sock.getsockname()[1]
    process = subprocess.Popen([executable, "--port", str(port), "--no-browser"],
                               start_new_session=(os.name != "nt"))
    base = f"http://127.0.0.1:{port}/"
    try:
        deadline = time.monotonic() + 60
        while True:
            if process.poll() is not None:
                raise RuntimeError(f"Launcher exited with {process.returncode}")
            try:
                with urllib.request.urlopen(base, timeout=1) as response:
                    assert response.status == 200 and b"CybType" in response.read()
                break
            except (OSError, TimeoutError):
                if time.monotonic() >= deadline:
                    raise
                time.sleep(0.5)
        for path, marker in [("", "CybType"), ("frequency-data.js", "CybTypeFrequencyPairs"), ("engine.js", "CybTypeEngine"),
                             ("trainer.js", "CybTypeTrainer"), ("browser-preferences.js", "CybTypePreferences"), ("app.js", "editor"),
                             ("style.css", "--")]:
            with urllib.request.urlopen(base + path, timeout=5) as response:
                assert response.status == 200
                policy=response.headers["Content-Security-Policy"]
                directives={parts[0]:parts[1:] for raw in policy.split(";") if (parts:=raw.strip().split())}
                for directive in ("default-src","connect-src","form-action","base-uri","frame-ancestors"):
                    assert directives[directive]==["'none'"]
                for directive in ("script-src","style-src"):
                    assert directives[directive]==["'self'"]
                assert "'unsafe-inline'" not in policy and "'unsafe-eval'" not in policy
                assert response.headers["Cross-Origin-Resource-Policy"] == "same-origin"
                assert response.headers["X-Frame-Options"] == "DENY"
                assert marker in response.read().decode("utf-8")
        for host in ("invalid.example", f"localhost:{port+1}", "localhost:invalid"):
            try:
                urllib.request.urlopen(urllib.request.Request(base, headers={"Host":host}), timeout=5)
            except HTTPError as exc:
                assert exc.code == 403
            else:
                raise AssertionError("Unexpected permission for a mismatched Host")
        try:
            urllib.request.urlopen(urllib.request.Request(base, method="POST"), timeout=5)
        except HTTPError as exc:
            assert exc.code == 501
        else:
            raise AssertionError("Unexpected write endpoint")
        duplicate=subprocess.run([executable,"--port",str(port),"--no-browser"],capture_output=True,timeout=45)
        assert duplicate.returncode==2 and b"No browser opened" in duplicate.stderr
        assert b"http://" not in duplicate.stdout
        print("CybType frozen launcher served assets, rejected mismatched Host and write requests, isolated cross-origin embedding and refused an occupied port.", flush=True)
    finally:
        # PyInstaller one-file bootloaders can spawn a child; reap the whole
        # process tree rather than waiting on a pipe inherited by the child.
        if os.name == "nt":
            if process.poll() is None:
                subprocess.run(["taskkill", "/T", "/F", "/PID", str(process.pid)],
                               check=False, capture_output=True, timeout=15)
        else:
            try:
                os.killpg(process.pid, signal.SIGTERM)
            except ProcessLookupError:
                pass
        try:
            process.wait(timeout=15)
        except subprocess.TimeoutExpired:
            process.kill()
            process.wait(timeout=5)

if __name__ == "__main__":
    main()
