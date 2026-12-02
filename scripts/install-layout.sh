# Shared installation paths and manifest validation.

fail() {
    printf '%s\n' "$*" >&2
    exit 1
}

resolve_destination() {
    destination=
    user_install=false
    if [[ $1 == --user ]]; then
        [[ -z ${DESTDIR:-} ]] || fail "Use either --user or DESTDIR."
        [[ ${HOME:-} == /* && $HOME != *:* && $HOME != *$'\n'* && $HOME != *$'\r'* ]] ||
            fail "A user installation requires an absolute HOME path without colons or line breaks."
        user_install=true
        user_data=${XDG_DATA_HOME:-$HOME/.local/share}
        user_config=${XDG_CONFIG_HOME:-$HOME/.config}
        [[ $user_data == /* && $user_config == /* ]] || fail "XDG data and config paths must be absolute."
        install_manifest="$user_data/slimoji/install-manifest"
        launcher_environment="$user_config/plasma-workspace/env/slimoji.sh"
        install_location="$HOME/.local"
        return
    fi
    if [[ -n ${DESTDIR:-} ]]; then
        [[ $DESTDIR == /* ]] || fail "DESTDIR must be an absolute path."
        destination=$(realpath -m -- "$DESTDIR")
        [[ $destination != / ]] || fail "Use an empty DESTDIR for a system installation."
    fi
    install_manifest="$destination/usr/share/slimoji/install-manifest"
    install_location="$destination/usr"
    check_staging_path "$install_manifest"
}

installed_path() {
    if ! $user_install; then
        printf '%s\n' "$destination$1"
        return
    fi
    case "$1" in
        /usr/bin/slimoji) printf '%s\n' "$install_location/bin/slimoji" ;;
        /usr/lib*/fcitx5/libslimoji.so) printf '%s\n' "$install_location/lib/slimoji/fcitx5/libslimoji.so" ;;
        /usr/share/fcitx5/addon/slimoji.conf) printf '%s\n' "$user_data/fcitx5/addon/slimoji.conf" ;;
        /usr/share/applications/org.slimoji.Slimoji.desktop) printf '%s\n' "$user_data/applications/org.slimoji.Slimoji.desktop" ;;
        /usr/share/fcitx5/themes/slimoji-command/*)
            printf '%s\n' "$user_data/fcitx5/themes/slimoji-command/${1##*/}" ;;
        *) fail "Unknown installation target: $1" ;;
    esac
}

check_staging_path() {
    if [[ -n $destination && $(realpath -m -- "$1") != "$destination/"* ]]; then
        fail "Path escapes DESTDIR: $1"
    fi
}

select_admin_command() {
    admin=()
    if ! $user_install && [[ -z $destination && $EUID -ne 0 ]]; then
        command -v sudo >/dev/null || fail "A system installation requires sudo or root."
        admin=(sudo)
    fi
}

lock_installation() {
    # Keep the directory in place so every install and uninstall locks the same inode.
    command -v flock >/dev/null || fail "The installer requires flock from util-linux."
    local directory=${install_manifest%/*}
    if [[ ! -d $directory ]]; then
        "${admin[@]}" install -d -- "$directory"
    fi
    exec {installation_lock}< "$directory"
    flock -x "$installation_lock"
}

load_install_manifest() {
    local manifest=$1 path name
    local -A seen=()
    install_paths=()

    [[ -f $manifest && ! -L $manifest ]] || fail "Invalid installer record: $manifest"
    while IFS= read -r path || [[ -n $path ]]; do
        case "$path" in
            /usr/bin/slimoji | /usr/share/applications/org.slimoji.Slimoji.desktop | \
            /usr/share/fcitx5/addon/slimoji.conf) ;;
            /usr/lib*/fcitx5/libslimoji.so)
                [[ $path =~ ^/usr/lib([0-9]+)?(/[a-zA-Z0-9_][a-zA-Z0-9_.-]*)?/fcitx5/libslimoji[.]so$ ]] ||
                    fail "Unexpected library path in installer record: $path" ;;
            /usr/share/fcitx5/themes/slimoji-command/*)
                name=${path##*/}
                [[ $path == "/usr/share/fcitx5/themes/slimoji-command/$name" &&
                   $name =~ ^[a-zA-Z0-9][a-zA-Z0-9_.-]*$ ]] ||
                    fail "Unexpected theme file in installer record: $path" ;;
            *) fail "Unexpected path in installer record: $path" ;;
        esac
        [[ $path == "$(realpath -sm -- "$path")" ]] || fail "Invalid path in installer record: $path"
        [[ ! -v 'seen[$path]' ]] || fail "Duplicate file in installer record: $path"
        check_staging_path "$destination$path"
        seen[$path]=1
        install_paths+=("$path")
    done < "$manifest"
    [[ ${#install_paths[@]} -gt 0 ]] || fail "Empty installer record: $manifest"
}

validate_staged_package() {
    local package=$1 theme_source=$2 path asset
    local -A expected=(
        [slimoji]=1 [libslimoji.so]=1 [slimoji.conf]=1 [org.slimoji.Slimoji.desktop]=1
        [theme.conf]=1
    )
    for asset in "$theme_source"/*.png; do
        [[ -f $asset ]] && expected["${asset##*/}"]=1
    done
    for path in "${install_paths[@]}"; do
        asset=${path##*/}
        [[ -v 'expected[$asset]' && -f "$package$path" && ! -L "$package$path" ]] ||
            fail "Unexpected or missing staged file: $path"
        unset 'expected[$asset]'
    done
    [[ ${#expected[@]} -eq 0 ]] || fail "Staged package is missing: ${!expected[*]}"
}

record_install_manifest() {
    local temporary
    temporary=$("${admin[@]}" mktemp -- "$install_manifest.XXXXXXXX")
    if ! "${admin[@]}" install -m 0644 -- "$1" "$temporary" ||
       ! "${admin[@]}" mv -fT -- "$temporary" "$install_manifest"; then
        "${admin[@]}" rm -f -- "$temporary"
        fail "Could not write installer record: $install_manifest"
    fi
}
