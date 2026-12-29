# CybType: desktop platform integration and privacy acceptance

## Current preview and purpose

CybType is a desktop-first typing assistant. Android and iOS are outside
the current project scope. The same bounded language rules are implemented
in the dependency-free Rust core and the standalone JavaScript editor;
the browser extension uses the JavaScript engine. The [compatibility
matrix](windows/COMPATIBILITY.md) and build-specific CI are the source of
truth for supported routes, not a general claim of system-wide input.

| Route | Current scope |
| --- | --- |
| Ordinary Russian/English keyboards | Standalone HTML editor and independent, explicitly activated Chromium extension. These do not modify OS keyboard lists. |
| Windows 10/11 native preview | User-selected TSF service; x64 and x86 components in one x64 Windows installer. Classic Notepad and synthetic ordinary RichEdit tested; separate restricted Word candidate with older x86 evidence; recent Word and ChatGPT Desktop unverified. |
| Linux native input | Actual private IBus protocol fixture with both Rust layout repairs and scope/focus safeguards; one real synthetic GTK3 entry correction and exact old-widget preedit transfer. Re-focus stayed literal; no native correction package or real desktop acceptance. Fcitx5 is an alternative framework, not an installed dependency. |
| macOS native input | Possible user-enabled InputMethodKit source; no implementation or live acceptance yet. |
| LibreOffice Writer app-local research | [Private Writer fixture](linux/WRITER-RESEARCH.md): exact built-in correction and Undo, technical-context blocker; separate explicit selection Rust proof. Not released. |
| Linux/macOS portable editor | [Exact tested hosts and architectures](docs/PORTABLE-DESKTOP.md), own local editor/trainer only. Not a native input method. |

### Why ordinary system keyboard profiles matter

Windows distinguishes a keyboard-layout profile from a text-input processor
profile, including the processor CLSID and profile GUID. The supported TSF
activation API selects one such profile; it is not a mechanism to inject
CybType processing into an unrelated stock layout. See
[Microsoft ActivateProfile](https://learn.microsoft.com/en-us/windows/win32/api/msctf/nf-msctf-itfinputprocessorprofilemgr-activateprofile)
and [TF_INPUTPROCESSORPROFILE](https://learn.microsoft.com/en-us/windows/win32/api/msctf/ns-msctf-tf_inputprocessorprofile).

The native preview deliberately leaves ordinary RU/EN profiles untouched.
Hosted installer acceptance verifies stock literal typing before installation,
after activation, after upgrade with both old DLLs locked, and after removal.
Two additional CybType profiles are still required for native correction.
In the ordinary-layout path, use the independent browser extension, standalone
editor, or a separately authorized app-local adapter. The Office AutoCorrect
trial is only an isolated experiment; it does not change the real Office
dictionary or establish system-wide behavior.

## Desktop-native research gate

Linux and macOS have their own input-service contracts and are not Windows
TSF clones. The research route is a user-selected input source rather than
a global keyboard observer or synthetic key injector.

- **Linux:** IBus exposes per-context purpose/hints and focus events via D-Bus.
  A purpose is a hint, potentially default/unknown; it must never alone grant
  edit permission. [IBusEngine](https://ibus.github.io/docs/ibus-1.5/IBusEngine.html)
  and [IBusInputContext](https://ibus.github.io/docs/ibus-1.5/IBusInputContext.html).
  Fcitx5 supports different input paths depending on compositor/client;
  [Fcitx Wayland documentation](https://www.fcitx-im.org/wiki/Using_Fcitx_5_on_Wayland).
  No compositor bypass or global X11 hook.
- **macOS:** InputMethodKit manages input sessions and client interaction.
  [Apple InputMethodKit](https://developer.apple.com/documentation/InputMethodKit)
  and [IMKInputController](https://developer.apple.com/documentation/inputmethodkit/imkinputcontroller).
  Future work must prove secure entry, focus and selection boundaries with a
  signed/notarized user-enabled source as appropriate. Do not equate any
  accessibility or event-tap permission with permission to rewrite text.

The first Linux milestone is a private synthetic IBus metadata-only probe:
`linux/` does not install an engine on a user's desktop. A separate [synthetic composition fixture](https://github.com/CybSpark/CybType/actions/runs/52624189835) verified actual IBus preedit and Rust correction in its own private context, including both layout directions and old-context raw focus-loss commit. A separate [private GTK3 fixture](https://github.com/CybSpark/CybType/actions/runs/52627437316)
verified one ordinary correction, old-widget raw preedit commit and protected
field pass-through; re-focus stayed literal with metadata unverified. An
[explicit host-only metadata change](https://github.com/CybSpark/CybType/actions/runs/52628236092)
kept no-spellcheck literal and rearmed correction after a fresh ordinary hint
and boundary; no permission can be manufactured on re-focus. Dynamic
scope changes can cancel a raw pending word. It is not a distributable IME.
Broader toolkit/compositor tests and proof of input ownership, commit/cancel
behavior, secure scopes, focus transitions and user opt-in must precede any
actual native correction implementation. A custom source may
still add a source to the system selector; ordinary-layout-only operation
must be tested separately rather than assumed.

## Reliability and privacy acceptance

1. Explicit installation, visible on/off state and immediate pause. No
   background keyboard logger, boot persistence without choice, raw
   keystroke journal, clipboard interception, server transmission or
   inspection of unrelated apps.
2. Process only a fresh owned composition in a positively identified ordinary
   field. Passwords, PIN, payment, unknown and private fields pass through.
   Do not treat scope metadata as an operating-system isolation boundary.
3. Per-app denylist and per-word exceptions. Technical editors, terminals,
   URLs, paths, mixed scripts, numbers and identifiers remain literal.
4. Only correct high-confidence completed words and bounded context. Undo
   must recheck the same context and exact owned range; never overwrite newer
   text. Where that proof is unavailable, do not implement post-commit undo;
   keep the host application's native undo.
5. Native profile switching only via supported platform APIs and explicit
   activation. No hidden defaults or silent additions. Modifier-gesture
   handling must not interfere with ordinary shortcuts.
6. Verify CPU/RAM on weak hardware. Smart/Lite/Off; no forced background
   service or network. Local settings are removable. Optional journal is
   bounded session metadata, not typed text.
7. Test on real supported OS/toolkit/compositor/app versions and synthetic
   documents. Keep a versioned compatibility matrix, exact CI artifacts,
   reproducible checksums and honest unsupported cases.
