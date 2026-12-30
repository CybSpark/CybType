"""Actual offline/browser interaction test; use Playwright Chromium when available."""
from pathlib import Path
from playwright.sync_api import sync_playwright,expect
ROOT=Path(__file__).resolve().parents[1]
def main():
    with sync_playwright() as p:
        browser=p.chromium.launch(headless=True)
        page=browser.new_page(viewport={"width":1440,"height":920},device_scale_factor=1)
        requests=[];errors=[]
        page.on("request",lambda req:requests.append(req.url) if req.url.startswith(("http:","https:")) else None)
        page.on("pageerror",lambda e:errors.append(str(e)))
        page.add_init_script("""window.__syntheticCspViolations=[];
          document.addEventListener('securitypolicyviolation',e=>window.__syntheticCspViolations.push(e.effectiveDirective));""")
        page.goto((ROOT/"CybType.html").as_uri())
        # The real single-file app runs its exact hashed inline assets,
        # while an unapproved synthetic script and style cannot execute.
        page.wait_for_function("window.CybTypeEngine && window.CybTypeApp")
        expect(page.locator("footer[data-build-id]")).to_contain_text("preview")
        build_id=page.locator("footer[data-build-id]").get_attribute("data-build-id")
        assert build_id and len(build_id)==12 and all(c in "0123456789abcdef" for c in build_id)
        actual=page.evaluate("""() => {
          window.__syntheticInlineRan=false;
          const script=document.createElement('script');
          script.textContent='window.__syntheticInlineRan=true';document.body.appendChild(script);
          const probe=document.createElement('div');probe.id='cybtype-csp-probe';document.body.appendChild(probe);
          const style=document.createElement('style');style.textContent='#cybtype-csp-probe{position:fixed}';
          document.head.appendChild(style);
          const result={ran:window.__syntheticInlineRan,position:getComputedStyle(probe).position};
          script.remove();style.remove();probe.remove();return result;
        }""")
        assert actual=={"ran":False,"position":"static"},actual
        page.wait_for_function("window.__syntheticCspViolations.some(v=>v==='script-src-elem'||v==='script-src') && window.__syntheticCspViolations.some(v=>v==='style-src-elem'||v==='style-src')")
        print("OFFLINE CSP: exact hashed bundle executes, unapproved synthetic inline script/style blocked; visible deterministic build fingerprint.")

        # Default follows system appearance; explicit preference is enum-only and survives reload.
        page.emulate_media(color_scheme="dark")
        expect(page.locator("html")).to_have_attribute("data-theme","dark")
        expect(page.get_by_role("button",name="Системная тема")).to_have_attribute("aria-pressed","true")
        page.get_by_role("button",name="Светлая тема").click()
        expect(page.locator("html")).to_have_attribute("data-theme","light")
        page.reload()
        expect(page.get_by_role("button",name="Светлая тема")).to_have_attribute("aria-pressed","true")
        assert page.evaluate("localStorage.getItem('cybtype-theme-v1')")=="light"
        page.get_by_role("button",name="Тёмная тема").focus()
        page.keyboard.press("Enter")
        expect(page.locator("html")).to_have_attribute("data-theme","dark")
        assert page.get_by_role("button",name="Тёмная тема").evaluate(
            "(el) => el === document.activeElement && getComputedStyle(el).outlineStyle !== 'none'"
        )
        page.emulate_media(color_scheme="light")
        expect(page.locator("html")).to_have_attribute("data-theme","dark")
        page.get_by_role("button",name="Системная тема").click()
        expect(page.locator("html")).to_have_attribute("data-theme","light")
        page.emulate_media(color_scheme="dark")
        expect(page.locator("html")).to_have_attribute("data-theme","dark")
        page.emulate_media(color_scheme="light")
        expect(page.locator("html")).to_have_attribute("data-theme","light")
        expect(page.get_by_role("heading",name="Редактор",exact=True)).to_be_visible()
        # The global mode stays visible in the compact frame and follows the real state.
        page.locator("#pause").click()
        expect(page.locator("#mode-pill")).to_have_attribute("data-mode", "off")
        expect(page.locator("#mode-pill")).to_contain_text("Выключен")
        page.locator("#pause").click()
        expect(page.locator("#mode-pill")).to_have_attribute("data-mode", "smart")
        # Keyboard navigation must retain a visible, non-ornamental focus indicator.
        page.locator("[data-tab=editor]").focus()
        page.keyboard.press("Tab")
        assert page.locator("[data-tab=rules]").evaluate(
            "(el) => el === document.activeElement && getComputedStyle(el).outlineStyle !== 'none'"
        )
        editor=page.locator("#editor")
        editor.fill("ghbdtn")
        editor.press("Space")
        expect(editor).to_have_value("Привет ")
        page.keyboard.press("Shift");page.keyboard.press("Shift")
        expect(editor).to_have_value("ghbdtn ")
        # Newly curated everyday words are reachable via the real editor.
        editor.fill("lfkmit")
        editor.press("Space")
        expect(editor).to_have_value("Дальше ")
        page.keyboard.press("Shift");page.keyboard.press("Shift")
        expect(editor).to_have_value("lfkmit ")
        editor.fill("фссузеув")
        editor.press("Space")
        expect(editor).to_have_value("Accepted ")
        editor.fill("lfkmit@example.com")
        editor.press("Space")
        expect(editor).to_have_value("lfkmit@example.com ")
        editor.fill("здра вствуйте")
        page.locator("#check-text").click()
        expect(editor).to_have_value("Здравствуйте")
        # Explicit partial-document correction preserves surrounding text,
        # exact native selection and undo; technical context stays literal.
        editor.fill("ghbdtn ghbdtn ghbdtn")
        expect(page.locator("#check-selection")).to_be_disabled()
        editor.evaluate("(el) => {el.focus(); el.setSelectionRange(7,13)}")
        expect(page.locator("#check-selection")).to_be_enabled()
        page.locator("#check-selection").click()
        expect(editor).to_have_value("ghbdtn привет ghbdtn")
        assert editor.evaluate("(el) => [el.selectionStart,el.selectionEnd]")==[7,13]
        page.screenshot(path=str(ROOT/"screenshots/readme-selection.png"),full_page=True)
        page.locator("#undo").click()
        expect(editor).to_have_value("ghbdtn ghbdtn ghbdtn")
        editor.fill("git ghbdtn")
        editor.evaluate("(el) => {el.focus(); el.setSelectionRange(4,10)}")
        page.locator("#check-selection").click()
        expect(editor).to_have_value("git ghbdtn")
        editor.fill("здра вствуйте")
        editor.evaluate("(el) => {el.focus(); el.setSelectionRange(5,13)}")
        page.locator("#check-selection").click()
        expect(editor).to_have_value("здра вствуйте")
        page.locator("#pause").click()
        expect(page.locator("#check-selection")).to_be_disabled()
        page.locator("#pause").click()
        editor.fill("Здравствуйте")
        print("EXPLICIT SELECTION: exact bounded correction, surrounding text, selected range, Undo, technical/partial literal and paused refusal verified.")
        # The own local editor keeps working after a long continuous line.
        intro = "обычный текст " * 45
        editor.fill(intro + "ghbdtn")
        editor.press("Space")
        expect(editor).to_have_value(intro + "привет ")
        page.locator("#undo").click()
        expect(editor).to_have_value(intro + "ghbdtn ")
        protected = "git " + intro + "ghbdtn"
        editor.fill(protected)
        editor.press("Space")
        expect(editor).to_have_value(protected + " ")
        editor.fill("Здравствуйте")
        print("LONG LOCAL LINE: bounded continuation, exact Undo, full-line command guard verified.")
        # Suggestions are explicit, exact and never splice a partially selected
        # token, protected line, or stale candidate. Existing spaces stay intact.
        editor.fill("здр")
        expect(page.locator("#suggestions button").first).to_have_text("здравствуйте")
        editor.press("Tab")
        expect(editor).to_have_value("здравствуйте ")
        page.locator("#undo").click()
        expect(editor).to_have_value("здр")
        editor.fill("здр  конец")
        editor.evaluate("(el) => {el.setSelectionRange(3,3);el.dispatchEvent(new Event('select'));}")
        expect(page.locator("#suggestions button").first).to_have_text("здравствуйте")
        editor.press("Tab")
        expect(editor).to_have_value("здравствуйте  конец")
        for raw,caret in [("здравствуйте",3),("git здр",7),("здр@example.invalid",3),("здр { }",3)]:
            editor.fill(raw)
            editor.evaluate("(el,i) => {el.setSelectionRange(i,i);el.dispatchEvent(new Event('select'));}",caret)
            expect(page.locator("#suggestions button")).to_have_count(0)
            editor.press("Tab")
            expect(editor).to_have_value(raw)
        editor.fill("здр")
        expect(page.locator("#suggestions button").first).to_have_text("здравствуйте")
        editor.evaluate("(el)=>{el.value='здрabc';el.setSelectionRange(3,3);}")
        editor.press("Tab")
        expect(editor).to_have_value("здрabc")
        editor.fill("Здравствуйте")
        print("LOCAL COMPLETION: explicit Tab, existing whitespace, exact Undo, technical/partial/stale refusal verified.")
        editor.fill("систем")
        expect(page.get_by_role("button",name="систему",exact=True)).to_be_visible()
        expect(editor).to_have_value("систем")
        page.get_by_role("button",name="систему",exact=True).click()
        expect(editor).to_have_value("систему ")
        page.locator("#undo").click()
        expect(editor).to_have_value("систем")
        editor.fill("ghbdtn")
        editor.evaluate("(el)=>{el.setSelectionRange(3,3);el.dispatchEvent(new Event('select'));}")
        page.locator("#manual-ru").click()
        expect(editor).to_have_value("ghbdtn")
        editor.fill("test@example.invalid")
        page.locator("#manual-ru").click()
        expect(editor).to_have_value("test@example.invalid")
        editor.fill("hello ghbdtn")
        editor.evaluate("(el)=>{el.value+='  ';el.setSelectionRange(el.value.length,el.value.length);el.dispatchEvent(new Event('select'));}")
        expect(editor).to_have_value("hello ghbdtn  ")
        page.locator("#manual-ru").click()
        expect(editor).to_have_value("hello привет  ")
        assert editor.evaluate("(el) => el.selectionStart")==len("hello привет  ")
        page.locator("#undo").click()
        expect(editor).to_have_value("hello ghbdtn  ")
        editor.fill("Здравствуйте")
        print("LOCAL WORD TOOLS: independently licensed explicit suggestions, preserved manual caret and protected implicit tokens verified.")
        editor.fill("Это привет коллеги из соседнего отдела.")
        page.locator("#check-text").click()
        expect(editor).to_have_value("Это привет коллеги из соседнего отдела.")
        editor.fill("привет коллеги")
        page.locator("#check-text").click()
        expect(editor).to_have_value("Привет, коллеги")
        page.locator("#undo").click()
        expect(editor).to_have_value("привет коллеги")
        editor.fill("Здравствуйте")
        print("LOCAL GREETING CONTEXT: preserved ambiguous noun phrase, genuine start comma and exact Undo.")
        # Long preceding unbroken tokens must not cause quadratic last-token
        # or alphabet-indicator scans during ordinary local editor input.
        raw="a"*20000+" систем"
        editor.fill(raw)
        expect(page.locator("#text-stats")).to_have_text(f"2 слов · {len(raw)} символов")
        expect(page.locator("#layout-indicator")).to_have_text("RU • текст")
        expect(page.get_by_role("button",name="систему",exact=True)).to_be_visible()
        page.get_by_role("button",name="систему",exact=True).click()
        expect(editor).to_have_value("a"*20000+" систему ")
        page.locator("#undo").click()
        expect(editor).to_have_value(raw)
        editor.fill("a"*20000+" ghbdtn")
        page.locator("#manual-ru").click()
        expect(editor).to_have_value("a"*20000+" привет")
        editor.fill("Здравствуйте")
        print("LOCAL LONG TOKEN: actual editor stats, bounded suggestions, explicit acceptance/Undo and manual conversion.")
        page.locator("[data-tab=journal]").click()
        expect(page.locator("#journal-list")).to_contain_text("Журнал пуст")
        page.locator("[data-tab=rules]").click()
        expect(page.locator("#log-enabled")).not_to_be_checked()
        page.locator("#log-enabled").check()
        page.locator("[data-tab=editor]").click()
        editor.fill("SyntheticSecret")
        page.locator("#manual-ru").click()
        page.locator("[data-tab=journal]").click()
        expect(page.locator("#journal-list")).to_contain_text("Только категория")
        expect(page.locator("#journal-list")).not_to_contain_text("SyntheticSecret")
        with page.expect_download() as download:
            page.locator("#export-log").click()
        import json
        payload=json.loads(Path(download.value.path()).read_text(encoding="utf-8"))
        assert payload["entries"] and all(set(e)=={"rule","time"} for e in payload["entries"])
        assert "SyntheticSecret" not in json.dumps(payload)
        page.locator("#clear-log").click()
        expect(page.locator("#journal-list")).to_contain_text("Журнал пуст")
        page.locator("[data-tab=dictionary]").click()
        page.locator("#exception-input").fill("ghbdtn")
        page.locator("#add-exception").click()
        page.locator("#shortcut-input").fill("дбр")
        page.locator("#expansion-input").fill("Добрый день")
        page.locator("#add-shortcut").click()
        # Browser-compatible local dictionary transfer uses the same strict
        # JSON schema, never the entered text or editor-only rule switches.
        page.locator("#transfer-details summary").click()
        before=page.evaluate("JSON.parse(localStorage.getItem('cybtype-settings-v1'))")
        old_text=editor.input_value()
        with page.expect_download() as downloaded:
            page.locator("#dict-export").click()
        data=Path(downloaded.value.path()).read_bytes()
        exported=json.loads(data)
        assert set(exported)=={"format","version","preferences"}
        assert exported["preferences"]["exceptions"]==before["exceptions"]
        assert exported["preferences"]["shortcuts"]==[[k,v] for k,v in before["shortcuts"].items()]
        assert "SyntheticSecret" not in data.decode()
        incoming={"format":exported["format"],"version":1,"preferences":{"mode":"off","exceptions":["synthetic"],"words":["пример"],"shortcuts":[["спс","Спасибо большое"]]}}
        with page.expect_file_chooser() as picker:
            page.locator("#dict-choose").click()
        picker.value.set_files({"name":"browser.json","mimeType":"application/json","buffer":json.dumps(incoming,ensure_ascii=False).encode()})
        expect(page.locator("#dict-apply")).to_be_enabled()
        expect(page.locator("#dict-transfer-feedback")).to_contain_text("Новых записей: 3")
        assert page.evaluate("JSON.parse(localStorage.getItem('cybtype-settings-v1'))")==before
        page.locator("#dict-apply").click()
        expect(page.locator("#dict-transfer-feedback")).to_contain_text("Добавлено записей: 3")
        after=page.evaluate("JSON.parse(localStorage.getItem('cybtype-settings-v1'))")
        assert after["mode"]==before["mode"] and after["rules"]==before["rules"] and after["logEnabled"]==before["logEnabled"]
        assert after["exceptions"]==before["exceptions"]+["synthetic"]
        assert after["words"]==before["words"]+["пример"]
        assert after["shortcuts"]=={**before["shortcuts"],"спс":"Спасибо большое"}
        assert editor.input_value()==old_text
        conflict={**incoming,"preferences":{**incoming["preferences"],"shortcuts":[["дбр","Другое"]]}}
        for content,msg in [(json.dumps(conflict,ensure_ascii=False).encode(),"другим значением"),(b"{bad","Некорректный"),(b"x"*(128*1024+1),"превышает")]:
            page.locator("#dict-file").set_input_files({"name":"invalid.json","mimeType":"application/json","buffer":content})
            expect(page.locator("#dict-transfer-feedback")).to_contain_text(msg)
            expect(page.locator("#dict-apply")).to_be_disabled()
            assert page.evaluate("JSON.parse(localStorage.getItem('cybtype-settings-v1'))")==after
        page.locator("#shortcut-input").fill("длин")
        page.locator("#expansion-input").fill("Раз два три")
        page.locator("#add-shortcut").click()
        page.locator("#dict-export").click()
        expect(page.locator("#dict-transfer-feedback")).to_contain_text("Файл не создан")
        print("DICTIONARY TRANSFER: actual compatible download/import merge, text/mode/rules preserved, conflict/invalid/oversize and lossy export refused.")
        # Native TXT bridge supports punctuation and longer explicit phrases,
        # but never writes an external personal.txt or changes editor content.
        before_native=page.evaluate("JSON.parse(localStorage.getItem('cybtype-settings-v1'))")
        with page.expect_download() as downloaded:
            page.locator("#native-export").click()
        native_txt=Path(downloaded.value.path()).read_text(encoding="utf-8")
        assert downloaded.value.suggested_filename=="CybType-native-draft.txt"
        assert "shortcut | длин | Раз два три" in native_txt
        assert "SyntheticSecret" not in native_txt
        with page.expect_file_chooser() as picker:
            page.locator("#native-choose").click()
        picker.value.set_files({"name":"native.txt","mimeType":"text/plain","buffer":"word | нативный\nshortcut | ссылка | Пара слов, текст\n".encode()})
        expect(page.locator("#dict-apply")).to_be_enabled()
        assert page.evaluate("JSON.parse(localStorage.getItem('cybtype-settings-v1'))")==before_native
        page.locator("#dict-apply").click();expect(page.locator("#dict-transfer-feedback")).to_contain_text("Добавлено записей: 2")
        after_native=page.evaluate("JSON.parse(localStorage.getItem('cybtype-settings-v1'))")
        assert after_native["words"]==before_native["words"]+["нативный"]
        assert after_native["shortcuts"]=={**before_native["shortcuts"],"ссылка":"Пара слов, текст"}
        assert after_native["mode"]==before_native["mode"] and after_native["rules"]==before_native["rules"] and editor.input_value()==old_text
        page.locator("#dict-file").set_input_files({"name":"bad.txt","mimeType":"text/plain","buffer":"shortcut | ссылка | Другое\n".encode()})
        expect(page.locator("#dict-transfer-feedback")).to_contain_text("другим значением")
        assert page.evaluate("JSON.parse(localStorage.getItem('cybtype-settings-v1'))")==after_native
        print("NATIVE DICTIONARY TRANSFER: actual TXT download and staged merge, punctuation/long phrase preservation, conflict refused; no external file write.")

        page.locator("[data-tab=editor]").click()
        editor.fill("ghbdtn")
        editor.press("Space")
        expect(editor).to_have_value("ghbdtn ")
        editor.fill("дбр")
        editor.press("Space")
        expect(editor).to_have_value("Добрый день ")
        page.screenshot(path=str(ROOT/"screenshots/editor.png"),full_page=True)
        page.locator("[data-tab=rules]").click()
        expect(page.locator("#rule-list")).to_contain_text("Лишние пробелы")
        page.screenshot(path=str(ROOT/"screenshots/rules.png"),full_page=True)
        page.locator("[data-tab=trainer]").click()
        expect(page.locator(".ct-trainer-title")).to_have_text("Слепая печать")
        page.locator(".ct-trainer-input").fill("ф")
        expect(page.locator(".ct-trainer-correct")).to_have_text("ф")
        page.locator(".ct-trainer-input").fill("фx")
        expect(page.locator(".ct-trainer-weak-keys")).to_contain_text("ы — 1")
        expect(page.locator(".ct-trainer-weak-keys")).not_to_contain_text("x")
        page.get_by_role("checkbox",name="С помощником").check()
        expect(page.locator(".ct-trainer-input")).to_have_value("")
        expect(page.locator(".ct-trainer-weak-keys")).to_be_hidden()
        expect(page.locator(".ct-trainer-guide")).to_contain_text("левый мизинец")
        expect(page.locator(".ct-trainer-history-summary")).to_contain_text("Без помощника")
        expect(page.locator(".ct-trainer-history-summary")).to_contain_text("С помощником")
        remember=page.get_by_role("checkbox",name="Хранить итоги на этом устройстве")
        expect(remember).not_to_be_checked()
        page.locator(".ct-trainer-input").fill("фx")
        expect(page.locator(".ct-trainer-weak-keys")).to_contain_text("ы — 1")
        page.wait_for_timeout(1100)
        page.locator(".ct-trainer-input").fill("фыва олдж фыва олдж ва ол ды жф алов фыва")
        expect(page.locator(".ct-trainer-history-summary")).to_contain_text("Завершено: 1")
        assert page.evaluate("localStorage.getItem('cybtype-trainer-aggregate-v1') === null")
        remember.check()
        aggregate=page.evaluate("JSON.parse(localStorage.getItem('cybtype-trainer-aggregate-v1'))")
        assert set(aggregate)=={"ru:0:assist"} and set(aggregate["ru:0:assist"])=={"sessions","attempts","errors","ms","fixes"}
        drill=page.get_by_role("button",name="Тренировать сложные клавиши")
        expect(drill).to_be_enabled()
        drill.click()
        practice_text=page.locator(".ct-trainer-prompt").text_content()
        assert "ы" in practice_text and "x" not in practice_text
        page.locator(".ct-trainer-input").fill(practice_text[:1])
        page.wait_for_timeout(1100)
        page.locator(".ct-trainer-input").fill(practice_text)
        expect(page.get_by_role("button",name="Вернуться к уроку")).to_be_enabled()
        assert page.evaluate("JSON.parse(localStorage.getItem('cybtype-trainer-aggregate-v1'))")==aggregate
        page.get_by_role("button",name="Вернуться к уроку").click()
        expect(page.locator(".ct-trainer-input")).to_have_value("")
        remember.uncheck()
        assert page.evaluate("localStorage.getItem('cybtype-trainer-aggregate-v1') === null")
        page.get_by_role("button",name="Очистить результаты").click()
        expect(page.locator(".ct-trainer-history-summary")).not_to_contain_text("Завершено: 1")
        page.screenshot(path=str(ROOT/"screenshots/trainer.png"),full_page=True)
        # Review actual content in both themes at desktop and mobile widths.
        for theme,theme_name in (("dark","Тёмная тема"),("light","Светлая тема")):
            page.get_by_role("button",name=theme_name).click()
            for width,height in ((1440,920),(390,844)):
                page.set_viewport_size({"width":width,"height":height})
                for tab in ("editor","rules","dictionary","journal","trainer"):
                    page.locator(f"[data-tab={tab}]").click()
                    expect(page.locator(f"#tab-{tab}")).to_be_visible()
                    assert page.evaluate("document.documentElement.scrollWidth <= window.innerWidth"),(theme,width,tab)
                    if tab in ("editor","trainer"):
                        path=f"{theme}-{width}-{tab}.png"
                        page.screenshot(path=str(ROOT/"screenshots"/path),full_page=True)
        page.locator("[data-tab=editor]").click()
        page.locator(".examples summary").focus()
        page.keyboard.press("Enter")
        expect(page.locator(".examples")).to_have_attribute("open","")
        expect(page.locator("[data-sample]").first).to_be_visible()
        page.keyboard.press("Enter")
        page.locator("#editor").fill("ghbdtn")
        page.get_by_role("button",name="Тёмная тема").click()
        expect(page.locator("#editor")).to_have_value("ghbdtn")
        expect(page.locator("#mode-pill")).to_have_attribute("data-mode","smart")
        for theme_name in ("Светлая тема","Тёмная тема"):
            page.get_by_role("button",name=theme_name).click()
            ratios=page.evaluate("""() => {
              const style=getComputedStyle(document.documentElement);
              const rgb=v=>v.trim().match(/[0-9a-f]{2}/gi).map(s=>parseInt(s,16)/255);
              const lum=v=>rgb(v).map(x=>x<=0.04045?x/12.92:((x+0.055)/1.055)**2.4).reduce((a,x,i)=>a+x*[0.2126,0.7152,0.0722][i],0);
              const ratio=(a,b)=>{const [m,n]=[lum(style.getPropertyValue(a)),lum(style.getPropertyValue(b))].sort((a,b)=>a-b);return (n+.05)/(m+.05)};
              return [["--text","--surface"],["--muted","--surface"],["--accent","--accent-soft"],["--on-accent","--accent"],["--error","--surface"],["--success","--bg"]].map(([a,b])=>ratio(a,b));
            }""")
            assert min(ratios)>=4.5,(theme_name,ratios)
        assert not requests,requests
        assert not errors,errors
        # Public README screenshots: a fresh offline editor with actual
        # synthetic corrections and an idle trainer (not automated WPM).
        demo=browser.new_page(viewport={"width":1280,"height":920},device_scale_factor=1)
        demo_requests=[];demo_errors=[]
        demo.on("request",lambda req:demo_requests.append(req.url) if req.url.startswith(("http:","https:")) else None)
        demo.on("pageerror",lambda e:demo_errors.append(str(e)))
        demo.goto((ROOT/"CybType.html").as_uri())
        demo.get_by_role("button",name="Светлая тема").click()
        raw="ghtdtn! я проверил что документ готов.\nздра вствуйте! зеленый текст исправлен.\nрудддщ world."
        expected="Привет! Я проверил, что документ готов.\nЗдравствуйте! Зелёный текст исправлен.\nHello world."
        demo.locator("#editor").fill(raw)
        demo.locator("#check-text").click()
        expect(demo.locator("#editor")).to_have_value(expected)
        demo.screenshot(path=str(ROOT/"screenshots/readme-editor.png"),full_page=True)
        demo.locator("[data-tab=trainer]").click()
        demo.get_by_role("button",name="Тёмная тема").click()
        demo.get_by_role("checkbox",name="С помощником").uncheck()
        expect(demo.locator(".ct-trainer-input")).to_have_value("")
        assert demo.evaluate("document.documentElement.scrollWidth <= window.innerWidth")
        demo.screenshot(path=str(ROOT/"screenshots/readme-trainer.png"),full_page=True)
        assert not demo_requests,demo_requests
        assert not demo_errors,demo_errors
        demo.close()
        browser.close()
if __name__=="__main__":
    (ROOT/"screenshots").mkdir(exist_ok=True);main()
