# Security policy

CybType is an **unsigned developer preview**, not a production-ready input
service or a data-loss-prevention product. Current exact, tested builds and
their limitations are in the [preview notes](release-notes/2026-12-30-preview.md).
Use synthetic text in a disposable test environment. Do not disable UAC,
browser restrictions, endpoint protection or code-signing policies.

## Data handling and boundaries

| Component | Designed boundary |
| --- | --- |
| Offline editor/trainer | Text and the latest compatible Undo transaction stay in the local page. Explicit settings and optional numeric training aggregates can be stored locally. Text is exported or copied only when the user requests it. No cloud model or telemetry. |
| Chromium extension | Temporary `activeTab` permission, explicit activation in one supported field, no permanent host permissions. Each toolbar gesture is bound to the observed top-level document and exact focused element before reading preferences; navigation, focus drift and pending cancellation do not arm a replacement field. Bounded owned input only, no automatic clipboard capture. Storage contains only explicit local preferences, restricted to trusted extension contexts. |
| Native Windows TSF | Starts paused and requires an explicit compatible profile and a verified live panel. Bounded owned composition and exact range/caret checks; optional journal stores only event categories and local time, not before/after text. Protected or unverified scope is refused. |
| Portable local launcher | Static assets served on IPv4 loopback only; no text-processing or write endpoint. Exact Host/port, bounded workers and idle timeouts; an occupied port fails without opening another instance. |

A selected website may itself process or transmit its field contents (including
autosave before submission). CybType does not control the site's behavior and
cannot identify every confidential or unlabeled field. Do not
put passwords, tokens, patient data or other real sensitive values into personal
words, abbreviations, test drafts, logs or an issue. The native consent checks
are not a security boundary against a hostile process already running as the
same Windows account. Local resource bounds are not an absolute denial-of-service
guarantee.

## Release verification

Use the exact source commit, checksums and workflow linked in the preview notes.
An archive's SHA-256 manifest detects accidental changes but does **not**
authenticate an unsigned publisher. The offline content fingerprint is also
not a digital signature. The deterministic standalone HTML uses exact SHA-256
CSP hashes for its own script and style, no unsafe-inline/eval; the local
launcher uses a self-only asset policy with `connect-src 'none'`. The MIT application code and separately licensed
CC BY-SA 4.0 lexical data have distinct notices.

The tested scope includes controlled Chromium models, synthetic ordinary
RichEdit, classic Notepad, installer ACL/registration/locked-file lifecycle,
bounded UTF-16 ABI cases and local launcher checks. These are reproducible
engineering tests, **not an independent penetration test or certification**.
Full Word support (beyond the latest limited real x86 synthetic trial), ChatGPT
Desktop, automatic correction with only the standard Windows keyboards, and
general native Linux/macOS typing have not been established. See the [compatibility matrix](windows/COMPATIBILITY.md).

## Reporting a vulnerability

If GitHub's private vulnerability-reporting feature is available for this
repository, use it for security reports. Otherwise open an issue asking the
maintainer for a private reporting channel, without exposing the vulnerability
or confidential information in public.

A useful report includes the exact commit/build identity, OS and application
version, enabled mode, minimal **synthetic** reproduction steps, expected and
observed behavior, and whether a protected context was involved. Please do
not attach real documents, personal data, credentials, raw keyboard traces,
or exploit details to a public issue. There is no promised response SLA for
this development preview.

## По-русски

Это неподписанный экспериментальный релиз. Проверяйте его на отдельном
личном тестовом ПК и только на синтетических данных. Пауза, ограниченный
контекст, защищённые поля, отсутствие глобального перехвата и локальные
настройки уменьшают риск, но не гарантируют обнаружение всех секретов.
SHA-256 и отпечаток сборки не заменяют цифровую подпись. О проблемах
безопасности сообщайте по приватному каналу с указанием версии сборки и
минимального вымышленного сценария; не публикуйте рабочие документы,
пароли и персональные данные.
