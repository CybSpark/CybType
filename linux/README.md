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
actual acceptance result must be verified before claiming any milestone.
