# CybType browser preview (MV3)

This independent Chromium-compatible preview is not a native Windows language switcher. It uses the existing local JavaScript engine, in an isolated extension content world, only after an explicit toolbar action. No native messaging or OS keyboard hooks. It does not change the operating system input language.

## Try it in a disposable browser profile

1. Download the verified CI artifact, confirm SHA-256, extract the inner ZIP. Or run `python browser-extension/build.py /path/to/new/output` from the exact checkout.
2. Open the extensions manager in a disposable Chromium-compatible browser. Load the unpacked folder only if browser policy permits. Do not disable browser or organizational controls. Never test on confidential records or production accounts.
3. Focus an ordinary empty plain-text multiline field (HTML textarea) on a local test page. Click CybType's toolbar button. ON indicates the selected field only. If the badge is !, this field is not supported. Click again to disable; moving focus or leaving the page also disables it.
4. Type synthetic `ghbdtn `, `руддщ `, `здра вствуйте `. Corrections occur on Space. F8 or two short releases of the same Shift can undo the last exact compatible correction. Ctrl+Shift and ordinary Shift typing are not shortcut triggers.

No persistent website permissions, storage, network service, background capture, or logging. The action requests temporary active-tab permission and only the top frame. Selected text areas require writable, visible and non-sensitive descriptors. Passwords, single-line inputs, masked/readonly fields, login forms, iframes and contenteditable editors are not supported. Only freshly typed letters/spaces from an observed line boundary and one bounded owned fragment are retained; pastes, uncertain or code-like lines, non-collapsed selections and changed cursor/ranges are not rewritten. Existing page text is not scanned. Web pages still receive their own input events; no guarantee a site's own scripts will accept a replacement.

The browser test runs in a newly created local Chromium profile on a synthetic loopback page through the real extension action. It checks opt-in, RU/EN repair, split words, undo, focus, private fields, code/paste and navigation. Separate branded Chrome/Edge manual acceptance is required; the browser extension is not listed in a browser store. The existing native TSF tests keep unknown browser scopes passive.
