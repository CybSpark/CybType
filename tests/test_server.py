import socket
import subprocess
import sys
from pathlib import Path
import threading
import time
import unittest
from http.client import HTTPConnection
from cybtype import App, LocalServer

def request(server,path="/",host=None,method="GET"):
    headers={} if host is None else {"Host":host}
    with_conn=HTTPConnection("127.0.0.1",server.server_port,timeout=3)
    try:
        with_conn.request(method,path,headers=headers)
        response=with_conn.getresponse()
        return response.status,dict(response.headers),response.read()
    finally:
        with_conn.close()

class ServerTest(unittest.TestCase):
    def test_assets_and_scope(self):
        with LocalServer(("127.0.0.1",0),App) as server:
            thread=threading.Thread(target=server.serve_forever,daemon=True);thread.start()
            try:
                for path,status in [("/",200),("/frequency-data.js",200),("/engine.js",200),("/trainer.js",200),("/app.js",200),("/browser-preferences.js",200),("/style.css",200),("/private",404),("/../engine.js",404),("/?test-only",200)]:
                    actual,headers,_=request(server,path)
                    self.assertEqual(actual,status)
                    if status==200:
                        self.assertIn("connect-src 'none'",headers["Content-Security-Policy"])
                        self.assertEqual(headers["Cross-Origin-Resource-Policy"],"same-origin")
                        self.assertEqual(headers["X-Frame-Options"],"DENY")
                port=server.server_port
                for host in ["example.invalid",f"localhost:{port+1}","localhost:invalid","localhost",f"127.0.0.1:{port}@example.invalid",f"example.invalid@localhost:{port}",f"localhost:{port}/"]:
                    self.assertEqual(request(server,host=host)[0],403)
                self.assertEqual(request(server,host=f"LOCALHOST:{port}")[0],200)
                # Raw request bypasses the HTTP client's own URI parser.
                with socket.create_connection(("127.0.0.1",port),timeout=2) as raw:
                    raw.sendall(f"GET http://[malformed HTTP/1.1\r\nHost: localhost:{port}\r\n\r\n".encode("ascii"))
                    with raw.makefile("rb") as response:
                        self.assertTrue(response.readline().startswith(b"HTTP/1.0 400"))
                self.assertEqual(request(server,method="POST")[0],501)
                for duplicate in [False,True]:
                    conn=HTTPConnection("127.0.0.1",port,timeout=3)
                    try:
                        conn.putrequest("GET","/",skip_host=True)
                        if duplicate:
                            conn.putheader("Host",f"localhost:{port}")
                            conn.putheader("Host",f"127.0.0.1:{port}")
                        conn.endheaders()
                        response=conn.getresponse();response.read()
                        self.assertEqual(response.status,403)
                    finally:
                        conn.close()
            finally:
                server.shutdown();thread.join()

    def test_bounded_connections_and_recovery(self):
        class SmallServer(LocalServer):
            max_connections=2
            request_timeout=1.5
        started=threading.Event()
        lock=threading.Lock()
        count=0
        class AnnounceApp(App):
            def setup(self):
                nonlocal count
                super().setup()
                with lock:
                    count+=1
                    if count==2: started.set()
        with SmallServer(("127.0.0.1",0),AnnounceApp) as server:
            thread=threading.Thread(target=server.serve_forever,daemon=True);thread.start()
            sockets=[]
            try:
                address=("127.0.0.1",server.server_port)
                for _ in range(2):
                    sock=socket.create_connection(address,timeout=2);sockets.append(sock)
                    sock.sendall(b"GET / HTTP/1.1\r\n")  # intentionally incomplete
                self.assertTrue(started.wait(2))
                with socket.create_connection(address,timeout=1) as excess:
                    try:
                        self.assertEqual(excess.recv(1),b"")
                    except ConnectionResetError:
                        pass
                # Both incomplete requests expire automatically; a normal
                # request is accepted again without restarting the server.
                deadline=time.monotonic()+5
                while True:
                    try:
                        self.assertEqual(request(server)[0],200)
                        break
                    except (OSError,ConnectionError):
                        if time.monotonic()>=deadline: raise
                        time.sleep(0.05)
            finally:
                for sock in sockets:sock.close()
                server.shutdown();thread.join()

    def test_port_collision_refused_without_opening_browser(self):
        script=Path(__file__).resolve().parents[1]/"cybtype.py"
        with LocalServer(("127.0.0.1",0),App) as server:
            duplicate=subprocess.run([sys.executable,str(script),"--port",str(server.server_port),"--no-browser"],capture_output=True,timeout=10)
        self.assertEqual(duplicate.returncode,2)
        self.assertIn(b"No browser opened",duplicate.stderr)
        self.assertNotIn(b"http://",duplicate.stdout)

    def test_non_loopback_bind_refused(self):
        with self.assertRaises(ValueError):
            LocalServer(("0.0.0.0",0),App)

if __name__=="__main__":unittest.main()
