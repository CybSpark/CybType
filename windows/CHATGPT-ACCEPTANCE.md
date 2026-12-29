# ChatGPT Desktop diagnostic candidate

This is a diagnostic step, **not an implementation of ChatGPT's editor**.
The installed app in the actual user observation was packaged as
`OpenAI.Codex_2p2nqsd0c76g0` and uses `ChatGPT.exe`. The previous
CybType module was present, but helper permission and System mode were off.
Module presence alone does not prove a TSF text store is available or safe.
The app's window was not returned by the connected computer's UI inventory;
actual composer typing was not attempted.

## Test entry point

1. On a disposable test PC or with an explicitly approved separate empty
   test composer, enable the helper and the experimental System mode, with
   Word preview disabled. No Windows layout defaults should be modified.
2. Select **Диагностика ChatGPT** in the control panel (the Word diagnostic
   remains available when the Word preview is enabled). Confirm its scope.
3. Switch from an ordinary keyboard to the matching CybType profile because
   TSF must reactivate. In a blank test composer, type `ghbdtn ` using physical
   keys, do **not** send it, and check the visible output. Clear only the
   synthetic draft. Read the diagnostic while it is still open.
4. Close diagnostic, pause helper, and turn off system mode when the test ends.

The diagnostic identifies only the observed packaged process using Windows
[GetCurrentPackageFamilyName](https://learn.microsoft.com/en-us/windows/win32/api/appmodel/nf-appmodel-getcurrentpackagefamilyname)
and exact basename. Neither value grants access to the editor. An unknown
package, executable, focus, ambiguous/missing InputScope, disabled or protected
field remains refused by the existing TSF scope policies. No global input
hook, file/network logging, raw text, typed keys, count, timestamps or window
titles. Stage flags are session-only and isolated from Word's mapping.
The diagnostic must not be used as evidence of editing permission.

The deliberately limited generic flags distinguish activation or sink failure,
unconfirmed focus/surface, missing/other scope, denied edit lock, composition
failure or correction. "No events" is not proof of incompatibility: check
profile activation, helper/system consent, installed module version and exact
package first; only synthetic test output establishes an actual repair.

## Verification

The COM smoke test verifies the exact identity predicate, separate mappings,
duplicate owner rejection, generic-only stages, absence of writes on disabled
or paused consent, clearing and closure. Windows build and synthetic tests
do not establish compatibility of the real ChatGPT composer.
