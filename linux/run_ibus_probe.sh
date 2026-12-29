#!/usr/bin/env bash
# Run only inside the disposable hosted CI runner. No real desktop/session.
set -euo pipefail
[[ "${GITHUB_ACTIONS:-}" == true && "${RUNNER_ENVIRONMENT:-}" == github-hosted ]]
[[ -n "${DBUS_SESSION_BUS_ADDRESS:-}" && -n "${DISPLAY:-}" ]]
root="$(mktemp -d "${RUNNER_TEMP}/cybtype-ibus.XXXXXX")"
chmod 700 "$root"
export CYBTYPE_IBUS_TEST_DIR="$root"
export HOME="$root/home" XDG_CONFIG_HOME="$root/config" XDG_CACHE_HOME="$root/cache"
export XDG_DATA_HOME="$root/data" XDG_RUNTIME_DIR="$root/runtime"
mkdir -p "$HOME" "$XDG_CONFIG_HOME" "$XDG_CACHE_HOME" "$XDG_DATA_HOME" "$XDG_RUNTIME_DIR"
chmod 700 "$XDG_RUNTIME_DIR"
export IBUS_ADDRESS="unix:path=$root/ibus.sock" IBUS_ADDRESS_FILE="$root/ibus-address" GSETTINGS_BACKEND=memory
engine_pid=
daemon_pid=
cleanup() {
  if [[ -n "$engine_pid" ]]; then kill "$engine_pid" 2>/dev/null || true; wait "$engine_pid" 2>/dev/null || true; fi
  if [[ -n "$daemon_pid" ]]; then kill "$daemon_pid" 2>/dev/null || true; wait "$daemon_pid" 2>/dev/null || true; fi
  rm -rf -- "$root"
}
trap cleanup EXIT
mkdir -p ibus-probe-results
gcc -std=c17 -Wall -Wextra -Werror -Wno-deprecated-declarations linux/ibus_scope_probe.c \
  $(pkg-config --cflags --libs ibus-1.0) -o "$root/probe"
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
"$root/probe" engine > ibus-probe-results/engine-stages.txt &
engine_pid=$!
for _ in {1..100}; do
  grep -qx ENGINE_READY ibus-probe-results/engine-stages.txt && break
  kill -0 "$engine_pid" || { echo "Probe engine failed"; exit 1; }
  sleep 0.1
done
grep -qx ENGINE_READY ibus-probe-results/engine-stages.txt
timeout 30s "$root/probe" client | tee ibus-probe-results/client-stages.txt
grep -qx CLIENT_ENGINE_CONFIRMED ibus-probe-results/client-stages.txt
grep -qx CLIENT_PASS_THROUGH_NO_PREEDIT_OR_COMMIT ibus-probe-results/client-stages.txt
grep -qx SCOPE_ORDINARY_METADATA_ONLY ibus-probe-results/engine-stages.txt
grep -qx SCOPE_PROTECTED ibus-probe-results/engine-stages.txt
grep -qx SCOPE_UNVERIFIED ibus-probe-results/engine-stages.txt
[[ $(grep -xc PASS_THROUGH ibus-probe-results/engine-stages.txt) -eq 6 ]]
# Do not upload a daemon log or general system metadata. Fixed stages only.
cat ibus-probe-results/engine-stages.txt
echo 'PASS: actual private IBus context metadata and literal pass-through; no claim of correction or desktop support.'
