#!/usr/bin/env bash
set -euo pipefail

repo_dir=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)
source "$repo_dir/scripts/install-layout.sh"

if [[ ${1:-} == --help ]]; then
    printf 'Usage: %s [--user]\nRemove the Slimoji files installed by install.sh.\nUse the same --user option or DESTDIR as the installer.\n' "$0"
    exit 0
fi
[[ $# -eq 0 || ( $# -eq 1 && $1 == --user ) ]] || fail "Unexpected argument. Run $0 --help for usage."
resolve_destination "${1:-}"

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

targets=()
for path in "${install_paths[@]}"; do
    targets+=("$(installed_path "$path")")
done
if $user_install; then
    targets+=("$launcher_environment")
fi
"${admin[@]}" rm -f -- "${targets[@]}"
"${admin[@]}" rm -f -- "$install_manifest"

printf 'Uninstalled Slimoji from %s. Your snippets and preferences were kept.\n' "$install_location"
if [[ -z $destination ]]; then
    printf 'Quit any running Slimoji and sign out and back in to unload the Fcitx addon.\n'
fi
