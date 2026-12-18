**English** · [Русский](README.ru.md)

# <img src="linux/dialmix.png" width="46" alt="DialMix icon"> DialMix

[![Version 4.2](assets/version.svg)](CHANGELOG.md) ![Windows and Linux](assets/platforms.svg) [![MIT License](assets/license.svg)](LICENSE)

DialMix is a lightweight app for Windows and Linux. Control **one app’s volume** with a keyboard dial, hotkeys, your mouse or a terminal. Turn down music during a call while keeping the other participants at the same volume. Switch the dial to your browser with a shortcut, even when another window has focus.

[Download from GitHub Releases](../../releases) · [Install](#installation) · [Terminal](#terminal) · [Build](#build-from-source) · [Release notes](docs/releases/4.2.en.md)

| Light theme | Dark theme |
| --- | --- |
| ![Main window in the light theme](docs/screenshots/home-light-en.png) | ![Main window in the dark theme](docs/screenshots/home-dark-en.png) |

## First use

1. Start playback in the app you want to control. Open DialMix and select it under **Audio Mixer Apps**. The selection takes effect immediately. The folder button lets you choose an executable before it plays audio.
2. Turn the volume dial or drag the slider. The level follows the app’s system mixer session. The speaker button toggles mute. The minus and plus buttons change the level by the configured step.
3. **Pause** suspends dial control without changing the app’s volume. Manual controls remain available. Resume to route volume keys back to the selected app.
4. Open **Settings → General** to choose a step of 1–10 percentage points, show volume in the tray, enable login startup or switch languages. Language changes are saved immediately. New profiles use Russian on Russian-language systems and English elsewhere. Earlier profiles default to Russian.
5. Where a system tray is available, closing the window keeps the dial active. Click the tray icon to reopen DialMix or use its context menu to pause or exit.

## Controls and appearance

| Control | How it works |
| --- | --- |
| Hotkeys | Click the keyboard button, pick an app or Pause, record a shortcut and save. Try F8 for music and F9 for a browser. |
| Automatic order | Recently focused apps move up when the desktop exposes the active process. Switching focus alone does not change the selected target. |
| Manual order | In General, select Manual. Drag the grip on a mixer row, or edit the number and click outside the field or press Enter. Esc cancels an edit. |
| App Icons | Search for an app, choose an image and set square, rounded, custom or inherited corners. Apply the result or restore the original icon. |
| Appearance | Switch themes, change the name and icon of DialMix, choose default icon corners and adjust the main window and tray popup sizes and radii. Use Apply to save drafts. |
| CSS | Open the active theme with the pencil, edit it and choose Reload CSS. The built-in theme leaves your file intact. Saved dimensions override CSS. |

The editor expects UTF-8 files up to 64 KiB. Start with [style.css](style.css) or [dark.css](dark.css). DialMix supports the selectors and properties in those files, including opacity, colors, button corners and slider styling. It implements a small subset of CSS.

<details>
<summary>Desktop screenshots · Linux</summary>

| Mixer and manual order | General |
| --- | --- |
| ![Mixer](docs/screenshots/mixer-en.png) | ![General](docs/screenshots/general-en.png) |
| **Appearance** | **Window sizes** |
| ![Appearance](docs/screenshots/look-en.png) | ![Windows](docs/screenshots/windows-en.png) |
| **App icons** | **Individual icon** |
| ![App icon library](docs/screenshots/library-en.png) | ![Icon corners](docs/screenshots/picture-en.png) |
| **Settings** | **Hotkeys** |
| ![Settings](docs/screenshots/settings-en.png) | ![Hotkeys](docs/screenshots/keys-en.png) |

Captured from the Linux Qt application with example audio sessions and project icons. The Windows application uses native rendering. See [capture details](docs/screenshots.md).

</details>

## Requirements

| Platform | Requirements |
| --- | --- |
| Windows x64 | Targets Windows 10 and 11 with Core Audio. Uses Win32 and GDI+. A native Windows hardware test is still needed. No separate Python or Qt installation for released Windows binaries. |
| Linux x86-64 | System `/usr/bin/python3` 3.10+, UTF-8 and a compatible glibc. Package tests use Debian 13. Other distributions need equivalent dependencies. The release binaries have no established minimum glibc version. Rebuild locally on older systems. |
| Linux audio | PulseAudio or pipewire-pulse via `pactl`, or native PipeWire via `pw-dump` and WirePlumber’s `wpctl`. `pw-mon` supports change notifications. |
| Linux desktop | Qt 5.15, PyQt5 and QtSvg. Install Qt translations for Russian standard dialogs. X11 uses libX11 and optionally xprop. Wayland global shortcuts need PyGObject, a running portal and a compatible desktop. |
| Terminal | Windows Terminal is recommended on Windows. Linux uses Python curses and a UTF-8 terminal. The console runs without Qt. |

The dial is optional. A keyboard such as the 8BitDo Retro Mechanical Keyboard must send standard volume up/down events. DialMix handles those events from all keyboards. A dial that changes an amplifier directly or uses a proprietary protocol may bypass the application.

## Installation

Choose an asset from [Releases](../../releases). Compare its SHA-256 digest with `SHA256SUMS.txt`. For example, run `Get-FileHash .\DialMix-4.2-Windows-x64.zip -Algorithm SHA256` or `sha256sum dialmix_4.2-1_amd64.deb`.

### Windows

- Run `DialMix-4.2-Setup-x64.exe` to install both interfaces in `%LOCALAPPDATA%\Programs\DialMix` for your user. Open the folder when prompted. The installer creates no shortcuts or uninstall entry.
- For a portable copy, extract `DialMix-4.2-Windows-x64.zip`. Launch `DialMix.exe` for the GUI or `.\console\dialmix.exe` in PowerShell for the terminal. The console-only archive places `dialmix.exe` at its root.
- Before updating, exit from the tray and stop any listener with `dialmix stop`. Keep your CSS files when replacing a portable build. The installer preserves themes already in its destination. Windows builds are unsigned.

### Linux

For Debian-based desktops using PulseAudio or pipewire-pulse, install the runtime dependencies for archive builds. The DEB declares its own dependencies.

```sh
sudo apt install python3 python3-pyqt5 python3-pyqt5.qtsvg qttranslations5-l10n python3-gi x11-utils qtwayland5 pulseaudio-utils
```

For native PipeWire use `pipewire-bin` and `wireplumber`. Choose **one** installation method.

```sh
# Debian package
sudo apt install ./dialmix_4.2-1_amd64.deb
dialmix-gui
dialmix list
```

```sh
# Fedora-compatible RPM, when available
sudo dnf install ./dialmix-4.2-1.x86_64.rpm
dialmix-gui
```

```sh
# Type 1 AppImage, requires libarchive.so.13 and the system dependencies above
chmod +x DialMix-4.2-x86_64.AppImage
./DialMix-4.2-x86_64.AppImage
./DialMix-4.2-x86_64.AppImage --terminal list
```

```sh
# Standalone folder with both interfaces
tar -xzf DialMix-4.2-Linux-x86_64.tar.gz
cd DialMix-4.2
./dialmix-gui
./dialmix list
# Optional user installation with launchers in ~/.local/bin
./install.py
```

```sh
# Terminal only
tar -xzf DialMix-4.2-Console-Linux-x86_64.tar.gz
cd DialMix-console-4.2
./dialmix
```

Keep the extracted directory together. Run `~/.local/lib/dialmix/install.py --remove` to remove the user installation. Disable login startup before moving or removing an installation.

### Profile locations

| Windows | Linux with default XDG paths |
| --- | --- |
| `HKCU\Software\DialMix` | `~/.config/dialmix/state.json` |
| CSS next to the desktop EXE | `~/.config/dialmix/style.css` and `dark.css` |
| `%LOCALAPPDATA%\DialMix\Icons` | `~/.local/share/dialmix/icons` |

## Terminal

Below, `dialmix` means the terminal executable on your PATH. Substitute `.\console\dialmix.exe` in the Windows portable folder, or `./dialmix` in an extracted Linux folder. Both interfaces share the user profile on the same OS.

Run `dialmix` with no arguments to start the TUI. Use the English keyboard layout for letter shortcuts.

![DialMix terminal with sample playback streams](docs/screenshots/terminal-en.png)

| Key | Action |
| --- | --- |
| ↑ / ↓, PgUp / PgDn | Move the highlight or change pages |
| Enter | Select the highlighted app |
| ← / → | Adjust the selected app by one step |
| M / P / R | Toggle mute, pause control, refresh the list |
| [ / ] / N | In manual order, move up, move down or enter a position |
| S / H / Q | Settings, help, quit |
| S then L / A | Switch language or toggle ordering |
| S then + / − | Increase or decrease the volume step |
| S then B / K | Bind Pause or the highlighted app. Submit an empty shortcut to remove it. |
| S then D | Reset control settings after typing `yes` |
| Esc | Cancel editing, leave a menu or exit the main screen |

### Command examples

Replace `Music Player` with a name returned by `list`. If names collide, use the quoted `@ID` from that list. IDs are platform-specific.

```sh
dialmix list
dialmix select "Music Player"
dialmix status
dialmix volume 50
dialmix volume +5
dialmix volume -5
dialmix mute
dialmix unmute
dialmix toggle-mute
dialmix pause
dialmix step 3
dialmix order manual
dialmix move "Music Player" 1
dialmix bind "Music Player" F8
dialmix keys
dialmix unbind "Music Player"
dialmix language
dialmix language en
dialmix --lang ru help
dialmix help
```

`language ru` and `language en` save the preference. `--lang` affects only that invocation. Redirected output preserves the existing field names and tabular format. `--human` forces localized output in a pipe. Linux also supports `dialmix --json list`, `dialmix --json status` and the `up` and `down` commands for desktop bindings.

One-shot commands exit immediately. To keep the dial active, leave the GUI or TUI running, run `dialmix listen` in the foreground, or use `dialmix start` and `dialmix stop` for the background listener.

## Build from source

Copy the HTTPS clone URL from **Code** on GitHub. From a shell with Git, set `REPO_URL` to that address. You may also extract the source archive and enter the directory with the Makefile.

```sh
git clone "$REPO_URL" DialMix
cd DialMix
```

### Native Windows build

Install Visual Studio 2022 with Desktop development with C++, the Windows SDK and Python 3.10+ on PATH. In an **x64 Native Tools Command Prompt**, from the repository root, run the following.

```bat
call src\build.cmd
python packaging\release.py msvc
```

This builds the C11 desktop program, console and setup program under `src` and writes the distributable files to `dist`. Run `src\console\dialmix.exe --lang en help` as a smoke test.

### Linux build and tests

Install the runtime dependencies above. The native C11 library supplies shared control logic. Python provides the Qt GUI, TUI and CLI. On Debian 13, use the following development packages.

```sh
sudo apt install build-essential dpkg-dev python3-yaml python3-markdown-it libarchive13t64 unzip rpm
make linux
./linux/dialmix-gui
./linux/dialmix version
python3 build/locales.py
/usr/bin/python3 tests/repository_test.py
make test
make packages deb appimage source
make check-packages
make rpm
```

The tests use isolated profiles and simulated audio devices. `make rpm` uses rpmbuild when available. Minimal build hosts use an unsigned RPM v4 writer for the same application files. The optional Windows cross-build, `make windows`, requires GCC targeting x86-64, GNU binutils with i386pep and `libLLVM.so.19.1`. After both platform builds, run `make bundle` for a combined local archive. To prepare individual assets in an empty directory, run `python3 packaging/publish.py dist release --tag v4.2.0`. See the [build workflow](.github/workflows/build.yml).

## Known limitations

- An app may only create a playback stream when it starts playing. Apps sharing one identity can be grouped. Windows can skip protected processes and lists up to 64 apps. Windows supports 24 app bindings plus Pause.
- Windows accepts single keys and two-key combinations. When pairing two ordinary keys, the first can reach the foreground app. Linux accepts one key or one modifier plus a key. Other software may reserve the same shortcut.
- Wayland restricts global key capture and active-window lookup. The GUI requests shortcuts through the desktop portal. Window tracking depends on Hyprland, Sway or kdotool support. If unavailable, use manual order and assign terminal commands in desktop settings. X11 may already have the media keys bound.
- Without a tray, closing the Linux GUI exits. If events are unavailable DialMix polls the mixer. Keep the same backend across processes. On Linux set `DIALMIX_BACKEND=pulse` or `DIALMIX_BACKEND=pipewire` to override automatic detection.
- Appearance, icon editing and tray controls belong to the desktop interface. Terminal controls are designed for audio, order, shortcuts and scripting.

## Contributing

Use [Issues](../../issues/new/choose) for bugs and proposals. See the [contribution guide](CONTRIBUTING.md) for patches, translation rules and pull requests. Report vulnerabilities through the [security policy](SECURITY.md). See the [changelog](CHANGELOG.md) for earlier releases.

## Authors

1. **ChatGPT (OpenAI)** — development, architecture design, optimization and technical implementation.
2. **narukami** — original idea, project ownership, feature design and ongoing development.

## License

Copyright © 2026 narukami. DialMix is released under the [MIT License](LICENSE). External dependencies retain their own licenses. In particular, open-source PyQt5 uses GPLv3. See [third-party notices](THIRD_PARTY_NOTICES.md) before redistributing a combined Linux GUI.
