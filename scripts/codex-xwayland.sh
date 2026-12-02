#!/usr/bin/env bash
set -euo pipefail

module_dir="${XDG_DATA_HOME:-$HOME/.local/share}/slimoji/gtk3"
if [[ -r $module_dir/immodules.cache ]]; then
    export GTK_IM_MODULE_FILE="$module_dir/immodules.cache"
    export LD_LIBRARY_PATH="$module_dir/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
fi

export GTK_IM_MODULE=fcitx
export XMODIFIERS=@im=fcitx
exec chatgpt --ozone-platform=x11 --gtk-version=3 "$@"
