# Portable desktop editor / переносимый редактор

**Unsigned development builds, not a system-wide keyboard.** These launch
CybType's own local editor and trainer in your browser. The independent
HTML file remains the recommended no-install path, particularly on older
or organizationally managed systems.

**Нативное системное исправление здесь не установлено.** Сборки запускают
собственный локальный редактор и тренажёр CybType. На старых или рабочих
компьютерах проще открыть [автономный HTML](https://raw.githubusercontent.com/CybSpark/CybType/2472b4849871ee122f9e4cc32e05e67c14649bd6/CybType.html).

## Exact verified builds / проверенные сборки

| Platform / платформа | Verified host / проверенная ОС | Artifact / архив |
| --- | --- | --- |
| Linux x64 | Ubuntu 22.04, glibc 2.35 | [CybType-Portable-Linux-x64-Preview](https://github.com/CybSpark/CybType/actions/runs/52638631523) |
| Linux ARM64 | Ubuntu 22.04, glibc 2.35 | [CybType-Portable-Linux-arm64-Preview](https://github.com/CybSpark/CybType/actions/runs/52638631523) |
| macOS Intel x64 | macOS 15.8.3 | [CybType-Portable-macOS-x64-Preview](https://github.com/CybSpark/CybType/actions/runs/52638631523) |
| macOS Apple Silicon ARM64 (earlier preview) | macOS 26.7.3 | [CybType-Portable-macOS-Preview](https://github.com/CybSpark/CybType/actions/runs/52627592674) |

For the first three archives the exact source is
`ece44c5fb3ea4330b6da5288774cbc5c36f34491`; for the earlier macOS ARM64 archive
tested on macOS 26 the exact source is `79e74b6013b47ec985d5aa948f9bef97a1889229`.
The first three current hosts ran 25 Rust unit tests and two integration tests;
the earlier Apple Silicon build ran 24 and two. Each verified host passed the
deterministic standalone HTML check and extracted-launcher acceptance. The
launcher served its local assets and rejected non-loopback HTTP Host.
The archives preserve executable permissions and include source commit, binary
SHA-256, build environment and license notices. No universal distro, older
macOS, real native typing, Intel/ARM cross-compatibility or notarization claim.
The current Apple Silicon binary is not yet verified; use current standalone HTML if needed.
These binary builds precede the newest standalone-only selected-text button; use the current HTML for that feature.

The GitHub run artifact is a ZIP containing the actual `.tar.gz` and its
SHA-256 file. Verify the archive checksum before extracting, then
`SHA256SUMS.txt` inside the extracted folder and `SOURCE-COMMIT.txt`.
Use a disposable test environment. Run the exact executable in the extracted
folder only if the operating system and organizational controls permit it.
Do not bypass Gatekeeper, signed-code requirements or security settings.

Проверьте SHA-256 скачанного tar.gz и файла внутри. Не меняйте системные
политики безопасности для запуска. Для Windows используйте отдельный
[проверенный установщик-предпросмотр](https://github.com/CybSpark/CybType/actions/runs/52639816409)
или комплект HTML/расширения без установки.

See [platform integration](../NATIVE.md) and
[compatibility matrix](../windows/COMPATIBILITY.md) for native input research.
