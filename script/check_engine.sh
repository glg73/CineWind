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
cd "$CINEWIND_ROOT"
if [[ ! -f "$CINEWIND_BUILD/libCineWind.a" ]]; then
    printf 'Run ./script/build_and_run.sh --build-only first.\n' >&2
    exit 1
fi

# Match the exact compiler definitions and architecture used for the application.
CINEWIND_TEMP="$(xcodebuild -project Builds/MacOSX/CineWind.xcodeproj \
    -scheme 'CineWind - Standalone Plugin' -configuration Debug \
    -destination 'platform=macOS' -showBuildSettings -json \
    | /usr/bin/python3 -c 'import json,os,sys; p=json.load(sys.stdin)[0]["buildSettings"]["TEMP_DIR"]; print(os.path.join(os.path.dirname(p), "CineWind - Shared Code.build"))')"
CINEWIND_RESPONSE="$(/usr/bin/python3 -c '
from pathlib import Path
import sys
files = [p for p in Path(sys.argv[1]).rglob("*-common-args.resp")
         if "-std=c++" in p.read_text() and "JUCE_SHARED_CODE=1" in p.read_text()]
if not files:
    sys.exit("No C++ build arguments found. Build the app first.")
print(max(files, key=lambda p: p.stat().st_mtime))
' "$CINEWIND_TEMP")"

if ! xcrun clang++ @"$CINEWIND_RESPONSE" -I Source Tests/EngineChecks.cpp \
    "$CINEWIND_BUILD/libCineWind.a" \
    -framework Accelerate -framework AudioToolbox -framework Cocoa \
    -framework CoreAudio -framework CoreAudioKit -framework CoreMIDI \
    -framework DiscRecording -framework Foundation -framework IOKit \
    -framework QuartzCore -framework Security -framework WebKit \
    -framework Metal -framework MetalKit \
    -o "$CINEWIND_BUILD/CineWindEngineChecks" \
    > "$CINEWIND_BUILD/engine-checks-build.log" 2>&1; then
    tail -60 "$CINEWIND_BUILD/engine-checks-build.log"
    exit 1
fi
if [[ $# == 0 ]]; then set -- regressions; fi
exec "$CINEWIND_BUILD/CineWindEngineChecks" "$@"
