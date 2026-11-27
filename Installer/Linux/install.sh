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

package_root="$(cd "$(dirname "$0")/.." && pwd)"
app_source="$package_root/bin/CineWind"
vst3_source="$package_root/vst3/CineWind.vst3"
icon_source="$package_root/share/icons/hicolor/512x512/apps/cinewind.png"
desktop_source="$package_root/share/applications/cinewind.desktop"

install_app=1
install_vst3=1
app_dir="${HOME}/.local/opt/CineWind"
vst3_dir="${HOME}/.vst3"

usage() {
    cat <<'EOF'
Usage: ./install.sh [options]

Installs CineWind standalone and VST3 to user-local folders by default.

Options:
  --app-only             Install only the standalone application.
  --vst3-only            Install only the VST3 plug-in.
  --app-dir PATH         Standalone application destination.
  --vst3-dir PATH        Parent directory for CineWind.vst3.
  --help                 Show this help.

Default application destination: ~/.local/opt/CineWind
Default VST3 destination:       ~/.vst3/CineWind.vst3
EOF
}

while [[ $# -gt 0 ]]; do
    case "$1" in
        --app-only)
            install_vst3=0
            ;;
        --vst3-only)
            install_app=0
            ;;
        --app-dir)
            app_dir="${2:?--app-dir requires a path}"
            shift
            ;;
        --vst3-dir)
            vst3_dir="${2:?--vst3-dir requires a path}"
            shift
            ;;
        --help)
            usage
            exit 0
            ;;
        *)
            echo "Unknown option: $1" >&2
            usage >&2
            exit 64
            ;;
    esac
    shift
done

if [[ ! -x "$app_source" || ! -d "$vst3_source" ]]; then
    echo 'The CineWind package is incomplete.' >&2
    exit 1
fi

if [[ "$install_app" -eq 0 && "$install_vst3" -eq 0 ]]; then
    echo '--app-only and --vst3-only cannot be combined.' >&2
    exit 64
fi

# Check every selected destination before copying either component.
if [[ "$install_app" -eq 1 && -e "$app_dir/CineWind" ]]; then
    echo "Standalone application already exists: $app_dir/CineWind" >&2
    echo 'Choose another --app-dir or remove the previous installation first.' >&2
    exit 2
fi
if [[ "$install_vst3" -eq 1 && -e "$vst3_dir/CineWind.vst3" ]]; then
    echo "VST3 plug-in already exists: $vst3_dir/CineWind.vst3" >&2
    echo 'Choose another --vst3-dir or remove the previous installation first.' >&2
    exit 2
fi

# A relative destination must still produce an absolute launcher/symlink target.
[[ "$app_dir" = /* ]] || app_dir="$PWD/$app_dir"
[[ "$vst3_dir" = /* ]] || vst3_dir="$PWD/$vst3_dir"

if [[ "$install_app" -eq 1 ]]; then

    mkdir -p "$app_dir"
    install -m 755 "$app_source" "$app_dir/CineWind"

    user_bin_dir="${HOME}/.local/bin"
    mkdir -p "$user_bin_dir"
    ln -sfn "$app_dir/CineWind" "$user_bin_dir/CineWind"

    desktop_dir="${HOME}/.local/share/applications"
    icon_dir="${HOME}/.local/share/icons/hicolor/512x512/apps"
    mkdir -p "$desktop_dir" "$icon_dir"
    install -m 644 "$icon_source" "$icon_dir/cinewind.png"
    # Escape Exec quoting first, then the desktop entry's string-escape layer.
    desktop_exec="$app_dir/CineWind"
    desktop_exec=${desktop_exec//\\/\\\\}
    desktop_exec=${desktop_exec//\"/\\\"}
    desktop_exec=${desktop_exec//\`/\\\`}
    desktop_exec=${desktop_exec//\$/\\\$}
    desktop_exec=${desktop_exec//\\/\\\\}
    desktop_exec=${desktop_exec//%/%%}
    while IFS= read -r line || [[ -n "$line" ]]; do
        if [[ "$line" = 'Exec=@CINEWIND_EXECUTABLE@' ]]; then
            printf 'Exec="%s"\n' "$desktop_exec"
        else
            printf '%s\n' "$line"
        fi
    done < "$desktop_source" > "$desktop_dir/cinewind.desktop"

    echo "Installed CineWind App: $app_dir/CineWind"
fi

if [[ "$install_vst3" -eq 1 ]]; then
    mkdir -p "$vst3_dir"
    cp -R "$vst3_source" "$vst3_dir/CineWind.vst3"
    echo "Installed CineWind VST3: $vst3_dir/CineWind.vst3"
fi

echo 'CineWind installation completed.'
