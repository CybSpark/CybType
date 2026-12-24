# CybType: platform integration and privacy acceptance criteria

## One engine, separate input services

The v0.1 prototype is a standalone editor and trainer. Native system-wide integration is not implemented or tested yet. The safe route is a user-selected input method, not passive keyboard logging, screenshot reading, clipboard interception, or injecting keystrokes into unknown windows.

| Platform | Proposed native adapter | Verification required |
| --- | --- | --- |
| Windows 10/11 | Text Services Framework (TSF) text service, registered by explicit installer; [Microsoft TSF docs](https://learn.microsoft.com/en-us/windows/win32/tsf/text-services-framework) | x64 and x86 app contexts, work profile, Word, Notepad, browser inputs, TSF InputScope and read-only/password controls, composition and undo, uninstall |
| macOS | InputMethodKit user-enabled source; [Apple InputMethodKit](https://developer.apple.com/documentation/inputmethodkit) | Intel and Apple Silicon, permissions and secure entry, Terminal, editors and browsers, selected layout |
| Linux | IBus engine / Fcitx5 alternative; [IBusEngine API](https://ibus.github.io/docs/ibus-1.5/IBusEngine.html) | GNOME/KDE under X11 and Wayland where the compositor/app supports IME; no evasion of Wayland restrictions |
| Android | User-selected InputMethodService; [Android IME](https://developer.android.com/develop/ui/views/touch-and-input/creating-input-method) | native input types, password/PIN/private and no-personalized-learning flags, no network permission, hardware keyboard variants |
| iOS/iPadOS | User-enabled keyboard extension without full network access; [Apple keyboard interface](https://developer.apple.com/documentation/uikit/configuring-a-custom-keyboard-interface) | secure fields and phone pads remain with system keyboard; apps may block custom keyboards; respect restrictions |

The shared engine currently has a JavaScript API: `correctTail(text, settings)`, `correctText(text, settings)`, `convertLayout(text, "ru"|"en")` and `suggest(prefix, settings)`. Native runtime may embed a tiny JS runtime or port the pure rules; fixture compatibility must be enforced before release. Rich grammar can eventually be an optional local model or dictionary module; low-memory mode remains bounded and does not require Java/cloud AI. Select open-source lexicons only after checking use and redistribution licenses.

## Privacy and reliability acceptance tests

1. Explicit installation, visible on/off state and immediate pause. No background key logger, boot persistence without the user's choice, raw keystroke journal, server transmission or inspection of unrelated apps.
2. Process only the active authorized composition/text-store context. Protected password/PIN/payment/unknown fields are pass-through; fail closed when scope cannot be verified. No personal learning or journal in sensitive/no-learning contexts.
3. Per-app denylist and per-word exceptions. Disable code editors/terminals by default until app compatibility is proven; protect URLs, emails, numbers, paths, identifiers and unusual mixed scripts. Never manipulate user text to remove a privacy or OS restriction.
4. Only correct high-confidence completed words and bounded context. A native undo stores one ephemeral edit transaction, validates the same focused text context, and never overwrites newer typed characters.
5. Native language selection changes only through supported OS APIs. Physical and virtual key behavior are separate. Double Shift is configurable/disableable and must not interfere with accessibility shortcuts.
6. Measure CPU/RAM on weak hardware. Provide off/lite/smart modes, no forced service or network. Local settings readable and removable; optional session journal records bounded metadata-only correction events, never typed text or before/after strings.
7. Test on real supported OS versions and synthetic documents. Clearly disclose unverified combinations rather than claim universal reliability.
