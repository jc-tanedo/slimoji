# Slimoji

Slimoji brings Rocket’s colon-triggered emoji and text shortcuts to KDE Plasma on Wayland. The Fcitx 5 addon provides inline completion, and the Qt desktop picker shares its search and saved shortcuts. Both work offline.

## Build and install

Install a C++20 compiler, CMake 3.22 or later, Qt 6.5 or later, KDE Frameworks 6 GlobalAccel, DBusAddons and WindowSystem, and Fcitx 5.1.9 or later with its development files and English emoji dictionary. On Arch Linux, install `base-devel`, `cmake`, `qt6-base`, `qt6-wayland`, `kglobalaccel`, `kdbusaddons`, `kwindowsystem`, `fcitx5`, `fcitx5-configtool`, and `fcitx5-qt`. Install `fcitx5-gtk` for GTK apps that use the GTK Fcitx module.

```sh
./install.sh --user
```

The user installer builds from source and installs into your home directory without `sudo`. It adds a Plasma login script so the system Fcitx process can find the user-installed addon. Sign out and back in to load that script. Run the same command again to update.

For a system-wide installation instead, run:

```sh
./install.sh
```

The system-wide installer uses `sudo` to copy the finished files into `/usr`.

On KDE Plasma Wayland, select **Fcitx 5** in **System Settings → Keyboard → Virtual Keyboard**. If Fcitx was already running when you installed the addon, log out and back in so KWin starts a fresh Fcitx process. Keep the **Keyboard** layout in your Fcitx input group for colon triggering. Open **Slimoji** from the application launcher.

The desktop command is `slimoji`.

## Uninstall

Quit Slimoji from its tray menu, then run:

```sh
./uninstall.sh --user
```

For a system-wide installation, use `./uninstall.sh`. Both modes keep your snippets and preferences. Sign out and back in to unload the Fcitx addon. Set `DESTDIR` to the same absolute directory for both scripts when testing a staged system installation.

## Use

- Type `:rocket` in a text field, then press **Enter** or **Tab** to insert 🚀. The arrow keys move through suggestions. A closing colon inserts an exact shortcut such as `:rocket:`.
- Press **Escape** to keep the typed text. With Slimoji running, **Ctrl+Alt+E** opens inline suggestions in a compatible text field or opens the desktop picker.
- Open **Preferences** from the tray menu or picker window to change the inline trigger and KDE picker shortcut. For example, with `;` as the trigger, type `;rocket;` for 🚀. Clear the picker shortcut field to disable the global shortcut, or use **Restore Defaults** and **Save** to reset your preferences.
- Under **Inline exclusions**, terminals, known IDEs, and known AI agent apps are excluded by default. Each group has its own toggle. The AI group includes ChatGPT/Codex. Add extra app IDs, such as `org.kde.konsole` or `konsole`, one per line. Matching is case-insensitive. The terminal group also covers fields whose app identifies them to Fcitx as terminal fields.
- Closing the picker window leaves its tray icon available. Select **Open Slimoji**, **Preferences**, or **Quit** from the tray menu. Launch Slimoji after signing in to enable the tray and global shortcut for that session.
- Search from the top of the picker, use **↑** and **↓** to choose a result, and press **Enter** to copy it. **My shortcuts** lets you search, add, and edit saved aliases and snippets. A shortcut named `sig` can be inserted inline with `:sig:`.
- Fcitx stores snippets, the trigger key, and exclusions at `${XDG_CONFIG_HOME:-$HOME/.config}/fcitx5/conf/slimoji.conf`. KDE stores the global picker shortcut with its other global shortcuts.

Inline completion depends on the focused app’s input-method support. App rules use the identity reported by Fcitx. Terminal field rules use the field type reported by the app. The trigger checks the character before the caret when the app provides surrounding text. Password and sensitive fields are skipped when the app identifies them as such. The desktop picker copies text to the clipboard for pasting in any application.

The inline picker uses Fcitx’s native input panel. In **Fcitx Configuration → Addons → Classic User Interface**, select **Slimoji Command Menu** for the matching dark theme. This theme also styles other Fcitx engines, including Mozc.

## Codex on XWayland

The packaged Linux ChatGPT/Codex client can use the GTK 3 Fcitx input module on XWayland. Install `fcitx5-gtk`, then fully quit ChatGPT/Codex and launch it with `./scripts/codex-xwayland.sh`. The launcher scopes the XWayland and Fcitx settings to this app. [Fcitx’s XWayland notes](https://fcitx-im.org/wiki/Using_Fcitx_5_on_Wayland#Chromium_/_Electron)

For a user-local GTK module, the launcher also accepts an `immodules.cache` under `${XDG_DATA_HOME:-$HOME/.local/share}/slimoji/gtk3`, with the module’s shared libraries under its `lib` subdirectory.

This build focuses on emoji, aliases, snippets, and search. [Fcitx’s Wayland setup guide](https://fcitx-im.org/wiki/Using_Fcitx_5_on_Wayland) covers app-specific configuration.
