# Third-party notices

## Scope of the MIT grant

The [MIT license](LICENSE) covers the original DialMix code, documentation and artwork. Keep the copyright and permission notice in copies and substantial portions. Third-party components retain their own licenses. The distributed packages use separately installed system libraries and programs.

## Linux graphical interface

- **PyQt5 and QtSvg bindings** · Copyright © Riverbank Computing Limited. The open-source distribution uses GPL version 3. Riverbank also offers a commercial license. See [PyQt licensing](https://www.riverbankcomputing.com/software/pyqt/) and the [licensing FAQ](https://www.riverbankcomputing.com/commercial/license-faq).
- **Qt 5 Core, Gui, Widgets, Svg, platform plugins and translations** · Copyright © The Qt Company Ltd. and contributors. The system modules used here are available under LGPLv3, with GPL or commercial options. Check the installed packages for their precise terms, including optional plugins. See [Qt licensing](https://www.qt.io/development/open-source-lgpl-obligations).
- **SIP runtime** · Supplied with the system Python bindings. The Debian 13 PyQt5 SIP package uses BSD-2-Clause. Check the distribution's python3-pyqt5.sip copyright file.

MIT permits combination with GPLv3 code. The resulting combination with open-source PyQt5 must be conveyed under GPLv3-compatible terms that satisfy GPLv3 as a whole. Preserve the MIT notice for the original portions. If you distribute such a combination, provide the GPL text, corresponding source and installation information where required. Installing the bindings separately does not grant an exemption from GPL obligations. Do not describe a bundle containing GPL PyQt5 as MIT-only. For a different distribution model, review Riverbank's commercial terms and the applicable Qt license.

The Linux GUI packages include reference copies of GPLv3 and LGPLv3 in the LICENSES directory. DialMix does not ship copies of PyQt5, SIP, Qt, Qt plugins or Qt translation catalogs. The standalone console does not import Qt. See the [GPL FAQ](https://www.gnu.org/licenses/gpl-faq.html#GPLCompatibleMeans).

## Other system components

| Component | Use | License or distribution terms |
| --- | --- | --- |
| Python 3 and standard library | Linux application, installer and build scripts | [PSF license and notices](https://docs.python.org/3/license.html) |
| ncurses | Terminal via Python curses | [Permissive ncurses license](https://invisible-island.net/ncurses/ncurses-license.html) |
| libX11 and xprop | X11 key handling and window lookup | X.Org permissive licenses, including MIT/X11 |
| PyGObject, GLib and GIO | Optional D-Bus portal integration | LGPL-2.1-or-later for the principal libraries |
| PulseAudio, PipeWire and WirePlumber | External pactl, pw-dump, pw-mon and wpctl commands | PulseAudio is principally LGPL-2.1-or-later with separately licensed parts. PipeWire and WirePlumber are principally MIT |
| swaymsg, hyprctl and kdotool | Optional desktop utilities executed as processes | Supplied by the desktop, with independent upstream terms |
| libarchive | Type 1 AppImage creation and extraction | [BSD-style terms, principally BSD-2-Clause](https://www.libarchive.org/) |
| glibc | Dynamic Linux runtime | LGPL-2.1-or-later with component-specific terms |
| Windows system APIs, Core Audio, GDI+, Shell and Segoe UI | Windows interfaces, audio, drawing and fonts | Provided by Windows under its own terms. No Windows DLLs or font files are redistributed |

The build uses GCC and GNU binutils, LLVM for the optional cross-build, or the Microsoft C toolchain and SDK for a native Windows build. Build tools are outside the application archive. Review runtime redistributable terms when changing toolchains. Distribution license records are available in /usr/share/doc on Debian systems and through rpm -q --licensefiles on RPM systems.

## Resources

The stock DialMix mark, the toolbar SVG paths, their compiled representations, the two CSS themes and the language catalogs come from the DialMix project. No third-party icon pack, font files, personal application icons or captured user data are included. Desktop icons are resolved at runtime. Screenshots use example audio sessions and project artwork. Third-party names refer to their respective products and imply no endorsement.

Downstream packagers who add fonts, icons, plugins or other binaries must check those additions and preserve their upstream notices.
