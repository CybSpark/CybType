# Stock-layout classic Notepad · research fixture

This disposable hosted CI experiment tests an **explicit selected-word**
operation in a newly launched classic Windows Notepad, without registering
CybType's TSF input method. It selects only an already available exact standard
US keyboard in the disposable session and uses synthetic text in a uniquely
created temporary file. It is not a distributable feature, global hotkey or
system-wide automatic correction mechanism.

The fixture locates only its own process and unique multiline classic Edit
control, checks focus, writable/non-password style and exact stock layout,
then reads only the bounded selected word through UI Automation TextPattern.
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

Primary API references:
- [UI Automation GetCurrentPatternAs](https://learn.microsoft.com/en-us/windows/win32/api/uiautomationclient/nf-uiautomationclient-iuiautomationelement-getcurrentpatternas)
- [UI Automation selected text ranges](https://learn.microsoft.com/en-us/windows/win32/api/uiautomationclient/nf-uiautomationclient-iuiautomationtextpattern-getselection)
- [Win32 EM_GETSEL](https://learn.microsoft.com/en-us/windows/win32/controls/em-getsel)
- [Win32 EM_REPLACESEL](https://learn.microsoft.com/en-us/windows/win32/controls/em-replacesel)
- [TSF active profile type](https://learn.microsoft.com/en-us/windows/win32/api/msctf/nf-msctf-itfinputprocessorprofilemgr-getactiveprofile)
