# Portable desktop editor / переносимый редактор

**Unsigned development builds, not a system-wide keyboard.** These launch
CybType's own local editor and trainer in your browser. The independent
HTML file remains the recommended no-install path, particularly on older
or organizationally managed systems.

**Нативное системное исправление здесь не установлено.** Сборки запускают
собственный локальный редактор и тренажёр CybType. На старых или рабочих
компьютерах проще открыть [автономный HTML](https://raw.githubusercontent.com/CybSpark/CybType/de1cb5f705c4d73e71c19e721f9b365be8291eef/CybType.html).

## Exact verified builds / проверенные сборки

| Platform / платформа | Verified host / проверенная ОС | Artifact / архив |
| --- | --- | --- |
| Linux x64 | Ubuntu 22.04, glibc 2.35 | [CybType-Portable-Linux-x64-Preview](https://github.com/CybSpark/CybType/actions/runs/52627987742) |
| Linux ARM64 | Ubuntu 22.04, glibc 2.35 | [CybType-Portable-Linux-arm64-Preview](https://github.com/CybSpark/CybType/actions/runs/52627987742) |
| macOS Intel x64 | macOS 15.8.3 | [CybType-Portable-macOS-x64-Preview](https://github.com/CybSpark/CybType/actions/runs/52627987742) |
| macOS Apple Silicon ARM64 | macOS 26.7.3 | [CybType-Portable-macOS-Preview](https://github.com/CybSpark/CybType/actions/runs/52627592674) |

For the first three archives the exact source is
`82af4a9ebdddb2e682bf73874f2cefe0afdd1cc0`; for the macOS ARM64 archive
tested on macOS 26 the exact source is `79e74b6013b47ec985d5aa948f9bef97a1889229`.
Each actual host ran 24 Rust unit tests, two integration tests, the
deterministic standalone HTML check and extracted-launcher acceptance. The
launcher served its local assets and rejected non-loopback HTTP Host.
The archives preserve executable permissions and include source commit, binary
SHA-256, build environment and license notices. No universal distro, older
macOS, real native typing, Intel/ARM cross-compatibility or notarization claim.

The GitHub run artifact is a ZIP containing the actual `.tar.gz` and its
SHA-256 file. Verify the archive checksum before extracting, then
`SHA256SUMS.txt` inside the extracted folder and `SOURCE-COMMIT.txt`.
Use a disposable test environment. Run the exact executable in the extracted
folder only if the operating system and organizational controls permit it.
Do not bypass Gatekeeper, signed-code requirements or security settings.

Проверьте SHA-256 скачанного tar.gz и файла внутри. Не меняйте системные
политики безопасности для запуска. Для Windows используйте отдельный
[проверенный установщик-предпросмотр](https://github.com/CybSpark/CybType/actions/runs/52620199567)
или комплект HTML/расширения без установки.

See [platform integration](../NATIVE.md) and
[compatibility matrix](../windows/COMPATIBILITY.md) for native input research.
