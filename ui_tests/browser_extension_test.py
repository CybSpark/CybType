"""Real MV3 extension in disposable Chromium, using the browser's action API.
No test-only permissions, no signed-in profiles, no external sites.
"""
from pathlib import Path
import tempfile
import threading
import json
import importlib.util
import os
import hashlib
from http.server import BaseHTTPRequestHandler,ThreadingHTTPServer
from playwright.sync_api import sync_playwright,expect

ROOT=Path(__file__).resolve().parents[1]
spec=importlib.util.spec_from_file_location("extension_build", ROOT/"browser-extension/build.py")
builder=importlib.util.module_from_spec(spec);spec.loader.exec_module(builder)
HTML=b"""<!doctype html><meta charset=utf-8><title>Synthetic CybType preview</title>
<textarea id=main aria-label="Ordinary prose"></textarea><textarea id=other></textarea>
<input id=single type=text autocomplete=off aria-label="Ordinary message">
<form role=search><input id=searchline type=search autocomplete=off aria-label="Search"></form>
<form><input id=genericLogin type=text></form>
<input id=autoUser type=text autocomplete=username><input id=digits type=text inputmode=numeric>
<input id=accountline type=text aria-label="Account number">
<input id=combo type=text role=combobox><input id=missingType>
<input id=limited type=text maxlength=7><input id=dynamic type=text>
<form role=search><input type=password><input id=guardedSearch type=search></form>
<input id=mailLine type=email><input id=urlLine type=url>

<input id=credential type=password><textarea id=privateNote data-sensitive></textarea>
<textarea id=readonly readonly></textarea><textarea id=masked style="-webkit-text-security:disc"></textarea>
<form><input type=password><textarea id=authnote></textarea></form>
<textarea id=fieldA autocomplete="section-auth one-time-code"></textarea>
<textarea id=fieldB autocomplete="SECTION-PAY BILLING CC-NUMBER"></textarea>
<textarea id=fieldC aria-label="one time code"></textarea>
<form><input autocomplete="section-pay billing cc-csc"><textarea id=fieldD></textarea></form>
<form id=fExternal><textarea id=fieldE></textarea></form><input form=fExternal autocomplete="section-pay cc-exp">
<form id=fNamed><input name=elements autocomplete="section-auth one-time-code"><textarea id=fieldF></textarea></form>
<textarea id=fieldG inputmode=numeric></textarea>
<textarea id=fieldH autocomplete="shipping street-address"></textarea>
<textarea id=fieldI aria-label="&#1060;&#1048;&#1054;"></textarea>
<textarea id=fieldJ aria-label="&#1057;&#1053;&#1048;&#1051;&#1057;"></textarea>
<textarea id=fieldK aria-label="&#1048;&#1053;&#1053;"></textarea>
<textarea id=fieldL name=patient_note></textarea>
<div contenteditable=plaintext-only id=fieldM aria-label="Clinical record" style="min-height:40px"></div>
<form><input autocomplete="email"><textarea id=fieldN></textarea></form>
<label for=fieldO>Patient record</label><textarea id=fieldO></textarea>
<label><span>&#1057;&#1053;&#1048;&#1051;&#1057;</span><textarea id=fieldP></textarea></label>
<span id=captionQ>Full name</span><textarea id=fieldQ aria-labelledby=captionQ></textarea>
<span id=captionR>Diagnosis</span><div contenteditable=plaintext-only id=fieldR aria-labelledby=captionR style="min-height:40px"></div>
<span id=captionS>Ordinary prose</span><textarea id=fieldS aria-labelledby=captionS></textarea>
<label for=fieldT><strong>Message</strong> body</label><textarea id=fieldT></textarea>
<label for=fieldU>Ordinary text</label><textarea id=fieldU></textarea>
<textarea id=fieldV aria-labelledby=missingCaption></textarea>
<span id=captionW>Comment<textarea id=otherLabelControl>Neighbor text</textarea></span><textarea id=fieldW aria-labelledby=captionW></textarea>
<span id=captionX>Medical record</span><div aria-labelledby=captionX><textarea id=fieldX></textarea></div>
<label>Ordinary message <textarea id=fieldY></textarea></label>
<label for=fieldZ aria-label="Private token">Comment</label><textarea id=fieldZ></textarea>
<label for=fieldAA><span>First</span> <em>name</em></label><input id=fieldAA type=text>
<span id=captionAB1>Full</span><span id=captionAB2>name</span><textarea id=fieldAB aria-labelledby="captionAB1 captionAB2"></textarea>
<label for=fieldAC>Date of</label><label for=fieldAC>birth</label><textarea id=fieldAC></textarea>
<span id=captionAD1>Ordinary</span><span id=captionAD2>message</span><textarea id=fieldAD aria-labelledby="captionAD1 captionAD2"></textarea>
<span id=helpAE>Patient record</span><textarea id=fieldAE aria-describedby=helpAE></textarea>
<textarea id=fieldAF aria-description="Date of birth"></textarea>
<span id=helpAG>name</span><label for=fieldAG>Full</label><textarea id=fieldAG aria-describedby=helpAG></textarea>
<textarea id=fieldAH aria-describedby=missingHelp></textarea>
<span id=helpAI>Notes<textarea id=otherHelpControl>Neighbor draft</textarea></span><textarea id=fieldAI aria-describedby=helpAI></textarea>
<span id=helpAJ>Ordinary notes</span><textarea id=fieldAJ aria-describedby=helpAJ></textarea>
<span id=helpAK>Clinical record</span><div aria-describedby=helpAK><textarea id=fieldAK></textarea></div>
<span id=helpAL>Ordinary help</span><span id=helpAM aria-describedby=helpAL>Nested help</span><textarea id=fieldAL aria-describedby=helpAM></textarea>
<textarea id=fieldAN aria-label="Ordinary note" aria-description="Free text"></textarea>
<textarea id=fieldAO aria-label="Code editor"></textarea>
<div class=monaco-editor><textarea id=fieldAP></textarea></div>
<div class=ace_editor><textarea id=fieldAQ></textarea></div>
<div class=cm-editor><textarea id=fieldAR></textarea></div>
<textarea id=fieldAS style="opacity:0"></textarea>
<textarea id=fieldAT style="width:2px;height:2px;padding:0;border:0"></textarea>
<div contenteditable=true id=rich><b>Sample</b></div>
<div contenteditable=plaintext-only id=plain style='min-height:40px;border:1px solid'></div>
<div data-sensitive><div contenteditable=plaintext-only id=privatePlain style='min-height:40px'></div></div>
<div contenteditable=plaintext-only id=markedPlain><b>Keep formatting</b></div>
<form><input type=password><div contenteditable=plaintext-only id=loginPlain style='min-height:40px'></div></form>"""
QUILL_HTML=b"""<!doctype html><meta charset=utf-8><title>Quill synthetic document</title>
<link rel=stylesheet href=/quill.css><div id=editor></div>
<script src=/quill.js></script><script>
window.editor=new Quill('#editor',{theme:'snow',modules:{toolbar:[['bold','italic']]}});
window.editor.setContents([{insert:'Bold',attributes:{bold:true}},{insert:' Italic',attributes:{italic:true}},{insert:'\\n\\n'}]);
window.editor.history.clear();
</script>"""
TRIX_HTML=b"""<!doctype html><meta charset=utf-8><title>Trix synthetic document</title>
<link rel=stylesheet href=/trix.css><script src=/trix.js></script>
<input id=content type=hidden value="&lt;div&gt;&lt;strong&gt;Bold&lt;/strong&gt; &lt;em&gt;Italic&lt;/em&gt;&lt;/div&gt;">
<trix-editor id=trix input=content></trix-editor>"""
PM_HTML=b"""<!doctype html><meta charset=utf-8><title>ProseMirror synthetic document</title>
<style>.ProseMirror { white-space: pre-wrap; min-height:120px; border:1px solid; padding:8px; }</style>
<div id=editor></div>
<script type="importmap">{"imports":{"prosemirror-view":"/pm/prosemirror-view.js","prosemirror-model":"/pm/prosemirror-model.js",
 "prosemirror-state":"/pm/prosemirror-state.js","prosemirror-transform":"/pm/prosemirror-transform.js","orderedmap":"/pm/orderedmap.js"}}</script>
<script type="module">
import {Schema} from 'prosemirror-model';
import {EditorState,TextSelection} from 'prosemirror-state';
import {EditorView} from 'prosemirror-view';
const schema=new Schema({nodes:{doc:{content:'paragraph+'},paragraph:{content:'text*',toDOM:()=>['p',0],parseDOM:[{tag:'p'}]},
 text:{group:'inline'}},marks:{strong:{toDOM:()=>['strong',0],parseDOM:[{tag:'strong'}]},em:{toDOM:()=>['em',0],parseDOM:[{tag:'em'}]}}});
function fresh(){
 const doc=schema.node('doc',null,[schema.node('paragraph',null,[schema.text('Bold',[schema.marks.strong.create()]),
 schema.text(' Italic',[schema.marks.em.create()])]),schema.node('paragraph')]);
 return EditorState.create({doc,selection:TextSelection.atEnd(doc)});
}
window.pm=new EditorView(document.querySelector('#editor'),{state:fresh(),attributes:{id:'prompt-textarea',role:'textbox','aria-multiline':'true'},
 handleKeyDown(view,event){if(event.key!=='Enter'||event.shiftKey||event.ctrlKey||event.altKey||event.metaKey)return false;
 const s=view.state.selection;if(!s.empty)return false;
 try{view.dispatch(view.state.tr.split(s.from).scrollIntoView());return true;}catch{return false;}}});
window.pmReset=()=>{pm.updateState(fresh());pm.focus();};
window.pmFocusEnd=()=>{pm.dispatch(pm.state.tr.setSelection(TextSelection.atEnd(pm.state.doc)));pm.focus();};
window.pmText=()=>pm.state.doc.textBetween(0,pm.state.doc.content.size,'\\n');
window.pmMarks=()=>pm.state.doc.firstChild.toJSON();
pmFocusEnd();
</script>"""
REACT_HTML=b"""<!doctype html><meta charset=utf-8><title>React controlled synthetic editor</title>
<div id=root></div><script src=/react/react.js></script><script src=/react/react-dom.js></script><script>
const h=React.createElement;
function Demo(){
 const [value,setValue]=React.useState(""),[other,setOther]=React.useState(""),[line,setLine]=React.useState("");
 const [revision,setRevision]=React.useState(0),[sensitive,setSensitive]=React.useState(false);
 React.useLayoutEffect(()=>{
   window.reactModel={value,other,line,revision,sensitive};
   window.reactRerender=()=>setRevision(r=>r+1);
   window.reactReset=()=>{setValue("");setOther("");setLine("");setSensitive(false)};
   window.reactSensitive=flag=>setSensitive(flag);
   window.reactSetMessage=text=>setValue(text);
 });
 return h("div",null,
   h("textarea",{id:"reactMessage",value,onChange:e=>setValue(e.target.value),"aria-label":sensitive?"Patient record":"Ordinary message"}),
   h("textarea",{id:"reactOther",value:other,onChange:e=>setOther(e.target.value),"aria-label":"Other message"}),
   h("input",{id:"reactLine",type:"text",value:line,onChange:e=>setLine(e.target.value),"aria-label":"Ordinary note",autoComplete:"off"}),
   h("output",{id:"revision"},revision));
}
ReactDOM.createRoot(document.getElementById("root")).render(h(Demo));
</script>"""
CODEMIRROR_HTML=b"""<!doctype html><meta charset=utf-8><title>CodeMirror synthetic code fixture</title>
<link rel=stylesheet href=/cm/codemirror.css><textarea id=source></textarea><textarea id=ordinary></textarea>
<script src=/cm/codemirror.js></script><script>
window.cm=CodeMirror.fromTextArea(document.getElementById("source"),{lineNumbers:true});
cm.setValue("const sentinel = 1;\\n");cm.setCursor(1,0);cm.focus();
</script>"""
class Handler(BaseHTTPRequestHandler):
    assets={}

    def do_GET(self):
        if self.path=="/":data,mime=HTML,"text/html; charset=utf-8"
        elif self.path=="/quill" and "/quill.js" in self.assets:data,mime=QUILL_HTML,"text/html; charset=utf-8"
        elif self.path=="/trix" and "/trix.js" in self.assets:data,mime=TRIX_HTML,"text/html; charset=utf-8"
        elif self.path=="/pm" and "/pm/prosemirror-view.js" in self.assets:data,mime=PM_HTML,"text/html; charset=utf-8"
        elif self.path=="/react" and "/react/react.js" in self.assets:data,mime=REACT_HTML,"text/html; charset=utf-8"
        elif self.path=="/cm" and "/cm/codemirror.js" in self.assets:data,mime=CODEMIRROR_HTML,"text/html; charset=utf-8"
        elif self.path in self.assets:data,mime=self.assets[self.path]
        elif self.path=="/favicon.ico":self.send_response(204);self.end_headers();return
        else:self.send_error(404);return
        self.send_response(200);self.send_header("Content-Type",mime)
        self.send_header("Content-Length",str(len(data)));self.end_headers();self.wfile.write(data)
    def log_message(self,*a):pass

def main():
    with tempfile.TemporaryDirectory(prefix="cybtype-browser-fixture-") as work:
        work=Path(work);ext=builder.build(work/"extension")
        manifest=json.loads((ext/"manifest.json").read_text())
        assert set(manifest["permissions"])=={"activeTab","scripting","storage"}
        assert "host_permissions" not in manifest and "content_scripts" not in manifest
        quill_dir=os.environ.get("CYBTYPE_QUILL_DIST")
        if quill_dir:
            for name,url,mime,sha in [
                ("quill.js","/quill.js","text/javascript","f6157c72ac9b3f51cdead426335688a027b12405d9d6a4daadd38a676b2d7ff2"),
                ("quill.snow.css","/quill.css","text/css","1c7948cd13aa92fac6390319bc1e5e461823da171519d3a768db56164f871636")]:
                data=(Path(quill_dir)/name).read_bytes()
                assert hashlib.sha256(data).hexdigest()==sha,name
                Handler.assets[url]=(data,mime)
        trix_dir=os.environ.get("CYBTYPE_TRIX_DIST")
        if trix_dir:
            for name,url,mime,sha in [
                ("trix.umd.min.js","/trix.js","text/javascript","f434532bdda32122aa27c120ac5ca288d34795b6ae83b868e9babef5e6e14230"),
                ("trix.css","/trix.css","text/css","7a35d25d0204a594f9f89a6fef18f74321ee2dae3970da3ac11e22c4305536ac")]:
                data=(Path(trix_dir)/name).read_bytes()
                assert hashlib.sha256(data).hexdigest()==sha,name
                Handler.assets[url]=(data,mime)
        pm_dir=os.environ.get("CYBTYPE_PM_DIST")
        if pm_dir:
            # Independently reverify the exact ESM bytes served by the isolated fixture.
            from fetch_pm_fixture import PACKAGES
            for name,(_,_,sha) in PACKAGES.items():
                data=(Path(pm_dir)/(name+".js")).read_bytes()
                assert hashlib.sha256(data).hexdigest()==sha,name
                Handler.assets["/pm/"+name+".js"]=(data,"text/javascript")
        react_dir=os.environ.get("CYBTYPE_REACT_DIST")
        if react_dir:
            from fetch_react_fixture import PACKAGES as REACT_PACKAGES
            for name,(_,_,sha) in REACT_PACKAGES.items():
                data=(Path(react_dir)/(name+".js")).read_bytes()
                assert hashlib.sha256(data).hexdigest()==sha,name
                Handler.assets["/react/"+name+".js"]=(data,"text/javascript")
        cm_dir=os.environ.get("CYBTYPE_CM_DIST")
        if cm_dir:
            from fetch_codemirror_fixture import ASSETS as CM_ASSETS
            for name,mime in [("codemirror.js","text/javascript"),("codemirror.css","text/css")]:
                data=(Path(cm_dir)/name).read_bytes()
                assert hashlib.sha256(data).hexdigest()==CM_ASSETS[name][1],name
                Handler.assets["/cm/"+name]=(data,mime)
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
                    # The options page is extension-owned; only explicitly entered
                    # preferences persist. Ordinary content cannot read storage.local.
                    def options_page():
                        opt=context.new_page()
                        opt.goto(f"chrome-extension://{ext_id}/options.html")
                        expect(opt.locator("#save")).to_be_enabled()
                        return opt
                    opt=options_page()
                    visuals=ROOT/"screenshots"/"browser-options";visuals.mkdir(parents=True,exist_ok=True)
                    for width,scheme in [(390,"dark"),(900,"light")]:
                        opt.set_viewport_size({"width":width,"height":850})
                        opt.emulate_media(color_scheme=scheme)
                        assert opt.evaluate("document.documentElement.scrollWidth <= document.documentElement.clientWidth"),"options horizontal overflow"
                        expect(opt.locator("#backup")).not_to_have_attribute("open","")
                        opt.screenshot(path=str(visuals/f"options-{width}-{scheme}.png"),full_page=True)
                        opt.locator("#backup summary").click()
                        assert opt.evaluate("document.documentElement.scrollWidth <= document.documentElement.clientWidth"),"backup horizontal overflow"
                        opt.screenshot(path=str(visuals/f"options-backup-{width}-{scheme}.png"),full_page=True)
                        opt.locator("#backup summary").click()
                    opt.locator("#mode").select_option("lite")
                    opt.locator("#exceptions").fill("ghbdtn\nПрЕвЕт")
                    opt.locator("#words").fill("руддщ")
                    opt.locator("#shortcuts").fill("спс | Спасибо большое\nпревет | Приветствие")
                    opt.locator("#save").click()
                    expect(opt.locator("#status")).to_have_text("Сохранено.")
                    expect(opt.locator("#exceptions")).to_have_value("ghbdtn\nпревет")
                    # Explicit local backup: actual browser download, staged
                    # import, separate draft replacement and separate Save.
                    opt.locator("#backup summary").click()
                    initial=worker.evaluate("async ()=>{const {preferences}=await chrome.storage.local.get('preferences');return preferences}")
                    with opt.expect_download() as downloaded:
                        opt.locator("#export").click()
                    export=downloaded.value
                    assert export.suggested_filename=="CybType-settings.json"
                    exported=Path(export.path()).read_bytes()
                    backup=json.loads(exported)
                    assert set(backup)=={"format","version","preferences"} and backup["preferences"]==initial
                    assert backup["format"]=="CybType-browser-preferences" and backup["version"]==1
                    alt={"format":backup["format"],"version":1,"preferences":{"mode":"off","exceptions":["synthetic"],"words":["пример"],"shortcuts":[["пример","Тестовый пример"]]}}
                    def import_bytes(data):
                        opt.locator("#import-file").set_input_files({"name":"synthetic.json","mimeType":"application/json","buffer":data})
                    with opt.expect_file_chooser() as picker:
                        opt.locator("#choose-import").click()
                    picker.value.set_files({"name":"synthetic.json","mimeType":"application/json","buffer":json.dumps(alt,ensure_ascii=False).encode("utf-8")})
                    expect(opt.locator("#import-apply")).to_be_enabled()
                    expect(opt.locator("#mode")).to_have_value("lite")
                    assert worker.evaluate("async ()=>{const {preferences}=await chrome.storage.local.get('preferences');return preferences}")==initial
                    opt.locator("#import-apply").click();expect(opt.locator("#mode")).to_have_value("off")
                    expect(opt.locator("#shortcuts")).to_have_value("пример | Тестовый пример")
                    assert worker.evaluate("async ()=>{const {preferences}=await chrome.storage.local.get('preferences');return preferences}")==initial
                    for raw,message in [(b"{bad","Некорректный"),(b"x"*(128*1024+1),"превышает"),(b"\xff","Не удалось"),(json.dumps({**alt,"history":[]}).encode(),"Некорректный")]:
                        import_bytes(raw)
                        expect(opt.locator("#backup-status")).to_contain_text(message)
                        expect(opt.locator("#import-apply")).to_be_disabled()
                        expect(opt.locator("#mode")).to_have_value("off")
                        expect(opt.locator("#shortcuts")).to_have_value("пример | Тестовый пример")
                        assert worker.evaluate("async ()=>{const {preferences}=await chrome.storage.local.get('preferences');return preferences}")==initial
                    opt.locator("#save").click();expect(opt.locator("#status")).to_have_text("Сохранено.")
                    assert worker.evaluate("async ()=>{const {preferences}=await chrome.storage.local.get('preferences');return preferences}")==alt["preferences"]
                    import_bytes(exported);expect(opt.locator("#import-apply")).to_be_enabled()
                    opt.locator("#import-apply").click();opt.locator("#save").click()
                    expect(opt.locator("#status")).to_have_text("Сохранено.")
                    assert worker.evaluate("async ()=>{const {preferences}=await chrome.storage.local.get('preferences');return preferences}")==initial
                    # Detect another options tab updating stored preferences
                    # after a draft was opened. Never overwrite detected changes.
                    other_opt=options_page()
                    other_opt.locator("#mode").select_option("off");other_opt.locator("#save").click()
                    expect(other_opt.locator("#status")).to_have_text("Сохранено.")
                    opt.bring_to_front();opt.locator("#mode").select_option("smart");opt.locator("#save").click()
                    expect(opt.locator("#status")).to_contain_text("Настройки были изменены")
                    expect(opt.locator("#mode")).to_have_value("smart")
                    opt.locator("#reset").click();expect(opt.locator("#status")).to_contain_text("Настройки были изменены")
                    assert worker.evaluate("async ()=>{const {preferences}=await chrome.storage.local.get('preferences');return preferences.mode}")=="off"
                    other_opt.bring_to_front();other_opt.locator("#mode").select_option("lite");other_opt.locator("#save").click()
                    expect(other_opt.locator("#status")).to_have_text("Сохранено.")
                    other_opt.close();opt.bring_to_front()
                    opt.locator("#mode").select_option("lite")
                    assert worker.evaluate("async ()=>{const {preferences}=await chrome.storage.local.get('preferences');return preferences}")==initial
                    print("PREFERENCES BACKUP: actual local download, strict/sized UTF-8 import, staged draft then Save, invalid files leave saved and draft unchanged, restore exact original settings.")
                    opt.locator("#exceptions").fill("aб")
                    opt.locator("#save").click()
                    expect(opt.locator("#status")).to_contain_text("Допустимы")
                    opt.close();page.bring_to_front()
                    prime();type_text("ghbdtn руддщ ")
                    expect_value("#main","ghbdtn руддщ ")
                    assert worker.evaluate("""async ()=>{
                      const [tab]=await chrome.tabs.query({active:true,currentWindow:true});
                      const [r]=await chrome.scripting.executeScript({target:{tabId:tab.id,frameIds:[0]},
                        func:async()=>{try{await chrome.storage.local.get('preferences');return false}catch{return true}}});
                      return r.result===true;
                    }"""),"content scripts must not read local preferences"
                    off();prime();type_text("знаю что ")
                    expect_value("#main","Знаю что ")
                    off();prime();type_text("hello спс ")
                    expect_value("#main","Hello Спасибо большое ")
                    page.keyboard.press("F8");expect_value("#main","Hello спс ")
                    off();prime();type_text("спс recieve ")
                    expect_value("#main","Спасибо большое receive ")
                    off();prime();type_text("превет ");expect_value("#main","превет ")
                    off();prime("#single");type_text("спс ");expect_value("#single","спс ");off()
                    assert worker.evaluate("async ()=>Object.keys(await chrome.storage.local.get(null)).join(',')")== "preferences"
                    assert worker.evaluate("async ()=>{const {preferences}=await chrome.storage.local.get('preferences');return preferences.exceptions.join(',')+':'+preferences.words.join(',')}")== "ghbdtn,превет:руддщ"
                    assert worker.evaluate("async ()=>{const {preferences}=await chrome.storage.local.get('preferences');return preferences.shortcuts}")==[["спс","Спасибо большое"],["превет","Приветствие"]]
                    opt=options_page()
                    expect(opt.locator("#mode")).to_have_value("lite")
                    opt.locator("#mode").select_option("off");opt.locator("#save").click()
                    expect(opt.locator("#status")).to_have_text("Сохранено.")
                    opt.close();page.bring_to_front()
                    page.locator("#main").click();page.locator("#main").fill("");action("OFF")
                    type_text("ghbdtn ");expect_value("#main","ghbdtn ")
                    opt=options_page();opt.locator("#reset").click()
                    expect(opt.locator("#status")).to_have_text("Настройки сброшены.")
                    opt.close();page.bring_to_front()
                    assert worker.evaluate("async ()=>Object.keys(await chrome.storage.local.get(null)).length")==0
                    page.locator("#main").fill("")
                    # No corrections without a user action granting activeTab.
                    page.locator("#main").click();type_text("ghbdtn ")
                    expect_value("#main","ghbdtn ")
                    prime();type_text("hello ghbdtn ")
                    expect_value("#main","Hello привет ")
                    page.keyboard.press("ShiftLeft");page.keyboard.press("ShiftLeft")
                    expect_value("#main","Hello ghbdtn ")
                    off();prime();type_text("pepole ")
                    expect_value("#main","People ")
                    page.keyboard.press("F8");expect_value("#main","pepole ")
                    off();prime();type_text("computerr ")
                    expect_value("#main","Computer ")
                    page.keyboard.press("F8");expect_value("#main","computerr ")
                    off();prime();type_text("unde rstand ")
                    expect_value("#main","Understand ")
                    page.keyboard.press("F8");expect_value("#main","unde rstand ")
                    off();prime();type_text("docment ")
                    expect_value("#main","Document ")
                    page.keyboard.press("F8");expect_value("#main","docment ")
                    off();prime();type_text("accdess ")
                    expect_value("#main","Access ")
                    page.keyboard.press("F8");expect_value("#main","accdess ")
                    off();prime();type_text("автроматически ")
                    expect_value("#main","Автоматически ")
                    page.keyboard.press("F8");expect_value("#main","автроматически ")
                    off();prime();type_text("рпосто ")
                    expect_value("#main","Просто ")
                    page.keyboard.press("ShiftLeft");page.keyboard.press("ShiftLeft")
                    expect_value("#main","рпосто ")
                    off();prime();type_text("yjhvfkmyj ")
                    expect_value("#main","Нормально ")
                    page.keyboard.press("F8");expect_value("#main","yjhvfkmyj ")
                    off();prime();type_text("рук ");expect_value("#main","рук ")
                    off();prime();type_text("ghtdtn ")
                    expect_value("#main","Привет ")
                    page.keyboard.press("F8");expect_value("#main","ghtdtn ")
                    off();prime();type_text("рудддщ ")
                    expect_value("#main","Hello ")
                    page.keyboard.press("ShiftLeft");page.keyboard.press("ShiftLeft")
                    expect_value("#main","рудддщ ")
                    off();prime();type_text("руддщ ")
                    expect_value("#main","Hello ")
                    page.keyboard.press("F8");expect_value("#main","руддщ ")
                    off();prime();type_text("здра вствуйте ");expect_value("#main","Здравствуйте ")
                    off();prime();type_text("ghbdtn ");page.keyboard.press("Shift+KeyA");page.keyboard.press("ShiftLeft")
                    expect_value("#main","Привет A")
                    off();prime();type_text("ghbdtn ");page.keyboard.press("ArrowLeft");page.keyboard.press("F8")
                    expect_value("#main","Привет ")
                    off();prime();type_text("const x= ghbdtn ");expect_value("#main","const x= ghbdtn ")
                    page.keyboard.press("Enter");type_text("ghbdtn ");expect_value("#main","const x= ghbdtn \nПривет ")
                    # Initial capitalization needs a positively fresh prose boundary.
                    off();prime();type_text("hello world. next word ")
                    expect_value("#main","Hello world. Next word ")
                    off();prime();type_text("hello. world ")
                    expect_value("#main","Hello. World ")
                    off();prime();type_text("привет мир. спасибо ")
                    expect_value("#main","Привет мир. Спасибо ")
                    off();prime();type_text("hello.example next ")
                    expect_value("#main","hello.example next ")
                    off();prime();type_text("const x= hello next ")
                    expect_value("#main","const x= hello next ")
                    off();prime();type_text("hello world next word ")
                    expect_value("#main","Hello world next word ")
                    off();prime();type_text("я знаю что ")
                    expect_value("#main","Я знаю, что ")
                    page.keyboard.press("F8");expect_value("#main","Я знаю что ")
                    off();prime();type_text("я спросила где ")
                    expect_value("#main","Я спросила, где ")
                    page.keyboard.press("F8");expect_value("#main","Я спросила где ")
                    off();prime();type_text("привет коллеги ")
                    expect_value("#main","Привет, коллеги ")
                    page.keyboard.press("F8");expect_value("#main","Привет коллеги ")
                    off();prime();type_text("это привет коллеги ")
                    expect_value("#main","Это привет коллеги ")
                    off();prime();type_text("hello world. привет коллеги ")
                    expect_value("#main","Hello world. Привет, коллеги ")
                    print("GREETING CONTEXT: actual bounded Chromium start and shifted mid-line, exact comma Undo.")
                    off();prime();type_text("потому что ");expect_value("#main","Потому что ")
                    off();prime();type_text("я уверен что он приехала ")
                    expect_value("#main","Я уверен, что он приехал ")
                    off();prime();type_text("в в магазин ");expect_value("#main","В магазин ")
                    off();prime();type_text("зеленый все ");expect_value("#main","Зелёный все ")
                    off();prime();type_text("const x= знаю что ");expect_value("#main","const x= знаю что ")
                    off();prime();type_text("git checkout ghbdtn ");expect_value("#main","git checkout ghbdtn ")
                    page.keyboard.press("Enter");type_text("ghbdtn ");expect_value("#main","git checkout ghbdtn \nПривет ")
                    off();prime("#single");type_text("знаю что ");expect_value("#single","знаю что ")
                    off();prime();type_text("hello ")
                    page.keyboard.press("F8");expect_value("#main","hello ")
                    off();prime("#single");type_text("hello ")
                    expect_value("#single","hello ")
                    off();prime()
                    # Existing content and programmatic multi-character insertion are not reconstructed.
                    off();page.locator("#main").fill("previous ghbdtn");action("ON");type_text(" ")
                    expect_value("#main","previous ghbdtn ")
                    off();prime();page.locator("#main").fill("ghbdtn");type_text(" ")
                    expect_value("#main","ghbdtn ")
                    # Blur disarms; even a return to the same field needs another action.
                    page.locator("#other").click();type_text("ghbdtn ");expect_value("#other","ghbdtn ")
                    page.locator("#main").click();page.locator("#main").fill("");type_text("ghbdtn ");expect_value("#main","ghbdtn ")
                    # Explicitly selected one-line ordinary fields and search.
                    prime("#single");type_text("ghbdtn ");expect_value("#single","привет ")
                    page.keyboard.press("F8");expect_value("#single","ghbdtn ")
                    off();prime("#searchline");type_text("руддщ ")
                    expect_value("#searchline","hello ")
                    page.keyboard.press("ShiftLeft");page.keyboard.press("ShiftLeft")
                    expect_value("#searchline","руддщ ")
                    off();prime("#limited");type_text("ghbdtn ");expect_value("#limited","привет ")
                    off();prime("#dynamic");page.locator("#dynamic").evaluate("(e)=>e.setAttribute('type','password')")
                    type_text("ghbdtn ");expect_value("#dynamic","ghbdtn ")
                    page.locator("#dynamic").evaluate("(e)=>{e.type='text';e.value='';e.setAttribute('autocomplete','one-time-code')}")
                    action("!");type_text("ghbdtn ");expect_value("#dynamic","ghbdtn ")
                    for selector in ("#genericLogin","#autoUser","#digits","#accountline","#combo","#missingType","#guardedSearch"):
                        page.locator(selector).click();action("!");type_text("ghbdtn ");expect_value(selector,"ghbdtn ")
                    for selector in ("#mailLine","#urlLine"):
                        page.locator(selector).click();action("!");type_text("ghbdtn ")
                        assert page.locator(selector).input_value().strip()=="ghbdtn"
                    print("SINGLE-LINE: explicit text/search, undo, length and dynamic type; form, autofill, numeric and credential-like refusals.")
                    # Password, private, login form, readonly, masked and contenteditable rejected.
                    for selector in ("#credential","#privateNote","#authnote","#readonly","#masked","#rich","#privatePlain","#markedPlain","#loginPlain"):
                        page.locator(selector).click();action("!")
                    page.locator("#credential").fill("");type_text("ghbdtn ");expect_value("#credential","ghbdtn ")
                    # Standard tokenized/case-insensitive autofill hints and associated
                    # form controls must refuse even when IDs do not hint at sensitivity.
                    for selector in ("#fieldA","#fieldB","#fieldC","#fieldD","#fieldE","#fieldF"):
                        page.locator(selector).click();action("!");type_text("ghbdtn ");expect_value(selector,"ghbdtn ")
                    # Dynamic sensitivity stops an armed field before any more processing.
                    prime();page.locator("#main").evaluate("(e)=>e.setAttribute('data-sensitive','')")
                    type_text("ghbdtn ");expect_value("#main","ghbdtn ")
                    page.locator("#main").evaluate("(e)=>e.removeAttribute('data-sensitive')")
                    prime();page.locator("#main").evaluate("(e)=>e.setAttribute('autocomplete','SECTION-AUTH ONE-TIME-CODE')")
                    type_text("ghbdtn ");expect_value("#main","ghbdtn ")
                    page.locator("#main").evaluate("(e)=>e.removeAttribute('autocomplete')")
                    # Explicit PII/autofill/medical descriptors are refused for
                    # multiline and plaintext surfaces, not just single-line inputs.
                    for selector in ("#fieldG","#fieldH","#fieldI","#fieldJ","#fieldK","#fieldL","#fieldN"):
                        page.locator(selector).click();action("!")
                        type_text("ghbdtn ");expect_value(selector,"ghbdtn ")
                    page.locator("#fieldM").click();action("!")
                    type_text("ghbdtn ");expect(page.locator("#fieldM")).to_have_text("ghbdtn")
                    prime();page.locator("#main").evaluate("(e)=>e.setAttribute('aria-label','Patient record')")
                    type_text("ghbdtn ");expect_value("#main","ghbdtn ")
                    page.locator("#main").evaluate("(e)=>e.setAttribute('aria-label','Ordinary prose')")
                    prime();type_text("ghbdtn ");expect_value("#main","Привет ");off()
                    print("SENSITIVE DESCRIPTORS: explicit personal/medical/autofill, multiline numeric, dynamic refusal; ordinary prose still works.")
                    # Associated labels are independent descriptors, even when
                    # the selected field's own attributes are ordinary. No
                    # neighboring field's text may participate in correction.
                    for selector in ("#fieldO","#fieldP","#fieldQ","#fieldV","#fieldW","#fieldX","#fieldZ","#fieldAA","#fieldAB","#fieldAC"):
                        page.locator(selector).click();action("!")
                        type_text("ghbdtn ");expect_value(selector,"ghbdtn ")
                    expect_value("#otherLabelControl","Neighbor text")
                    page.locator("#fieldR").click();action("!")
                    type_text("ghbdtn ");expect(page.locator("#fieldR")).to_have_text("ghbdtn")
                    for selector in ("#fieldS","#fieldT","#fieldU","#fieldY","#fieldAD"):
                        prime(selector);type_text("ghbdtn ");expect_value(selector,"Привет ");off()
                    # Relabel an armed field before the boundary: the previously
                    # typed range and continuation remain literal after disarm.
                    prime("#fieldS");type_text("ghbdtn")
                    page.locator("#captionS").evaluate("(e)=>e.textContent='Patient record'")
                    type_text(" ");expect_value("#fieldS","ghbdtn ")
                    page.locator("#captionS").evaluate("(e)=>e.textContent='Ordinary prose'")
                    type_text("ghbdtn ");expect_value("#fieldS","ghbdtn ghbdtn ")
                    prime("#fieldS");type_text("ghbdtn ");expect_value("#fieldS","Привет ");off()
                    prime("#fieldU");type_text("ghbdtn")
                    page.locator("label[for=fieldU]").evaluate("(e)=>e.textContent='Date of birth'")
                    type_text(" ");expect_value("#fieldU","ghbdtn ")
                    page.locator("label[for=fieldU]").evaluate("(e)=>e.textContent='Ordinary text'")
                    prime("#fieldU");type_text("ghbdtn ");expect_value("#fieldU","Привет ");off()
                    # Bound both label text length and unresolved references.
                    page.locator("#captionS").evaluate("(e)=>e.textContent='a'.repeat(513)")
                    page.locator("#fieldS").fill("");page.locator("#fieldS").click();action("!")
                    type_text("ghbdtn ");expect_value("#fieldS","ghbdtn ")
                    page.locator("#captionS").evaluate("(e)=>e.textContent='Ordinary prose'")
                    print("LABEL GUARDS: explicit label and aria-labelledby, nested/wrapping labels, unknown/complex refs, relabel disarm, ordinary rearm; no neighboring values changed.")
                    # Associated descriptions use the same bounded descriptor guard.
                    for selector in ("#fieldAE","#fieldAF","#fieldAG","#fieldAH","#fieldAI","#fieldAK","#fieldAL"):
                        page.locator(selector).click();action("!")
                        type_text("ghbdtn ");expect_value(selector,"ghbdtn ")
                    expect_value("#otherHelpControl","Neighbor draft")
                    for selector in ("#fieldAJ","#fieldAN"):
                        prime(selector);type_text("ghbdtn ");expect_value(selector,"Привет ");off()
                    prime("#fieldAJ");type_text("ghbdtn")
                    page.locator("#helpAJ").evaluate("(e)=>e.textContent='Medical record'")
                    type_text(" ");expect_value("#fieldAJ","ghbdtn ")
                    page.locator("#helpAJ").evaluate("(e)=>e.textContent='Ordinary notes'")
                    type_text("ghbdtn ");expect_value("#fieldAJ","ghbdtn ghbdtn ")
                    prime("#fieldAJ");type_text("ghbdtn ");expect_value("#fieldAJ","Привет ");off()
                    prime("#fieldAN");type_text("ghbdtn")
                    page.locator("#fieldAN").evaluate("(e)=>e.setAttribute('aria-description','Patient record')")
                    type_text(" ");expect_value("#fieldAN","ghbdtn ")
                    page.locator("#fieldAN").evaluate("(e)=>e.setAttribute('aria-description','Free text')")
                    prime("#fieldAN");type_text("ghbdtn ");expect_value("#fieldAN","Привет ");off()
                    print("DESCRIPTION GUARDS: explicit description and describedby, aggregate label/description, nested/missing refusal, dynamic disarm, ordinary rearm; neighbor unchanged.")
                    for selector in ("#fieldAO","#fieldAP","#fieldAQ","#fieldAR","#fieldAS","#fieldAT"):
                        page.locator(selector).focus();action("!")
                        type_text("ghbdtn ");expect_value(selector,"ghbdtn ")
                    print("TECHNICAL SURFACES: explicit code descriptor, model host classes, invisible and tiny fields stay literal.")
                    # Explicit plaintext-only editing host; preserve its text-node identity.
                    plain=page.locator("#plain")
                    def plain_value(value):
                        assert plain.evaluate("(e)=>e.textContent.replace(/\\u00a0/g,' ')")==value
                        assert plain.evaluate("(e)=>e.childNodes.length===1 && e.firstChild.nodeType===3")
                    def prime_plain():
                        plain.evaluate("(e)=>e.replaceChildren()")
                        plain.click();action("ON")
                    prime_plain();type_text("hello ghbdtn ")
                    plain_value("Hello привет ")
                    page.keyboard.press("ShiftLeft");page.keyboard.press("ShiftLeft")
                    plain_value("Hello ghbdtn ")
                    off();prime_plain();type_text("руддщ ")
                    plain_value("Hello ")
                    page.keyboard.press("F8");plain_value("руддщ ")
                    off();prime_plain();type_text("здра вствуйте ");plain_value("Здравствуйте ")
                    off();prime_plain();type_text("превет ");plain_value("Привет ")
                    off();plain.evaluate("(e)=>{e.textContent='previous ghbdtn';getSelection().collapse(e.firstChild,e.firstChild.length)}");action("ON");type_text(" ");plain_value("previous ghbdtn ")
                    off();prime_plain();page.keyboard.insert_text("ghbdtn");type_text(" ");plain_value("ghbdtn ")
                    off();prime_plain();type_text("const x= ghbdtn ");plain_value("const x= ghbdtn ")
                    off();prime_plain();type_text("ghbdtn ")
                    page.keyboard.press("ArrowLeft");page.keyboard.press("F8");plain_value("Привет ")
                    off();prime_plain();type_text("ghbdtn ")
                    # Replacing an owned node with identical text makes undo stale.
                    plain.evaluate("(e)=>{e.replaceChildren(document.createTextNode(e.textContent));getSelection().collapse(e.firstChild,e.firstChild.length)}")
                    page.keyboard.press("F8");plain_value("Привет ")
                    off();prime_plain();type_text("ghbdtn ")
                    # A newly inserted child must not be flattened or changed.
                    plain.evaluate("(e)=>{const b=document.createElement('b');b.textContent='keep';e.append(b);getSelection().collapse(b.firstChild,4)}")
                    page.keyboard.press("F8");assert plain.locator("b").inner_text()=="keep"
                    assert plain.evaluate("(e)=>e.firstChild.data.replace(/\\u00a0/g,' ')")=="Привет "
                    action("!")
                    assert page.locator("#rich b").inner_text()=="Sample"
                    assert page.locator("#markedPlain b").inner_text()=="Keep formatting"
                    # After navigation default is off.
                    page.goto(url);page.locator("#main").click();type_text("ghbdtn ");expect_value("#main","ghbdtn ")
                    # A real model-based rich text editor, loaded from pinned loopback assets.
                    if quill_dir:
                        page.goto(url+"quill");page.wait_for_function("window.editor?.root?.isContentEditable")
                        page.evaluate("editor.setSelection(editor.getLength()-1,0,'user')")
                        page.wait_for_function("document.activeElement===editor.root")
                        action("ON")
                        type_text("ghbdtn ")
                        page.wait_for_function("editor.getText()==='Bold Italic\\nПривет \\n'")
                        page.keyboard.press("F8")
                        page.wait_for_function("editor.getText()==='Bold Italic\\nghbdtn \\n'")
                        assert page.evaluate("editor.getText()")=="Bold Italic\nghbdtn \n"
                        off()
                        # Follow a real Enter into a new adjacent blank paragraph
                        # without another toolbar action; prior content/format stays intact.
                        page.evaluate("editor.setContents([{insert:'Bold',attributes:{bold:true}},{insert:' Italic',attributes:{italic:true}},{insert:'\\n\\n'}]);editor.setSelection(editor.getLength()-1,0,'user')")
                        action("ON");type_text("ghbdtn ")
                        page.wait_for_function("editor.getText()==='Bold Italic\\nПривет \\n'")
                        page.keyboard.press("Enter");type_text("руддщ ")
                        page.wait_for_function("editor.getText()==='Bold Italic\\nПривет \\nHello \\n'")
                        page.keyboard.press("F8")
                        page.wait_for_function("editor.getText()==='Bold Italic\\nПривет \\nруддщ \\n'")
                        assert badge()=="ON"
                        off()
                        # Smart prose comma is a single exact owned edit, not a document scan.
                        page.evaluate("editor.setContents([{insert:'Bold',attributes:{bold:true}},{insert:' Italic',attributes:{italic:true}},{insert:'\\n\\n'}]);editor.setSelection(editor.getLength()-1,0,'user')")
                        action("ON");type_text("я знаю что ")
                        page.wait_for_function("editor.getText()==='Bold Italic\\nЯ знаю, что \\n'")
                        page.keyboard.press("F8")
                        page.wait_for_function("editor.getText()==='Bold Italic\\nЯ знаю что \\n'")
                        off()
                        # A greeting/vocative comma requires the actual fresh
                        # paragraph proof, not a shifted two-word model buffer.
                        page.evaluate("editor.setContents([{insert:'Bold',attributes:{bold:true}},{insert:' Italic',attributes:{italic:true}},{insert:'\\n\\n'}]);editor.setSelection(editor.getLength()-1,0,'user')")
                        action("ON");type_text("привет коллеги ")
                        page.wait_for_function("editor.getText()==='Bold Italic\\nПривет, коллеги \\n'")
                        page.keyboard.press("F8")
                        page.wait_for_function("editor.getText()==='Bold Italic\\nПривет коллеги \\n'")
                        off()
                        page.evaluate("editor.setContents([{insert:'Bold',attributes:{bold:true}},{insert:' Italic',attributes:{italic:true}},{insert:'\\n\\n'}]);editor.setSelection(editor.getLength()-1,0,'user')")
                        action("ON");type_text("это привет коллеги ")
                        page.wait_for_function("editor.getText()==='Bold Italic\\nЭто привет коллеги \\n'")
                        assert page.evaluate("editor.getContents().ops.slice(0,2)")==[
                            {"attributes":{"bold":True},"insert":"Bold"},
                            {"attributes":{"italic":True},"insert":" Italic"}]
                        off()
                        print("QUILL GREETING CONTEXT: exact fresh and shifted mid-line model text, formatting and native F8.")
                        # A populated or styled paragraph must never be armed.
                        page.evaluate("editor.setSelection(2,0,'user')");action("!")
                        # Fresh second paragraph: split-word repair and exact double-Shift undo.
                        page.evaluate("editor.setContents([{insert:'Bold',attributes:{bold:true}},{insert:' Italic',attributes:{italic:true}},{insert:'\\n\\n'}]);editor.setSelection(editor.getLength()-1,0,'user')")
                        action("ON")
                        type_text("здра вствуйте ")
                        page.wait_for_function("editor.getText()==='Bold Italic\\nЗдравствуйте \\n'")
                        page.keyboard.press("ShiftLeft");page.keyboard.press("ShiftLeft")
                        page.wait_for_function("editor.getText()==='Bold Italic\\nздра вствуйте \\n'")
                        off()
                        # Reverse layout and typo in another blank paragraph; Quill Delta
                        # must contain ordinary spaces, not a visual NBSP substitute.
                        page.evaluate("editor.setContents([{insert:'Bold',attributes:{bold:true}},{insert:' Italic',attributes:{italic:true}},{insert:'\\n\\n'}]);editor.setSelection(editor.getLength()-1,0,'user');editor.history.clear()")
                        action("ON");type_text("руддщ превет ")
                        page.wait_for_function("editor.getText()==='Bold Italic\\nHello привет \\n'")
                        page.keyboard.press("Control+z")
                        page.wait_for_function("editor.getText()==='Bold Italic\\n\\n'")
                        if badge()=="ON":off()
                        else:assert badge()==""
                        # A fresh paragraph with formatting enabled must stay passive.
                        page.evaluate("editor.setContents([{insert:'Bold',attributes:{bold:true}},{insert:' Italic',attributes:{italic:true}},{insert:'\\n\\n'}]);editor.setSelection(editor.getLength()-1,0,'user')")
                        action("ON")
                        page.keyboard.press("Control+b");type_text("ghbdtn ")
                        page.wait_for_function("editor.getText()==='Bold Italic\\nghbdtn \\n'")
                        assert page.evaluate("editor.getContents().ops.some(o=>o.insert==='ghbdtn ' && o.attributes?.bold===true)")
                        # Refuse populated plain paragraph and keep existing text.
                        page.evaluate("editor.setSelection(editor.getLength()-1,0,'user')")
                        if badge()=="ON":off()
                        action("!")
                        assert page.evaluate("editor.getContents().ops.slice(0,2)")==[
                            {"attributes":{"bold":True},"insert":"Bold"},
                            {"attributes":{"italic":True},"insert":" Italic"}]
                        assert page.locator(".ql-editor > p:first-child strong").inner_text()=="Bold"
                        assert page.locator(".ql-editor > p:first-child em").inner_text().strip()=="Italic"
                        print("QUILL 2.0.3: RU/EN, typo, split-word, F8/double Shift and Ctrl+Z; document model and existing formatted runs preserved.")
                    else:
                        print("QUILL: SKIPPED (provide pinned CYBTYPE_QUILL_DIST)")
                    # Real ProseMirror model; use only the selected ordinary blank
                    # paragraph and never reconstruct or flatten past styled content.
                    if pm_dir:
                        page.goto(url+"pm");page.wait_for_function("window.pm?.dom?.isContentEditable")
                        page.evaluate("pmFocusEnd()");page.wait_for_function("document.activeElement===pm.dom")
                        prefix=page.evaluate("pmMarks()")
                        action("ON");type_text("ghbdtn ")
                        page.wait_for_function("pmText()==='Bold Italic\\nПривет '")
                        page.keyboard.press("F8")
                        page.wait_for_function("pmText()==='Bold Italic\\nghbdtn '")
                        assert page.evaluate("pmMarks()")==prefix
                        off()
                        # A real model may re-render the first freshly owned
                        # character. Exercise this reproducibly, then forbid
                        # identical replacement of later or corrected nodes.
                        for _ in range(3):
                            page.evaluate("pmReset()");action("ON");type_text("g")
                            page.evaluate("""() => {const p=pm.dom.lastElementChild;
                                const n=document.createTextNode(p.textContent);
                                p.replaceChildren(n);getSelection().collapse(n,n.length)}""")
                            type_text("hbdtn ")
                            page.wait_for_function("pmText()==='Bold Italic\\nПривет '")
                            page.keyboard.press("F8")
                            page.wait_for_function("pmText()==='Bold Italic\\nghbdtn '")
                            off()
                        page.evaluate("pmReset()");action("ON");type_text("я")
                        page.evaluate("""() => {const p=pm.dom.lastElementChild;
                            const n=document.createTextNode(p.textContent);
                            p.replaceChildren(n);getSelection().collapse(n,n.length)}""")
                        type_text(" ")
                        page.wait_for_function("pmText()==='Bold Italic\\nЯ '")
                        page.keyboard.press("F8")
                        page.wait_for_function("pmText()==='Bold Italic\\nя '")
                        off()
                        page.evaluate("pmReset()");action("ON");type_text("gh")
                        page.evaluate("""() => {const p=pm.dom.lastElementChild;
                            const n=document.createTextNode(p.textContent);
                            p.replaceChildren(n);getSelection().collapse(n,n.length)}""")
                        type_text("bdtn ")
                        page.wait_for_function("pmText()==='Bold Italic\\nghbdtn '")
                        off();page.evaluate("pmReset()")
                        action("ON");type_text("ghbdtn ")
                        page.wait_for_function("pmText()==='Bold Italic\\nПривет '")
                        page.evaluate("""() => {const p=pm.dom.lastElementChild;
                            const n=document.createTextNode(p.textContent);
                            p.replaceChildren(n);getSelection().collapse(n,n.length)}""")
                        page.keyboard.press("F8")
                        page.wait_for_function("pmText()==='Bold Italic\\nПривет '")
                        assert page.evaluate("pmMarks()")==prefix
                        off();page.evaluate("pmReset()")
                        action("ON");type_text("ghbdtn ")
                        page.wait_for_function("pmText()==='Bold Italic\\nПривет '")
                        page.keyboard.press("Enter");type_text("руддщ ")
                        page.wait_for_function("pmText()==='Bold Italic\\nПривет \\nHello '")
                        page.keyboard.press("ShiftLeft");page.keyboard.press("ShiftLeft")
                        page.wait_for_function("pmText()==='Bold Italic\\nПривет \\nруддщ '")
                        assert page.evaluate("pmMarks()")==prefix
                        off();page.evaluate("pmReset()")
                        action("ON");type_text("hello world. next word ")
                        page.wait_for_function("pmText()==='Bold Italic\\nHello world. Next word '")
                        assert page.evaluate("pmMarks()")==prefix
                        off();page.evaluate("pmReset()")
                        action("ON")
                        # Capture only events from the synthetic local model, on failure.
                        page.evaluate("""() => {
                          window.cybSmartTrace=[];const ids=new WeakMap();let next=1;
                          const id=n=>{if(!n)return 0;if(!ids.has(n))ids.set(n,next++);return ids.get(n)};
                          const add=e=>{const p=pm.dom.lastChild;const n=p?.firstChild;const sel=getSelection();
                            cybSmartTrace.push([e.type,e.inputType,e.data,e.isTrusted,id(n),p?.textContent,
                              id(sel?.anchorNode),sel?.anchorOffset,sel?.anchorNode?.nodeName,sel?.anchorNode?.isConnected,sel?.anchorNode===p,sel?.anchorNode?.textContent])};
                          for(const kind of ['beforeinput','input'])pm.dom.addEventListener(kind,add,true);
                        }""")
                        type_text("я уверен что ")
                        try:
                            page.wait_for_function("pmText()==='Bold Italic\\nЯ уверен, что '",timeout=5000)
                        except Exception:
                            print("SYNTHETIC PM SMART TRACE",page.evaluate("cybSmartTrace"),"MODEL",repr(page.evaluate("pmText()")),"BADGE",badge(),flush=True)
                            raise
                        page.keyboard.press("ShiftLeft");page.keyboard.press("ShiftLeft")
                        page.wait_for_function("pmText()==='Bold Italic\\nЯ уверен что '")
                        assert page.evaluate("pmMarks()")==prefix
                        off();page.evaluate("pmReset();pm.dispatch(pm.state.tr.addStoredMark(pm.state.schema.marks.strong.create()))")
                        action("ON");type_text("ghbdtn ")
                        page.wait_for_function("pmText()==='Bold Italic\\nghbdtn '")
                        assert page.evaluate("pm.state.doc.lastChild.firstChild.marks.some(m=>m.type.name==='strong')")
                        assert page.evaluate("pmMarks()")==prefix
                        if badge()=="ON":off()
                        page.evaluate("pmReset();pm.dom.setAttribute('data-sensitive','')")
                        action("!");type_text("ghbdtn ")
                        page.wait_for_function("pmText()==='Bold Italic\\nghbdtn '")
                        page.evaluate("pm.dom.removeAttribute('data-sensitive');pmReset();pm.dom.removeAttribute('id');pm.dom.removeAttribute('role')")
                        action("!");type_text("ghbdtn ")
                        page.wait_for_function("pmText()==='Bold Italic\\nghbdtn '")
                        assert page.evaluate("pmMarks()")==prefix
                        # Explicit local shortcut expansion uses only the fresh
                        # model paragraph; never borrow the generated words as
                        # a later physical typing proof.
                        page.evaluate("pm.dom.setAttribute('id','prompt-textarea');pm.dom.setAttribute('role','textbox');pmReset()")
                        opt=options_page();opt.locator("#shortcuts").fill("спс | Спасибо большое")
                        opt.locator("#save").click();expect(opt.locator("#status")).to_have_text("Сохранено.")
                        opt.close();page.bring_to_front();page.evaluate("pmReset()")
                        action("ON");type_text("спс ")
                        page.wait_for_function("pmText()==='Bold Italic\\nСпасибо большое '")
                        page.keyboard.press("F8");page.wait_for_function("pmText()==='Bold Italic\\nспс '")
                        assert page.evaluate("pmMarks()")==prefix
                        off();opt=options_page();opt.locator("#reset").click();expect(opt.locator("#status")).to_have_text("Настройки сброшены.")
                        opt.close();page.bring_to_front()
                        print("PROSEMIRROR 1.40.0: exact model, layout, sentence capitals, adjacent paragraph, F8/double Shift; styled and sensitive refusals; explicit shortcut expansion.")
                    else:
                        print("PROSEMIRROR: SKIPPED (provide pinned CYBTYPE_PM_DIST)")
                    # Trix owns its own immutable document model and is deliberately passive.
                    if trix_dir:
                        page.goto(url+"trix")
                        page.wait_for_function("document.querySelector('trix-editor')?.editor")
                        editor=page.locator("trix-editor");editor.click()
                        editor.evaluate("(e)=>{const end=e.editor.getDocument().getLength()-1;e.editor.setSelectedRange([end,end])}")
                        page.keyboard.press("Enter")
                        page.wait_for_function("document.activeElement===document.querySelector('trix-editor')")
                        # Trix may keep italic active across Enter. Preserve its own
                        # immutable document slice rather than assume a DOM run ends there.
                        prefix=editor.evaluate("(e)=>JSON.stringify(e.editor.getDocument().getDocumentAtRange([0,11]))")
                        assert editor.evaluate("(e)=>e.editor.getDocument().getBlocks()[0].text.getAttributesAtPosition(1).bold===true && e.editor.getDocument().getBlocks()[0].text.getAttributesAtPosition(8).italic===true")
                        action("!")
                        type_text("ghbdtn ")
                        page.wait_for_function("document.querySelector('trix-editor').editor.getDocument().toString().includes('ghbdtn')")
                        model=editor.evaluate("(e)=>e.editor.getDocument().toString().replace(/\\u00a0/g,' ')")
                        assert model=="Bold Italic\nghbdtn \n",repr(model)
                        page.keyboard.press("F8")
                        assert editor.evaluate("(e)=>e.editor.getDocument().toString().replace(/\\u00a0/g,' ')")==model
                        assert editor.evaluate("(e)=>JSON.stringify(e.editor.getDocument().getDocumentAtRange([0,11]))")==prefix
                        assert editor.evaluate("(e)=>e.editor.getDocument().getBlocks()[0].text.getAttributesAtPosition(1).bold===true && e.editor.getDocument().getBlocks()[0].text.getAttributesAtPosition(8).italic===true")
                        assert editor.locator("strong").first.inner_text().strip().startswith("Bold")
                        assert editor.locator("em").first.inner_text().strip().startswith("Italic")
                        print("TRIX 2.1.21: PASS_THROUGH_ONLY; document model and original formatting preserved.")
                    else:
                        print("TRIX: SKIPPED (provide pinned CYBTYPE_TRIX_DIST)")
                    if react_dir:
                        # React-controlled fields must preserve the application's
                        # state, not just the transient native DOM value.
                        page.goto(url+"react")
                        # Official npm 18.3.1 ReactDOM UMD reports the exact prerelease
                        # build suffix internally despite the published package version.
                        page.wait_for_function("window.reactModel && document.querySelector('#reactMessage')")
                        assert page.evaluate("[React.version,ReactDOM.version]")==["18.3.1","18.3.1-next-f1338f8080-20240426"]
                        def model_value(key,value):
                            page.wait_for_function("([key,value])=>reactModel[key]===value",arg=[key,value])
                        def reset_react():
                            page.evaluate("reactReset()")
                            model_value("value","");model_value("other","");model_value("line","")
                        page.locator("#reactMessage").click();action("ON")
                        type_text("ghbdtn ")
                        expect_value("#reactMessage","Привет ");model_value("value","Привет ")
                        page.evaluate("reactRerender()");model_value("revision",1)
                        expect_value("#reactMessage","Привет ")
                        page.keyboard.press("F8")
                        expect_value("#reactMessage","ghbdtn ");model_value("value","ghbdtn ")
                        off();reset_react();page.locator("#reactMessage").click();action("ON")
                        type_text("ghbdtn ");model_value("value","Привет ")
                        page.evaluate("reactSetMessage('External synthetic update')")
                        model_value("value","External synthetic update")
                        page.keyboard.press("F8")
                        expect_value("#reactMessage","External synthetic update");model_value("value","External synthetic update")
                        off();reset_react()
                        page.locator("#reactMessage").click();action("ON")
                        type_text("hello world. next ")
                        expect_value("#reactMessage","Hello world. Next ");model_value("value","Hello world. Next ")
                        page.keyboard.press("F8");model_value("value","Hello world. next ")
                        page.locator("#reactOther").click();type_text("ghbdtn ")
                        expect_value("#reactOther","ghbdtn ");model_value("other","ghbdtn ")
                        model_value("value","Hello world. next ")
                        reset_react();page.locator("#reactMessage").click();action("ON")
                        type_text("ghbdtn");page.evaluate("reactSensitive(true)");model_value("sensitive",True)
                        type_text(" ");model_value("value","ghbdtn ")
                        page.evaluate("reactSensitive(false)");model_value("sensitive",False)
                        type_text("ghbdtn ");model_value("value","ghbdtn ghbdtn ")
                        reset_react();page.locator("#reactLine").click();action("ON")
                        type_text("ghbdtn ");expect_value("#reactLine","привет ");model_value("line","привет ")
                        page.keyboard.press("F8");model_value("line","ghbdtn ");off()
                        print("REACT 18.3.1: controlled textarea and input model parity, rerender/F8, external model update refusal, sentence capitals, blur and sensitive relabel refusal.")
                    else:
                        print("REACT: SKIPPED (provide pinned CYBTYPE_REACT_DIST)")
                    if cm_dir:
                        page.goto(url+"cm")
                        page.wait_for_function("window.cm && CodeMirror.version==='5.65.16'")
                        page.evaluate("cm.focus()")
                        assert page.evaluate("document.activeElement===cm.getInputField()")
                        action("!")
                        type_text("ghbdtn ")
                        page.wait_for_function("cm.getValue()==='const sentinel = 1;\\nghbdtn '")
                        page.locator("#ordinary").click();action("ON")
                        type_text("ghbdtn ");expect_value("#ordinary","Привет ");off()
                        assert page.evaluate("cm.getValue()")== "const sentinel = 1;\nghbdtn "
                        print("CODEMIRROR 5.65.16: real model input refused and unchanged; fresh ordinary field still works.")
                    else:
                        print("CODEMIRROR: SKIPPED (provide pinned CYBTYPE_CM_DIST)")
                    # Host-owned fixture only: demonstrate that a toggle reuses
                    # the exact engine in the isolated world and that a stale
                    # content API is stopped rather than re-injected over.
                    page.goto(url);prime()
                    assert worker.evaluate("""async ()=>{
                      const [tab]=await chrome.tabs.query({active:true,currentWindow:true});
                      const [r]=await chrome.scripting.executeScript({target:{tabId:tab.id,frameIds:[0]},
                        func:()=>{globalThis.__cybTypeTestEngine=globalThis.CybTypeEngine;return true;}});
                      return r.result;
                    }""")
                    off();prime();type_text("ghbdtn ");expect_value("#main","Привет ")
                    assert worker.evaluate("""async ()=>{
                      const [tab]=await chrome.tabs.query({active:true,currentWindow:true});
                      const [r]=await chrome.scripting.executeScript({target:{tabId:tab.id,frameIds:[0]},
                       func:()=>globalThis.__cybTypeTestEngine===globalThis.CybTypeEngine});
                      return r.result;
                    }""")
                    assert worker.evaluate("""async ()=>{
                      const [tab]=await chrome.tabs.query({active:true,currentWindow:true});
                      const [r]=await chrome.scripting.executeScript({target:{tabId:tab.id,frameIds:[0]},
                        func:()=>{const old=globalThis.CybTypeBrowserPreview;
                          globalThis.CybTypeBrowserPreview=Object.freeze({version:'synthetic-stale',toggle:old.toggle});return true;}});
                      return r.result;
                    }""")
                    action("!");type_text("ghbdtn ");expect_value("#main","Привет ghbdtn ")
                    page.reload();prime();type_text("ghbdtn ");expect_value("#main","Привет ");off()
                    print("ISOLATED WORLD: same engine on repeat toggle; stale API stopped, fresh reload activates normally.")
                    # Delay only the actual worker's internal preference read in
                    # this isolated fixture. The real action snapshot has already
                    # run. Same-origin reloads retain activeTab authority, but
                    # must not inherit the previous document's consent.
                    def begin_delayed_action():
                        worker.evaluate("""() => {
                          const original=preferencesForGesture;
                          let release;
                          const gate={blocked:false,release:()=>release?.(),
                            restore:()=>{preferencesForGesture=original;delete globalThis.__cybTestGestureGate;}};
                          globalThis.__cybTestGestureGate=gate;
                          preferencesForGesture=async()=>{
                            if(!gate.blocked){gate.blocked=true;await new Promise(r=>release=r);}
                            return original();
                          };
                        }""")
                        cdp.send("Extensions.triggerAction",{"id":ext_id,"targetId":target})
                        for _ in range(40):
                            if worker.evaluate("()=>globalThis.__cybTestGestureGate?.blocked===true"):return
                            page.wait_for_timeout(100)
                        raise AssertionError("toolbar gesture did not reach delayed synthetic preferences")
                    def finish_delayed_action():
                        worker.evaluate("()=>globalThis.__cybTestGestureGate?.release()")
                        for _ in range(50):
                            if worker.evaluate("()=>pendingActions.size===0"):break
                            page.wait_for_timeout(100)
                        else:raise AssertionError("pending toolbar action did not finish")
                        worker.evaluate("()=>globalThis.__cybTestGestureGate?.restore()")
                    def restore_delayed_action():
                        worker.evaluate("()=>{globalThis.__cybTestGestureGate?.release();globalThis.__cybTestGestureGate?.restore();}")
                    # Focus moves to another ordinary field before settings
                    # arrive: the original gesture cannot authorize it.
                    page.goto(url);page.locator("#main").click()
                    try:
                        begin_delayed_action();page.locator("#other").click()
                        finish_delayed_action()
                        assert badge()!="ON"
                        type_text("ghbdtn ");expect_value("#other","ghbdtn ")
                    finally:restore_delayed_action()
                    page.locator("#other").fill("");action("ON");type_text("ghbdtn ");expect_value("#other","Привет ");off()
                    # Reload the exact same URL while a toolbar action is
                    # pending. Its old document may not arm the new one.
                    page.goto(url);page.locator("#main").click()
                    try:
                        begin_delayed_action();page.reload();page.locator("#main").click()
                        finish_delayed_action()
                        assert badge()!="ON"
                        type_text("ghbdtn ");expect_value("#main","ghbdtn ")
                    finally:restore_delayed_action()
                    page.locator("#main").fill("");action("ON");type_text("ghbdtn ");expect_value("#main","Привет ");off()
                    # An impatient second click cancels an outstanding action,
                    # not a second concurrent observer or unintended activation.
                    page.goto(url);page.locator("#main").click()
                    try:
                        begin_delayed_action();cdp.send("Extensions.triggerAction",{"id":ext_id,"targetId":target})
                        for _ in range(40):
                            if worker.evaluate("()=>[...pendingActions.values()].some(r=>r.cancelled)"):break
                            page.wait_for_timeout(100)
                        else:raise AssertionError("rapid second action was not cancelled")
                        finish_delayed_action()
                        assert badge()!="ON"
                        type_text("ghbdtn ");expect_value("#main","ghbdtn ")
                    finally:restore_delayed_action()
                    page.locator("#main").fill("");action("ON");type_text("ghbdtn ");expect_value("#main","Привет ");off()
                    # Same-document navigation via history API invalidates
                    # an already armed field, even without a new document.
                    page.goto(url);prime()
                    page.evaluate("history.pushState(null,'','#fixture-navigation')")
                    type_text("ghbdtn ");expect_value("#main","ghbdtn ")
                    print("DOCUMENT-BOUND GESTURE: actual delayed focus/reload/second-click cancellation, same-document navigation refusal and fresh explicit activation.")

                    assert not errors,errors
                    assert all(req.startswith(url) for req in requests),requests
                    print("PASS: real extension action, opt-in field-only correction, double Shift/F8, safe code/paste/caret, plaintext-only editor including undo, protected/marked-up fields, navigation and no external page requests.")
                finally:context.close()
        finally:server.shutdown();server.server_close()
if __name__=="__main__":main()
