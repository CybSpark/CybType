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
        page.goto((ROOT/"CybType.html").as_uri())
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
        editor.fill("здра вствуйте")
        page.locator("#check-text").click()
        expect(editor).to_have_value("Здравствуйте")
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
        page.get_by_role("checkbox",name="С помощником").check()
        expect(page.locator(".ct-trainer-input")).to_have_value("")
        expect(page.locator(".ct-trainer-guide")).to_contain_text("левый мизинец")
        expect(page.locator(".ct-trainer-history-summary")).to_contain_text("Без помощника")
        expect(page.locator(".ct-trainer-history-summary")).to_contain_text("С помощником")
        remember=page.get_by_role("checkbox",name="Хранить итоги на этом устройстве")
        expect(remember).not_to_be_checked()
        page.locator(".ct-trainer-input").fill("ф")
        page.wait_for_timeout(1100)
        page.locator(".ct-trainer-input").fill("фыва олдж фыва олдж ва ол ды жф алов фыва")
        expect(page.locator(".ct-trainer-history-summary")).to_contain_text("Завершено: 1")
        assert page.evaluate("localStorage.getItem('cybtype-trainer-aggregate-v1') === null")
        remember.check()
        aggregate=page.evaluate("JSON.parse(localStorage.getItem('cybtype-trainer-aggregate-v1'))")
        assert set(aggregate)=={"ru:0:assist"} and set(aggregate["ru:0:assist"])=={"sessions","attempts","errors","ms","fixes"}
        remember.uncheck()
        assert page.evaluate("localStorage.getItem('cybtype-trainer-aggregate-v1') === null")
        page.get_by_role("button",name="Очистить результаты").click()
        expect(page.locator(".ct-trainer-history-summary")).not_to_contain_text("Завершено: 1")
        page.screenshot(path=str(ROOT/"screenshots/trainer.png"),full_page=True)
        page.set_viewport_size({"width":390,"height":844})
        # At a narrow width, all five actual task surfaces remain reachable without
        # horizontal document overflow, not just the initial trainer screen.
        for tab in ("editor","rules","dictionary","journal","trainer"):
            page.locator(f"[data-tab={tab}]").click()
            expect(page.locator(f"#tab-{tab}")).to_be_visible()
            assert page.evaluate("document.documentElement.scrollWidth <= window.innerWidth"),tab
            if tab == "editor":
                page.screenshot(path=str(ROOT/"screenshots/mobile-editor.png"),full_page=True)
        page.screenshot(path=str(ROOT/"screenshots/mobile.png"),full_page=True)
        assert not requests,requests
        assert not errors,errors
        browser.close()
if __name__=="__main__":
    (ROOT/"screenshots").mkdir(exist_ok=True);main()
