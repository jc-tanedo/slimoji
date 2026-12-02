<h1 align="center">Slimoji</h1>

<p align="center">
  <strong>Emoji, symbols, and text shortcuts as you type</strong><br>
  For KDE Plasma on Wayland · Powered by Fcitx 5 · Works offline
</p>

<p align="center">Try <code>:rocket</code> + <kbd>Enter</kbd> → 🚀</p>

<p align="center">
  <a href="#get-started">Get started</a> ·
  <a href="#use-slimoji">Usage</a> ·
  <a href="#troubleshooting">Troubleshooting</a> ·
  <a href="#credits">Credits</a>
</p>

<p align="center">
  <img src="docs/screenshots/desktop-picker.gif" width="580" alt="The Slimoji picker updates its emoji suggestions as heart, fire, and rocket are typed">
  <br>
  <a href="docs/screenshots/desktop-picker.png">Static preview</a>
</p>

## Get started

Slimoji builds from source. You’ll need **KDE Plasma on Wayland**, **Fcitx 5**, and the build dependencies below. The per-user installer doesn’t need sudo.

<details>
<summary>Build dependencies</summary>

On Arch Linux, install Git, the build tools, and the desktop and input-method packages:

```sh
sudo pacman -S --needed git base-devel cmake qt6-base qt6-wayland kglobalaccel kdbusaddons kwindowsystem fcitx5 fcitx5-configtool fcitx5-qt
```

On other distributions, install Git, Bash, `flock` (from util-linux), a C++20 compiler, CMake 3.22+, Qt 6.5+ with Widgets and D-Bus, KDE Frameworks 6 GlobalAccel, DBusAddons and WindowSystem, and Fcitx 5.1.9+ with development files and the English emoji dictionary. You’ll also need the Fcitx frontend for the apps you want to type in.

</details>

1. Clone the repository and run the user installer:

   ```sh
   git clone https://github.com/jc-tanedo/slimoji.git
   cd slimoji
   ./install.sh --user
   ```

2. In **System Settings → Keyboard → Virtual Keyboard**, select **Fcitx 5**. Keep a **Keyboard** layout in your Fcitx input group. Sign out of Plasma and back in so Fcitx can load the new addon.
3. Launch **Slimoji** from the app launcher to enable the tray icon and global shortcut. Try typing `:rocket` in a regular text field in Kate and press **Enter**.

## Use Slimoji

- **Insert as you type.** Type `:` and a name, use **↑** or **↓** to select a suggestion, then press **Enter** or **Tab**. Press **Esc** to keep what you typed. Typing an exact shortcut with a closing colon, like `:rocket:`, also inserts it.
- **Search and copy.** Press **Ctrl+Alt+E** while Slimoji is running. It opens inline suggestions in a compatible text field or opens the desktop picker. To open the desktop picker directly, choose **Open Slimoji** from the tray. Press **Enter** on a desktop result to copy it, then paste it where you need it.
- **Save a snippet.** In the desktop picker, choose **My shortcuts → New shortcut**. Name a snippet `sig` and type `:sig:` to insert it later. You can save an emoji alias the same way.

![Slimoji’s Fcitx popup suggesting the rocket emoji next to the text cursor](docs/screenshots/inline-picker.png)

## Preferences

Open **Preferences** from the tray menu or the desktop picker to change the trigger key, picker shortcut, or app exclusions. Clear the picker shortcut to disable it. Use **Defaults → Save** to restore your preferences.

Slimoji excludes terminals, known IDEs, and known AI agent apps by default. You can toggle each group independently or add application IDs such as `org.kde.konsole`, one per line.

<details>
<summary>See the Preferences window</summary>

![Slimoji Preferences showing the trigger key, global shortcut, and app exclusion controls](docs/screenshots/preferences.png)

</details>

## Troubleshooting

<details>
<summary>Typing a colon does nothing</summary>

Try `:rocket` in Kate first. If it fails there, confirm **Fcitx 5** is selected as Plasma’s virtual keyboard and that you’ve signed out and back in since installation. Check that your Fcitx input group includes a keyboard layout.

If it works in Kate but fails in another app, check **Preferences → Inline exclusions** and confirm the app supports Fcitx input. You can always search and copy from the desktop picker.

</details>

<details>
<summary>Use inline completion in ChatGPT or Codex on XWayland</summary>

The launcher requires the Linux desktop client’s `chatgpt` command and the GTK 3 Fcitx frontend. On Arch, the frontend is available as `fcitx5-gtk`. In Slimoji’s **Preferences**, turn off **AI agent apps and harnesses** if you want inline suggestions in these apps.

Fully quit ChatGPT or Codex, then run this from the Slimoji checkout:

```sh
./scripts/codex-xwayland.sh
```

For a user-local GTK module, the launcher also reads `immodules.cache` from `${XDG_DATA_HOME:-$HOME/.local/share}/slimoji/gtk3` and loads its libraries from the `lib` subdirectory.

</details>

<details>
<summary>Use the Slimoji theme for inline suggestions</summary>

In **Fcitx Configuration → Addons → Classic User Interface**, select **Slimoji Command Menu** for both the regular and dark themes. Fcitx shares this theme across input methods, including Mozc.

</details>

## Update or uninstall

To update a user install, quit Slimoji from its tray menu, then run these commands from your checkout. Sign out and back in to reload Fcitx and launch Slimoji again.

```sh
git pull --ff-only
./install.sh --user
```

To uninstall, quit Slimoji, run `./uninstall.sh --user`, then sign out and back in. Your snippets and preferences are kept.

<details>
<summary>System-wide install and configuration paths</summary>

Use `./install.sh` and `./uninstall.sh` without `--user` for a system-wide installation under `/usr`. The scripts use sudo for system file changes. For a staged install, set the same absolute `DESTDIR` when installing and uninstalling.

Fcitx stores the trigger, snippets, and exclusions in `${XDG_CONFIG_HOME:-$HOME/.config}/fcitx5/conf/slimoji.conf`. KDE stores the global shortcut with its other shortcuts.

</details>

## Credits

- Matthew Palmer’s macOS app inspired Slimoji’s colon-triggered emoji and snippet workflow. [Rocket](https://matthewpalmer.net/rocket/)
- The command-menu design inspired Slimoji’s keyboard-first picker. [cmdk](https://github.com/dip/cmdk)
- The input method provides inline suggestions, text insertion, and the emoji dictionary. [Fcitx 5](https://github.com/fcitx/fcitx5)
- The desktop picker and preferences use Qt Widgets. Global shortcuts and desktop integration use KDE Frameworks. [Qt Widgets](https://doc.qt.io/qt-6/qtwidgets-index.html) · [KDE Frameworks](https://develop.kde.org/products/frameworks/)
- OpenAI’s Codex and ChatGPT helped build, test, and document Slimoji. [Codex](https://openai.com/codex/) · [ChatGPT](https://chatgpt.com/)

## License

[GNU General Public License v3.0](LICENSE)
