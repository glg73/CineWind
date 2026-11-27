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

# Submit a Developer-ID-signed CineWind archive to Apple. Set the keychain
# profile name through CINEWIND_NOTARY_PROFILE; credentials never enter Git.

project_root="$(cd "$(dirname "$0")/.." && pwd)"
version="1.0.0"
profile="${CINEWIND_NOTARY_PROFILE:-}"
archive=""
installer_app=""

usage() {
    echo 'Usage: notarize_macos_release.sh [--archive PATH] [--installer PATH]'
}

while [[ $# -gt 0 ]]; do
    case "$1" in
        --archive) archive="${2:?--archive requires a path}"; shift ;;
        --installer) installer_app="${2:?--installer requires a path}"; shift ;;
        --help) usage; exit 0 ;;
        *) echo "Unknown option: $1" >&2; usage >&2; exit 64 ;;
    esac
    shift
done

if [[ -z "$profile" ]]; then
    echo 'Set CINEWIND_NOTARY_PROFILE to a notarytool keychain profile.' >&2
    exit 64
fi

if ! security find-identity -v -p codesigning | rg -Fq 'Developer ID Application'; then
    echo 'Developer ID Application certificate is required before notarization.' >&2
    exit 2
fi

if [[ -n "$installer_app" ]]; then
    if [[ ! -d "$installer_app" ]]; then
        echo "Installer app not found: $installer_app" >&2
        exit 3
    fi
    if [[ -z "$archive" ]]; then
        archive="${installer_app%.app}.zip"
    fi
    if [[ -e "$archive" ]]; then
        echo "Archive already exists: $archive" >&2
        exit 4
    fi
    ditto -c -k --keepParent "$installer_app" "$archive"
fi

if [[ -z "$archive" ]]; then
    archive="$project_root/Releases/CineWind-${version}-macOS-distribution.zip"
fi

if [[ ! -f "$archive" ]]; then
    echo "Release archive not found: $archive" >&2
    exit 3
fi

xcrun notarytool submit "$archive" --keychain-profile "$profile" --wait
echo "Notarization accepted: $archive"

if [[ -n "$installer_app" ]]; then
    xcrun stapler staple "$installer_app"
    xcrun stapler validate "$installer_app"
    codesign --verify --deep --strict --verbose=2 "$installer_app"
    spctl -a -vv "$installer_app"

    notarized_archive="${archive%.zip}-notarized.zip"
    if [[ -e "$notarized_archive" ]]; then
        echo "Notarized archive already exists: $notarized_archive" >&2
        exit 4
    fi
    ditto -c -k --keepParent "$installer_app" "$notarized_archive"
    shasum -a 256 "$notarized_archive"
    echo "Publishable installer archive: $notarized_archive"
fi
