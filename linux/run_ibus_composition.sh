#!/usr/bin/env bash
# Run only inside the disposable hosted CI runner. No real desktop/session.
set -euo pipefail
[[ "${GITHUB_ACTIONS:-}" == true && "${RUNNER_ENVIRONMENT:-}" == github-hosted ]]
[[ -n "${DBUS_SESSION_BUS_ADDRESS:-}" && -n "${DISPLAY:-}" ]]
root="$(mktemp -d "${RUNNER_TEMP}/cybtype-ibus-compose.XXXXXX")"
chmod 700 "$root"
export CYBTYPE_IBUS_TEST_DIR="$root"
# Preserve the runner's Rust toolchain location before isolating HOME for
# the actual IBus processes. Build only in this temporary target directory.
export RUSTUP_HOME="${RUSTUP_HOME:-$HOME/.rustup}" CARGO_HOME="${CARGO_HOME:-$HOME/.cargo}"
export HOME="$root/home" XDG_CONFIG_HOME="$root/config" XDG_CACHE_HOME="$root/cache"
export XDG_DATA_HOME="$root/data" XDG_RUNTIME_DIR="$root/runtime"
mkdir -p "$HOME" "$XDG_CONFIG_HOME" "$XDG_CACHE_HOME" "$XDG_DATA_HOME" "$XDG_RUNTIME_DIR"
chmod 700 "$XDG_RUNTIME_DIR"
export IBUS_ADDRESS="unix:path=$root/ibus.sock" IBUS_ADDRESS_FILE="$root/ibus-address" GSETTINGS_BACKEND=memory CARGO_TERM_COLOR=never
engine_pid=
daemon_pid=
cleanup() {
  if [[ -n "$engine_pid" ]]; then kill "$engine_pid" 2>/dev/null || true; wait "$engine_pid" 2>/dev/null || true; fi
  if [[ -n "$daemon_pid" ]]; then kill "$daemon_pid" 2>/dev/null || true; wait "$daemon_pid" 2>/dev/null || true; fi
  rm -rf -- "$root"
}
trap cleanup EXIT
mkdir -p ibus-composition-results
export CARGO_TARGET_DIR="$root/rust-target"
echo 'Building exact Rust core for synthetic fixture.'
rustc --version
if ! cargo rustc --locked --release --manifest-path rust-core/Cargo.toml --lib -- --print native-static-libs > "$root/rust-link.log" 2>&1; then
  cat "$root/rust-link.log"; exit 1
fi
rust_libs="$(sed -n 's/^note: native-static-libs: //p' "$root/rust-link.log" | tail -1)"
if [[ -z "$rust_libs" ]]; then cat "$root/rust-link.log"; exit 1; fi
# The static Rust core is the exact repository implementation, not a second model.
gcc -std=c17 -Wall -Wextra -Werror -Wno-deprecated-declarations linux/ibus_composition_probe.c \
  $(pkg-config --cflags ibus-1.0) "$CARGO_TARGET_DIR/release/libcybtype_core.a" \
  $(pkg-config --libs ibus-1.0) $rust_libs -o "$root/probe"
ibus version
pkg-config --modversion ibus-1.0
# Foreground daemon, private address, no system panel or config.
ibus-daemon --address="$IBUS_ADDRESS" --single --cache=none > "$root/daemon.log" 2>&1 &
daemon_pid=$!
for _ in {1..100}; do
  [[ -S "$root/ibus.sock" ]] && break
  kill -0 "$daemon_pid" || { echo "Private daemon failed"; exit 1; }
  sleep 0.1
done
[[ -S "$root/ibus.sock" ]]
"$root/probe" engine > ibus-composition-results/engine-stages.txt &
engine_pid=$!
for _ in {1..100}; do
  grep -qx ENGINE_READY ibus-composition-results/engine-stages.txt && break
  kill -0 "$engine_pid" || { echo "Probe engine failed"; exit 1; }
  sleep 0.1
done
grep -qx ENGINE_READY ibus-composition-results/engine-stages.txt
timeout 60s "$root/probe" client | tee ibus-composition-results/client-stages.txt
for stage in INITIAL_UNKNOWN_PASSTHROUGH FRESH_EN_RU_EXACT_COMMIT FRESH_RU_EN_EXACT_COMMIT \
  RAW_PREFIX_AND_PATH_SUFFIX_PRESERVED FOCUS_TRANSFER_RAW_OLD_CONTEXT_ONLY PASSWORD_PRIVATE_PASSTHROUGH \
  UNVERIFIED_PASSTHROUGH FOCUS_REARM_AND_PREEDIT_BACKSPACE \
  DYNAMIC_PROTECTED_SCOPE_NO_COMMIT_PREEDIT_CANCELLED DYNAMIC_SCOPE_FRESH_BOUNDARY_REARM \
  MIXED_SCRIPT_RAW_PREFIX_NO_SUFFIX_REPAIR WORD_LIMIT_RAW_PREFIX_AND_LITERAL_SUFFIX \
  NEW_UNMARKED_CONTEXT_NO_STALE_AUTHORIZATION CLIENT_NO_SURROUNDING_TEXT_REQUEST; do
  grep -qx "$stage" ibus-composition-results/client-stages.txt
done
# Only fixed synthetic result categories are uploaded.
echo 'PASS: actual private IBus preedit/commit roundtrip with Rust core and focus/protected fixtures. No desktop support claim.'
# Real toolkit widgets, same isolated daemon only. No desktop settings touched.
gcc -std=c17 -Wall -Wextra -Werror -Wno-deprecated-declarations linux/gtk_widget_probe.c \
  $(pkg-config --cflags --libs ibus-1.0 gtk+-3.0 xtst x11) -o "$root/gtk-probe"
GDK_BACKEND=x11 GTK_IM_MODULE=ibus timeout 60s "$root/gtk-probe" | tee ibus-composition-results/gtk-widget-stages.txt
grep -qx GTK_SYNTHETIC_WIDGET_FIXTURE_COMPLETE ibus-composition-results/gtk-widget-stages.txt
grep -qx GTK_PASSWORD_LITERAL ibus-composition-results/gtk-widget-stages.txt
grep -qx GTK_NO_SPELLCHECK_LITERAL ibus-composition-results/gtk-widget-stages.txt
grep -qx GTK_PRIVATE_WIDGET_NO_STALE_PREEDIT ibus-composition-results/gtk-widget-stages.txt
