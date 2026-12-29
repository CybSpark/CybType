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

## First-word capitalization: separate synthetic acceptance

The reported issue was a lowercase first word in the desktop ChatGPT
composer. Do not equate wrong-layout repair with capitalization. In the
same exact verified Windows preview, with the helper permitted and the
CybType profile active, start each case in a freshly empty **unsent** test
composer. Use physical typing, no paste, and check the visible draft:

| Case | Expected if the field is eligible |
| --- | --- |
| `hello ` | `Hello ` |
| `привет ` | `Привет ` |
| `hello world. next ` | `Hello world. Next ` |
| `ghbdtn ` | `Привет ` |
| `git checkout ghbdtn ` | literal unchanged |
| F8 after a supported last replacement | the precise prior fragment, no other edit |

If the exact package refuses the composer, the unchanged literal input is
the safe outcome, **not an acceptance pass**. Do not weaken scope checks.
In a separate fresh draft with ordinary RU/EN profiles or paused helper,
literal input must remain unchanged. Clear the synthetic draft after each
case; never submit it or modify real chats. Record app/Windows version,
build commit, helper/diagnostic status and pass/fail only. No raw user text.

## Verification

The COM smoke test verifies the exact identity predicate, separate mappings,
duplicate owner rejection, generic-only stages, absence of writes on disabled
or paused consent, clearing and closure. Windows build and synthetic tests
do not establish compatibility of the real ChatGPT composer.

An independent browser extension test using a pinned official React 18.3.1
controlled textarea/input passed model parity, first/sentence capitals, exact
undo after rerender and refusal after an external model update or sensitive
relabel in [hosted Chromium](https://github.com/CybSpark/CybType/actions/runs/52613074898).
This does not test the actual ChatGPT site or ChatGPT Desktop.

## Isolated WebView2 evidence (not the ChatGPT application)

An independent disposable Windows host using the pinned official Microsoft
WebView2 SDK 1.0.3800.47 and runtime 158.0.4370.61 ran a local inline synthetic
fixture. The [exact CI run](https://github.com/CybSpark/CybType/actions/runs/52626702498)
initialized the controller and local page, then verified baseline and System
mode physical input in its owned ordinary, password, email and URL fields.
The ordinary examples `ghbdtn` and `hello` stayed literal
(`SYNTHETIC_LAYOUT_LITERAL_TSF_DELIVERY_UNVERIFIED` and
`SYNTHETIC_CAPITAL_LITERAL_TSF_DELIVERY_UNVERIFIED`); all three protected fields
remained literal. No native correction or TSF delivery in the WebView2 field
was established. This is safe pass-through evidence only: do not infer
actual ChatGPT Desktop behavior, a supported browser extension, or a new
production adapter. No actual user account, service, network navigation or
real editor was involved. The diagnostic scope and focus gates remain intact.
