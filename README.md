<p align="center">
  <img src="docs/readme-hero.svg" width="100%" alt="CybType: offline RU/EN input assistant. Example: ghtdtn, как дела? becomes Привет, как дела?">
</p>

# CybType

**An offline Russian/English typing assistant and touch-typing trainer.** Repair a mistyped word, keep the original keyboard workflow when using the browser extension, and practice typing with or without assistance.

[Русский](README.ru.md) · [Compatibility](windows/COMPATIBILITY.md) · [Development](#build-and-test) · [Security](SECURITY.md) · [Issues](https://github.com/CybSpark/CybType/issues)

> **Developer preview, not a production-ready universal keyboard.** The offline editor and independent browser extension work with ordinary RU/EN layouts. Native Windows TSF requires two additional input profiles and is tested only in specific contexts.

## Get started

| Choose your path | Download / test | Where it works |
| --- | --- | --- |
| **Offline editor + trainer** | [No-install RU/EN bundle](https://github.com/CybSpark/CybType/actions/runs/52656630506) · [Download CybType.html](https://raw.githubusercontent.com/CybSpark/CybType/55c45fc8f6f5d596154a55fd3f7bab0a365fb824/CybType.html) | Open locally in a modern browser on Windows, Linux or macOS; no installation. |
| **Browser extension 0.2.17** | [Verified Chromium preview · artifact](https://github.com/CybSpark/CybType/actions/runs/52656630506) · [Instructions](browser-extension/README.md) | Chromium 106+; explicitly selected supported field; ordinary RU/EN; no native TIP. |
| **Portable desktop editor** | [Linux/macOS builds and exact architectures](docs/PORTABLE-DESKTOP.md) | Own local editor/trainer launcher, not native system typing. |
| **Native Windows preview** | [Verified x64/x86 installer · artifact](https://github.com/CybSpark/CybType/actions/runs/52656630494) · [Installation](installer/INSTALL-NOTICE.txt) | Windows x64, additional CybType TSF profiles; isolated Notepad/RichEdit tests passed. |

The no-install bundle includes the offline file, unpacked experimental extension, Russian quick-start guide, data notices and checksum manifest; no native installer or keyboard profiles. [Guide](docs/STANDARD-LAYOUTS.md).

The browser and Windows links lead to exact successful GitHub Actions runs; download **CybType-Standard-RU-EN-Preview**, **CybType-Browser-Preview**, or **CybType-Windows-Dual-Architecture-Installer-Preview** as appropriate (GitHub may require sign-in). Check the included SHA-256 manifest. The Windows installer is unsigned; use a disposable test environment. Do not disable system security or test with confidential documents. [One-pass test checklist (RU)](docs/QUICK-ACCEPTANCE.md).

## Small examples, actual behavior

| Before | After | Rule |
| --- | --- | --- |
| `ghbdtn` | `Привет` | Wrong layout |
| `ghtdtn` | `Привет` | Wrong layout + curated typo |
| `pepole` | `People` | Unique adjacent swap (Smart) |
| `computerr` | `Computer` | Accidental repeated letter (Smart) |
| `unde rstand` | `Understand` | Accidental internal space (Smart) |
| `docment` | `Document` | Missing internal letter (Smart) |
| `accdess` | `Access` | Extra neighboring internal letter (Smart) |
| `я спросила где` | `Я спросила, где` | Curated comma context (Smart) |
| `здра вствуйте` | `Здравствуйте` | Accidental split |
| `я знаю что делать` | `Я знаю, что делать` | Capital + contextual comma |
| `зеленый текст` | `Зелёный текст` | Explicit ё substitution |
| `спс` | `Спасибо большое` | User-defined shortcut |
| `git checkout ghbdtn` | unchanged | Protected technical line |

Examples are verified in the standalone editor/browser preview under the appropriate mode, not a claim about every application. The Rust engine and JavaScript editor share synthetic regression cases; the native adapter has its own narrower policy.

<p align="center">
  <img src="docs/readme-editor.png" width="100%" alt="Actual CybType editor after six corrections in a synthetic Russian and English sample">
</p>

*Actual automated UI capture, synthetic text, light theme.*

<details>
<summary>Explicit selected-text check</summary>
<p align="center"><img src="docs/readme-selection.png" width="100%" alt="Actual local CybType editor with only the middle of three synthetic ghbdtn words corrected and selected"></p>
<em>Only the selected word changed; the adjacent text was left literal. Actual Chromium UI capture.</em>
</details>

### Make it yours

- Smart, Lite and Off modes; local personal words, exceptions and at-will abbreviations.
- In the local editor, explicitly check selected text without changing adjacent words; complete selected tokens only, technical context preserved, compatible Undo. Long continuous lines keep working after 240 characters: the full local line is checked for known technical markers, then only trailing complete tokens are considered.
- Smart editor completions use the existing independent lexical targets (up to six explicit choices, curated and personal words first). Tab or a click accepts a fresh complete token; partial/technical/stale contexts are refused. Lite stays compact. Manual unselected conversion requires a whole word.
- Local JSON transfer between the offline editor and the browser extension, plus compatible UTF-8 native dictionary drafts. Imports are staged and refuse conflicts or lossy conversions; no automatic native-file changes.
- The standalone file has an exact SHA-256 asset policy and a visible content fingerprint; the fingerprint is not a publisher signature. Browser activation is bound to the exact document and focused field and stops on navigation or focus drift.
- Suggestions are explicitly accepted. F8 or two short solo Shift presses can undo the last compatible correction in supported contexts (offline editor has its own shortcuts).
- Twelve Russian and English touch-typing lessons, raw speed/accuracy separated from assisted fixes. Session-only difficult-key feedback and a short adaptive drill; practice does not affect lesson history.
- Light, dark and system themes; optional session journal records rule categories and time, not before/after text.

<p align="center">
  <img src="docs/readme-trainer.png" width="100%" alt="Actual dark-mode touch-typing trainer at the start of a lesson, with the next finger guide and zero attempts">
</p>

<p align="center">
  <img src="docs/readme-windows.png" height="360" alt="Experimental Windows native control panel, initially paused">
  <img src="docs/readme-browser.png" height="360" alt="Browser local preferences for mode, exceptions, personal words and shortcuts">
</p>

*Real CI captures; native panel paused by default and browser settings stored locally.*

<details>
<summary>Local preference backup and transfer</summary>
<p align="center"><img src="docs/readme-transfer.png" width="600" alt="Actual browser settings page, light theme, expanded local JSON transfer controls"></p>
<em>Actual Chromium UI: export visible draft, inspect import, replace draft, then save separately. No typing history or cloud sync.</em>
</details>

<details>
<summary>Native personal dictionary: guided, editable draft</summary>
<p align="center"><img src="docs/readme-dictionary.png" width="665" alt="Actual native personal dictionary with word, exception and shortcut draft controls and synthetic entries"></p>
<em>Hosted UI test: three guided rule types, invalid input rejected, Cancel makes no settings file. Save is explicit.</em>
</details>

## Compatibility at a glance

| Context | Status |
| --- | --- |
| Standalone editor / trainer | Tested Chromium UI; no OS keyboard switching. |
| Browser extension | Verified local Chromium tests with textarea, simple plaintext editing, Quill 2.0.3 and ProseMirror 1.40.0 fresh ordinary paragraphs, and React 18.3.1 controlled textarea/input with exact model parity and rerender. Trix 2.1.21 and CodeMirror 5.65.16 are verified pass-through only. Unsupported/private/marked-up fields pass through, including explicit personal/medical descriptors, associated labels/descriptions and numeric/contact autofill hints. |
| Windows classic Notepad | Actual isolated hosted test; composition and undo, commit on Enter. |
| Classic Notepad with stock US keyboard | [Explicit selected-word research](research/stock-notepad/README.md): actual physical stock typing, selected correction and native Ctrl+Z, no CybType TIP registration. Single short synthetic line; not an installed or automatic adapter. |
| Windows ordinary RichEdit | Actual hosted synthetic control; verified layout, sentence capitals, punctuation and exact undo. |
| LibreOffice Writer | [Private app-local research](linux/WRITER-RESEARCH.md): native AutoCorrect and Undo verified, technical-context blocker; separate selected-word Rust proof. Not released. |
| Word desktop | Actual Word x86 on 55c45fc: seven selected synthetic corrections and exact Ctrl+Z; separately gated equal-length tokens. Full Word/x64 compatibility not established. |
| Native Chrome / Edge via TSF | Safe pass-through only; independent browser extension is a different path. |
| ChatGPT Desktop | Exact-process, opt-in stage-only diagnostic; actual composer repair not established. |
| Stock Windows RU/EN | Both exact ordinary layouts preserve literal input before install, after install and activation, after upgrade, and after uninstall; extra CybType profiles still required for native correction. |
| Native Linux / macOS | Not released. Private Linux IBus/GTK correction proof only; portable own editor builds verified separately. |

[Full compatibility matrix](windows/COMPATIBILITY.md) · [Word acceptance](windows/WORD-ACCEPTANCE.md) · [ChatGPT diagnostic](windows/CHATGPT-ACCEPTANCE.md) · [Ordinary-layout Office experiment](office-preview/README.md)

## Local-first by design

No cloud model, telemetry, global keyboard hook or automatic clipboard capture. The native service checks an explicit eligible foreground context, observes bounded owned input only and is paused until permitted. The browser extension checks explicit personal and patient/clinical-record descriptors, including bounded associated labels and accessible label/description references, refuses numeric/contact autofill and disarms when descriptors become sensitive. It is not a DLP detector for unlabeled confidential text. It uses temporary active-tab permission, no permanent host permissions, and stores only explicitly supplied local preferences. The offline editor and trainer do not save typed text automatically; optionally saved lesson totals are numeric aggregates only. Do not enter credentials in abbreviations. See the [security and native details](windows/README.md) and [browser privacy limits](browser-extension/README.md).

## Verified engineering

**Latest verified builds:** Windows and standard RU/EN `55c45fc` · December 30, 2026. Each download points to its own independently verified platform run. [Developer preview notes, December 30](release-notes/2026-12-30-preview.md). The independently licensed corpus adds 4,639 exact layout repairs, 2,662 exact adjacent-letter repairs, 3,113 repeated-letter repairs, 3,380 accidental-space repairs, 1,816 missing-internal-letter repairs and 2,267 extra neighboring-letter repairs in Smart mode, plus 250 authored exact two-word comma contexts. No additional changes to the 95,702 original source words in isolated or combined layout and typo checks, and no new join changes in 95,702 synthetic source-word pairs; this is a corpus regression test, not a measured real-world accuracy rate. The [cross-runtime audit](https://github.com/CybSpark/CybType/actions/runs/52636961385) found and resolved 28 Lite-mode differences: 147,829 bounded cases now agree and 382,808 clean-word/pair cases are unchanged in both engines. A [further contextual audit](https://github.com/CybSpark/CybType/actions/runs/52652020762) matched 1,500 contextual decisions and preserved six mid-line greeting cases that would otherwise gain an unwanted comma.

| Check | Evidence |
| --- | --- |
| Rust rules and JS parity, combined layout + typo corpus | [Tests](https://github.com/CybSpark/CybType/actions/runs/52620199424) · [Rust benchmark and unit tests](https://github.com/CybSpark/CybType/actions/runs/52614904465) |
| Reproducible licensed corpus and preservation of source words | [Corpus acceptance](https://github.com/CybSpark/CybType/actions/runs/52606081585) |
| Actual Windows synthetic input and classic Notepad | [Acceptance](https://github.com/CybSpark/CybType/actions/runs/52646059360) |
| Protected install, both bitnesses, stock layout preservation, update while previous DLLs locked | [Installer tests](https://github.com/CybSpark/CybType/actions/runs/52656630494) |
| Compact lazy data, exact web parity | [441,734 differential outputs and cold-index benchmark](https://github.com/CybSpark/CybType/actions/runs/52606081581) |
| Exact whole-text performance and local word tools | [71 tests and Chromium](https://github.com/CybSpark/CybType/actions/runs/52656630519) · [Bulk and completion parity](https://github.com/CybSpark/CybType/actions/runs/52644525467) |
| Long-token interaction (synthetic, exact output) | [12,000 comparisons and performance](https://github.com/CybSpark/CybType/actions/runs/52653031862) |
| Actual local browser extension tests | [Chromium model acceptance incl. React](https://github.com/CybSpark/CybType/actions/runs/52656630506) |
| README visuals, no fabricated results | [Synthetic editor and idle trainer capture](https://github.com/CybSpark/CybType/actions/runs/52597538589) |

On the same GitHub Actions runner, compact lexical strings reduced synthetic cold Lite heap from 3,703.9 to 1,716.7 KiB and Smart from 4,690.3 to 3,463.8 KiB; the first 100 Lite operations including startup took 20.4 → 8.3 ms. This measures a Node engine fixture, not keyboard latency in a real app. All 441,734 differential outputs and all six source TSVs were unchanged.

In the Rust core, build-generated immutable frequency indexes remove runtime sorting/decoding/allocation. The exact [same-runner benchmark](https://github.com/CybSpark/CybType/actions/runs/52614904465) compared 1,890,000 outputs byte-for-byte; the median of 31 fresh-process first-six Smart calls fell from 2,345.90 to 44.92 µs (52×), with warm synthetic throughput within about 4% in either direction. A [repeat measurement](https://github.com/CybSpark/CybType/actions/runs/52620199415) showed 1,538.66 → 35.83 µs (43×) with the same 1,890,000 outputs unchanged and warm throughput within about 1%. The example binary grew by 21%; the compressed Windows installer artifact grew about 4%. This measures engine calls only, not Windows app startup or typing latency.

A successful update from a distinct verified build does not require a separate manual removal or Windows reboot: close the panel, select the standard keyboard, close the test editor and run the new verified installer. Reopen the test editor after upgrade. Loaded old DLLs are cleaned at the next normal restart; the installer does not force-unload them. It is not a binary delta or background downloader.

## Build and test

```sh
node --test tests/*.test.js
python build_offline.py
cargo test --locked --manifest-path rust-core/Cargo.toml
```

Open `CybType.html` directly or run `python cybtype.py` for the local loopback editor. The native Windows build uses Rust and a thin C++ TSF adapter; see the [native build instructions](windows/README.md), [portable core](rust-core/README.md), [platform roadmap](NATIVE.md) and [design system](DESIGN.md).

To report a problem, include app/OS version, exact preview build, a synthetic example, expected and actual output, and whether the assistant was enabled. Never attach credentials, actual documents or personal typing traces.

**CybSpark · [MIT code](LICENSE)** · separately licensed [FrequencyWords-derived data, CC BY-SA 4.0](data/README.md) · original independent implementation.
