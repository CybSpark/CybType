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
Word uses a bounded fresh token after Space, with an independent asynchronous TSF read and an exact equal-length native Word Range replacement. It never enumerates document content or reads filenames. No Enter-triggered language switch, F8, double Shift or suggestions are supported on this path; use Word Undo.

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
This early read-only trial did not demonstrate editing through the adapter. See the later actual acceptance result below; complete platform and negative-case acceptance remain necessary.

## Manual acceptance (synthetic text only)

1. Use a disposable Windows VM with licensed Word of the matching architecture, both English and
   Russian CybType profiles and the matching verified dual-architecture Windows x64 package. Follow the
   development preview registration instructions from README. Use an isolated
   blank document, e.g. a new Word instance via the documented WINWORD.EXE /w
   switch; do not open existing or real documents. Turn off cloud autosave for
   this synthetic test. Do not disable protected-mode or code-integrity policy.
2. With Word opt-in disabled, type synthetic ghbdtn and a space and confirm no correction.
   Enable preview, select English CybType, type a neutral warm-up word and space, then type the synthetic word again. Check the visible result and physical Ctrl+Z (ordinary Word Undo). Repeat across consecutive words at multiple typing speeds and the Russian CybType profile. Verify the document and profile; the standard Russian/English layouts are intentional pass-through. Enter, automatic language switching, F8, double Shift, and Tab completion are not acceptance claims for the Word path.
3. Put synthetic sentinel text before and after the test position. Confirm
   correction touches only the fresh word; moving the caret, changing selection, another edit or switching windows must cancel outstanding corrections rather than modify other text.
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


## Real Word x86 evidence and integrated preview (2026-12-28)

An earlier installed build from exact source `2689cccfaa6f504500be301181d3faf8060b2748` (Windows installer run 51784405129) was exercised in a new blank Word 16.0.5569.1000 x86 document on Windows 10, with synthetic physical key input and no real documents. With the assistant and the separate Word toggle enabled and the CybType profile actually selected:

- EN-layout to RU: 7/7 known candidates across slow and consecutive typing, including `ghbdtn`, `rfr`, `ljv`.
- RU-layout to EN: 4/5 known candidates, including `hello` and `world`. One fast `world` attempt was missed; the slower repeat worked. Ordinary Russian profile produced no diagnostic events and passed through, as intended.
- Physical Ctrl+Z restored the prior incorrect-layout word. Uniform bold formatting remained bold. A word with a formatting change mid-token passed through, as did typing with Word mode off and the assistant paused.
- Diagnostic flags confirmed actual correction and the one-space NativeOM boundary reconciliation. This does not establish protected-document, full-speed, modern Word, x64 Word or general typing compatibility.

The integrated preview preserves that exact native adapter, combines it with the light/dark/system panel, and corrects one demonstrable state inconsistency: when the native transaction successfully resolves an already-observed Space at +1, the otherwise-empty next-token baseline may still hold the earlier position. Only a successful exact native transaction with unchanged generation, same context, live subscription, exact document and focused window can advance that empty baseline by one. Ordinary fresh scope, contiguous-position, identity, deadline, lexical, formatting, and exact-text checks remain mandatory before the next write. A pending sample superseded by a new key continues to cancel; v8 diagnostics records that fixed stage only. The new chain unit test covers stale, reverse, larger, unset and mid-word offsets. The integrated build needs its own real Word acceptance; the earlier 11/12 measurement is not a result of this change.


## Integrated real Word trial and next-position regression

On 28 December, installed integration build 52280395643-1-1 (source
`4aa0f4e350ec8bc11c4ffd43ba6fdb9312b84125`) was tested in the same Word x86
version. Known EN-to-RU words: 2/3 with a 140 ms artificial delay, 5/10
without extra delay, 3/6 with 350 ms delay. Known RU-to-EN words: 3/6 with
140 ms delay. The pronounced alternating failure persisted even slowly.
The stage display showed the verified +1 Space boundary but did not show
the new superseded-sample flag. This build did not pass acceptance.

The regression test models the still-delayed first-letter sample: advancing
the baseline unconditionally rejects it. The revised chain retains the
sampled baseline and the independently proved +1 position as a one-letter
alternative. It accepts only a consecutive first-letter delta from either
of those two known baselines; the alternative is consumed immediately and
cleared at reset, Space or invalidation. Subsequent deltas and all actual
TSF scope/native range/text/policy/font/focus/generation checks remain
unchanged. No document text is recovered or cached. The test reproduces
the previous failure and covers both paths; desktop Word acceptance of
this revision is still required.

## Actual Word x86 acceptance of boundary correction and complex DOCX (2026-12-28)

Exact commit `6e5d7970c85c56661c625a60013338ffcc87df70`, build 52283008916-1-1,
on Word 16.0.5569.1000 x86: repeated the same 25 known words with the
previous speed mix, all 25 corrected. Ten more consecutive reverse-layout
words without artificial pauses and two uniformly bold words also passed
(37/37). Ordinary Ctrl+Z restored the prior wrong-layout token; mixed
formatting and pause passed through.

Five separately generated local synthetic modern DOCX files were opened
in actual Word: ordinary paragraph, two-cell table, a PAGE field, a text
content control, and enforced read-only document protection. The ordinary
paragraph corrected three subsequent layout tokens but skipped the cold
first one; the table corrected both known reverse-layout tokens in the
left cell, with the right-cell KEEP unchanged. In a document containing a
PAGE field and a document containing a content control (including typing
inside the control), the assistant passed the input through with stage-only
NativeOM rejection. The protected document kept its exact original text.
All five on-disk fixture SHA-256 values were unchanged after closing without
saving. These were synthetic documents, not real user files.

## Cold entry baseline candidate

The next revision requests a single deferred, metadata-only sample before
the first key after service activation, Word focus entry, or selection
movement. Two independently observed matching collapsed positions in the
same verified ordinary document and application, a live event subscription,
unchanged TSF context, a bounded generation and deadline, and the normal
permission/readonly/disabled checks are prerequisites. It seeds only an
empty chain, not a character or edit permission. Any newer key or event
cancels the pending task, and incompatible positions remain unproven.
No background polling, document text recovery, or raw key record is added.
All actual correction remains subject to fresh TSF scope and exact bounded
range, identity, deadline, formatting and lexical checks. Rapid first input
may still precede the snapshot; in that case the first partial word must be
skipped. A real Word first-word and repeated-sequence regression test is
required for this candidate.

## Cold entry retry candidate

The first preflight-only revision (source
`057136437b4a8672583fec0b8bef734eeba78e2a`, build 52290659698-1-1) was
tested in actual modern DOCX on Word x86. Preflight reported a positive
metadata sample but the first layout word still passed through after
profile selection and after Enter. Ten known warm tokens in each
direction all corrected at fast input. The first cold word is not
considered fixed.

The revised candidate adds one bounded 15 ms low-priority metadata retry
only when the preflight seeded an empty chain and the first post-key
sample shows exactly the pre-input position. That zero delta is not a
character. The retry must independently prove exactly +1, unchanged
generation, focus, TSF context, document identity and live Word events.
A newer key or event cancels it, and zero/negative/larger deltas still
refuse. No key character, text read, or mutation is added by the retry.
Test cases cover a successful +1, zero or +2 rejection, reset, unseeded
position, and stale/cancelled one-shot timers. The real Word acceptance
must be repeated against this exact build.

## Actual cold-retry candidate acceptance (2026-12-28)

Exact source `58245e508d28ca85653e409d076329fb7e415295`, Windows
build 52292535854-1-1, Tests 52292535836: both CI checks succeeded.
On Windows 10 with desktop Word 16.0.5569.1000 x86, the staged dual-architecture
update completed without restarting Windows. A verified synthetic ordinary
DOCX gave these physical-key results:

| Scenario | Expected layout words | Corrected |
| --- | ---: | ---: |
| Profile entry and slow series | 4 | 3 |
| New paragraph and slow series | 3 | 2 |
| Neutral warm-up then rapid EN to RU | 10 | 10 |
| Neutral warm-up then rapid RU to EN | 10 | 10 |
| Total | 27 | 25 |

Ctrl+Z restored only the last wrong-layout word. The first cold word still
passed through in both slow cases; the retry did not resolve this limitation.
Session-only aggregate flags included positive idle probe, native caret
observation, async read, candidate, correction, one-position boundary
resolution, selection invalidation and superseded sample. They establish
that the respective stages occurred during the session, not their order
or causal attribution to either failed word. The assistant and Word mode
were paused at the end. No real documents or persisted keyboard history
were used.

Next acceptance must distinguish preflight cancellation, absence of the
seeded chain, first sample lag, timer supersession and event invalidation
without relaxing the ordinary-document or exact fresh-range gates. Batch
changes and deterministic tests before the next single PC update; do not
claim first-word support until cold, warm and negative cases pass.

## Cold-entry diagnostic isolation (next candidate)

The previous documentation/test-only commit `98766f3c09fbaaf7f5a834dd2f4230d17cb5a8a1`
passed Tests 52295630386 and Windows dual-architecture 52295630463.
The numeric chain tests include 84 extra position/cancellation combinations.
This next revision extends the opt-in v9 diagnostic mapping from 64 to 96
available bits (82 defined stages). The new fixed bits distinguish initial
probe scheduling/cancellation, preflight rejection or seed, expiry, no
baseline, confirmed or rejected first shift, retry scheduling/start/result,
supersession and event invalidation. The view still has no trace, count,
position, raw keys, text, timestamps, paths or persistence. It records only
which stages have occurred since reset, not their order, and does not permit
any editing. The existing privacy gates, input handling, numeric comparisons,
intent classification, deadlines and replacement transaction are unchanged.

For the next single real Word test, reset the diagnostic before each isolated
case, return to the synthetic document, select the profile, type one wrong-layout
word and a space, inspect the output, then inspect the reached stages. Repeat
separately after Enter, after a longer idle pause, rapid warm input, reverse
layout, and a negative synthetic control/field/protected document. Aggregate
flags across several words cannot attribute a failure to any particular word.
Avoid opening real documents during diagnostic opt-in. If the seed is absent
or invalidated, a longer timer is not a justified fix. If a valid seed and
retry fail, investigate how Word commits input before changing the algorithm.

Microsoft's documented [OnTestKeyDown](https://learn.microsoft.com/en-us/windows/win32/api/msctf/nf-msctf-itfkeyeventsink-ontestkeydown)
is a query whether the text service would handle the key, not confirmation
of insertion. [OnEndEdit](https://learn.microsoft.com/en-us/windows/win32/api/msctf/nf-msctf-itftexteditsink-onendedit)
reports completed edit sessions, but prior actual Word testing did not provide
sufficient per-character confirmations. [OnEndEditTransaction](https://learn.microsoft.com/en-us/windows/win32/api/msctf/nf-msctf-itfedittransactionsink-onendedittransaction)
may coalesce such notifications; it is not evidence that Word will deliver
one for each letter. [WM_TIMER](https://learn.microsoft.com/en-us/windows/win32/winmsg/wm-timer)
is deliberately low priority and can be superseded, so do not simply increase
the timeout or infer movement from a delayed key. Evidence-driven evaluation
of an event-based alternative is deferred until these isolated diagnostics are
observed on actual Word. No global keyboard hook or text recovery is added.

## One-shot cold pre-key recovery (next preview, actual Word not yet tested)

The stage-only v9 build `5d81bd412b29fd3b88afd59a1680714eb0adc283`
passed Tests 52297481539 and Windows dual-architecture 52297481403.
The user PC still has the preceding runtime; no intermediate update was made.
A concrete deterministic failure is seed expiry: after 1500 ms without
ordinary input, the prior code clears its position only on the next posted
observation, which necessarily skips the first partial word. This is a
code-level scenario, not proof it caused every observed cold failure.

In smart mode only, an expired or unavailable chain on an ordinary Word
letter now attempts one fresh pre-key metadata proof using the exact same
shared helper as the prior idle preflight. It requires two independently
matching collapsed positions, no restrictions/fields/content controls,
unchanged focus/document/context/generation, and the live event subscription.
The combined acceptance window is 100 ms; it cannot force a synchronous COM
call to return within that window. A slow or reentrant host must fail closed;
subsequent ordinary input is unchanged. The service never marks the key eaten,
never treats the pre-key position as an inserted character, and the independent
post-key +1, bounded range, actual scope, equal-length text comparison, native
identity, formatting, and transaction validation remain mandatory. No raw
keys, document content, or text history are stored by the new path. A failed
probe is not repeated on every key in an unverified document; the gate resets
only after a full positive ordinary-document proof or exact focus/context
detachment. Lite mode does not request the synchronous pre-key fallback.
The v10 diagnostic map includes exactly three additional stage flags to record
pre-key attempt/positive/denied; older diagnostic map names are isolated.

Required acceptance in the single next PC session: cold first word after
profile selection, Enter and deliberate >1.5 s pause; both layouts; slow/fast
ordinary input; caret movement and pre-existing text sentinel; negative
protected/read-only and content control/field documents; homogeneous/mixed
formatting preservation; Word Undo; and no noticeable input stalls. The CI
runner does not provide licensed desktop Word. Avoid claiming support from
synthetic numeric tests or from compilation. If cold pre-key metadata is
still rejected in the host, do not relax any validation or add a global hook.

## Actual pre-key candidate acceptance and bounded follow-up (2026-12-28)

Exact source `69fb08a5d14c7cd6c686f7bc9badc5e7e1c0c0ff`, Windows
build 52304638740-1-1, Tests 52304638722 and Windows 52304638740: both
passed. Staged update on Word 16.0.5569.1000 x86 did not restart Windows.
Two isolated slow cold attempts after a deliberate >1.5 s pause (profile
entry and middle of the same paragraph) each showed: successful pre-key
seed, first zero-delta retry and subsequent +1 confirmation, actual boundary
ready, asynchronous TSF read entered, ordinary Word scope allowed, but
no candidate stage. The first layout word was unchanged in both. The
following new-paragraph series corrected 2/3, and two rapid warm series
corrected 10/10 each: total 22/25; Word Ctrl+Z restored the last original
wrong-layout word. The separate PAGE-field fixture passed three words
through unchanged with explicit pre-key denial and no correction. Both
on-disk synthetic fixture hashes remained unchanged after closing without
saving; helper and diagnostic modes were then disabled. No actual user
documents were used. This confirms initial position proof but does not
prove which exact async candidate condition failed.

A deterministic flaw remains in the previous chain: after the first retry
confirms +1, the next posted sample can still equal that confirmed position.
The previous caller discarded the entire word count on that zero, yet could
form a partial word candidate at the end. The preceding-character guard
then correctly refuses any partial suffix. The new synthetic test models
this path explicitly; it is a plausible explanation to test, not yet a
proven account of the actual Word failure above.

The next candidate allows one delayed verification for any zero-delta key
in an independently established fresh chain, including Space when at least
two fresh letters are proved. The initial unverified baseline never
qualifies. Only a new exact +1 confirms the corresponding letter/space;
zero, negative, +2, stale, wrong-intent, overflow or newer input/event still
reset/refuse. Deferred Space independently refreshes the FULL document
metadata before the unchanged scope/TSF/native transaction. A successful
prior word's alternative-space handling is unchanged. No broadening of the
read/write ranges, input collection or content history is introduced.
The v11 stage-only diagnostic flags distinguish stale async read, scope,
span/word, prior boundary and dictionary/pair rejection plus chain retry
results, without recording position, count, input, text or timing.
Next test should evaluate both slow and fast, both directions, new paragraph,
idle, restricted DOCX, and exact Ctrl+Z; no claim of actual cold correction
until verified.

## Actual chain-retry result and paragraph-entry candidate (2026-12-28)

Exact runtime `0480d127caeb1cf23e4e81d477e35997f3244393`, Windows
build 52307554626-1-1, Tests 52307554638 and Windows 52307554626 passed.
Additional local exhaustive numeric checks: 16,376 valid immediate/lagged
patterns for 2–12 letters plus Space and 308 invalid delta cases passed
with ASan (leak detection unavailable under the sandbox) and UBSan.

Actual Word x86, synthetic ordinary DOCX, staged update without reboot:
- After selecting the correct CybType profile and waiting >1.5 s, the
  first word corrected in both directions. Diagnostic flags confirm the
  pre-key proof, first-letter retry, later zero retry and final correction.
- First word after a >1.5 s pause in the same paragraph and after Enter
  with a two-second pause also corrected.
- After Enter with only 350 ms pause, two isolated first words remained
  unchanged. The isolated diagnostic reached ordinary scope, async read,
  native boundary, preflight seed and first-letter delta, then **prior
  boundary denied** (no candidate). It does not record the prior character.
- Rapid EN→RU series after neutral warm-up 10/10. In RU→EN a rapid first
  warm-up trial corrected 9/10, then 10/10 with a slower neutral warm-up.
  Word Ctrl+Z restored the final original word in both successful series.
  Standard-layout control trials are excluded from correction rates.
- Original fixture SHA-256 unchanged; Word closed without saving and the
  helper and Word preview were disabled. This revision was not retested
  against complex DOCX; the immediately preceding runtime's PAGE-field
  refusal was confirmed on actual Word.

A short-Enter issue may be caused by posted preflight seeing the caret
before Word completes the paragraph break. This is consistent with the
successful longer-pause and pre-key observations, not yet proof that every
prior-boundary denial is a miscount. The next revision records a one-shot
paragraph-entry refresh requirement in smart mode: no asynchronous seed is
accepted for that pending Enter, and any provisional position is discarded
when the next physical letter arrives. That letter uses the already-tested
same two-snapshot pre-key proof, still requiring independent +1/zero-delta
retry and the unchanged TSF scope, lexical boundary, exact native text,
formatting and transaction checks. If proof fails, leave input untouched.
Lite mode retains the existing no-synchronous-probe behavior; no new
permissions or logging. The v12 diagnostic distinguishes prior-range API
failure from an actual nonseparator character. The latter remains a hard
refusal; neither cause is bypassed. All 16,684 deterministic cases are now
included in the repository regression test. A real Word short-Enter test
is required before claiming that this remaining case is resolved.

## Reusable synthetic acceptance fixtures

Generate a fresh suite with `python windows/word_fixtures.py <new-directory>`.
The generator refuses existing output directories and reads no existing files.
It creates seven plain DOCX packages (ordinary, table, PAGE field, content
control, document protection, mixed-format sentinel, header story), plus a
manifest containing SHA-256 and the explicit test scenario for each. All
content is fixed synthetic text; there are no macros, external links or
network calls. The standard library test suite validates package CRCs,
relationships, content types, exact structures, no overwrite and
reproducibility within the same generator/runtime. An independent python-docx
reader also opened all seven packages locally; actual desktop Word
acceptance remains a separate requirement. Do not copy real documents into
the test suite. Before and after each manual trial, compare the original
fixture hash to the manifest and close without saving synthetic inputs.

## Cross-editor regression gate (preview branch)

The fixture-generator commit `61d0696e9ac975e44d47e90237ef1b0920e9eb4b`
passed Tests 52310649908 and Windows dual-architecture 52310650031.
Preview branch changes now also schedule the existing disposable Windows
TSF synthetic UI workflow, formerly only automatic on main. The harness
reuses its own unique empty Notepad fixture and foreground/process checks;
new checks exercise actual double Shift undo and pass-through after session
pause. It does not open a user's document or run on a personal test PC.
A skip because hosted Windows lacks a compatible interactive Notepad is not
a pass, and the workflow still reports that installed desktop Word is not
configured for actual application acceptance.

The cloud audit also found that the web engine's known personal word
`привет` still suggested extending it to `приветствие`; this contradicted
the native Rust locked-prefix policy. The portable web/offline engine now
refuses suggestions on protected personal words just as it does on
exceptions, while unlocked/partial prefixes continue to offer suggestions.
The native owned-composition rule now refuses malformed leading-space
input before token splitting, so the caller cannot accidentally remove
leading whitespace while replacing a token. The C++ adapter and Rust
regressions cover this and both layout directions. Two Shift timing tests
also explicitly cover invalid releases and exact hold/gap edges. These
changes are independent of Word paragraph handling and are consolidated
into the next preview package, without installing on the user's PC.

## Hosted native acceptance and browser privacy gate

Cross-editor commit `10236ddfb9a1a6f8f602e58fc18da63610f69187` passed
Tests 52312850291, Windows installer 52312855816, and actual interactive
Windows TSF synthetic UI workflow 52312850262. Its isolated, real classic
Notepad run explicitly verified correction, F8, double Shift, pause, and no
unsafe Space-triggered profile switch. The synthetic TSF hosts also verified
both Enter and supported instant profile transitions, private/URL/default
scope refusal, moved-caret safety, protected fields, exact per-application
exclusion and restoration. Word executable was absent on the hosted runner;
this is not a real Word acceptance for v12. The user's PC was not used.

The browser audit found that the old sensitive-field gate matched only
unprefixed autofill hints. Standard [HTML autocomplete detail tokens](https://html.spec.whatwg.org/multipage/form-control-infrastructure.html#autofill)
may carry section/billing prefixes and case variations, such as a prefixed
one-time-code or payment hint. The old literal and regex predicates did
not reject these synthetic descriptors. The new check tokenizes hints
case-insensitively and rejects payment, password and one-time-code hints;
form-owned controls are checked via the prototype collection, including
externally associated controls and named-control shadowing. It checks
attributes only, never neighboring values, and refuses large/unknown forms.
The real extension regression adds six isolated synthetic denied fields plus
an already-armed field whose autocomplete hint becomes sensitive. Normal
ordinary-field correction/undo tests remain unchanged. The local predicate
and packaging checks passed; the actual extension suite will run in hosted
Chromium because the cloud runtime lacks its browser executable. Both the
native Chrome/Edge pass-through workflow and the extension workflow now
run automatically for relevant preview branch changes. No change to extension
permissions, network collection or installed software on the user's PC.

## Real Word x86 acceptance — combined preview, 2026-12-29

Exact runtime: `131e775e7a195708e1ef5565b6d90d809aca033d`, Windows
installer 52314017907-1-1 (SHA256 EXE
`c9791a941a0c3862f4e74981c907ef010f7f074fbf40b43a090693062378ac45`).
The previously installed preview was updated once without a Windows reboot.
Microsoft Word 16.0.5569.1000 x86 on Windows 10, opted-in experimental Word
mode, physical key input, separate synthetic `01-ordinary.docx` and
`03-field.docx` only. Diagnostic flags confirm the native CybType profile
and correction rather than ordinary keyboard layout output.

- First complete wrong-layout word after 350 ms from Enter and 140 ms
  between key presses: 3/3 English-to-Russian and 3/3 Russian-to-English.
  The initial paragraph refresh flag and actual correction were observed.
- First word after the long layout/idle sequence corrected in both
  directions once the active CybType profile was confirmed. A preliminary
  ordinary-profile/unconfirmed `Руддщ` was excluded from correction counts.
- Rapid consecutive input after an ordinary `Test`/`Тест`: 9/10 in each
  direction, a second Russian-to-English trial again 9/10. The first
  intended correction after the neutral initial word remained unchanged;
  the rest corrected. Ctrl+Z restored the final wrong-layout `цщкдв`.
- Isolated `Test ghbdtn` reproduced the miss both with immediate typing
  and a one-second pause. The diagnostic confirmed `WordAsyncPriorDenied`
  and `WordChainLetterRejected`; the preceding lexical boundary was
  rejected, not a missing prior-range API. `Привет test привет` corrected
  both surrounding candidates with 140 ms spacing. The exact native
  position sequence is not directly logged, so the cause is a hypothesis.
- The synthetic document containing PAGE was refused as a whole; 3/3
  wrong-layout words remained unchanged with actual input-service events
  and documented NativeOM rejection. Visible field/sentinel preserved.
  Both original files matched their hashes after closing without saving.
  Helper, Word preview and diagnostics were turned off again. No real
  documents were opened or read; no reboot or browser installation.

The short-Enter issue passed on this exact build. General Word support is
still experimental: the neutral-word transition failed, and x64 Word,
other Office versions, and complete protected-format coverage are unverified.

## Follow-up candidate: independently verified neutral Space

The numeric chain has a demonstrable gap: after an exact native Space
observation the chain has zero letters. Before this change it could only
retry a delayed first letter if it came from an idle metadata seed, not a
verified ordinary-word boundary. A zero sample therefore dropped that
first letter; subsequent contiguous letters could yield a partial suffix
that the lexical guard correctly refused. This models the real failure,
but does not establish that Word actually returned that zero in that trial.

The candidate adds a single bounded retry seed exclusively after the
same-generation async scope/read independently verifies the full token,
ASCII trailing Space and left separator (before dictionary classification).
A generic or unverified position, invalidated/moved/new context, second
Space, stale or mismatched position, and invalid retry deltas remain
rejected. Exactly +1 is required from the existing nonblocking retry;
no zero is counted, no additional text is read, and the complete native
transaction and lexical boundary guard remain unchanged. Unit tests cover
neutral, delayed, unverified, superseded and rejected paths. Actual Word
acceptance of this candidate remains pending; no installation is requested.


## Actual Word x86 neutral-boundary acceptance — 2026-12-29

Exact runtime source `52ce3d05d890ea8a42eed36138e41d768cd1f7c5`,
installer `52460215628-1-1` (EXE SHA256
`b3cc74864858e3bdfc6f571e11a1667941510f17b910ce6332b9fdc0debf028e`).
Tests 52460215640, Windows dual-architecture 52460215628, actual classic
Notepad/TSF 52460215720 and actual Chrome/Edge pass-through 52460215629
completed successfully. Hosted Word was absent; the following is a
separate real Word 16.0.5569.1000 x86 / Windows 10 trial on an authorized
test PC, with the actual RU/EN CybType profiles and session diagnostics.

| Synthetic scenario | Corrected / expected |
| --- | ---: |
| Cold profile selection and 1.8 s pause, both directions | 2/2 |
| First wrong-layout word after an ordinary Test/Тест, 140 ms additional key delay | 2/2 |
| Same transition with additional one-second pause | 2/2 |
| First wrong-layout word 350 ms after Enter, three each direction | 6/6 |
| Ten successive wrong-layout words each direction after neutral warm-up, extra 65 ms between key calls | 20/20 |
| Same consecutive series with no extra programmed key delay | 17/20 (8/10 EN→RU, 9/10 RU→EN) |

The two speed bands include tool input overhead and are not calibrated
keystroke latency or maximum words-per-minute benchmarks. Ctrl+Z restored
the final converted word in the stress trial. The actual diagnostic showed
a newer key superseding a pending position retry and refusing the word;
no attempt was made to recover past text or bypass the lexical guard.
The first neutral-word transition at measured ordinary speed is fixed
on this build. The fastest unpaced stress trial still misses input; the
fail-closed behavior is intentional when exact fresh evidence is absent.

A separately verified synthetic DOCX containing a content control
preserved the raw layout in three wrong-layout words outside the control
and one inside (4/4), with positive service activity and NativeOM policy
rejection; the control's original KEEP and surrounding sentinel remained.
Both original DOCX SHA256 values were checked before and after the
trial; the files were closed without saving. The helper, diagnostics and
Word mode were turned off again. The update required no Windows restart.
No real document was opened. PAGE was tested on the preceding runtime;
this run does not claim that every negative scenario was retested.

This is a meaningful ordinary-document layout-repair milestone, not
general Word or system-wide compatibility. Word x64, other Office
versions, arbitrary applications, full protected/formatting coverage,
automatic language-profile change in Word, grammar/punctuation in Word
and high-load input remain unverified or unsupported. Retain the opt-in
preview and conservative refusal; avoid repeated installations simply to
chase the unpaced stress case.


## Actual Word x86 equal-length spelling acceptance — 2026-12-29

Exact runtime `6874660162f23bccc85e165cb07c57b32e4f7034`, installer
`52521365065-1-1` (EXE SHA256
`d253f2c5f39390ed58d44d1136fd17d8e75172a8e1322ecb4a1f586f70e87130`).
Tests 52521365006, synthetic TSF UI 52521364943, browser pass-through
52521364942 and dual-architecture installer 52521365065 passed. The old
panel was closed and the update installed without reboot on the authorized
Windows test PC. Actual local Word x86, synthetic `01-ordinary.docx`, Word
preview enabled, physical keys with 140 ms additional delay per key.

| Input | Result | CybType diagnostic |
| --- | --- | --- |
| ghbdtn | Привет | Correction |
| превет | привет | Correction |
| зеленый | зелёный | Correction |
| спосибо | спасибо | Correction |
| руддщ | hello | Correction |
| москва | Москва | Correction |
| recieve | receive | Rule denied; likely native Office AutoCorrect, not counted |
| keybaord | keyboard | Rule denied; likely native Office AutoCorrect, not counted |

Ctrl+Z restored `руддщ` from the last layout repair. The exact six
confirmed CybType corrections include both layout directions, two same-language
spelling repairs, ё and name capitalization. The English spelling outcomes
are not credited to CybType because the fresh dictionary decision was denied.
No protected-document test in this run; prior evidence applies only to its
identified runtimes. Closed without saving, original synthetic document SHA256
`2ccd0d1f5a584bc14d54ddc35e652ca83be9610a2a133bcc45b7aa748e72d2b7`
unchanged, Word closed, diagnostics closed, helper paused and Word/System modes
off. No Office AutoCorrect changes or standard keyboard configuration changes.
This still requires an active CybType keyboard profile; ordinary-layout Office
trial is a separate prototype and remains unverified in a real Office profile.


## Verified limited Word x86 trial on 55c45fc (2026-12-30)

The exact unsigned Windows installer built from
[`55c45fc8f6f5d596154a55fd3f7bab0a365fb824`](https://github.com/CybSpark/CybType/tree/55c45fc8f6f5d596154a55fd3f7bab0a365fb824)
([installation run 52656630494](https://github.com/CybSpark/CybType/actions/runs/52656630494),
build identity `52656630494-1-1`) was updated on the authorized test PC without
rebooting Windows. Archive and installer SHA-256 matched the CI manifests.
The x86 installed module loaded in Word 16.0.5569.1000 x86. An initial empty
synthetic document, opened before enabling the Word mode, showed literal input
and no diagnostic events after the mode was enabled. Rather than reinstalling or
rebooting, a separate fresh Word process was opened after enabling the live
assistant and Word-only preview, with the selected English CybType profile.

The fresh unsaved synthetic document produced the following visible results:

| Physical input followed by Space | Observed result |
| --- | --- |
| ghbdtn | привет |
| ghtdtn | привет |
| Ctrl+Z immediately after the second repair | ghtdtn (exact raw word restored) |
| ghbdtn, ghtdtn, rfr, rnj, gjrf after a warm-up word | привет, привет, как, кто, пока |
| git checkout ghbdtn (new paragraph) | Git checkout ghbdtn (Word's first-letter capitalization; last token remained literal) |
| ghbdtn after exiting diagnostics, switching Word preview off and pausing helper | Ghbdtn (literal except Word's capitalization) |

Seven of seven selected positive cases were visibly repaired, with the actual
session-only diagnostic reporting **Исправление собственной композиции выполнено**,
TSF activation and Word editing/caret evidence. The technical example remained
literal in this trial; the diagnostic also showed cancellation / unconfirmed
cursor positions, so this is not proof of universal technical-context coverage.
The paused input was literal. Only separately opened synthetic documents were
used; no existing documents were read, written or saved; the assistant was
paused after the test. This is a limited Word x86 result, not a general Word/x64
support claim or proof of arbitrary rich-document editing; Office's independent
capitalization must not be credited to CybType. Full timing, protected documents,
other Office releases and all input patterns still require separate acceptance.
