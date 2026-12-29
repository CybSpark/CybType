# CybType core (Rust)
Dependency-free, bounded, offline language core; dual RU/EN text rules shared by future native desktop adapters.
 
`cargo test --locked` exercises synthetic rule parity, modes, personal words, exceptions, shortcuts, suggestions, stress bounds and FFI contract. `cargo run --release --locked --example throughput` measures only the local correction engine on synthetic inputs, not input-latency, memory usage on someone's laptop, or UI integration.

## ABI
Windows builds the Rust library using `x86_64-pc-windows-msvc` and static CRT. The small C++ adapter passes disjoint caller-owned buffers (max 80 UTF-16 units) into `cybtype_correct_utf16`. A negative return means preserve the original input. The core retains no pointers, invokes no OS-specific input APIs, and accepts no data on its own.

Only the portable library is cross-platform at this stage. Windows integration is tested separately; none of these tests establish native macOS/Linux integration. The native UI currently selects Smart/Lite with a session-only event; the native panel saves explicit local personal rules and accepts a visibly offered Tab suggestion. The standalone HTML uses JavaScript.

Frequency candidates are generated into immutable UTF-8 byte-range indexes at
build time, directly from the six separate licensed TSV files. Indexes use
static safe slices; no runtime allocation, sort or TSV decoding at first
Smart lookup. The deterministic full-corpus comparison and fresh-process
engine benchmark are separate from real keyboard latency.
