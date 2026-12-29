![CybType — CybSpark](docs/cover.jpg)

# CybType

**Remember what you wanted to type, not what your keyboard happened to type.**

A lightweight, offline RU/EN input-assistance prototype and touch-typing trainer by CybSpark. This is original software, not a Yandex Punto Switcher clone or an affiliation.

[Русское описание](README.ru.md) · [Native platform roadmap](NATIVE.md) · [Design system](DESIGN.md)

**v0.2.2-preview:** expanded conservative input rules, opt-in numeric lesson progress and a separate experimental Windows TSF input method. Both use a restrained, local-first interface. Earlier releases may retain the previous appearance.

## Choose an input path

- **Without extra Windows keyboard profiles:** the offline editor or the separate
  [browser extension](browser-extension/README.md), with explicit field activation.
- **Native Windows preview:** two additional CybType TSF profiles; standard RU/EN
  remain unchanged. Actual compatibility depends on a positively verified input
  surface. Review the [compatibility matrix](windows/COMPATIBILITY.md).
- **Ordinary-layout Office experiment:** [fixed-rule trial](office-preview/README.md)
  in a disposable profile only; real Office behavior is not yet verified.

## Run now

Open **CybType.html** in a modern browser. It contains all scripts/styles and runs offline on Windows, Linux and macOS. Hardware keyboard shortcuts depend on the platform. No installation, account, network or global keyboard monitoring is needed.

Alternatively, Python 3.10+ and a browser:

    python cybtype.py

The launcher serves the application on loopback only. No runtime third-party packages are needed.

## Standalone editor and trainer features

- Conservative automatic wrong-layout repair (RU ↔ EN), bounded common-typo dictionary, accidental word splits, two capitals, sentence starts, a small list of names/places, explicit ё substitutions, duplicate function words and a few context-specific grammar/punctuation rules.
- Preview vocabulary expansion: 684 additional everyday RU/EN forms (248 Russian, 436 English), checked against shared synthetic layout fixtures. This remains a bounded dictionary; unknown and ambiguous input is not automatically guessed.
- Rules can be enabled individually. Smart, Lite and Off modes; Lite omits contextual grammar and comma insertion and reduces trainer updates. The dictionaries are small and do not claim grammar completeness. Unknown or ambiguous words may remain unchanged. Very long lines are left unchanged during automatic tail correction when the full context cannot be verified.
- User vocabulary, words excluded from correction and abbreviation expansions; autocomplete suggestions accepted with Tab or a click. Manual selection/word layout conversion, full-text explicit check, copy and TXT export.
- Double solo Shift (or Ctrl+Alt+Z) cancels the last compatible edit in the editor; it will not overwrite a changed fragment. The session correction journal is opt-in and records only timestamp and rule category; never before/after text, even in exports.
- 12 original typing lessons, RU/EN, raw attempts CPM/WPM (five characters), raw error count and accuracy separated from assisted fixes, exact completion progress, pause/reset and finger guidance. Optional local numeric totals for completed lessons distinguish assisted and unassisted practice. Changing the lesson toggle restarts the lesson; global pause always disables correction, and mixed-mode attempts are not added to totals. Saved results can be erased.

**Standalone scope:** `CybType.html` performs automatic repairs only in its own editor and trainer. It does not switch the operating system keyboard, register global hotkeys or monitor other applications. The separate Windows native developer preview below is optional; it is not part of the browser editor. Review corrections before using the text. No AI/cloud model is used.

Appearance: light, dark or system in the offline editor and trainer. The browser stores only the appearance choice; the native Windows panel has the same three modes for its current session and respects Windows high contrast. System window frames and dialogs remain native.

## Privacy

Editor and training text stay in memory and are not saved to localStorage or sent anywhere. User-entered rules, exceptions, custom words and shortcuts are stored locally in the browser. Trainer progress is session-only unless explicitly saved: only bounded numeric aggregates per lesson and mode, no raw text, events or timestamps. Do not enter secrets in shortcuts. The correction journal defaults to off and stores only session timestamps and categories; exporting editor text is a separate explicit action. No network lookups, telemetry, global keyboard hooks, background input scraping or automatic clipboard access. Browser text services may operate independently of this app.

## Development

    node --test tests/*.test.js
    python build_offline.py

The offline build has a network-blocking Content Security Policy. The optional local static server accepts loopback Host only. A real Chromium interaction test is included for CI; core and simulated trainer tests also run without Chromium.

Broader native compatibility requires platform-specific input methods, testing of secure fields, app exclusions, focus and composition, undo correctness, larger offline dictionaries, memory/performance and cross-platform packaging.

## Automated packaging

GitHub Actions is configured to create unsigned editor-launcher development artifacts on Windows x64, Linux x64 and the hosted macOS runner. These development workflows smoke-test each launcher on its build OS and record the actual architecture and SHA-256 manifest when a build succeeds. The same offline HTML is the no-install fallback across platforms. These are not native OS input methods. Before releasing executable files, review the exact runtime license notices and build/test results.

## Windows native developer preview

The separate **Windows x64 OS** developer preview includes x64 and x86 TSF modules and one x64 control panel. It is distributed independently of the standalone HTML and remains experimental, disabled for correction by default. See [Windows preview](windows/README.md) for scope, build and VM acceptance tests. It is not a generally verified system-wide keyboard.

## Native Rust language core

The desktop preview now builds its bounded RU/EN language rules as a dependency-free **Rust** static library. The Windows text-service and tray control use a narrow C++ adapter to the Rust UTF-16 ABI; existing standalone HTML/JavaScript remains separate. Smart and Lite are session-selectable in the native control panel, with correction paused by default. Rust also provides bounded personal vocabulary, exception and prefix-suggestion APIs for future native UI integration. The portable core is designed for Windows, Linux and macOS; successful core builds do not establish native input-method compatibility. **Native macOS/Linux keyboard integration is not released.**

Earlier hosted Windows tests verified composition and F8 in isolated RichEdit and classic Notepad. The security preview requires fresh ordinary scope before a Space transition; classic Notepad is deliberately Enter-only now. These results do not guarantee compatibility with new Notepad, other Windows versions or arbitrary applications. See [native preview requirements](windows/README.md).

The native Windows preview now uses the local personal-rule file and displays explicit Tab completions in Smart mode. See [personal rules](windows/README.md#personal-rules-and-tab-preview). The native panel also has a separately opt-in, session-only correction event journal with category counters and a bounded history; it records no typed text. An optional native preview can switch the real Windows input language on Enter after a single-word layout repair, preserving F8 before commit; two short solo presses of the same Shift can request the same guarded undo. A separate Space preview permits a transition in ordinary RichEdit fields and attempts it in other explicit ordinary TSF stores with opt-in system mode when fresh scope and exact committed range are verified; classic Notepad retains composition/F8 before Enter but not instant Space switching.

**Microsoft Word candidate:** the optional desktop Word preview is deliberately
off until explicitly enabled. The exact preview `52ce3d0` passed 6/6 short-pause
paragraph-entry corrections, 4/4 ordinary-word transitions, 20/20 consecutive
words at an additional 65 ms key-call delay, Ctrl+Z and content-control
refusal in Word x86. Unpaced stress was 17/20; other versions are unverified. The next candidate adds equal-length spelling, ё and selected capitalization after Space with the same guarded NativeOM path; actual Word x86 runtime 6874660 confirmed six repairs including Russian spelling, ё, capitalization, both layout directions and Ctrl+Z. This is not general Word compatibility; see [Word manual acceptance](windows/WORD-ACCEPTANCE.md).

**System-wide candidate:** a separately opt-in TSF mode permits explicitly
ordinary text contexts in previously unlisted applications, with exact
executable exclusions and no global keyboard hooks. Generic unknown/default/private scopes remain passive.
See [native limits](windows/README.md#system-wide-developer-preview) and
[separate x86 preview](windows/README-x86.md).

## Standard keyboard layout research

The [Office AutoCorrect trial](office-preview/README.md) is a separate, opt-in proof of concept for ordinary RU/EN profiles without CybType keyboard registration. It uses a tiny curated pack in an isolated Office profile; real Office acceptance is pending. It is not a replacement for the TSF service, does not switch input language, and is not included in the installer.

## Unified installer developer preview

The optional Inno Setup builder in [installer/](installer/) packages both the
x64 and x86 text service on **x64 Windows**, with one x64 control panel.
The installer uses the protected Program Files directory and registers
the profiles once, adding the same owned COM class in the 32-bit registry
view. It refuses to overwrite an existing registration or unexpected directory.
It does not start the program, select a default keyboard, disable security
policy or alter personal settings. Select a standard keyboard and exit the
control panel before removing the preview. A loaded DLL may remain locked until
Windows restarts; it must be queued for deletion rather than forcibly unloaded.
Actual dual registration, removal and ordinary input are checked in the
[installer workflow](.github/workflows/windows-installer.yml). See the
[installation notice](installer/INSTALL-NOTICE.txt). Unsigned; use a disposable
test environment only, not a production or confidential-data workstation.

The separate [browser acceptance workflow](.github/workflows/windows-tsf-browser.yml)
opens newly created local synthetic pages in isolated browser profiles. The real Chrome and Edge acceptance reports showed `PASS_THROUGH_ONLY`: text
was passed through, including protected fields, and automatic correction in those
browsers was not demonstrated. This is a safe limitation, not supported browser
wide correction. Unknown input scopes remain passive.

## Screenshots

Actual v0.2.2 browser editor and isolated Windows control-panel captures from CI 51665731949, with synthetic input only.

![CybType editor](docs/editor-v0.2.2.png)

![CybType Windows control panel](docs/control-panel-v0.2.2.png)

[Typing trainer v0.2.2 — actual automated UI capture](docs/trainer-v0.2.2.png). The displayed speed is automated fixture input, not a human benchmark.

## Separate browser extension candidate

The optional [browser preview](browser-extension/README.md) is deliberately separate from native TSF. It uses temporary active-tab permission, a single explicitly selected ordinary textarea, supported explicit one-line text/search field, simple plaintext-only editing host, or fresh ordinary paragraph in experimental Quill mode and the existing offline language engine. It does not change the OS input language or claim full Chrome/Edge/Word support. See its acceptance workflow and limitations before testing.

**Initial capitals candidate:** Smart native mode capitalizes a known same-alphabet first word in a positively empty ordinary text store. Browser extension 0.1.3 additionally recognizes a fully observed prose sentence boundary in ordinary multi-line editors. The separate Word path is unchanged, and the ChatGPT desktop app remains unverified.
