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
    case "${1##*/}" in
        slimoji) printf '%s\n' "$install_location/bin/slimoji" ;;
        libslimoji.so) printf '%s\n' "$install_location/lib/slimoji/fcitx5/libslimoji.so" ;;
        slimoji.conf) printf '%s\n' "$user_data/fcitx5/addon/slimoji.conf" ;;
        org.slimoji.Slimoji.desktop) printf '%s\n' "$user_data/applications/org.slimoji.Slimoji.desktop" ;;
        theme.conf | panel.png | selection.png | previous.png | next.png | checked.png | submenu.png)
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

load_install_manifest() {
    local manifest=$1 path name
    local -A seen=()
    install_paths=()

    [[ -f $manifest && ! -L $manifest ]] || fail "Invalid installer record: $manifest"
    while IFS= read -r path || [[ -n $path ]]; do
        case "$path" in
            /usr/bin/slimoji | /usr/share/applications/org.slimoji.Slimoji.desktop | \
            /usr/share/fcitx5/addon/slimoji.conf | /usr/lib*/fcitx5/libslimoji.so | \
            /usr/share/fcitx5/themes/slimoji-command/*)
                ;;
            *) fail "Unexpected path in installer record: $path" ;;
        esac
        [[ $path == "$(realpath -sm -- "$path")" ]] || fail "Invalid path in installer record: $path"
        name=${path##*/}
        if [[ $path == /usr/share/fcitx5/themes/slimoji-command/* ]]; then
            case "$name" in
                theme.conf | panel.png | selection.png | previous.png | next.png | checked.png | submenu.png)
                    [[ $path == "/usr/share/fcitx5/themes/slimoji-command/$name" ]] ||
                        fail "Unexpected path in installer record: $path" ;;
                *) fail "Unexpected path in installer record: $path" ;;
            esac
        fi
        [[ ! -v 'seen[$name]' ]] || fail "Duplicate file in installer record: $name"
        check_staging_path "$destination$path"
        seen[$name]=1
        install_paths+=("$path")
    done < "$manifest"

    for name in slimoji libslimoji.so slimoji.conf org.slimoji.Slimoji.desktop \
        theme.conf panel.png selection.png previous.png next.png checked.png submenu.png; do
        [[ -v 'seen[$name]' ]] || fail "Incomplete installer record: $manifest"
    done
}
