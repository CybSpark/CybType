"""Real MV3 extension in disposable Chromium, using the browser's action API.
No test-only permissions, no signed-in profiles, no external sites.
"""
from pathlib import Path
import tempfile
import threading
import json
import importlib.util
from http.server import BaseHTTPRequestHandler,ThreadingHTTPServer
from playwright.sync_api import sync_playwright,expect

ROOT=Path(__file__).resolve().parents[1]
spec=importlib.util.spec_from_file_location("extension_build", ROOT/"browser-extension/build.py")
builder=importlib.util.module_from_spec(spec);spec.loader.exec_module(builder)
HTML=b"""<!doctype html><meta charset=utf-8><title>Synthetic CybType preview</title>
<textarea id=main aria-label="Ordinary prose"></textarea><textarea id=other></textarea>
<input id=credential type=password><textarea id=privateNote data-sensitive></textarea>
<textarea id=readonly readonly></textarea><textarea id=masked style="-webkit-text-security:disc"></textarea>
<form><input type=password><textarea id=authnote></textarea></form>
<div contenteditable=true id=rich>Sample</div>"""
class Handler(BaseHTTPRequestHandler):
    def do_GET(self):
        self.send_response(200);self.send_header("Content-Type","text/html; charset=utf-8")
        self.send_header("Content-Length",str(len(HTML)));self.end_headers();self.wfile.write(HTML)
    def log_message(self,*a):pass

def main():
    with tempfile.TemporaryDirectory(prefix="cybtype-browser-fixture-") as work:
        work=Path(work);ext=builder.build(work/"extension")
        manifest=json.loads((ext/"manifest.json").read_text())
        assert set(manifest["permissions"])=={"activeTab","scripting"}
        assert "host_permissions" not in manifest and "content_scripts" not in manifest
        server=ThreadingHTTPServer(("127.0.0.1",0),Handler)
        thread=threading.Thread(target=server.serve_forever,daemon=True);thread.start()
        url=f"http://127.0.0.1:{server.server_port}/"
        try:
            with sync_playwright() as p:
                context=p.chromium.launch_persistent_context(str(work/"profile"),channel="chromium",headless=True,args=[
                    f"--disable-extensions-except={ext}",f"--load-extension={ext}",
                    "--enable-unsafe-extension-debugging","--disable-background-networking"])
                try:
                    worker=context.service_workers[0] if context.service_workers else context.wait_for_event("serviceworker",timeout=15000)
                    ext_id=worker.url.split("/")[2]
                    page=context.pages[0] if context.pages else context.new_page()
                    requests=[];errors=[]
                    page.on("request",lambda req:requests.append(req.url))
                    page.on("pageerror",lambda e:errors.append(str(e)))
                    page.goto(url);page.bring_to_front()
                    cdp=context.browser.new_browser_cdp_session()
                    # The action API requires a tab target, not its page target.
                    for extra in context.pages:
                        if extra!=page:extra.close()
                    tabs=cdp.send("Target.getTargets",{"filter":[{"type":"tab","exclude":False}]})["targetInfos"]
                    matches=[t for t in tabs if t.get("url")==url]
                    if not matches and len(tabs)==1:matches=tabs
                    assert len(matches)==1, "isolated browser tab target not uniquely identified"
                    target=matches[0]["targetId"]
                    def badge():
                        return worker.evaluate("async ()=>{const [tab]=await chrome.tabs.query({active:true,currentWindow:true});return chrome.action.getBadgeText({tabId:tab.id})}")
                    def action(state):
                        cdp.send("Extensions.triggerAction",{"id":ext_id,"targetId":target})
                        page.wait_for_timeout(180)
                        for _ in range(40):
                            if badge()==state:return
                            page.wait_for_timeout(100)
                        raise AssertionError(f"browser action did not set expected badge {state!r}; actual {badge()!r}")
                    def type_text(text):page.keyboard.type(text,delay=5)
                    def expect_value(selector,value):expect(page.locator(selector)).to_have_value(value)
                    def prime(selector="#main"):
                        page.locator(selector).click()
                        page.locator(selector).fill("")
                        action("ON")
                    def off():
                        action("")
                    # No corrections without a user action granting activeTab.
                    page.locator("#main").click();type_text("ghbdtn ")
                    expect_value("#main","ghbdtn ")
                    prime();type_text("hello ghbdtn ")
                    expect_value("#main","hello привет ")
                    page.keyboard.press("ShiftLeft");page.keyboard.press("ShiftLeft")
                    expect_value("#main","hello ghbdtn ")
                    off();prime();type_text("руддщ ")
                    expect_value("#main","hello ")
                    page.keyboard.press("F8");expect_value("#main","руддщ ")
                    off();prime();type_text("здра вствуйте ");expect_value("#main","здравствуйте ")
                    off();prime();type_text("ghbdtn ");page.keyboard.press("Shift+KeyA");page.keyboard.press("ShiftLeft")
                    expect_value("#main","привет A")
                    off();prime();type_text("ghbdtn ");page.keyboard.press("ArrowLeft");page.keyboard.press("F8")
                    expect_value("#main","привет ")
                    off();prime();type_text("const x= ghbdtn ");expect_value("#main","const x= ghbdtn ")
                    page.keyboard.press("Enter");type_text("ghbdtn ");expect_value("#main","const x= ghbdtn \nпривет ")
                    # Existing content and programmatic multi-character insertion are not reconstructed.
                    off();page.locator("#main").fill("previous ghbdtn");action("ON");type_text(" ")
                    expect_value("#main","previous ghbdtn ")
                    off();prime();page.locator("#main").fill("ghbdtn");type_text(" ")
                    expect_value("#main","ghbdtn ")
                    # Blur disarms; even a return to the same field needs another action.
                    page.locator("#other").click();type_text("ghbdtn ");expect_value("#other","ghbdtn ")
                    page.locator("#main").click();page.locator("#main").fill("");type_text("ghbdtn ");expect_value("#main","ghbdtn ")
                    # Password, private, login form, readonly, masked and contenteditable rejected.
                    for selector in ("#credential","#privateNote","#authnote","#readonly","#masked","#rich"):
                        page.locator(selector).click();action("!")
                    page.locator("#credential").fill("");type_text("ghbdtn ");expect_value("#credential","ghbdtn ")
                    # Dynamic sensitivity stops an armed field before any more processing.
                    prime();page.locator("#main").evaluate("(e)=>e.setAttribute('data-sensitive','')")
                    type_text("ghbdtn ");expect_value("#main","ghbdtn ")
                    page.locator("#main").evaluate("(e)=>e.removeAttribute('data-sensitive')")
                    # After navigation default is off.
                    page.goto(url);page.locator("#main").click();type_text("ghbdtn ");expect_value("#main","ghbdtn ")
                    assert not errors,errors
                    assert all(req.startswith(url) for req in requests),requests
                    print("PASS: real extension action, opt-in field-only correction, double Shift/F8, safe code/paste/caret, protected fields, navigation and no external page requests.")
                finally:context.close()
        finally:server.shutdown();server.server_close()
if __name__=="__main__":main()
