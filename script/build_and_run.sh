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

CINEWIND_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
CINEWIND_BUILD="$CINEWIND_ROOT/Builds/MacOSX/build/Debug"
CINEWIND_APP="$CINEWIND_BUILD/CineWind.app"
CINEWIND_MODE="${1:-run}"

case "$CINEWIND_MODE" in
    run|--verify|--build-only|--debug|--logs) ;;
    *) printf 'Usage: %s [--build-only|--verify|--debug|--logs]\n' "$0" >&2; exit 2 ;;
esac

mkdir -p "$CINEWIND_BUILD"
# Stop only instances of the canonical application before rebuilding its bundle.
if [[ "$CINEWIND_MODE" != --build-only ]]; then
    while IFS= read -r cinewind_pid; do
        if [[ "$(ps -p "$cinewind_pid" -o comm=)" == "$CINEWIND_APP/Contents/MacOS/CineWind" ]]; then
            kill -TERM "$cinewind_pid"
        fi
    done < <(pgrep -x CineWind || true)
fi

if ! xcodebuild -project "$CINEWIND_ROOT/Builds/MacOSX/CineWind.xcodeproj" \
    -scheme 'CineWind - Standalone Plugin' -configuration Debug \
    -destination 'platform=macOS' \
    CONFIGURATION_BUILD_DIR="$CINEWIND_BUILD" \
    CODE_SIGN_IDENTITY="${CINEWIND_SIGNING_IDENTITY:--}" CODE_SIGN_STYLE=Manual build \
    > "$CINEWIND_BUILD/build.log" 2>&1; then
    tail -80 "$CINEWIND_BUILD/build.log"
    exit 1
fi
printf 'Build succeeded: %s\n' "$CINEWIND_APP"
if [[ "$CINEWIND_MODE" == --build-only ]]; then exit 0; fi

if [[ "$CINEWIND_MODE" == --debug ]]; then
    exec lldb -- "$CINEWIND_APP/Contents/MacOS/CineWind"
fi

touch "$CINEWIND_BUILD/launch.marker"
/usr/bin/open -n "$CINEWIND_APP"
if [[ "$CINEWIND_MODE" == --verify ]]; then
    sleep 5
    cinewind_found=0
    while IFS= read -r cinewind_pid; do
        if [[ "$(ps -p "$cinewind_pid" -o comm=)" == "$CINEWIND_APP/Contents/MacOS/CineWind" ]]; then
            printf 'Application running: PID %s\n' "$cinewind_pid"
            cinewind_found=1
        fi
    done < <(pgrep -x CineWind || true)
    if [[ "$cinewind_found" != 1 ]]; then
        printf 'Application did not remain running.\n' >&2
        exit 1
    fi
    cinewind_crashed=0
    for cinewind_reports in "$HOME/Library/Logs/DiagnosticReports" /Library/Logs/DiagnosticReports; do
        if [[ -d "$cinewind_reports" ]]; then
            while IFS= read -r cinewind_report; do
                printf 'New crash report: %s\n' "$cinewind_report" >&2
                cinewind_crashed=1
            done < <(find "$cinewind_reports" -maxdepth 1 -type f \
                \( -name 'CineWind*.ips' -o -name 'CineWind*.crash' \) \
                -newer "$CINEWIND_BUILD/launch.marker" -print)
        fi
    done
    [[ "$cinewind_crashed" == 0 ]]
elif [[ "$CINEWIND_MODE" == --logs ]]; then
    exec /usr/bin/log stream --info --style compact --predicate 'process == "CineWind"'
fi
