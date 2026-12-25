# Microsoft Word: opt-in developer candidate, not verified support

The dual-architecture Windows x64 preview includes x86 and x64 native text
service modules. An interactive disposable licensed/test Word 32-bit or 64-bit
installation (Office 16 standard Program Files layout) is required. Neither
Office architecture has passed full Word acceptance. No Office license or
installation is included.
The GitHub runner's hosted UI acceptance probes for desktop Word but does not
install or automate it. Build/COM smoke or a SKIP_WORD is not a Word test pass.

The separate **Word: пробный режим** toggle is off by default and requires
explicit opt-in each session. If the CybType profile was already active in Word
while disabled, select a standard profile and reselect CybType after enabling.
The candidate permits only the known Word executable, the visible focused
same-thread _WwG document surface of an OpusApp window, and an exact TSF
document view HWND with explicit ordinary input scope. Unknown/absent scope,
other windows, read-only/disabled/secure fields and changed caret are rejected.
No special Word object-model edits or surrounding-text extraction are used;
only own composition. Enter commits the composition and may switch the profile.
Immediate post-commit Space/F8 is not implemented for Word.

## Session-only Word diagnostics

Enable the assistant and the separate Word preview only for a blank synthetic
document. Click **Диагностика Word**, accept the diagnostic-specific notice,
then reselect a regular keyboard followed by a CybType profile in Word.
Type `ghbdtn ` physically and return to the diagnostic window. The panel
shows a fixed set of reached stages and the latest stage, not counts. It
does not retain characters, key codes, window names, document paths, time,
or files, and does not change any eligibility rule. Unknown/absent scope
continues to fail closed. Closing the window, pausing the assistant or
turning off Word preview ends the diagnostic. No external service is used.

A real Windows 10 / Word 16.0.5569.1000 x86 manual check confirmed installation
and x86 module loading but **no correction** for synthetic text. The exact TSF
rejection was not observed. Diagnostic output is needed before proposing a
narrow compatibility fix; do not broaden unknown or protected fields.

## Manual acceptance (synthetic text only)

1. Use a disposable Windows VM with licensed Word of the matching architecture, both English and
   Russian CybType profiles and the matching verified dual-architecture Windows x64 package. Follow the
   development preview registration instructions from README. Use an isolated
   blank document, e.g. a new Word instance via the documented WINWORD.EXE /w
   switch; do not open existing or real documents. Turn off cloud autosave for
   this synthetic test. Do not disable protected-mode or code-integrity policy.
2. With Word opt-in disabled, type synthetic ghbdtn and a space and confirm no correction.
   Enable preview, select English CybType and type the synthetic word again.
   Check the visible result, then F8 before Enter and confirm exact restoration.
   Repeat with Enter; verify the document, actual Windows input language,
   normal subsequent RU typing and reverse conversion. Verify both Smart/Lite,
   personal rules and displayed Tab acceptance only if their UI is present.
3. Put synthetic sentinel text before and after the test position. Confirm
   correction touches only the service's own word; F8 after moving caret,
   selection change, another edit or switching windows must not alter other text.
   Verify unchanged Word formatting and normal navigation, shortcuts,
   undo/redo and normal typing when paused.
4. Test synthetic protected/read-only document and unrelated dialog/search/
   password fields (no real secrets). Ensure they pass through; no correction,
   no profile switch and no journal event. Unknown scope must also pass through.
5. Exit/pause the panel, choose standard keyboard, unregister preview and
   confirm normal input. Delete only the temporary synthetic document.
   Record Word/Windows versions, bitness, field/scope behavior and exact
   pass/fail for each case. Do not label Word supported unless actual acceptance
   succeeds. Even when accepted, this is a limited preview, not production
   approval for confidential documents.

References: [Word command-line switches](https://support.microsoft.com/en-us/office/lifecycle/command-line-switches-for-microsoft-office-products),
[Word document window class](https://learn.microsoft.com/en-us/windows/win32/api/oleacc/nf-oleacc-accessibleobjectfromwindow),
[TSF input scopes](https://learn.microsoft.com/en-us/windows/win32/api/inputscope/ne-inputscope-inputscope).
