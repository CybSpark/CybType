# Stock-layout system input research

Independent CybType experiment for the operating-system event route. The
test is deliberately **not an input helper or key logger**. It accepts only
our tagged synthetic test events in our own two test controls, never physical
user keystrokes or another window, and is runnable only on a disposable
GitHub-hosted CI runner. No install, TSF profile registration, startup task,
clipboard access, all-window text scan, logging of typed text, transmission
or persistent text buffer.

The test compares the exact standard Windows US and Russian layout before and after each case. The test-specific
boundary signal is delivered by Windows independently of the selected
keyboard; the correction uses our existing Rust rules and a bounded exact
selection in our own synthetic field. A password field, an unarmed event,
another focused field, disabled help, a changed document and untagged
input must not trigger correction. Stock-language activation is now covered in a separate opt-in synthetic phase (see evidence below).

This is evidence about the transport and ownership boundaries only. A
production system helper needs independent review of a fail-closed focus
and ordinary-text capability proof, races between fields and OS event
ordering, partial writes, IME/selection composition, input integrity levels,
performance and rollback. In particular, a global hook receives an OS
callback even for sensitive apps; nothing here permits capturing those
keystrokes. Do not use a generic 'unknown means ordinary' fallback.


## Evidence and gate policy

[Exact hosted Windows run 52691795989](https://github.com/CybSpark/CybType/actions/runs/52691795989)
passed the tagged synthetic stock RU/EN test on 30 December 2026. Source
`67ba85ca3699e1b2ed0ebc6a510e912eeb100bce`. Two native control types were
corrected with exact caret position, and masked, untagged, paused, focus and
document-change cases passed through. This is not a real-user-input backend.

`gate.rs` is the next independent portable Rust policy candidate. It stores
only ephemeral focus/session/revision/position metadata, never text or keys.
It requires positive ordinary editable field evidence, explicit negative
private/excluded/address evidence, exact scope and fresh monotonic proof.
Out-of-order responses, changed focus, stale generation, pause, clock
regression and failed exact-range validation deny correction. The exhaustive
test covers all 2,187 three-valued combinations of seven evidence properties;
only the fully proven ordinary editable case is admitted. This is pure policy,
not proof that any arbitrary accessibility provider supplies reliable metadata.

## Metadata-only UI Automation fixture

The new lab samples only numeric and boolean properties of **empty native
controls belonging to its own process**; it checks exact foreground, HWND,
PID, keyboard focus and matching UIA element before considering editability.
It rejects missing properties using the non-defaulting UIA API. No names,
text values, selected text, typing events or clipboard data are queried.
A separate COM worker samples the properties while the fixture's UI thread
dispatches messages. Evidence expires, and focus changes invalidate it even
if the user returns to the same HWND. An explicitly known synthetic ordinary
purpose is separately required: a false password flag alone is insufficient.
This is a research-only proof, not a way to infer the purpose of arbitrary
application fields or a production input backend. A real adapter still needs
its own independent positive purpose and atomic edit proof.

### Verified result (30 December 2026)

[Exact hosted Windows run 52694879862](https://github.com/CybSpark/CybType/actions/runs/52694879862),
source `ba5c7b09154e697cc0a3d76182a4935a7809c02e`, passed the stock transport,
six Rust tests and read-only metadata fixture. The ordinary empty Edit
(cold 187 ms, warm 172 ms, fresh 172 ms) and RichEdit (204 ms) showed the
required native identity, focus and explicit metadata. The empty protected
control (109 ms), readonly control (140 ms), ordinary-looking control of
unknown purpose (172 ms) and non-text control (109 ms) were refused; stale,
returned-focus and nonowned controls were also refused.

Earlier runs using desktop-wide focused-element queries took 531–625 ms
and correctly failed the 250 ms request limit. The final route deliberately
only supports a native HWND that itself owns keyboard focus: exact native
focus and cached UIA PID/HWND/HasKeyboardFocus, without global focused-element
queries, and repeated native identity checks. This is not a generic proof
for HWND-less accessibility nodes. No contents or keys were read in the
metadata fixture. The UIA query remains asynchronous and must never block
the keyboard. The fixture's ordinary-purpose signal is explicitly supplied
by the test, not inferred from absence of a password flag. The Rust policy
and metadata fixture are still separate; no production correction path is
yet connected to the UIA proof.

## Joint fixture candidate

The disposable joint fixture reuses the metadata-only worker and the exact
Rust Gate policy through a research-only static library; the existing Rust
correction core accepts only two hard-coded synthetic tokens. A tagged
boundary posts a window message, requests a bounded UIA proof asynchronously,
and polls a result on the fixture thread. The hook passes every key through.
An intervening tagged or untagged event, lost focus, changed generation,
pause, unknown purpose or old proof cancels rather than holds input. The
Rust authority consumes a one-shot plan only after the fixture revalidates
its exact native focus, collapsed caret and owned range; it never receives
real keystrokes or field text. The only text accepted by the correction
bridge is one of two explicit synthetic tokens, and only the owned short
fixture is read. Native selection plus replacement is laboratory evidence,
not a proof of atomic edits in arbitrary apps. No actual user input, no
installer, no distribution, no extra keyboard layout.

### Verified joint transport

[Hosted Windows run 52697005214](https://github.com/CybSpark/CybType/actions/runs/52697005214)
on source `1a75d1adaefdc9f5924974620b5893fb6b0903be` passed the actual joint
tagged fixture: ordinary native Edit/RichEdit on stock RU/EN, asynchronous
metadata, original Rust admission and correction, no physical input buffering.
Continuation, focus ABA, pause, ambiguity, protected/readonly, untagged and
expired proof cases were refused. No production deployment.

The preflight experiment keeps the previous same-field proof only until its
original 150 ms deadline during a new metadata request; a failed refresh or
context change revokes it. A tagged boundary with a still-valid proof may
use the exact Rust-gated edit without another UIA request. With no current
proof the previous asynchronous path remains; expired evidence must never
be used. This does not hold physical input or make a claim about arbitrary
OS/application text surfaces.

### Verified preflight

[Hosted Windows run 52697901882](https://github.com/CybSpark/CybType/actions/runs/52697901882)
source `a11edea3b97b488ad330e2aef57247cf8ae103d5`, passed eight Rust tests,
the stock-layout transport, metadata-only proof and the joint fixture.
A fresh preflight while tagged synthetic letters continued entered the
corrected text in **47 ms** after the boundary without a new UIA query.
An expired preflight was refused and required a fresh asynchronous request;
protected, ambiguity, focus change/return, continuation, pause and other
existing negative cases passed. This is measured in one disposable runner,
not a latency promise for arbitrary applications or a released system helper.

### Bounded tagged-token candidate

The next fixture derives the candidate from actually delivered, injected
fixture-tagged key-down events, mapped by Windows under the observed stock
layout with a known neutral synthetic modifier state. It does not read
physical keyboard state. The independent Rust token accepts only Latin and
Cyrillic letters, one explicit space boundary and backspace; it is bounded
to 80 UTF-16 units, clears on overflow/refusal, and never handles an untagged
event. Exact owned field and caret verification still precede the Rust gate
and replacement. The correction bridge remains a small explicit synthetic
allowlist; production input tracking or arbitrary real text are not enabled.

### One-shot own-fixture undo candidate

The tagged fixture's F8 requests reversal of only its last independently
confirmed synthetic edit. Sending a replacement is insufficient: the
expected output and collapsed caret must actually be observed. The record
contains only a known bounded synthetic before/after pair, exact native
focus and stock keyboard. The record is consumed before any asynchronous
undo proof; the same Rust admission and exact range/caret checks govern
the reverse edit. Repeated F8, changed text/caret, lost/returned focus and
pause must not edit the fixture. The undo does not create another undo
record. No real keystrokes, passwords, user texts or typing logs.

[Hosted Windows run 52699245575](https://github.com/CybSpark/CybType/actions/runs/52699245575)
source `7489364e360ce03805a64c129ae312a117f36271` confirmed 8 Rust gate
tests, 3 token-model tests and the whole stock-layout fixture. English
typo repair, actual backspace before correction, Russian typo/yo repair
and bounded overflow pass-through were observed. Fast-path measured 46 ms
in this run. No physical input was buffered.

[Hosted Windows run 52699536335](https://github.com/CybSpark/CybType/actions/runs/52699536335)
source `e81a0791039fd3aea982db541b5d85335299316c` passed eight gate
and three token-model tests and the whole integrated fixture. Actual tagged
F8 reversed one confirmed own edit; repeat F8 did not. Moved caret, changed
range, focus ABA and pause all refused undo. The fixture again verified
English/Russian typo repair, backspace, overflow and 46 ms preflight.
This is isolated native fixture evidence, not a released system helper.

### Optional stock-layout transition candidate

In a separate opt-in test phase the Rust core must positively report an
inter-alphabet correction, and the replacement's exact text and caret must
be independently confirmed. A queued intent remains bound to the exact
owned HWND/PID/foreground, old stock HKL, original correction, generation,
and a short deadline. Continuing input, pause or context change revokes it.
Only a target that is both enumerated as a built-in keyboard profile and
already loaded may be activated; no registration, enabling, loading or
reordering. The initial candidate uses the official current-thread
`ActivateKeyboardLayout(target, 0)` API, verifies native HKL and active
TSF keyboard-profile type, and refuses on disagreement. F8 consumes its
own confirmed edit and restores the previous stock locale only after the
actual reverse edit. Same-alphabet spelling changes do not switch. The
workflow verifies exactly two unchanged stock profile identifiers after the
fixture. This is a disposable CI/owned-window experiment, not a released
or cross-application production transition.

### Verified opt-in stock transition and fresh manual reproof

[Hosted Windows run 52704027176](https://github.com/CybSpark/CybType/actions/runs/52704027176)
on source `2b5186834c90a96c7c91b1be35973abac7b7b24c` passed both real stock
layout directions, F8 restoring the original token and original stock
language, same-alphabet no-switch cases, continuation/pause cancelling a
queued transition, and post-switch input invalidating the own-edit record.
The workflow verified exactly the same two ordinary RU/EN profiles afterward.

The previous experiments recorded a real reentrant unknown input callback
during the already-issued stock activation. It still revokes the old
transaction, with no automatic edit or old undo permission restored.
The fixture may separately keep only its own previously confirmed synthetic
edit as a short-lived manual candidate after observing the completed
activation, exact owned focus/text/caret, and no subsequent context changes.
Only an explicit tagged F8 can consume that candidate and request a wholly
new UIA/Rust-gated proof. Further input, focus/caret/text change, pause or
expiry prevents reversal. No physical input is processed; the callback is
not presumed harmless or classified by key code. The owned fixture has the
entire exact synthetic range; this is not yet a production proof for
foreign controls, cross-application switching, or arbitrary user input.


### Verified contextual edits with different lengths

[Hosted Windows run 52705864330](https://github.com/CybSpark/CybType/actions/runs/52705864330)
on source `0b29a9c7fae573e6424eacbd216642820c83363d` passed the
general Tests workflow, the 8 Rust gate and 4 Rust token tests, the actual
joint stock-layout fixture and exact two-profile verification. The lab
explicitly selects single-word, proven-empty initial-word or two-piece
synthetic context; no runtime inference of arbitrary field purpose is claimed.
A tagged internal space adds one delimiter, a second finishes the bounded
phrase. The bridge only admits named known cases and calls the existing
original Rust correction APIs.

Confirmed native Edit/RichEdit results include English and Russian first
word capitalization, `keybo ard` → `keyboard`, `здра вствуйте` →
`здравствуйте`, `спросил где` → `спросил, где` and `привет коллеги` →
`привет, коллеги`. Each tagged F8 independently re-proves its current
exact range and restores the original text/caret, including when lengths
differ; repeat F8 cannot revive authority. Unchanged phrases, unknown
metadata, masked/read-only controls, nonempty initial context, pause during
proof, moved caret, code starters and unknown first words were refused.
The same two standard RU/EN profiles remained, with no installation or
actual user input. This proves neither universal contextual detection nor
a production-ready cross-application write path. The current lab must
not be shipped or run on users' computers.


### Separate process capability evidence and architecture boundary

[Hosted Windows run 52706733853](https://github.com/CybSpark/CybType/actions/runs/52706733853)
on source `b0d9eef477a632a0bbbb14560b04380028e30db9` passed the
general tests, stock fixture and a new read-only UI Automation capability
probe. The parent directly launches the same executable with a fixed
child-mode argument and inherits only two confined IPC handles. The child
owns the five empty synthetic controls. The parent checks exact child
process lifetime, PID/TID, root and field HWND, native focus and
non-defaulted provider metadata before requesting availability or caret
metadata. It reads no document, values, names or typed content. No
external write, keyboard hook, clipboard or input injection is present
in this new probe.

Observed capability metadata (one runner, 30 December 2026):

| Own child fixture | TextPattern | TextPattern2 | ValuePattern | Active collapsed caret / selection | Elapsed |
|--|--|--|--|--|--|
| Native Edit, first | unknown | unknown | yes | unknown | 171 ms |
| Native Edit, warm | unknown | unknown | yes | unknown | 157 ms |
| Native RichEdit | yes | yes | yes | yes / single | 296 ms |

The richer provider exceeded the existing 250 ms request budget; the
measurement grants no authority. The plain Edit did not return explicit
TextPattern availability; unknown must not be reinterpreted as support.
Lost focus, wrong PID, protected, read-only and unknown-purpose controls
were rejected before any UIA query. Same two stock RU/EN profiles remained.

The platform [TextPattern documentation](https://learn.microsoft.com/en-us/windows/desktop/WinAuto/uiauto-about-text-and-textrange-patterns)
describes read/navigation/selection, not a general atomic insertion or
replace transaction. [GetCaretRange](https://learn.microsoft.com/windows/win32/api/uiautomationclient/nf-uiautomationclient-iuiautomationtextpattern2-getcaretrange)
depends on the TextPattern2 provider and active focus. A generic full-value
overwrite cannot substitute for an exact range edit in arbitrary document
providers. These observations rule out claiming general automatic
cross-app correction on the basis of UIA capabilities alone, not all other
platform-based approaches. Keep the existing protected TSF path intact.

Next architectural question: can a separately categorized auxiliary TSF
service coexist with the two standard input profiles without becoming a
keyboard TIP, and receive a supported, scoped text-store edit transaction
rather than physical keystrokes? Microsoft documents
[custom categories](https://learn.microsoft.com/en-us/windows/win32/api/msctf/nf-msctf-itfcategorymgr-registercategory),
[profile types and categories](https://learn.microsoft.com/en-us/windows/win32/api/msctf/ns-msctf-tf_inputprocessorprofile)
and [process-scoped activation](https://learn.microsoft.com/en-us/windows/win32/api/msctf/nf-msctf-itfinputprocessorprofilemgr-activateprofile).
These APIs alone do not prove this configuration works; any test must
prove exact coexistence, reversible registration on disposable CI only,
and no key or text observation by the test service. No deployment until
positive evidence. A manual explicit-selection correction mode could
offer a bounded fallback, but is not the requested automatic feature.


### Auxiliary TSF result: no confirmed coexistence

Microsoft documents [local-process profile registration](https://learn.microsoft.com/en-us/windows/win32/api/msctf/nf-msctf-itfinputprocessorprofilemgr-registerprofile),
[local-process unregistration](https://learn.microsoft.com/en-us/windows/win32/api/msctf/nf-msctf-itfinputprocessorprofilemgr-unregisterprofile)
and custom category registration. The research fixture uses only those
limited scopes. No hidden-profile flag, keyboard/speech/handwriting category,
session-wide activation, keystroke or text sink, or user-PC deployment.
The inert COM class only counts its own Activate/Deactivate calls inside
the specifically named disposable probe process, and requires CI guards.

[Run 52708434339](https://github.com/CybSpark/CybType/actions/runs/52708434339)
source `687dcbc1d4a2154a73a34bcda2da13aefc860765`: custom category and
local profile registration succeeded, but the required exact non-keyboard
category did not appear on the returned profile, so the test refused
activation. Cleanup succeeded and stock RU/EN were unchanged.

[Run 52708669360](https://github.com/CybSpark/CybType/actions/runs/52708669360)
source `edf11fac97ec05d50bf763c774226cab9c80e5e5`: one controlled retry
using the documented service/profile-then-category order, fresh COM objects
and [FindClosestCategory](https://learn.microsoft.com/en-us/windows/win32/api/msctf/nf-msctf-itfcategorymgr-findclosestcategory).
Both category membership and category-of-TIP membership were returned
correctly. Exact local profiles were returned with correct CLSID,
profile GUIDs, language IDs and type, but both returned category
`{00000000-0000-0000-0000-000000000000}` instead of the required
custom category. No activation attempted, no keyboard input or text
observed. Explicit local-profile/category and unique COM-key cleanup
succeeded; before/after exactly `0409:00000409`, `0419:00000419`.
A successful CI research run means this negative result was collected
and cleaned up, not that the candidate works. There is no confirmed
automatic correction service coexisting with ordinary layouts from this
experiment. No further retries by masking it as another TIP type or
weakening the proof.

Practical boundaries: the existing native keyboard TSF path supports
automatic correction for verified TSF editors, but it does not meet the
requirement to retain only the native RU/EN profiles. A common explicit
user-triggered correction action using selected/provided text could retain
the ordinary layouts, but would not deliver fully automatic correction.
Both are different product tradeoffs; neither is universal, and the
research-only synthetic inputs must not be deployed as a production
keyboard backend. Keep the existing branches and installations unchanged
until the product tradeoff is selected.


### Automatic mode instead of per-word hotkeys: two standard event providers

Product correction, 30 December: the hotkey must toggle a persistent
automatic mode (not correct every word on demand), with ordinary stock
RU/EN and no separate editor workflow. The portable explicit-clipboard
preview is not a solution to that revised requirement.

[Run 52715464175](https://github.com/CybSpark/CybType/actions/runs/52715464175),
source `2ccfff1d9299d1e2207fc91d4c7df87f9ad38357`, tested a
process-filtered out-of-context WinEvent `EVENT_OBJECT_VALUECHANGE` for
a known empty, explicitly owned synthetic child field. Its callback only
records metadata and a pending flag, never keystrokes or text. The parent
only reads the child's bounded synthetic text, confirms exact focus and
caret/range, and uses targeted native selection/replacement messages on
that owned child. One activation corrected two words, and pausing blocked
the next correction. The native Edit emitted events, RichEdit did not.

[Run 52715788341](https://github.com/CybSpark/CybType/actions/runs/52715788341)
demonstrated that adding a scoped UI Automation TextChanged subscription
did deliver RichEdit events, but that run did not confirm both corrections.
It must not be interpreted as successful broad compatibility.

[Run 52716078229](https://github.com/CybSpark/CybType/actions/runs/52716078229),
source `c9215aaf582e4a6cc104255973edbf2b7bd0997f`, independently confirmed
two automatic words after one activation in native Edit and two in
RichEdit (12 UIA events, no native value events on RichEdit). Pausing
left the next text literal; focus loss, protected, readonly and unknown
purpose were refused. Exactly two stock profiles remained. No actual user
input, keyboard hook, external applications, user document or deployment.
The earlier timing failure remains a limitation. The scoped architecture
supports a capability-based native backend rather than a separate
implementation per program, but a real user-facing mode still needs explicit
ordinary-field consent, bounded selected line/token context, focus/race
guards, and a real editor acceptance test. Native Win32 editing and
TextChanged notifications are not a general atomic writing interface for
Word, Electron or arbitrary HWND-less surfaces.


### Chromium accessibility provider experiment (30 December 2026)

[Hosted Windows run 52719989863](https://github.com/CybSpark/CybType/actions/runs/52719989863), source `b7ea6cb34ebc00cc6e2346d21457a0190d672400`, used an installed browser version 159.0.8154.59 with a disposable profile for each local synthetic field. No accounts, general keyboard observation, clipboard, or user content. The first plain input attempt could not establish foreground; a second with the documented `--force-renderer-accessibility` switch exposed its provider. The textarea, password and read-only input exposed providers with ordinary launch options. Contenteditable did not establish the required focused provider even with the switch.

| Synthetic control | TextPattern | TextPattern2 | ValuePattern | TextChanged | Result |
|--|--|--|--|--|--|
| Single line (forced accessibility) | yes | unknown | yes | 1 | No proven caret; no write |
| Textarea (normal) | yes | unknown | yes | 1 | No proven caret; no write |
| Contenteditable (normal and forced) | unknown | unknown | unknown | not subscribed | Focused provider refused |
| Password / readonly (normal) | yes | unknown | yes | not subscribed | Denied by fixture purpose before text/caret/event request |

The input and textarea provider metadata was sampled in 31 and 16 ms, respectively; this is not correction latency. No value was read or written because the exact caret proof was not available. The only observed event source was the deliberately timed synthetic fixture mutation, not real typed input. The workflow completed its observations; it did **not** pass a browser correction acceptance test. [Microsoft's TextPattern overview](https://learn.microsoft.com/en-us/dotnet/framework/ui-automation/ui-automation-textpattern-overview) documents reading and navigation, not a generic atomic edit operation. [ValuePattern](https://learn.microsoft.com/en-us/dotnet/api/system.windows.automation.valuepattern) represents an entire value; existence alone does not establish a safe range edit. [Chromium accessibility documentation](https://www.chromium.org/developers/accessibility/windows-accessibility/) documents the forced-accessibility switch, which was used only as a diagnostic in this fixture. Do not treat unknown or a successful event subscription as write authority or claim support for Word, ChatGPT, arbitrary browsers or other apps. No production changes or updates to the user's PC resulted from this lab.
