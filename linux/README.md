# Linux IBus private protocol and toolkit research

This is a CI-only investigation, **not an installable desktop input method**.
The initial scope-only probe uses a private disposable daemon, display, home
and D-Bus session with synthetic input contexts; it reports only fixed
scope/lifecycle stage names, ignores all key parameters, and returns false.
It never requests surrounding text, commits, edits, forwards keys, or writes
user preferences. It refuses to run outside the hosted fixture environment.

The goal is to establish which input-scope callbacks a real IBus daemon
delivers before designing a user-selected Linux input source. An ordinary
purpose/hint is metadata, not permission to change user text; protected and
ambiguous contexts must fail closed. No result from these isolated fixtures certifies real desktop clients,
Qt, Wayland, LibreOffice, or all GTK applications.
The ordinary-layout offline editor and independent browser extension remain
the available cross-platform paths.

API references:
- [IBusEngine](https://ibus.github.io/docs/ibus-1.5/IBusEngine.html)
- [IBusInputContext](https://ibus.github.io/docs/ibus-1.5/IBusInputContext.html)
- [IBusInputPurpose and hints](https://ibus.github.io/docs/ibus-1.5/ibus-ibustypes.html)

## Scope fixture result

The exact [scope-only hosted run](https://github.com/CybSpark/CybType/actions/runs/52623217985)
used IBus 1.5.34-rc2: all six synthetic events passed through, ordinary
metadata, protected and unverified scopes were observed, and no surrounding
text request, visible preedit or commit was issued. This is a private IBus
protocol test, not a Linux desktop correction claim.

A separate **CI-only composition roundtrip** tests the real IBus preedit/commit
contract with the existing Rust core, only on synthetic fields in a private
daemon. It requires a fresh host-owned boundary before consuming letters,
keeps a bounded owned word, uses the daemon's raw preedit focus-loss mode,
and refuses unverified/private fields and stale focus. The fixture checks
literal fallback and old-client focus isolation. It is not installable and
does not authorize editing based on scope metadata in a real app; the
actual [hosted acceptance](https://github.com/CybSpark/CybType/actions/runs/52624189835) passed both layout directions, initial unknown literal input, raw path prefix, protected/unverified pass-through, old-client raw preedit on focus loss, rearm and preedit Backspace, no surrounding-text request. The [additional dynamic-scope and word-limit lifecycle cases](https://github.com/CybSpark/CybType/actions/runs/52624607512) passed; the scope-transition raw preedit loss remains a production blocker.

**Production blocker:** if an active preedit's scope becomes private, the
fixture cancels it rather than writing to a newly protected field. That
can lose an uncommitted raw word; a real adapter must prove a host-owned
commit/cancel lifecycle or offer a safe non-consuming path before enabling
correction outside the disposable fixture. No general IBus correction claim.

## Actual GTK3 widget acceptance

The [exact hosted GTK3 run](https://github.com/CybSpark/CybType/actions/runs/52627437316)
used the same private Xvfb/IBus daemon and guard-checked XTEST input only to
the fixtures' exact focused synthetic widget. An ordinary GTK3 entry
corrected `hello ghbdtn ` to `hello привет `; a subsequent pending raw
preedit was committed to the old ordinary widget only when focus moved.
Password and no-spellcheck widgets remained literal, with no stale preedit.
Re-focusing the ordinary widget stayed literal: automatic scope
reauthorization on re-focus is not established. The [follow-up host-driven
metadata test](https://github.com/CybSpark/CybType/actions/runs/52628236092)
proved that changing the fixture widget's own hint to no-spellcheck stays
literal, and changing it back to explicit spellcheck plus a fresh boundary
rearms exact Rust correction. This is a host-provided fresh signal, not a
license to force hints on other apps. The earlier dynamic protected-scope
transition can still lose pending raw input. These are valuable toolkit
results, not a real desktop, Wayland, or production-ready native IME.

## Separate Writer investigation

[Private Writer app-local research](WRITER-RESEARCH.md) compares ordinary
keyboard-compatible native replacement and a separate explicit selection
command with actual Rust core, style/range guards and native Undo. Technical-context replacement
is a blocker for unsafe profile-wide AutoCorrect; no production adapter.
