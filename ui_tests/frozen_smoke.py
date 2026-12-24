"""Smoke-test an actual packaged local launcher on an OS runner."""
import subprocess
import sys
import urllib.request
from urllib.error import HTTPError

def main():
    process = subprocess.Popen([sys.argv[1], "--port", "0", "--no-browser"],
                               stdout=subprocess.PIPE, stderr=subprocess.PIPE,
                               text=True, encoding="utf-8")
    try:
        # The launcher emits the loopback address once it has bound a socket.
        line = process.stdout.readline().strip()
        if not line.startswith("CybType: http://127.0.0.1:"):
            raise AssertionError(f"Launcher failed: {line!r}")
        base = line.split(" ", 1)[1]
        for path, marker in [("", "CybType"), ("engine.js", "CybTypeEngine"),
                             ("trainer.js", "CybTypeTrainer"), ("app.js", "editor"),
                             ("style.css", "--")]:
            with urllib.request.urlopen(base + path, timeout=5) as response:
                assert response.status == 200
                assert "connect-src 'none'" in response.headers["Content-Security-Policy"]
                assert marker in response.read().decode("utf-8")
        try:
            urllib.request.urlopen(urllib.request.Request(base, headers={"Host": "invalid.example"}), timeout=5)
        except HTTPError as exc:
            assert exc.code == 403
        else:
            raise AssertionError("Unexpected permission for a non-loopback Host")
    finally:
        process.terminate()
        try:
            process.communicate(timeout=10)
        except subprocess.TimeoutExpired:
            process.kill()
            process.communicate()

if __name__ == "__main__":
    main()
