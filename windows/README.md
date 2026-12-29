# CybType Windows Native Preview

**Developer preview for 64-bit Windows 10/11 hosts, including x64 and x86 text-service modules. Use a disposable VM and synthetic text.** This is a separate native Text Services Framework (TSF) input service and a tray control panel. It is not a global keyboard hook and does not replace the standalone editor/trainer. Classic system32 Notepad and synthetic RichEdit are the tested native editors; modern packaged Notepad and general desktop Word compatibility are not verified. See build-specific Word x86 evidence below and the [compatibility matrix](COMPATIBILITY.md).

## What is implemented

- A user-selected English/Russian TSF profile, opt-in and off by default. A native tray control panel with pause, exit-and-pause, Windows language settings, test window and offline editor/trainer.
- Conservative local RU/EN layout repair, typo table, common split words, repeated prepositions, names/case, selected ё and grammar/comma rules. The bounded correction rules live in the dependency-free Rust static library, called via a small C++ UTF-16 adapter. They run only on a completed, service-owned composition (space boundary), except for the separately opted-in Word committed-input preview described below. Native Smart/Lite modes are selectable in the tray panel; Lite omits comma/contextual grammar passes.
- Undo with F8 or Ctrl+Alt+Z while the last compatible correction is still in the active composition. The module checks the exact range and caret; no global hotkeys. Two short consecutive solo presses of the same Shift key can request the same guarded undo. The physical modifier events are passed through; a held or mixed Shift, another key, focus change, protected scope or pause cancels the gesture. Broad app compatibility remains experimental.
- No network, clipboard capture, keylogger, log file or automatic startup. The standard path holds only this service's current bounded composition (at most 80 characters) and one undo transaction. The optional Word path holds a bounded position chain and temporarily the single exact verified token during correction; it never records a key stream. Enable/pause requires a private same-user/SYSTEM session object and a verified live panel owner (PID, creation time, packaged path). It defaults to paused; unowned or stale events are rejected. This cooperative check is not an isolation boundary against a hostile process already running as the same Windows account. Consent objects store no user preferences or typed content. Default eligibility requires a verified executable path and document surface: the bundled test window and classic system Notepad. Explicit IS_TEXT, collapsed selection and foreground focus are required outside the narrowly identified classic document and separately opted-in Word candidate. A renamed executable or unverified WordPad is not automatically trusted. A narrow compatibility branch positively identifies the built-in classic system32 Notepad: exact system executable, foreground Notepad root, unique standard multiline Edit (no password/read-only mode, no masking), and matching TSF document HWND. This allows its known ordinary document when it explicitly lacks InputScope; other unknown fields still pass through unless the specifically gated Word adapter independently verifies the ordinary document. Explicit private or other scopes are never overridden. No confidential application data should be used in a pilot. Text services disabled, read-only, secure mode, password style, private, unverified missing/unrecognized scope, clipboard/protected app and nonallowlisted processes pass through. The separate hosted classic system Notepad acceptance is verified; WordPad and modern packaged Notepad are not established.
- The user must deliberately select a CybType input profile; the module never changes system language defaults. The two CybType profiles are additional to existing RU/EN, not a way to make standard keyboards invoke this TIP. Use the independent browser extension or offline editor for ordinary RU/EN without extra profiles.

## Build and verification

Run `windows\build.cmd` from the Visual Studio x64 developer prompt (MSVC, Windows SDK, Rust stable 1.85+ with x86_64-pc-windows-msvc target). It runs Rust unit tests, 28 C++ ABI/parity assertions, and a COM loader smoke test. The smoke validates exports, COM class/interface lifetime and no consumption in inactive/null contexts. Hosted CI separately attempts registration, COM activation and unregistration in its disposable runner. Hosted Windows synthetic UI tests separately verify actual TSF composition in RichEdit and the isolated classic Notepad process, with final commit on Enter in classic Notepad. Broad app compatibility, live Windows 10/11 versions, exact OS layout switching, and protected fields outside the tested synthetic contexts still need validation.

### Updating the dual-architecture installer

CI packages use a unique protected `CybTypePreview-<run>-<attempt>-<slot>`
directory for each build. Exit the panel, select an ordinary keyboard, and
close the test editor; run the new verified installer. An exact supported
previous installation is automatically removed by its verified uninstaller;
manual separate removal is not required for a successful update. Once its
owned x64/x86 registrations are removed, the new build installs into its own
fresh directory even when old DLL cleanup is queued for the next normal
Windows restart. Reinstallation into a still-existing build directory is
refused. Do not bypass unregistration or clear pending-delete operations.
Restart the test editor to load the new registered module. Loaded stale DLLs
reject consent from a control panel in a different directory; the shared
profile itself is not installed twice. User dictionary/settings are retained.
CI tests deliberately lock both old DLL files, uninstall, reject reuse of the
same build path, and exercise both bitnesses from a distinct build without a
Windows restart. This is a staged preview update, not automatic hot reload.

For a **manual disposable VM test only**, use the matching CI artifact and the Windows SDK/admin test environment. Copy the complete artifact to a new administrator-owned directory (e.g. C:\Program Files\CybSpark\CybTypePreview), verify SHA256SUMS.txt, then explicitly register the DLL with 64-bit elevated regsvr32. Do not register from a user-writable folder. If installation is rejected, do not bypass OS safeguards. Select an existing standard keyboard again before unregistering the DLL (`regsvr32 /u`). Do not install on a work PC until the manual acceptance tests pass.

1. Launch the control panel, open the test window. Select CybType English / Russian via Win+Space from the installed profiles. If unavailable, stop and investigate registration; do not make a default-profile change.
2. Enable the assistant in the control panel. Test synthetic `ghbdtn `, `руддщ `, `здра вствуйте `, `спосибо `, `в москве `, `знаю что `. Type a space after the word. Only explicit ordinary scopes may be repaired. Test F8 immediately after a repair, then move caret/switch app/type inside existing text and verify no unrelated text is replaced.
3. In the masked private test field, type a synthetic phrase and verify it is not repaired; verify normal pass-through on pause, protected contexts and apps outside the allowlist. Check backspace, navigation focus changes, punctuation, digit sequences, copy/paste, Alt+Tab, Shift and existing keyboard shortcuts. No network or typed-text persistence should occur.
4. Switch to a standard keyboard, exit and pause, unregister, confirm the normal keyboard still works. Record OS version, app versions, observations and remaining issues.

See [Microsoft TSF registration](https://learn.microsoft.com/en-us/windows/win32/tsf/text-service-registration) and [input scopes](https://learn.microsoft.com/en-us/windows/win32/api/inputscope/ne-inputscope-inputscope). The unsigned test module should not be installed in production. No system policy or signed-code requirement should be disabled.

## Personal rules and Tab preview

In the native control panel, open **Словарь и сокращения**. Add one rule per line in the UTF-8 editor (comments start with #):

    слово | киберзащита
    запрет | ghbdtn
    сокращение | дбр | Добрый день

Equivalent English tags: word, exception, shortcut. Only explicit user entries are stored in the user's **local** app-data CybSpark/CybType/personal.txt; never enter credentials or sensitive phrases. There is no automatic dictionary learning, no raw text logging, and no cloud sync. The editor validates every rule and replaces only the app's settings file on Save. File size is bounded to 64 KiB, config is cached for up to one second; invalid/unreadable config fails closed. Native pause is still session-only.

Smart mode shows a short-lived, non-activating completion next to the TSF caret only if its position and current own composition are known. Tab accepts the displayed candidate; otherwise Tab passes through unchanged. F8 or Ctrl+Alt+Z undoes a compatible completion while the same composition is active. Lite mode does not display suggestions, but still honors explicit personal rules. Synthetic Windows UI acceptance checks the actual personal settings file, exact exclusion, abbreviation expansion and undo, visible completion, Tab acceptance and protected field pass-through. Compatibility with other editor types remains unverified.

## Session correction journal

Open **Журнал и статистика** in the control panel or tray menu. It is disabled at startup, and must be explicitly enabled each session. The last 100 successful correction events show local time and category (layout repair, other correction, accepted Tab completion, or undo); separate counts cover the session. No text, before/after strings, custom expansions, keystrokes, application names or document metadata enter this journal. Only corrections that have already passed the normal field/editor checks can generate an event. As with correction itself, private fields and paused input do not generate events. Disabling or clearing wipes the bounded memory; the panel owns the section and no log file, export, telemetry or network is implemented. Contended journal writes are skipped rather than blocking typing. The same-user/LocalSystem ACL restricts the session-local metadata section. This is a category-only journal, not a reconstruction of user typing.

Windows synthetic acceptance verifies opt-in, ring bounds, clear/disable, exact observed correction/undo counts, and no records from private or paused fields. 

## Optional Windows language switching (commit-only preview)

The separate **Смена языка по Enter** toggle is off by default. When an unambiguous final word has been repaired into the other alphabet (either on its own or after one unchanged ordinary word in the same owned composition), pressing Enter immediately afterward commits the owned composition and requests that Windows switch to the corresponding enabled CybType language profile. F8 before Enter still undoes the repair and cancels the request. Other input, changed caret, focus, unknown scope, pause, or unavailable target input language cancel or prevent the switch. No system defaults are changed; both English and Russian CybType profiles must already be installed/enabled. Enter mode is intentionally not instant switching on Space: a TSF profile change can deactivate the old service and end its undo transaction. The synthetic probe checks actual profile/language state in both directions when both languages are available. See [Microsoft TSF language change](https://learn.microsoft.com/en-us/windows/win32/api/msctf/nf-msctf-itfinputprocessorprofiles-changecurrentlanguage).



### Instant Space preview

The toggle cycles Off → Space → Enter → Off (session only). Space mode is supported in explicit ordinary Unicode RichEdit fields. The opt-in system mode also attempts a transition in other positively identified ordinary TSF text stores, using only the exact service-owned range and a fresh scope check. Non-RichEdit stores never use the native range fallback, and post-transition undo is available only if their exact TSF context and range survive. Classic Notepad and Word remain commit-only; unknown and private scopes remain passive. A fresh synchronous scope check is mandatory before any native range read or transition at key-up. If the context, caret, scope or edit lock is unavailable or changed, the corrected word may remain committed, but no language switch or stale committed undo is allowed. No classic line-prefix read occurs in Space mode. Classic system Notepad uses the existing composition and F8-before-Enter path only because its transitory store cannot guarantee fresh scope after Space. The synthetic same-HWND test changes the InputScope from ordinary text to private between Space-down and Space-up and requires no anchor read or language switch. Other editor types remain unverified; the exact scope and range gates are mandatory.

## Word developer candidate

The separate Word toggle is disabled by default, with a warning and explicit
opt-in. The dual-architecture package includes x86 and x64 modules; an actual interactive acceptance test for the matching Word architecture is required. A real Word x86 check loaded the module but did not demonstrate correction because Word omitted InputScope. Real Word trials also showed incomplete synchronous edits and text-change notifications. The candidate now passes input through while observing only native caret position deltas after each eligible key; Word application events invalidate position chains. At a proven space boundary it requires fresh ordinary-document NativeOM evidence and independent asynchronous TSF read scope before checking only the bounded fresh token. The equal-length RU/EN dictionary correction then uses Word's native Range API after rechecking exact document identity, caret, bounded text and conservative uniform font attributes. Protected, read-only, final or restricted documents, mixed or unknown formatting, and documents with fields/form fields/content controls are rejected. This path is experimental. In an earlier exact x86 research build, real Word corrected 11/12 recognized synthetic words in both directions; Ctrl+Z and homogeneous bold passed, but one rapid word was missed. The exact build `52ce3d0` was tested in actual Word x86 on 2026-12-29: 6/6 first words after a 350 ms Enter pause, 4/4 after an ordinary first word, 20/20 consecutive words with an additional 65 ms between key calls, Ctrl+Z and 4/4 content-control refusals passed. With no added inter-key delay the stress series gave 17/20; unconfirmed input safely passes through. No x64 Word or general compatibility claim. Earlier build `131e775` also refused documents containing PAGE. The optional **Диагностика Word** window shows only in-memory stage flags for the blank test document; closing it clears them. There is no text, key logging, counts, timestamp or disk storage. All permission, focus, TSF and fresh-range gates remain; explicit private/other or unverified scope passes through.
See [WORD-ACCEPTANCE.md](WORD-ACCEPTANCE.md). The new candidate supports equal-length dictionary layout and spelling repairs, ё and selected capitalization after a space. Length-changing spelling, shortcuts, multi-word repairs, punctuation, Enter correction, automatic profile switching, F8 and double-Shift undo are not enabled in the Word path. Same-language repairs use the same exact range, uniform-font and document guards and must match the dedicated Rust policy; synthetic transaction tests are not proof of general Word compatibility. Actual Word x86 runtime 6874660 separately confirmed six repairs, including two Russian spelling corrections, ё, capitalization, both layout directions and Ctrl+Z (see WORD-ACCEPTANCE.md). Ordinary Word Undo passed in the exact combined x86 build described above; each subsequent build needs repeat acceptance.

## System-wide developer preview

The separate System mode toggle defaults off and requires explicit opt-in.
It allows any TSF-enabled foreground process that exposes an explicit
single IS_TEXT ordinary field, exact same-thread focused document view (or
recognized standard editor descendant), collapsed caret, writable context
and non-secure state. A generic IS_DEFAULT, missing/unknown/ambiguous scope,
password/PIN/URL/email/private fields, masked standard controls and disabled
or read-only contexts pass through. Known classic Notepad compatibility
and gated Word candidate remain separate; this toggle does not bypass Word
gating. Terminal, credential and security processes have built-in exclusions.
This is not a global keyboard hook: custom/non-TSF applications, secure desktop
and unsupported fields remain passive. Switch to a standard keyboard and back
after enabling if the foreground application was already using CybType.

Use **Исключения приложений** to save one exact executable basename per line
(e.g. chrome.exe or game.exe), with optional comments starting #. The parser
accepts ASCII letters/numbers/dot/underscore/hyphen plus .exe, maximum 512 names,
case-insensitive, no paths. The local guarded excluded-apps.txt settings file
contains names only, can be edited in the panel, and is rechecked within
half a second. Invalid/unavailable config fails closed. All modes honor these
exclusions; no process inventory, typing text or app content is saved.
Games with no supported ordinary scope naturally pass through; add the specific
game executable if its text field should always remain untouched. Not all
third-party programs expose trustworthy ordinary scopes; do not infer universal
compatibility from the synthetic acceptance.

Synthetic Windows CI runs the same test UI under a **different executable
basename not on the original allowlist** with mode off and on; test verifies
ordinary input and F8, protected/ambiguous/URL fields, exact exclusion and
removal, and pause. This is separate from tests of actual classic Notepad.
A fresh ordinary control can start a new composition after a verified TSF
context switch. If an old composition reference survives a child-control
switch, it is discarded without reading or editing its range; the new
focus, scope and collapsed caret must pass the same checks again before
the first new letter is accepted. Unexpected edits or caret movement within
the same context still fail closed. Synthetic acceptance switches between
two ordinary RichEdit controls during unfinished input, then checks the
first word and isolated undo in the second.

A separate x86 build and smoke/conditional actual input test are described in
[README-x86.md](README-x86.md). The [exact dual-architecture preview installer](https://github.com/CybSpark/CybType/actions/runs/52639816409)
verified registration, staged update while old x64/x86 DLLs were locked,
ordinary keyboard preservation and uninstall on a disposable hosted x64
Windows runner. That does not establish a native 32-bit Windows OS installer.


## Registration and installer hardening
Direct registration refuses existing CLSID registrations and TSF profile conflicts. Manual unregister requires the actual registered module path. The unified installer rejects unexpected directory links and verifies administrator-controlled owner/ACL on Program Files and an existing CybSpark parent. A disposable CI weak-ACL and conflicting-CLSID fixture tests refusal; never install on a production workstation.

### Initial capitals (Smart mode preview)

One fresh known same-alphabet word can be capitalized after Space if the ordinary text store was proven empty before starting its composition (same-focus Unicode RichEdit length zero or non-transitory TSF position-only proof). Unknown, personal, shortcut, code-like, nonempty, and private text does not receive this rule. Layout conversion retains its case contract; no original surrounding document text is read. The separately proven RichEdit .!?+Space boundary is described below; other native stores and the separate Word path do not inherit that proof. ChatGPT Desktop remains unverified.


### ChatGPT Desktop diagnostic

[Separate acceptance procedure](CHATGPT-ACCEPTANCE.md): System mode with Word preview off exposes an opt-in stage-only diagnostic for the observed packaged ChatGPT executable. No scope or editing permission changes, only isolated flags. Actual ChatGPT composer input remains unverified.


### Native sentence boundary candidate (RichEdit)

In an explicitly ordinary Unicode RichEdit control, the service may retain a short-lived exact native caret position at the end of a freshly owned known prose token. The first TSF gravity-anchor candidate failed the hosted delimiter proof; the revised RichEdit-only adapter verifies its own committed token and the current collapsed native caret instead. Punctuation (`.`, `!`, `?`) and Space remain host-owned. After their physical events, independent exact scoped proof of one and then two newly typed delimiter characters at that same native caret anchor can enable the existing Smart first-word rule. No unrelated prior text or other field is read. Unknown words, code starters, personal rules, domain-like no-space sequences, missing scope, navigation, focus/context changes or expired/mismatched position do not grant the rule. Word, classic Notepad and ChatGPT are not claimed. The candidate must pass the synthetic UI test before distribution.

### Guided personal dictionary editing

The native panel's dictionary window includes three explicit rule types
(word, exception, shortcut), a key and optional replacement form. Adding a
rule only builds and validates the visible draft with the existing Rust
dictionary parser. Nothing is written until the separate Save button.
Malformed entries leave the draft unchanged; Cancel makes no settings file.
The editable text remains available for advanced use. Duplicate shortcut keys
follow the existing last-rule-wins policy. Never enter passwords or secrets.

Before saving the dictionary or app exclusions, the panel compares the
original file state and bytes with a fresh read. If a separate editor changed
the file, it refuses the attempted overwrite and preserves the visible draft.
This detects already-observed conflicts; it is not an atomic filesystem
compare-and-swap against a writer racing a subsequent replace operation.

The control panel title displays the numeric build ID from its own versioned
installer directory, or explicitly identifies a local preview. It does not
expose the path, inspect other processes, or claim a verified signature or
active DLL. Match it to the downloaded BUILD-ENVIRONMENT.txt for test reports.
The hosted installer fixture checks the actual title before and after upgrade.
