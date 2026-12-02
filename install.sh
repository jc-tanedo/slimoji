#!/usr/bin/env bash
set -euo pipefail

repo_dir=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)
source "$repo_dir/scripts/install-layout.sh"

usage() {
    printf 'Usage: %s [--user] [--install-deps]\n' "$0"
    cat <<'EOF'
Install under /usr, or use --user to install for your account without sudo.
On Arch Linux and derivatives, --install-deps installs missing packages with
pacman before building. It uses sudo when packages are missing and you are
not root. Omit it if the dependencies are already available.
Set DESTDIR to an absolute directory to stage a system installation.

For manual dependency setup, use Bash, flock (util-linux), a C++20 compiler,
CMake 3.22+, Qt 6.5+ with Widgets and D-Bus, KDE Frameworks 6 GlobalAccel,
DBusAddons and WindowSystem, and Fcitx 5.1.9+ with development files, the input
frontend for your apps, and the English emoji dictionary.
EOF
}

install_dependencies() {
    [[ -f /etc/arch-release ]] && command -v pacman >/dev/null ||
        fail "Automatic dependency installation is available on Arch Linux and derivatives. Run $0 --help for manual requirements."
    local -a packages=(
        base-devel cmake util-linux qt6-base qt6-wayland
        kglobalaccel kdbusaddons kwindowsystem fcitx5 fcitx5-configtool fcitx5-qt
    )
    local package
    local -a missing=()
    for package in "${packages[@]}"; do
        if ! pacman -Q "$package" >/dev/null 2>&1; then
            missing+=("$package")
        fi
    done
    if [[ ${#missing[@]} -eq 0 ]]; then
        printf 'Slimoji dependencies are already installed.\n'
        return
    fi
    local -a admin=()
    if [[ $EUID -ne 0 ]]; then
        command -v sudo >/dev/null || fail "Installing missing dependencies requires sudo or root."
        admin=(sudo)
    fi
    "${admin[@]}" pacman -S --needed "${missing[@]}"
}

mode=
with_dependencies=false
for argument in "$@"; do
    case "$argument" in
        --user) mode=--user ;;
        --install-deps) with_dependencies=true ;;
        --help) usage; exit 0 ;;
        *) fail "Unexpected argument: $argument. Run $0 --help for usage." ;;
    esac
done
resolve_destination "$mode"
if $with_dependencies; then
    [[ -z $destination ]] || fail "Install dependencies separately before staging with DESTDIR."
    install_dependencies
fi
command -v cmake >/dev/null || fail "CMake is required to build Slimoji. Run $0 --help for dependency setup."

work_dir=$(mktemp -d)
trap 'rm -rf -- "$work_dir"' EXIT

cmake -S "$repo_dir" -B "$work_dir/build" -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=/usr
cmake --build "$work_dir/build" --parallel
DESTDIR="$work_dir/package" cmake --install "$work_dir/build"

manifest="$work_dir/build/install_manifest.txt"
load_install_manifest "$manifest"
validate_staged_package "$work_dir/package" "$repo_dir/data/inline-theme"

if $user_install; then
    # An absolute Exec path lets Plasma launch the app even if ~/.local/bin is outside PATH.
    executable="$install_location/bin/slimoji"
    executable=${executable//\\/\\\\\\\\}
    executable=${executable//\"/\\\\\"}
    executable=${executable//\$/\\\\\$}
    executable=${executable//\`/\\\\\`}
    executable=${executable//%/%%}
    desktop="$work_dir/package/usr/share/applications/org.slimoji.Slimoji.desktop"
    while IFS= read -r line; do
        if [[ $line == Exec=* ]]; then
            printf 'Exec="%s"\n' "$executable"
        else
            printf '%s\n' "$line"
        fi
    done < "$desktop" > "$desktop.user"
    mv -- "$desktop.user" "$desktop"

    for path in "${install_paths[@]}"; do
        if [[ ${path##*/} == libslimoji.so ]]; then
            system_addons=${path%/*}
        fi
    done
    # Plasma sources this file before starting KWin. Fcitx's override replaces its
    # default search path, so preserve existing directories or use its build-time default.
    {
        printf "slimoji_system_addons='%s'\n" "${system_addons//\'/\'\\\'\'}"
        cat <<'EOF'
slimoji_addons="$HOME/.local/lib/slimoji/fcitx5"
case ":${FCITX_ADDON_DIRS:-}:" in
    *":$slimoji_addons:"*) ;;
    *) export FCITX_ADDON_DIRS="$slimoji_addons:${FCITX_ADDON_DIRS:-$slimoji_system_addons}" ;;
esac
unset slimoji_addons slimoji_system_addons
EOF
    } > "$work_dir/plasma-env.sh"
fi

select_admin_command
lock_installation
current_paths=("${install_paths[@]}")
previous_paths=()
if [[ -e $install_manifest || -L $install_manifest ]]; then
    load_install_manifest "$install_manifest"
    previous_paths=("${install_paths[@]}")
fi
# Keep both inventories until the upgrade finishes so either script can recover an interruption.
printf '%s\n' "${current_paths[@]}" "${previous_paths[@]}" | sort -u > "$work_dir/pending-manifest"
record_install_manifest "$work_dir/pending-manifest"
declare -A current_targets=()
for path in "${current_paths[@]}"; do
    mode=0644
    if [[ $path == /usr/bin/slimoji ]]; then
        mode=0755
    fi
    target=$(installed_path "$path")
    "${admin[@]}" install -D -m "$mode" -- "$work_dir/package$path" "$target"
    current_targets["$target"]=1
done
if $user_install; then
    install -Dm644 -- "$work_dir/plasma-env.sh" "$launcher_environment"
fi
for path in "${previous_paths[@]}"; do
    target=$(installed_path "$path")
    if [[ ! -v 'current_targets[$target]' ]]; then
        "${admin[@]}" rm -f -- "$target"
    fi
done
record_install_manifest "$manifest"

printf 'Installed Slimoji in %s.\n' "$install_location"
if [[ -z $destination ]]; then
    printf 'Quit any running Slimoji. On Plasma Wayland, run ./scripts/reload-fcitx.sh from the checkout, then launch Slimoji.\n'
fi
