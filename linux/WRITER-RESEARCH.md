# LibreOffice Writer: ordinary-layout research

**Private hosted CI fixtures only. Not a released extension, installer, or
system-wide typing assistant.** Do not copy the fixture profile into a
real LibreOffice installation.

CybType's Windows TSF preview requires its own profiles. The independent
browser adapter and offline editor use ordinary keyboards. Writer provides
a separate application-local path worth investigating without a global
keyboard hook.

## Actual AutoCorrect experiment

In [the exact hosted acceptance](https://github.com/CybSpark/CybType/actions/runs/52633812335)
LibreOffice Writer 26.2.7.3 used two isolated disposable profiles and actual
synthetic blank documents. A local UNO pipe and Writer UI-test object issued
each synthetic character to the exact owned editor; no system keyboard
interceptor or user document was involved.

| Check | Result |
| --- | --- |
| Stock baseline | `hello ghbdtn cybfixture cybother ` stayed literal (except Writer's optional sentence capital). |
| Trial profile | `ghbdtn` → `привет`, `cybfixture` → `cybspark fixture`; unknown word stayed literal. |
| Built-in Undo | Immediately restored the raw corrected word. |
| Synthetic URL and email | Literal text preserved in these examples. |
| Technical command | **Blocker:** `git ghbdtn` was changed. A static replacement table cannot reliably protect technical input. |

Only two original test rules were staged into a bounded copy of the
**installed** vendor AutoCorrect archive within the isolated profile.
The original installed archive was verified unchanged. No vendor data,
test profile or user settings is redistributed. A real user's Office or
Writer dictionary must not be modified using this experiment.

## Explicit selection alternative

The [exact Writer selection fixture](https://github.com/CybSpark/CybType/actions/runs/52635139874)
tested the same dependency-free Rust core compiled as an actual library,
on the stock baseline profile without trial replacement rules. It checked
one explicit synthetic selected range in the exact owned blank main document,
held an independent range marker and rechecked identity, contents and
uniform style before edit. Only equal-length single RU/EN words were eligible.
Two examples, `ghbdtn` → `привет` and `recieve` → `receive`, preserved
surrounding text and ten checked uniform style properties, including bold,
color and size. Native Writer Undo restored both original words and style.

Digits, dotted, unchanged, length-changing, collapsed, mixed-style and
hyperlink selections were refused. Moving to a different identical word
during computation and a simulated host text edit were both refused without
overwriting the new state. Documents containing an actual page field, table
or protected section were refused by presence-only metadata; unknown metadata
also refuses. These intentionally conservative limits do not establish all
rich-document or protected-document compatibility.

This is proof of a narrow explicit selection command-shaped fixture on
actual synthetic Writer data, not automatic Writer correction, a distributable
extension, or real user Office-profile compatibility.

Production design would additionally require a separately authorized,
visible user command, audited scope/selection/format protection, safe
unsupported fallback, per-word exceptions, and real supported editor versions.
The fixture is not a general document or confidential-field detector.

References: [LibreOffice AutoCorrect replacement table](https://help.libreoffice.org/latest/en-US/text/shared/01/06040200.html),
[isolated UserInstallation parameter](https://help.libreoffice.org/latest/en-US/text/shared/guide/start_parameters.html),
[UNO UITest service](https://api.libreoffice.org/docs/idl/ref/servicecom_1_1sun_1_1star_1_1ui_1_1test_1_1UITest.html).
