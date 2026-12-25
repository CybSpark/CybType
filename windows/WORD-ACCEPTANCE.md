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
document view HWND. Explicit nonordinary or malformed scope is always rejected.
The alternate Word adapter is attempted only when the TSF precheck confirms
the other gates and an ordinary or recognized missing InputScope. A fixed
read-only NativeOM property query must independently prove a matching main
story insertion point in a writable, non-final, unrestricted, unprotected
document with no fields, form fields or content controls, and no Protected
View windows. Unknown, contradictory, slow or missing evidence fails closed.
The query runs outside the TSF edit lock, is not cached between callbacks,
and must match the same focus, root, and context at the subsequent edit lock.
No Word object-model edits, document enumeration, filenames, or text extraction are used;
only own composition. Enter commits the composition and may switch the profile.
Immediate post-commit Space/F8 is not implemented for Word.

## Session-only Word diagnostics

Enable the assistant and the separate Word preview only for a blank synthetic
document. Click **Диагностика Word**, accept the diagnostic-specific notice,
then reselect a regular keyboard followed by a CybType profile in Word.
Type `ghbdtn ` physically and return to the diagnostic window. The panel
shows a fixed set of reached stages and the latest stage, not counts. It
does not retain characters, key codes, window names, document paths, time,
or files, and does not change any eligibility rule. Absent scope without independent
positive evidence continues to fail closed. Closing the window, pausing the assistant or
turning off Word preview ends the diagnostic. No external service is used.

A real Windows 10 / Word 16.0.5569.1000 x86 manual check confirmed installation
and x86 module loading but **no correction** for synthetic text. The exact TSF
rejection was confirmed as missing InputScope in a later isolated test.
A read-only NativeOM probe distinguished the ordinary blank document from
synthetic protected documents, form field codes/results and content controls.
This does not demonstrate editing through the new adapter. Synthetic IDispatch
and policy tests validate the fixed metadata query; actual Word input latency,
composition and all negative cases still require interactive acceptance.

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
   no profile switch and no journal event. Also test synthetic content controls,
   field code/result, non-main story and missing/contradictory NativeOM values.
   Unknown scope without positive Word-document evidence must pass through.
5. Exit/pause the panel, choose standard keyboard, unregister preview and
   confirm normal input. Delete only the temporary synthetic document.
   Record Word/Windows versions, bitness, field/scope behavior and exact
   pass/fail for each case. Do not label Word supported unless actual acceptance
   succeeds. Even when accepted, this is a limited preview, not production
   approval for confidential documents.

References: [Word command-line switches](https://support.microsoft.com/en-us/office/lifecycle/command-line-switches-for-microsoft-office-products),
[Word document window class](https://learn.microsoft.com/en-us/windows/win32/api/oleacc/nf-oleacc-accessibleobjectfromwindow),
[TSF input scopes](https://learn.microsoft.com/en-us/windows/win32/api/inputscope/ne-inputscope-inputscope).

## Precision diagnostics after the second real Word trial

The subsequent native-adapter build was installed and tested on Word x86.
The three synthetic inputs remained uncorrected; the aggregate metadata
rejection was observed. The earlier edit-session diagnostic did not distinguish
an unavailable synchronous callback from a callback that was entered and itself
returned an error. This build records those separately, and rejects nominal
success if the callback did not run. The Word metadata probe distinguishes an
unavailable NativeOM interface, inconsistent window/document identity,
unsupported or restrictive metadata, and stale focus/elapsed proof. These
are ephemeral flags, not text, raw error messages, document names, or timings.
They do not change the protected-document policy or claim Word compatibility.

## Cold NativeOM initialization

On the isolated Word x86 test PC, three read-only cross-process full
metadata probes took 123–157 ms on their first run (over the 100 ms policy
budget), followed by fifteen 30–51 ms warm runs. These are external
measurements in background synthetic documents, not in-process TSF timings.
The window/document identities and property types were valid. This suggests
cold initialization is a possible contributor, not the established cause.

After a stale/native-object failure, a single nonactivating message-only
window task may retry metadata on Word's UI thread outside the keystroke
callback. It first rechecks exact focus, active TSF context, preview consent,
exclusions and all ordinary TSF gates; its result is discarded and the
next key still requires a completely fresh proof. No document text, keys,
or previous proof is cached, and no document action is performed by this
task. It is cancelled on context/focus change or deactivation. Diagnostics
can distinguish whether native metadata was accessible outside key handling.

## Committed-input Word experimental path

Real Word x86 returned no synchronous callback in six typing trials despite
successful service activation and the single-step update. The new Word-only
path does not consume any Word keystroke. It subscribes to ITfTextEditSink,
records only whether a letter or a space was pressed, and requires one exact
contiguous one-character range change at the collapsed caret for each fresh
letter and the final space. Any unmatched edit, moved caret, new key after
the scheduled boundary, stale epoch, context/focus change, or lost consent
cancels the candidate. It reads no text until positive ordinary-document
NativeOM evidence outside the key callback and an asynchronous TSF read
session confirm the exact anchored span. It handles equal-length known
layout conversions after a space only; Enter, automatic profile switching,
F8/double Shift, split-word repair and suggestions are not supported on
this path yet. Ordinary Word Undo must be verified.

Microsoft states that a TSF service should only modify text it entered
as part of a composition. The read-only TSF session never writes to host
text: the final deferred native Word Range operation has to independently
confirm the same native document, unchanged insertion point, exact range
text, ordinary document restrictions, uniform common font properties,
and the final live input generation before changing only the word
(not the space). No stored history or document content is exported.
This is experimental until verified in actual Word, including formatting,
undo, and protected-document tests. 

A separate actual Word x86 NativeOM test (not CybType) replaced exactly
`ghbdtn` with `привет`, retained the following space and collapsed caret,
and one Document.Undo(1) restored the prior text. Plain and homogeneous
bold/italic formatting survived, while mixed bold/italic lost its run
boundaries. Consequently the native path must refuse mixed or unknown
formatting, and full native Word acceptance must confirm refusal and
preservation. Physical Ctrl+Z has not yet been verified.

## Native caret observation (replaces previous OnEndEdit experiment)

The real Word x86 run with the previous backend received some TSF
OnEndEdit events but did not confirm any full fresh word range. An
independent read-only ApplicationEvents4 test found zero
WindowSelectionChange events during three ordinary letters and a space
(caret positions 0 → 1 → 2 → 3 → 4), but one event each for Left and Right.
Two more ordinary inputs advanced positions 4 → 5 → 6 with no new event.

The revised preview therefore uses the exact native collapsed caret
positions after eligible input, in a deferred UI-thread task, and a
Word.ApplicationEvents4 subscription only to cancel on movements or
other application events. It reads no event arguments. A starting
position sample establishes a baseline, not a typed character; the first
partial word deliberately cannot be modified. Every subsequent character
must advance exactly one position in the same document. Missed samples,
rapid input before the preceding observation completed, non-letter input,
changed focus or document identity, a selection event, an invalid/stale
proof, or unavailable subscription cancel the candidate. A space boundary
requires an independently refreshed positive ordinary-document proof,
asynchronous TSF read scope and exact bounded preceding word plus
separator. No synchronous TSF write is requested. The native write
retains a second exact document identity and caret position check,
compares the word and space, confirms uniform common font properties,
and does not retain prior document text. The initial incomplete word
and too-fast or unconfirmed input pass through.

Actual Word acceptance is still required: use an isolated /w blank
document, first type an ordinary warm-up word and space, then test both
wrong-layout directions slowly enough for the native snapshots to
complete, verifying the v5 diagnostics. If there is no async read
callback or no fresh boundary, do not claim correction or bypass scope.
Test physical Ctrl+Z, preservation of uniform formatting, and refusal
of mixed/protected/form-field/read-only documents before enabling
anything beyond this restricted preview.

## Native transaction diagnostics (internal preview)

The full native Word replacement transaction now returns a fixed stage-only rejection rather than a single generic failure. It distinguishes metadata, identity, caret, range, exact-text, final metadata/caret, uniform font, timeout, context/generation, and the final property put. No typed characters, coordinates, paths, or HRESULT text appear in the diagnostic IPC. Both the initial and final scope, privacy, and 100ms deadline guards remain; the candidate generation is also checked after reentrant context queries.

The native smoke test uses a synthetic IDispatch document to verify the exact production transaction, including one equal-length write with the original space and caret preserved, and no writes on mismatched candidate, different document, stale position, changed policy, mixed formatting, invalid range, timeout or failed property put. This does not substitute for desktop Word acceptance. The independent raw IDispatch test on actual hidden Word x86 passed three times (29–35ms), but the installed TSF preview reached the candidate and rejected the mutation in Word. Do not describe the new diagnostics as a fix or Word as supported until the installed path passes.

## Reconciling an already observed Space

Real desktop Word x86 with the v6 diagnostic reached the exact TSF dictionary candidate but returned the native caret mismatch stage. The posted pre-read boundary sample may precede the host's final commit of the same Space. The candidate must already be a fresh, exact word plus one ASCII space under the independent async TSF read and verified context. NativeOM then independently accepts a fresh collapsed caret at the same position or exactly +1 only. Both native full metadata observations and all subsequent target/caret comparisons must agree on that resolved position. The preceding character must independently be whitespace or start of story; the entire exact word and space and font are checked, and the same generation, focus, event subscription, and deadline are checked before write. No document text search, no larger or reverse offsets, no weakened scope or stale-candidate permission. A successful delayed boundary has its own stage-only flag. Real Word acceptance is still required.

## Separate post-commit scheduling experiment

The v7 real Word x86 attempt confirmed the native caret observation, boundary and asynchronous TSF read, but not a fresh dictionary candidate (0/6). This does not establish a changed caret delta or modified document. No additional installation should be required simply to diagnose the same failure.

The experiment replaces the immediate posted sampling and NativeOM commit callback with a single cancellable 15ms low-priority window timer, leaving the independent TSF read, exact token, same-or-one native boundary, scope restrictions and existing deadlines unchanged. A new key or selection event cancels the sample; an early, cancelled or stale timer is ignored. Microsoft documents [WM_TIMER queue priority](https://learn.microsoft.com/en-us/windows/win32/winmsg/wm-timer) and [KillTimer's pending-message caveat](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-killtimer). The native smoke case tests queue priority and rejection of cancelled/stale timers, not Word itself. This is a separate engineering hypothesis, not a released fix.

The lab also records fixed-stage rejections within the asynchronous TSF read (stale context, caret, scope, range clone/extent, bounded text shape, preceding boundary, dictionary, unambiguous layout, queued write). The diagnostic IPC remains session-only, opt-in and does not include text, keys, timestamps, positions, paths or HRESULT messages.

The separately reconstructed `WordCaretAcceptance.cs` fixture must be run only in a clean, disposable Word test account with no open Word sessions or add-ins. It uses a hidden instance with seven synthetic documents and does not activate a window, access existing files, change global settings or send keyboard input. Compilation and explicit isolation consent refusal can be checked without Word in hosted CI; execution of this reconstructed fixture is not yet verified. Previous independent raw IDispatch acceptance was 7/7 for the equivalent cases, but cannot prove TSF compatibility.

The lab branch is deliberately **not an installer/release branch**. An independent licensed Windows/Word test environment is needed for repeated real TSF acceptance; the currently connected user's Word is not a continuous test runner. Real acceptance must cover both installed profiles, successful automatic correction, no typing lost, caret movement, protected fields, mixed formatting, Ctrl+Z and realistic typing speeds before a stable Word support claim.
