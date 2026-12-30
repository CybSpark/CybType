"""Local static CybType editor/typing trainer; no keyboard capture or remote API."""
from http.server import BaseHTTPRequestHandler,ThreadingHTTPServer
from pathlib import Path
import argparse
import socket
import threading
import webbrowser

WEB=Path(__file__).parent/"web"
ASSETS={"/":("index.html","text/html; charset=utf-8"),"/style.css":("style.css","text/css; charset=utf-8"),"/frequency-data.js":("frequency-data.js","application/javascript; charset=utf-8"),"/engine.js":("engine.js","application/javascript; charset=utf-8"),"/trainer.js":("trainer.js","application/javascript; charset=utf-8"),"/app.js":("app.js","application/javascript; charset=utf-8"),"/browser-preferences.js":("browser-preferences.js","application/javascript; charset=utf-8")}

class LocalServer(ThreadingHTTPServer):
    """Loopback-only static server with bounded workers and idle timeouts."""
    max_connections=16
    request_timeout=5.0
    # Windows SO_REUSEADDR permits shared binds. Use an exclusive listener.
    allow_reuse_address=not hasattr(socket,"SO_EXCLUSIVEADDRUSE")

    def __init__(self,address,handler):
        if address[0]!="127.0.0.1":
            raise ValueError("CybType must bind to IPv4 loopback")
        self._slots=threading.BoundedSemaphore(self.max_connections)
        super().__init__(address,handler)

    def server_bind(self):
        if hasattr(socket,"SO_EXCLUSIVEADDRUSE"):
            self.socket.setsockopt(socket.SOL_SOCKET,socket.SO_EXCLUSIVEADDRUSE,1)
        super().server_bind()

    def get_request(self):
        connection,address=super().get_request()
        try:
            connection.settimeout(self.request_timeout)
        except OSError:
            connection.close()
            raise
        return connection,address

    def process_request(self,request,address):
        if not self._slots.acquire(blocking=False):
            self.shutdown_request(request)
            return
        try:
            super().process_request(request,address)
        except BaseException:
            self._slots.release()
            raise

    def process_request_thread(self,request,address):
        try:
            super().process_request_thread(request,address)
        finally:
            self._slots.release()

class App(BaseHTTPRequestHandler):
    def do_GET(self):
        port=self.server.server_port
        allowed={f"127.0.0.1:{port}",f"localhost:{port}"}
        if port==80:
            allowed.update(("127.0.0.1","localhost"))
        hosts=self.headers.get_all("Host",[])
        if len(hosts)!=1 or hosts[0].lower() not in allowed:
            self.send_error(403);return
        # Static origin-form requests only. A malformed absolute URI cannot
        # reach a URL parser or a filesystem path. Query data is ignored.
        path=self.path.partition("?")[0]
        if not path.startswith("/"):
            self.send_error(400);return
        item=ASSETS.get(path)
        if not item:
            self.send_error(404);return
        name,kind=item;data=(WEB/name).read_bytes()
        self.send_response(200);self.send_header("Content-Type",kind)
        self.send_header("Content-Length",str(len(data)));self.send_header("Cache-Control","no-store")
        self.send_header("X-Content-Type-Options","nosniff")
        self.send_header("Referrer-Policy","no-referrer")
        self.send_header("Cross-Origin-Resource-Policy","same-origin")
        self.send_header("X-Frame-Options","DENY")
        self.send_header("Content-Security-Policy","default-src 'none'; script-src 'self'; style-src 'self'; connect-src 'none'; form-action 'none'; base-uri 'none'; frame-ancestors 'none'")
        self.end_headers();self.wfile.write(data)
    def log_message(self,*args):pass

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--port",type=int,default=8793)
    parser.add_argument("--no-browser",action="store_true")
    args=parser.parse_args()
    if not 0<=args.port<=65535:
        parser.error("--port must be between 0 and 65535")
    try:
        listener=LocalServer(("127.0.0.1",args.port),App)
    except OSError:
        parser.exit(2,f"CybType: cannot start on local port {args.port}. No browser opened. "
                       "If another CybType instance is running, close it; otherwise choose --port 0 for a separate session. "
                       "Browser settings are isolated by port.\n")
    with listener as server:
        url=f"http://127.0.0.1:{server.server_port}/"
        print(f"CybType: {url}",flush=True)
        if not args.no_browser:threading.Thread(target=webbrowser.open,args=(url,),daemon=True).start()
        try:server.serve_forever()
        except KeyboardInterrupt:pass

if __name__=="__main__":main()
