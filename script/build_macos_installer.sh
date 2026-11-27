#!/bin/zsh
# Created by Gianluigi Antonelli.
#
# Free software for creative, educational and research purposes,
# developed for audio, cinema and multimedia applications.
#
# Distributed under the GNU Affero General Public License.
#
# Copyright (C) 2026 Gianluigi Antonelli.
set -euo pipefail

project_dir="$(cd "$(dirname "$0")/.." && pwd)"
build_dir="$project_dir/Builds/MacOSX/build/Debug"
source_file="$project_dir/Installer/macOS/CineWindInstaller.swift"
info_file="$project_dir/Installer/macOS/Info.plist"
logo_file="$project_dir/grafica/CineWind_logo.png"
font_file="$project_dir/grafica/Manrope-Variable.ttf"
app_icon_file="$project_dir/Installer/macOS/AppIcon.icns"
mode="development"
output_dir="$project_dir/CineWind"
payload_dir="${CINEWIND_PAYLOAD_DIR:-$build_dir}"
development_identity="-"
distribution_identity="Developer ID Application"

usage() {
    print 'Usage: build_macos_installer.sh [--development|--distribution] [--output PATH]'
}

while [[ $# -gt 0 ]]; do
    case "$1" in
        --development) mode="development" ;;
        --distribution) mode="distribution" ;;
        --output) output_dir="${2:?--output requires a path}"; shift ;;
        --help) usage; exit 0 ;;
        *) print -u2 "Unknown option: $1"; usage >&2; exit 64 ;;
    esac
    shift
done

if [[ "$mode" == 'distribution' ]]; then
    signing_identity="${CINEWIND_SIGNING_IDENTITY:-$distribution_identity}"
else
    signing_identity="${CINEWIND_SIGNING_IDENTITY:-$development_identity}"
fi

if [[ "$signing_identity" != '-' ]] && ! security find-identity -v -p codesigning | rg -Fq "$signing_identity"; then
    print -u2 "Required signing identity is unavailable: $signing_identity"
    exit 2
fi

if [[ ! -d "$payload_dir/CineWind.app" || ! -d "$payload_dir/CineWind.component" || ! -d "$payload_dir/CineWind.vst3" ]]; then
    print -u2 "CineWind payloads are missing from: $payload_dir"
    exit 3
fi

version="$(/usr/libexec/PlistBuddy -c 'Print :CFBundleShortVersionString' "$payload_dir/CineWind.app/Contents/Info.plist")"
output_app="$output_dir/CineWind Installer.app"

if [[ -e "$output_app" ]]; then
    print -u2 "Installer already exists: $output_app"
    print -u2 "Choose another output folder or move the existing installer aside."
    exit 1
fi

stage="$(mktemp -d /tmp/cinewind-installer-app.XXXXXX)"
bundle="$stage/CineWind Installer.app"
sdk="$(xcrun --show-sdk-path)"

mkdir -p "$output_dir" "$bundle/Contents/MacOS" "$bundle/Contents/Resources/Payloads"
xcrun swiftc -parse-as-library -O -target arm64-apple-macos13.0 -sdk "$sdk" -framework SwiftUI -framework AppKit "$source_file" -o "$stage/CineWind Installer-arm64"
xcrun swiftc -parse-as-library -O -target x86_64-apple-macos13.0 -sdk "$sdk" -framework SwiftUI -framework AppKit "$source_file" -o "$stage/CineWind Installer-x86_64"
lipo -create "$stage/CineWind Installer-arm64" "$stage/CineWind Installer-x86_64" -output "$bundle/Contents/MacOS/CineWind Installer"
ditto "$info_file" "$bundle/Contents/Info.plist"
ditto --norsrc "$logo_file" "$bundle/Contents/Resources/CineWind_logo.png"
ditto --norsrc "$font_file" "$bundle/Contents/Resources/Manrope-Variable.ttf"
ditto --norsrc "$project_dir/grafica/LICENSE-Manrope-OFL.txt" "$bundle/Contents/Resources/LICENSE-Manrope-OFL.txt"
ditto "$project_dir/LICENSE" "$bundle/Contents/Resources/LICENSE"
ditto "$project_dir/THIRD_PARTY_NOTICES.md" "$bundle/Contents/Resources/THIRD_PARTY_NOTICES.md"
ditto "$app_icon_file" "$bundle/Contents/Resources/AppIcon.icns"
ditto "$payload_dir/CineWind.app" "$bundle/Contents/Resources/Payloads/CineWind.app"
ditto "$payload_dir/CineWind.component" "$bundle/Contents/Resources/Payloads/CineWind.component"
ditto "$payload_dir/CineWind.vst3" "$bundle/Contents/Resources/Payloads/CineWind.vst3"
timestamp_option=()
if [[ "$signing_identity" != '-' ]]; then timestamp_option=(--timestamp); fi
codesign --force --deep --options runtime "${timestamp_option[@]}" --sign "$signing_identity" "$bundle"
ditto "$bundle" "$output_app"
codesign --verify --deep --strict --verbose=2 "$output_app"

if [[ "$signing_identity" == '-' ]]; then mode="ad-hoc"; else mode="$mode-signed"; fi
print "Created $mode CineWind Installer $version: $output_app"
