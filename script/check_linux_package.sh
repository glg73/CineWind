#!/usr/bin/env bash
# Created by Gianluigi Antonelli.
#
# Free software for creative, educational and research purposes,
# developed for audio, cinema and multimedia applications.
#
# Distributed under the GNU Affero General Public License.
#
# Copyright (C) 2026 Gianluigi Antonelli.
set -euo pipefail

# Run in a disposable, non-root account with Xvfb and the runtime dependencies.
[[ "$EUID" -ne 0 ]] || { echo 'Run these checks as a standard user.' >&2; exit 1; }
package_file="$(realpath "${1:?Pass the Linux release archive}")"
default_app_dir="$HOME/.local/opt/CineWind"
default_vst="$HOME/.vst3/CineWind.vst3"
desktop_file="$HOME/.local/share/applications/cinewind.desktop"
launcher="$HOME/.local/bin/CineWind"
for path in "$default_app_dir" "$default_vst" "$desktop_file" "$launcher"; do
    [[ ! -e "$path" && ! -L "$path" ]] || { echo "Test account already has CineWind: $path" >&2; exit 1; }
done
test_root="$(mktemp -d '/tmp/CineWind package checks.XXXXXX')"
app_pid=''
cleanup() {
    local status=$?
    if [[ "$status" -ne 0 && -f "$test_root/app.log" ]]; then cat "$test_root/app.log"; fi
    if [[ -n "$app_pid" ]]; then kill "$app_pid" 2>/dev/null || true; fi
    rm -rf "$test_root" "$default_app_dir" "$default_vst"
    rm -f "$desktop_file" "$launcher"
}
trap cleanup EXIT
tar -xzf "$package_file" -C "$test_root"
package_root="$test_root/CineWind-1.0.0-linux-x86_64"
installer="$package_root/install/install.sh"
[[ -x "$installer" && -x "$package_root/bin/CineWind" ]]

check_dependencies() {
    local output
    output="$(ldd "$1")"
    printf '%s\n' "$output"
    if [[ "$output" == *'not found'* ]]; then
        echo "Missing runtime library: $1" >&2
        exit 1
    fi
}

check_window() {
    local window=''
    for attempt in {1..100}; do
        kill -0 "$app_pid" 2>/dev/null || { cat "$test_root/app.log"; echo 'CineWind exited during startup' >&2; exit 1; }
        window="$(xdotool search --onlyvisible --pid "$app_pid" --name CineWind 2>/dev/null | head -n 1 || true)"
        [[ -z "$window" ]] || break
        sleep 0.2
    done
    [[ -n "$window" ]] || { cat "$test_root/app.log"; echo 'CineWind main window missing' >&2; exit 1; }
    sleep 3
    kill -0 "$app_pid"
    xdotool getwindowname "$window"
    xdotool getwindowgeometry "$window"
    kill "$app_pid"
    wait "$app_pid" 2>/dev/null || true
    app_pid=''
}

check_app() {
    local executable="$1"
    [[ -x "$executable" ]]
    cmp "$package_root/bin/CineWind" "$executable"
    check_dependencies "$executable"
    (cd /tmp && exec "$executable") > "$test_root/app.log" 2>&1 &
    app_pid=$!
    check_window
    desktop-file-validate "$desktop_file"
    gio launch "$desktop_file" > "$test_root/app.log" 2>&1
    for attempt in {1..100}; do
        # Container PID 1 may leave zombies from a previous desktop launch.
        # Match the live installed executable, rather than just the process name.
        while IFS= read -r candidate; do
            if [[ "$(readlink "/proc/$candidate/exe" 2>/dev/null || true)" = "$executable" ]]; then
                app_pid="$candidate"
                break
            fi
        done < <(pgrep -u "$(id -u)" -x CineWind || true)
        [[ -z "$app_pid" ]] || break
        sleep 0.2
    done
    [[ -n "$app_pid" ]] || { cat "$test_root/app.log"; echo 'Desktop launcher did not start CineWind' >&2; exit 1; }
    [[ "$(readlink "/proc/$app_pid/exe")" = "$executable" ]]
    check_window
    echo 'PASS: installed app and desktop launcher create a CineWind window'
}

check_vst() {
    local module="$1/Contents/x86_64-linux/CineWind.so"
    cmp "$package_root/vst3/CineWind.vst3/Contents/x86_64-linux/CineWind.so" "$module"
    check_dependencies "$module"
    python3 - "$module" <<'PY'
import ctypes
import sys
module = ctypes.CDLL(sys.argv[1])
module.ModuleEntry.argtypes = [ctypes.c_void_p]
module.ModuleEntry.restype = ctypes.c_bool
assert module.ModuleEntry(module._handle), 'VST3 ModuleEntry failed'
module.GetPluginFactory.restype = ctypes.c_void_p
factory = module.GetPluginFactory()
assert factory, 'VST3 returned no plug-in factory'
vtable = ctypes.cast(factory, ctypes.POINTER(ctypes.POINTER(ctypes.c_void_p))).contents
release = ctypes.CFUNCTYPE(ctypes.c_uint32, ctypes.c_void_p)(vtable[2])
release(factory)
module.ModuleExit.restype = ctypes.c_bool
assert module.ModuleExit(), 'VST3 ModuleExit failed'
print('PASS: installed VST3 loads and returns its plug-in factory')
PY
}

"$installer"
check_app "$default_app_dir/CineWind"
check_vst "$default_vst"

# A collision in the second component must not leave half of an installation.
if "$installer" --app-dir "$test_root/partial app" > "$test_root/collision.log" 2>&1; then
    echo 'Installer unexpectedly overwrote an existing VST3' >&2
    exit 1
fi
[[ ! -e "$test_root/partial app/CineWind" ]]
rm -rf "$default_app_dir" "$default_vst"

custom_app_dir="$test_root/Custom app à & test"
custom_vst_dir="$test_root/Custom VST3 à & test"
"$installer" --app-dir "$custom_app_dir" --vst3-dir "$custom_vst_dir"
check_app "$custom_app_dir/CineWind"
check_vst "$custom_vst_dir/CineWind.vst3"

cd "$test_root"
"$installer" --app-only --app-dir 'relative app à & test'
[[ ! -e "$default_vst" ]]
check_app "$test_root/relative app à & test/CineWind"
"$installer" --vst3-only --vst3-dir 'relative VST3 à & test'
[[ ! -e "$default_app_dir/CineWind" ]]
check_vst "$test_root/relative VST3 à & test/CineWind.vst3"
if "$installer" --app-only --vst3-only; then
    echo 'Installer accepted mutually exclusive selections' >&2
    exit 1
fi
echo 'PASS: default/custom/relative destinations, component selection and collision handling'
