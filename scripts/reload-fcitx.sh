#!/usr/bin/env bash
set -euo pipefail

if [[ ${1:-} == --help ]]; then
    printf 'Usage: %s\nRestart KDE Plasma Wayland’s Fcitx 5 input method and check that Slimoji loads.\n' "$0"
    exit 0
fi
if [[ $# -ne 0 ]]; then
    printf 'Unexpected arguments. Run %s --help for usage.\n' "$0" >&2
    exit 1
fi

fail() {
    printf '%s\n' "$*" >&2
    exit 1
}

[[ ${XDG_SESSION_TYPE:-} == wayland && -d ${XDG_RUNTIME_DIR:-} ]] ||
    fail "Run this from your Plasma Wayland session."
for tool in fcitx5 flock gdbus kreadconfig6 kwriteconfig6; do
    command -v "$tool" >/dev/null || fail "$tool is required to refresh Fcitx."
done

exec {refresh_lock}> "$XDG_RUNTIME_DIR/slimoji-fcitx-refresh.lock"
flock -n "$refresh_lock" || fail "Another Slimoji refresh is running."

input_method() {
    kreadconfig6 --file kwinrc --group Wayland --key InputMethod
}

set_input_method() {
    kwriteconfig6 --file kwinrc --group Wayland --key InputMethod "$@"
}

fcitx_owner() {
    gdbus call --session --timeout 1 --dest org.freedesktop.DBus \
        --object-path /org/freedesktop/DBus \
        --method org.freedesktop.DBus.GetNameOwner org.fcitx.Fcitx5 2>/dev/null
}

original=$(input_method)
case "${original##*/}" in
    org.fcitx.Fcitx5.desktop|fcitx5-wayland-launcher.desktop) ;;
    *) fail "Select Fcitx 5 in System Settings → Keyboard → Virtual Keyboard first." ;;
esac
old_owner=$(fcitx_owner || :)
refresh_dir=$(mktemp -d "$XDG_RUNTIME_DIR/slimoji-fcitx.XXXXXXXX")
desktop="$refresh_dir/fcitx5.desktop"

cleanup() {
    # Leave a setting changed by someone else during the refresh alone.
    if [[ $(input_method) == "$desktop" ]]; then
        if ! set_input_method --notify "$original"; then
            printf 'Could not restore the Fcitx selection. Re-select Fcitx 5 in System Settings.\n' >&2
            return
        fi
    fi
    rm -f -- "$refresh_dir/launch-fcitx" "$desktop"
    rmdir -- "$refresh_dir"
}
trap cleanup EXIT
trap 'exit 130' INT
trap 'exit 143' TERM

# KWin must start Fcitx with a fresh Wayland input-method socket. Source the
# user installer’s environment here because the running KWin has not read it yet.
cat > "$refresh_dir/launch-fcitx" <<'LAUNCHER'
#!/bin/sh
set -e
environment="${XDG_CONFIG_HOME:-$HOME/.config}/plasma-workspace/env/slimoji.sh"
if [ -r "$environment" ]; then
    . "$environment"
fi
exec fcitx5
LAUNCHER
chmod 700 "$refresh_dir/launch-fcitx"
launcher="$refresh_dir/launch-fcitx"
launcher=${launcher//\\/\\\\\\\\}
launcher=${launcher//\"/\\\\\"}
launcher=${launcher//\$/\\\\\$}
launcher=${launcher//\`/\\\\\`}
launcher=${launcher//%/%%}
cat > "$desktop" <<DESKTOP
[Desktop Entry]
Type=Application
Name=Fcitx 5 (Slimoji refresh)
Exec="$launcher"
X-KDE-Wayland-VirtualKeyboard=true
X-KDE-Wayland-Interfaces=org_kde_plasma_window_management
DESKTOP

set_input_method --notify "$desktop"
for attempt in {1..45}; do
    [[ $(input_method) == "$desktop" ]] || fail "The virtual keyboard selection changed during the refresh."
    new_owner=$(fcitx_owner || :)
    if [[ -n $new_owner && $new_owner != "$old_owner" ]] &&
        gdbus call --session --timeout 1 --dest org.fcitx.Fcitx5 --object-path /slimoji \
            --method org.slimoji.Slimoji.InlinePreferences >/dev/null 2>&1; then
        # Restore the saved selection without requesting another restart.
        # Keep the runtime launcher available in case KWin respawns Fcitx this session.
        set_input_method "$original"
        trap - EXIT
        printf 'Fcitx restarted and loaded Slimoji.\n'
        exit 0
    fi
    sleep .2
done
fail "Fcitx did not load Slimoji after the refresh. Sign out of Plasma and back in to try again."
