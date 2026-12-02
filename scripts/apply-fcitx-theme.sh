#!/usr/bin/env bash
set -euo pipefail

if [[ ${1:-} == --help ]]; then
    printf 'Usage: %s\nSelect Slimoji Command Menu for the regular and dark Fcitx themes.\n' "$0"
    exit 0
fi

fail() {
    printf '%s\n' "$*" >&2
    exit 1
}

[[ $# -eq 0 ]] || fail "Unexpected arguments. Run $0 --help for usage."
command -v gdbus >/dev/null || fail "gdbus is required to change the Fcitx theme."

theme=slimoji-command
config=fcitx://config/addon/classicui
controller=(gdbus call --session --timeout 3 --dest org.fcitx.Fcitx5 --object-path /controller)
get_config=("${controller[@]}" --method org.fcitx.Fcitx.Controller1.GetConfig)

# Fcitx lists the installed themes in the Classic UI configuration metadata.
current=$("${get_config[@]}" "$config") || fail "Start Fcitx 5 with Classic User Interface enabled, then try again."
[[ $current == *"'$config/theme/$theme'"* ]] ||
    fail "Fcitx cannot find the Slimoji theme. Install Slimoji and reload Fcitx first."

"${controller[@]}" --method org.fcitx.Fcitx.Controller1.SetConfig "$config" \
    "<{'Theme': <'$theme'>, 'DarkTheme': <'$theme'>}>" >/dev/null ||
    fail "Fcitx could not apply the Slimoji theme."

updated=$("${get_config[@]}" "$config") || fail "Could not verify the theme selection."
[[ $updated == *"'Theme': <'$theme'>"* && $updated == *"'DarkTheme': <'$theme'>"* ]] ||
    fail "Fcitx did not accept the Slimoji theme settings."
printf 'Applied Slimoji Command Menu to the regular and dark Fcitx themes.\n'
