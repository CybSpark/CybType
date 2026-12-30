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
