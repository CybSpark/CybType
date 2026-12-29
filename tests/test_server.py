import threading
import unittest
from http.client import HTTPConnection
from cybtype import App, ThreadingHTTPServer

class ServerTest(unittest.TestCase):
 def test_assets_and_scope(self):
  with ThreadingHTTPServer(("127.0.0.1",0),App) as server:
   thread=threading.Thread(target=server.serve_forever,daemon=True);thread.start()
   try:
    for path,status in [("/",200),("/frequency-data.js",200),("/engine.js",200),("/trainer.js",200),("/app.js",200),("/browser-preferences.js",200),("/style.css",200),("/private",404)]:
     conn=HTTPConnection("127.0.0.1",server.server_port,timeout=3);conn.request("GET",path)
     resp=conn.getresponse();resp.read();self.assertEqual(resp.status,status)
     if status==200:self.assertIn("connect-src 'none'",resp.headers["Content-Security-Policy"])
     conn.close()
    conn=HTTPConnection("127.0.0.1",server.server_port,timeout=3);conn.request("GET","/",headers={"Host":"example.invalid"})
    resp=conn.getresponse();resp.read();self.assertEqual(resp.status,403);conn.close()
   finally: server.shutdown();thread.join()

if __name__=="__main__":unittest.main()
