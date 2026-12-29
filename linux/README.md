# Linux IBus scope-only prototype

This is a CI-only investigation, **not an installable or correction-capable
input method**. The private disposable daemon, display, home and D-Bus
session receive one synthetic input context; the probe reports only fixed
scope/lifecycle stage names, ignores all key parameters, and returns false.
It never requests surrounding text, commits, edits, forwards keys, or writes
user preferences. It refuses to run outside the hosted fixture environment.

The goal is to establish which input-scope callbacks a real IBus daemon
delivers before designing a user-selected Linux input source. An ordinary
purpose/hint is metadata, not permission to change user text; protected and
ambiguous contexts must fail closed. No result from this synthetic fixture
certifies real GTK/Qt, X11/Wayland, LibreOffice, or other desktop clients.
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
actual [hosted acceptance](https://github.com/CybSpark/CybType/actions/runs/52624189835) passed both layout directions, initial unknown literal input, raw path prefix, protected/unverified pass-through, old-client raw preedit on focus loss, rearm and preedit Backspace, no surrounding-text request. The additional dynamic-scope and word-limit lifecycle cases are a separate candidate.

**Production blocker:** if an active preedit's scope becomes private, the
fixture cancels it rather than writing to a newly protected field. That
can lose an uncommitted raw word; a real adapter must prove a host-owned
commit/cancel lifecycle or offer a safe non-consuming path before enabling
correction outside the disposable fixture. No general IBus correction claim.

The next candidate adds actual GTK3 entries inside the same private Xvfb/IBus
fixture, guarded XTEST keys only to the exact owned focused widget, ordinary
metadata repair or literal outcome, password/no-spellcheck literal pass-through
and old-widget focus handling. If GTK does not deliver safe scope or commits
raw preedit differently, the result must be reported as a limitation, not
coerced into correction. No real desktop or Wayland support claim.
