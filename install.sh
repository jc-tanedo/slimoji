#!/usr/bin/env bash
set -euo pipefail

repo_dir=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)
source "$repo_dir/scripts/install-layout.sh"

if [[ ${1:-} == --help ]]; then
    printf 'Usage: %s [--user]\nInstall under /usr, or use --user to install for your account without sudo.\nSet DESTDIR to an absolute directory to stage a system installation.\n' "$0"
    exit 0
fi
[[ $# -eq 0 || ( $# -eq 1 && $1 == --user ) ]] || fail "Unexpected argument. Run $0 --help for usage."
resolve_destination "${1:-}"
command -v cmake >/dev/null || fail "CMake is required to build Slimoji. See README.md for dependencies."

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
    printf 'Quit any running Slimoji. Sign out and back in to reload the Fcitx addon, then launch Slimoji.\n'
fi
