# CybType: supported input paths and test boundaries

This document describes the developer preview, not production compatibility.
Use only synthetic text in a disposable Windows/browser profile.

| Path | Ordinary system RU/EN only? | Verified evidence and limitations |
|---|---|---|
| Offline `CybType.html` | Yes | Own editor and 12 typing lessons only; no OS layout switching. |
| Chromium browser extension | Yes | Explicit toolbar activation in one selected ordinary field; local RU/EN repair, safe punctuation and undo. Real Chromium with local textarea, Quill 2.0.3, ProseMirror 1.40.0 and React 18.3.1 controlled textarea/input model parity were verified; Trix and unsupported/sensitive fields pass through. Actual ChatGPT website and branded browser compatibility require separate test. |
| Windows TSF developer installer | **No**: two additional CybType profiles | The service is registered as a separate Windows text service. It runs only with its selected profile and live panel consent. Existing/default RU/EN are not changed. Four entries may be visible; hiding the CybType profiles does not turn them into standard keyboards. |
| Classic system Notepad | CybType profile | Actual hosted classic Notepad test: composition, F8/double Shift, pause, final commit on Enter. No automatic Space profile switch. Modern packaged Notepad not established. |
| Explicit ordinary RichEdit | CybType profile | Actual hosted synthetic control: layout, first-word and observed sentence capitals, exact F8 and safe refusal. No arbitrary document range or unknown scope access. |
| Native Chrome and Edge via TSF | CybType profile | Safe pass-through only. This is separate from the browser extension. |
| Word desktop native candidate | CybType profile | Separately gated; earlier real Word x86 synthetic document accepted a limited equal-length token policy, both layouts, selected typos, ё and Ctrl+Z. No general Word/x64 compatibility, length-changing repairs or rich-document support claim. |
| Office ordinary-layout trial | Yes | A fixed nine-rule AutoCorrect experiment; simulated adapter and read-only plan verified, real Office behavior not verified. Do not install into a real Office profile. No automatic OS layout switching. |
| ChatGPT Desktop | Not yet established | Exact packaged-process stage-only diagnostic, no text/keys stored. Presence of DLL or diagnostic flags is not proof of editor correction. |
| Native macOS/Linux | No released integration | Offline HTML works independently; no released native system keyboard. |

## If you do not want extra Windows keyboard profiles

The browser extension or offline HTML editor requires no TSF installation.
For the browser extension, use the standard RU/EN keyboard and explicitly arm
the selected ordinary editor. The extension repairs text; it does not switch
the Windows input language. The Office trial is not a replacement for a
general-purpose system keyboard. There is intentionally no global keyboard
hook, clipboard monitor or background text collection to bridge this gap.

## Verified baseline references (preview, 29–30 December 2026)

- [Native c013e60 synthetic UI and actual classic Notepad](https://github.com/CybSpark/CybType/actions/runs/52606081594) and [dual-architecture installer](https://github.com/CybSpark/CybType/actions/runs/52606081583): exact candidate, isolated install/upgrade/uninstall and normal keyboard preservation; real Word unavailable in the runner.
- [Browser aa9ea56](https://github.com/CybSpark/CybType/actions/runs/52613074898): pinned React controlled inputs with exact model parity, rerender/F8, external model-change refusal, sentence capitals, sensitive relabel; prior Quill/ProseMirror/Trix and privacy regressions pass. Actual ChatGPT site and Desktop remain unverified.

- [Windows 3382c81 synthetic UI acceptance](https://github.com/CybSpark/CybType/actions/runs/52554988651):
  one-word and observed .!?+Space sentence starts, exact undo, ordinary
  RichEdit and classic Notepad, protected and unknown-scope refusals.
- [Windows 4dcec88 literal punctuation](https://github.com/CybSpark/CybType/actions/runs/52560798771):
  exact ordinary RichEdit-owned comma and colon, literal @ and slash with
  adjoining email/path-like tokens preserved; unsupported scopes remain passive.
- [Windows dual-bitness package/update](https://github.com/CybSpark/CybType/actions/runs/52554988671):
  verified install, staged upgrade with old locked DLLs, ordinary keyboard
  preservation and uninstall. No Windows reboot performed.
- [Browser 0.1.5, 35ab08d](https://github.com/CybSpark/CybType/actions/runs/52560158526):
  actual local Chromium using pinned real rich-editor models; curated comma,
  grammar, ё, duplicate-word and undo tests. No actual user account or site.
- [Office ordinary-layout simulated trial](https://github.com/CybSpark/CybType/actions/runs/52559328309):
  read-only inspection, same-path lock, late conflict handling, rollback,
  interruption and invalid state refusal.
- [Rust same-runner performance](https://github.com/CybSpark/CybType/actions/runs/52554809388):
  synthetic median 5×200,000 engine operations; full personal rule lists
  (512 each) Smart 3017.2→1091.9 ns/operation, Lite 2487.4→841.0 ns/operation.
  Empty-list performance was approximately unchanged. Not app/input latency.

These baseline references do not certify every newer build. Match the archive's
BUILD-ENVIRONMENT.txt source commit and SHA256SUMS.txt against its own successful
CI run when testing a newer candidate.

See [Word acceptance](WORD-ACCEPTANCE.md) and
[ChatGPT diagnostic acceptance](CHATGPT-ACCEPTANCE.md) for precise synthetic
test instructions. A failed or unsupported field must preserve normal input;
do not weaken scope checks or disable system security to force activation.
