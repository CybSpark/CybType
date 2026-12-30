# Portable desktop editor / переносимый редактор

**Unsigned development builds, not a system-wide keyboard.** These launch
CybType's own local editor and trainer in your browser. The independent
HTML file remains the recommended no-install path, particularly on older
or organizationally managed systems.

**Нативное системное исправление здесь не установлено.** Сборки запускают
собственный локальный редактор и тренажёр CybType. На старых или рабочих
компьютерах проще открыть [автономный HTML](https://raw.githubusercontent.com/CybSpark/CybType/50a3e0f9fa443202af756eee46b8733bf885010e/CybType.html).

## Exact verified builds / проверенные сборки

| Platform / платформа | Verified host / проверенная ОС | Artifact / архив |
| --- | --- | --- |
| Linux x64 | Ubuntu 22.04, glibc 2.35 | [CybType-Portable-Linux-x64-Preview](https://github.com/CybSpark/CybType/actions/runs/52645300853) |
| Linux ARM64 | Ubuntu 22.04, glibc 2.35 | [CybType-Portable-Linux-arm64-Preview](https://github.com/CybSpark/CybType/actions/runs/52645300853) |
| macOS Intel x64 | macOS 15.8.3 | [CybType-Portable-macOS-x64-Preview](https://github.com/CybSpark/CybType/actions/runs/52645300853) |
| macOS Apple Silicon ARM64 (earlier preview) | macOS 26.7.3 | [CybType-Portable-macOS-Preview](https://github.com/CybSpark/CybType/actions/runs/52627592674) |

For the first three archives the exact source is
`30f7e32ead097f2d1e5bd68100de28088b501dd9`; for the earlier macOS ARM64 archive
tested on macOS 26 the exact source is `79e74b6013b47ec985d5aa948f9bef97a1889229`.
The first three current hosts ran 25 Rust unit tests and two integration tests;
the earlier Apple Silicon build ran 24 and two. Each verified host passed the
deterministic standalone HTML check and extracted-launcher acceptance. The
launcher served its local assets, refused mismatched Host/port and writes,
isolated cross-origin embedding, and refused a port already occupied without
opening the old instance. All three hosts and Windows-source CI also ran four
loopback tests, including bounded connections and recovery. The optional
launcher accepts at most 16 concurrent connections with a five-second idle
timeout; this is a resource bound, not an absolute denial-of-service guarantee.
For an occupied port, close only a known earlier CybType instance or explicitly
choose `--port 0` for a separate session (browser settings are isolated by port).
The archives preserve executable permissions and include source commit, binary
SHA-256, build environment and license notices. No universal distro, older
macOS, real native typing, Intel/ARM cross-compatibility or notarization claim.
The current Apple Silicon binary is not yet verified; use current standalone HTML if needed.
The three current builds contain the selected-text, long-line and explicit completion/manual-range improvements of source 50a3e0f; the optional launcher hardening is source 30f7e32. The earlier Apple Silicon build predates those features; use current standalone HTML instead.

The GitHub run artifact is a ZIP containing the actual `.tar.gz` and its
SHA-256 file. Verify the archive checksum before extracting, then
`SHA256SUMS.txt` inside the extracted folder and `SOURCE-COMMIT.txt`.
Use a disposable test environment. Run the exact executable in the extracted
folder only if the operating system and organizational controls permit it.
Do not bypass Gatekeeper, signed-code requirements or security settings.

Проверьте SHA-256 скачанного tar.gz и файла внутри. Не меняйте системные
политики безопасности для запуска. Для Windows используйте отдельный
[проверенный установщик-предпросмотр](https://github.com/CybSpark/CybType/actions/runs/52644525528)
или комплект HTML/расширения без установки.

See [platform integration](../NATIVE.md) and
[compatibility matrix](../windows/COMPATIBILITY.md) for native input research.
