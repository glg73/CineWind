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

project_root="$(cd "$(dirname "$0")/.." && pwd)"
project_file="$project_root/Builds/MacOSX/CineWind.xcodeproj"
canonical_build_dir="$project_root/Builds/MacOSX/build/Debug"
release_root="$project_root/Releases"
version="1.0.0"
mode="locally-signed"
signing_identity="${CINEWIND_SIGNING_IDENTITY:--}"
if [[ "$signing_identity" == '-' ]]; then mode="ad-hoc"; fi

if [[ "${1:-}" == "--distribution" ]]; then
    mode="distribution"
    signing_identity="${CINEWIND_SIGNING_IDENTITY:-Developer ID Application}"
elif [[ "${1:-}" == "--development" || -z "${1:-}" ]]; then
    :
elif [[ -n "${1:-}" ]]; then
    echo "Usage: $0 [--development|--distribution]" >&2
    exit 64
fi

if [[ "$signing_identity" != '-' ]] && ! security find-identity -v -p codesigning | rg -Fq "$signing_identity"; then
    echo "Required signing identity is unavailable: $signing_identity" >&2
    exit 2
fi

xcodebuild \
    -project "$project_file" \
    -target "CineWind - All" \
    -configuration Release \
    ARCHS="arm64 x86_64" ONLY_ACTIVE_ARCH=NO \
    CONFIGURATION_BUILD_DIR="$canonical_build_dir" \
    CODE_SIGN_IDENTITY="$signing_identity" \
    CODE_SIGN_STYLE=Manual

artifacts=(
    "$canonical_build_dir/CineWind.app"
    "$canonical_build_dir/CineWind.component"
    "$canonical_build_dir/CineWind.vst3"
)

for artifact in "${artifacts[@]}"; do
    test -e "$artifact"
    codesign --verify --deep --strict --verbose=2 "$artifact"
done

mkdir -p "$release_root"
staging_dir="$(mktemp -d "$release_root/.CineWind-${version}-macOS.XXXXXX")"
final_dir="$release_root/CineWind-${version}-macOS-${mode}"
archive_path="$release_root/CineWind-${version}-macOS-${mode}.zip"

if [[ -e "$final_dir" ]]; then
    echo "Release already exists: $final_dir" >&2
    exit 3
fi

if [[ -e "$archive_path" ]]; then
    echo "Release archive already exists: $archive_path" >&2
    exit 3
fi

ditto "$project_root/Installer/macOS/README.md" "$staging_dir/README.md"
ditto "$project_root/LICENSE" "$staging_dir/LICENSE"
ditto "$project_root/THIRD_PARTY_NOTICES.md" "$staging_dir/THIRD_PARTY_NOTICES.md"
ditto "$project_root/grafica/LICENSE-Manrope-OFL.txt" "$staging_dir/LICENSE-Manrope-OFL.txt"
ditto "$canonical_build_dir/CineWind.app" "$staging_dir/CineWind.app"
ditto "$canonical_build_dir/CineWind.component" "$staging_dir/CineWind.component"
ditto "$canonical_build_dir/CineWind.vst3" "$staging_dir/CineWind.vst3"
installer_mode="--development"
if [[ "$mode" == 'distribution' ]]; then installer_mode="--distribution"; fi
CINEWIND_SIGNING_IDENTITY="$signing_identity" CINEWIND_PAYLOAD_DIR="$canonical_build_dir" \
    "$project_root/script/build_macos_installer.sh" "$installer_mode" --output "$staging_dir"
mv "$staging_dir" "$final_dir"
ditto -c -k --keepParent "$final_dir" "$archive_path"

echo "Exported: $final_dir"
echo "Archive: $archive_path"
