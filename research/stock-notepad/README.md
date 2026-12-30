# Stock-layout classic Notepad · research fixture

This disposable hosted CI experiment tests an **explicit selected-word**
operation in a newly launched classic Windows Notepad, without registering
CybType's TSF input method. It selects only an already available exact standard
US keyboard in the disposable session and uses synthetic text in a uniquely
created temporary file. It is not a distributable feature, global hotkey or
system-wide automatic correction mechanism.

The fixture locates only its own process and unique multiline classic Edit
control, checks focus, writable/non-password style and exact stock layout,
then attempts one of two deliberately separate test builds:
- UI Automation TextPattern selected word (historical actual host returned
  no TextPattern, run 52647006749; no UIA correction was proved).
- Classic Unicode Edit's bounded single-line path. The current line count,
  length, indexes and selection must prove one unwrapped short line (≤80
  characters) and the EM_GETLINE payload must exactly match the known
  synthetic fixture before the selected word can be used. This is not a
  fallback for arbitrary UI Automation fields. The line-only compile mode
  does not invoke UI Automation. Both builds additionally verify actual
  synthetic physical typing using the existing stock layout.
The independently known synthetic document and absolute Win32 selection
offsets are checked before the explicit equal-length Rust word correction and
again before replacement. The native edit control's selection replacement and
Undo are tested. Technical/partial/collapsed selections, moved identical
occurrences and intervening synthetic edits must be refused.

The entire text comparison is **fixture-only** (known synthetic text, ≤100
characters), not a mechanism to read existing user documents. No global
keyboard hooks, clipboard, continuous monitoring, typing journal, TSF
registration or external service. No test on a real user computer. UIA
metadata and separate Win32 calls alone do not prove an atomic edit on an
arbitrary application; a production adapter would need separate application
identity, scope, selection/formatting and transaction proof. Modern Notepad,
Word, ChatGPT Desktop and general stock-layout automatic input are outside
this experiment. A skipped or failed host is not acceptance.

## Actual result · 30 December 2026

[Hosted Windows run 52647404321](https://github.com/CybSpark/CybType/actions/runs/52647404321),
exact source `a7e929afab0436a9dc51a91749c8e7f71bd1aea4`, passed the **separate
classic Unicode Edit one-line build**. A freshly launched actual classic
Notepad under the existing stock US keyboard received physical `ghbdtn`
literally. The explicit selected-word operation then changed it to
`привет`, and physical native Ctrl+Z restored the original. The fixture
also verified reverse layout (`руддщ` → `hello`), `recieve` → `receive`,
surrounding text preservation and native Undo. Technical, partial and
collapsed selections, moved identical words and intervening synthetic
document edits were refused. No CybType TIP was registered and the stock
keyboard remained active.

The prior UIA route failed closed at TextPattern on the actual hosted
classic Edit ([run 52647006749](https://github.com/CybSpark/CybType/actions/runs/52647006749)).
The successful line build uses no UI Automation and is not an unrestricted
fallback. No runtime software or installable adapter is added to the
Windows preview. Production transactions, real documents, arbitrary
applications, automatic stock-layout correction and the Russian stock
profile itself were not established by this fixture.

Primary API references:
- [UI Automation GetCurrentPatternAs](https://learn.microsoft.com/en-us/windows/win32/api/uiautomationclient/nf-uiautomationclient-iuiautomationelement-getcurrentpatternas)
- [UI Automation selected text ranges](https://learn.microsoft.com/en-us/windows/win32/api/uiautomationclient/nf-uiautomationclient-iuiautomationtextpattern-getselection)
- [Win32 EM_GETSEL](https://learn.microsoft.com/en-us/windows/win32/controls/em-getsel)
- [Win32 EM_GETLINE](https://learn.microsoft.com/en-us/windows/win32/controls/em-getline)
- [Win32 EM_GETLINECOUNT and wrapping](https://learn.microsoft.com/en-us/windows/win32/controls/em-getlinecount)
- [Win32 EM_REPLACESEL](https://learn.microsoft.com/en-us/windows/win32/controls/em-replacesel)
- [TSF active profile type](https://learn.microsoft.com/en-us/windows/win32/api/msctf/nf-msctf-itfinputprocessorprofilemgr-getactiveprofile)
