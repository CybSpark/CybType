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
input must not trigger correction. No automatic language switch in this lab.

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
