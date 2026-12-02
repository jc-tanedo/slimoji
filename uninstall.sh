#!/usr/bin/env bash
set -euo pipefail

repo_dir=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)
source "$repo_dir/scripts/install-layout.sh"

mode=
preserve_preferences=false
for argument in "$@"; do
    case "$argument" in
        --user) mode=--user ;;
        --preserve-preferences) preserve_preferences=true ;;
        --help)
            printf 'Usage: %s [--user] [--preserve-preferences]\n' "$0"
            printf 'Use the same --user option or DESTDIR as the installer.\n'
            printf 'Keep snippets and preferences without prompting with --preserve-preferences.\n'
            exit 0 ;;
        *) fail "Unexpected argument: $argument. Run $0 --help for usage." ;;
    esac
done
resolve_destination "$mode"

if [[ ! -d ${install_manifest%/*} ]]; then
    printf 'No Slimoji installer record found in %s.\n' "$install_location"
    exit 0
fi
select_admin_command
lock_installation
if [[ ! -e $install_manifest && ! -L $install_manifest ]]; then
    printf 'No Slimoji installer record found in %s.\n' "$install_location"
    exit 0
fi
load_install_manifest "$install_manifest"

delete_preferences=false
if [[ -z $destination ]] && ! $preserve_preferences; then
    printf 'Delete Slimoji’s saved snippets, inline preferences, and picker shortcut? [y/N] ' >&2
    if IFS= read -r answer; then
        case "${answer,,}" in y|yes) delete_preferences=true ;; esac
    fi
fi

if $delete_preferences; then
    config_dir=${XDG_CONFIG_HOME:-$HOME/.config}
    shortcuts="$config_dir/kglobalshortcutsrc"
    if [[ -f $shortcuts ]]; then
        command -v kwriteconfig6 >/dev/null || fail "kwriteconfig6 is required to remove Slimoji’s saved shortcut."
        if command -v gdbus >/dev/null && [[ -n ${DBUS_SESSION_BUS_ADDRESS:-} ]]; then
            gdbus call --session --timeout 2 --dest org.kde.kglobalaccel --object-path /kglobalaccel \
                --method org.kde.KGlobalAccel.unregister org.slimoji.Slimoji OpenPicker >/dev/null 2>&1 || true
        fi
        for key in OpenPicker _k_friendly_name; do
            kwriteconfig6 --file "$shortcuts" --group org.slimoji.Slimoji --key "$key" --delete
        done
    fi
    rm -f -- "$config_dir/fcitx5/conf/slimoji.conf"
fi

targets=()
for path in "${install_paths[@]}"; do
    targets+=("$(installed_path "$path")")
done
if $user_install; then
    targets+=("$launcher_environment")
fi
"${admin[@]}" rm -f -- "${targets[@]}"
"${admin[@]}" rm -f -- "$install_manifest"

printf 'Uninstalled Slimoji from %s.\n' "$install_location"
if [[ -z $destination ]]; then
    if $delete_preferences; then
        printf 'Removed your saved snippets, inline preferences, and picker shortcut.\n'
    else
        printf 'Your snippets and preferences were kept.\n'
    fi
    printf 'Quit any running Slimoji and sign out and back in to unload the Fcitx addon.\n'
fi
