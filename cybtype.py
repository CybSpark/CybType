"""Local static CybType editor/typing trainer; no keyboard capture or remote API."""
from http.server import BaseHTTPRequestHandler,ThreadingHTTPServer
from pathlib import Path
from urllib.parse import urlsplit
import argparse
import threading
import webbrowser

WEB=Path(__file__).parent/"web"
ASSETS={"/":("index.html","text/html; charset=utf-8"),"/style.css":("style.css","text/css; charset=utf-8"),"/frequency-data.js":("frequency-data.js","application/javascript; charset=utf-8"),"/engine.js":("engine.js","application/javascript; charset=utf-8"),"/trainer.js":("trainer.js","application/javascript; charset=utf-8"),"/app.js":("app.js","application/javascript; charset=utf-8"),"/browser-preferences.js":("browser-preferences.js","application/javascript; charset=utf-8")}

class App(BaseHTTPRequestHandler):
    def do_GET(self):
        try:
            p=urlsplit("//"+self.headers.get("Host",""))
            if p.hostname not in {"localhost","127.0.0.1"} or p.username or p.password:
                self.send_error(403);return
        except ValueError:
            self.send_error(403);return
        item=ASSETS.get(urlsplit(self.path).path)
        if not item:
            self.send_error(404);return
        name,kind=item;data=(WEB/name).read_bytes()
        self.send_response(200);self.send_header("Content-Type",kind)
        self.send_header("Content-Length",str(len(data)));self.send_header("Cache-Control","no-store")
        self.send_header("X-Content-Type-Options","nosniff")
        self.send_header("Referrer-Policy","no-referrer")
        self.send_header("Content-Security-Policy","default-src 'none'; script-src 'self'; style-src 'self'; connect-src 'none'; form-action 'none'; base-uri 'none'; frame-ancestors 'none'")
        self.end_headers();self.wfile.write(data)
    def log_message(self,*args):pass

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--port",type=int,default=8793)
    parser.add_argument("--no-browser",action="store_true")
    args=parser.parse_args()
    with ThreadingHTTPServer(("127.0.0.1",args.port),App) as server:
        url=f"http://127.0.0.1:{server.server_port}/"
        print(f"CybType: {url}",flush=True)
        if not args.no_browser:threading.Thread(target=webbrowser.open,args=(url,),daemon=True).start()
        try:server.serve_forever()
        except KeyboardInterrupt:pass

if __name__=="__main__":main()
