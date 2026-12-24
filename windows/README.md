# CybType Windows Native Preview

**Developer preview, Windows 10/11 x64 only. Use a disposable VM and synthetic text.** This is a separate native Text Services Framework (TSF) input service and a tray control panel. It is not a global keyboard hook and does not replace the standalone editor/trainer.

## What is implemented

- A user-selected English/Russian TSF profile, opt-in and off by default. A native tray control panel with pause, exit-and-pause, Windows language settings, test window and offline editor/trainer.
- Conservative local RU/EN layout repair, typo table, common split words, repeated prepositions, names/case, selected ё and grammar/comma rules. The limited C++ rules run only on a completed, service-owned composition (space boundary).
- Undo with F8 or Ctrl+Alt+Z while the last compatible correction is still in the active composition. The module checks the exact range and caret; no global hotkeys. Double Shift, system layout switching after repair, native suggestions on Tab, persistent journal/personal dictionary, animation and broad app compatibility are future work (those web-editor functions remain separate).
- No network, clipboard capture, keylogger, log file or automatic startup. Only this service's current bounded composition (at most 80 characters) and one undo transaction are held in memory. Enable/pause is a session-only event owned by the control panel: it defaults to paused and disappears on panel exit. It stores no user preferences or typed content. Only the test window, Notepad and WordPad process names are eligible, and only explicit ordinary input scopes (IS_TEXT/IS_DEFAULT), no selected text, and foreground focus. No confidential application data should be used in a pilot. Text services disabled, read-only, secure mode, password style, private, missing or unrecognized scope, clipboard/protected app and nonallowlisted processes pass through. Notepad/WordPad compatibility is not established by the build test.
- The user must deliberately select a CybType input profile; the module never changes system language defaults.

## Build and verification

Run `windows\build.cmd` from the Visual Studio x64 developer prompt (MSVC, Windows SDK). It runs 18 C++ assertions and a COM loader smoke test. The smoke validates exports, COM class/interface lifetime and no consumption in inactive/null contexts. Hosted CI separately attempts registration, COM activation and unregistration in its disposable runner. These checks do **not** prove live composition, keyboard-switch behavior or password-field behavior across real apps.

For a **manual disposable VM test only**, use the matching CI artifact and the Windows SDK/admin test environment. Copy the complete artifact to a new administrator-owned directory (e.g. C:\Program Files\CybSpark\CybTypePreview), verify SHA256SUMS.txt, then explicitly register the DLL with 64-bit elevated regsvr32. Do not register from a user-writable folder. If installation is rejected, do not bypass OS safeguards. Select an existing standard keyboard again before unregistering the DLL (`regsvr32 /u`). Do not install on a work PC until the manual acceptance tests pass.

1. Launch the control panel, open the test window. Select CybType English / Russian via Win+Space from the installed profiles. If unavailable, stop and investigate registration; do not make a default-profile change.
2. Enable the assistant in the control panel. Test synthetic `ghbdtn `, `руддщ `, `здра вствуйте `, `спосибо `, `в москве `, `знаю что `. Type a space after the word. Only explicit ordinary scopes may be repaired. Test F8 immediately after a repair, then move caret/switch app/type inside existing text and verify no unrelated text is replaced.
3. In the masked private test field, type a synthetic phrase and verify it is not repaired; verify normal pass-through on pause, protected contexts and apps outside the allowlist. Check backspace, navigation focus changes, punctuation, digit sequences, copy/paste, Alt+Tab, Shift and existing keyboard shortcuts. No network or typed-text persistence should occur.
4. Switch to a standard keyboard, exit and pause, unregister, confirm the normal keyboard still works. Record OS version, app versions, observations and remaining issues.

See [Microsoft TSF registration](https://learn.microsoft.com/en-us/windows/win32/tsf/text-service-registration) and [input scopes](https://learn.microsoft.com/en-us/windows/win32/api/inputscope/ne-inputscope-inputscope). The unsigned test module should not be installed in production. No system policy or signed-code requirement should be disabled.
