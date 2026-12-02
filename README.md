<h1 align="center">/slɪˈmoʊdʒi/</h1>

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

| Desktop picker | Inline picker |
| :---: | :---: |
| <img src="docs/screenshots/desktop-picker.gif" width="360" alt="The desktop picker updates its emoji suggestions as heart, fire, and rocket are typed"> | <img src="docs/screenshots/inline-picker.gif" width="360" alt="Inline suggestions appear beside the cursor and insert heart, fire, and rocket into a note"> |

## Get started

Slimoji builds from source for **KDE Plasma on Wayland**.

1. With Git installed, clone the repository and run the user installer. On Arch Linux and derivatives, `--install-deps` sets up missing packages and may prompt for sudo.

   ```sh
   git clone https://github.com/jc-tanedo/slimoji.git
   cd slimoji
   ./install.sh --user --install-deps
   ```

   If you already have the dependencies, run `./install.sh --user` for a no-sudo install. On other distributions, use `./install.sh --help` to see the requirements, then run `./install.sh --user`.

2. In **System Settings → Keyboard → Virtual Keyboard**, select **Fcitx 5**. Keep a **Keyboard** layout in your Fcitx input group. Then reload Fcitx from the checkout:

   ```sh
   ./scripts/reload-fcitx.sh
   ```

   This restarts Fcitx through Plasma without logging you out or requiring sudo. If the refresh fails, sign out of Plasma and back in.

3. Launch **Slimoji** from the app launcher to enable the tray icon and global shortcut. Try typing `:rocket` in a regular text field in Kate and press **Enter**.

4. **Optional.** Apply the Slimoji theme to Fcitx’s inline suggestions:

   ```sh
   ./scripts/apply-fcitx-theme.sh
   ```

   This applies **Slimoji Command Menu** to both light and dark modes across Fcitx input methods, including Mozc. To switch themes later, open **Fcitx Configuration → Addons → Classic User Interface**.

## Use Slimoji

- **Insert as you type.** Type `:` and a name, use **↑** or **↓** to select a suggestion, then press **Enter** or **Tab**. Press **Esc** to keep what you typed. Typing an exact shortcut with a closing colon, like `:rocket:`, also inserts it.
- **Search by meaning.** Related keywords work in both pickers. Try `:look` or `:stare` for 👀, `:flame` for 🔥, or `:mind-blown` for 🤯.
- **Search and copy.** Press **Ctrl+Alt+E** while Slimoji is running. It opens inline suggestions in a compatible text field or opens the desktop picker. To open the desktop picker directly, choose **Open Slimoji** from the tray. Press **Enter** on a desktop result to copy it, then paste it where you need it.
- **Save a snippet.** In the desktop picker, choose **My shortcuts → New shortcut**. Name a snippet `sig` and type `:sig:` to insert it later. You can save an emoji alias the same way.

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

Try `:rocket` in Kate first. If it fails there, confirm **Fcitx 5** is selected as Plasma’s virtual keyboard and that your Fcitx input group includes a keyboard layout. Run `./scripts/reload-fcitx.sh` from the checkout to load the addon in the current session.

If it works in Kate but fails in another app, check **Preferences → Inline exclusions** and confirm the app supports Fcitx input. You can always search and copy from the desktop picker.

</details>

## Update or uninstall

To update a user install, quit Slimoji from its tray menu, then run these commands from your checkout. Launch Slimoji again after the refresh succeeds.

```sh
git pull --ff-only
./install.sh --user
./scripts/reload-fcitx.sh
```

To uninstall, quit Slimoji and run `./uninstall.sh --user`. When asked whether to delete your saved snippets, inline preferences, and picker shortcut, press **Enter** to keep them or type **y** to delete them. Use `./uninstall.sh --user --preserve-preferences` to keep them without a prompt. Sign out and back in to unload the addon.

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
