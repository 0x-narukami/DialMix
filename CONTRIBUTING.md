# Contributing to DialMix

[English guide](README.md) · [Русская документация](README.ru.md) · [Security reports](SECURITY.md)

1. Search existing issues. For a bug, include the version, interface, platform, expected behavior and a minimal reproduction. For a feature, describe the use case and alternatives. Remove sensitive information from attachments.
2. Fork the repository, clone your fork and branch from the default branch. For example, run `git switch -c fix/mixer-order`.
3. Keep changes focused. Follow the surrounding C11 and Python style and the repository's EditorConfig. Preserve stable application IDs, stored configuration, shortcut behavior, CSS properties, exit codes and machine-readable output. Keep disk I/O, audio scans and unnecessary repaints out of interactive hot paths.
4. Add a regression test when possible. Run the checks below. Open a pull request describing what you tested and which environments remain untested. Include before-and-after screenshots for visual changes, with example data only.
5. Contribute work that you can distribute under the [MIT license](LICENSE). Record upstream terms and required notices for new dependencies or artwork in [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).

## Development

Follow the [build instructions](README.md#build-from-source) or [инструкции по сборке](README.ru.md#сборка-из-исходников). On Linux use the system Python with PyQt5 and QtSvg, a C11 compiler, Make and the test dependencies. On Windows run the native build in an x64 Visual Studio developer prompt.

```sh
python3 build/locales.py
/usr/bin/python3 tests/repository_test.py
make test
make packages deb appimage source
make check-packages
```

The Linux suite uses temporary profiles, simulated audio sessions, a pseudo-terminal, offscreen Qt and native tests of Windows handlers with simulated system calls. Use a real Windows session for Core Audio, native dialogs, tray behavior and hardware testing. Verify Linux shortcuts under X11 and a portal-capable Wayland session. A clean checkout must build without per-user settings. Use `make assets` to refresh Windows SVG and CSS headers. Keep generated headers and binaries out of commits.

## Translation

Edit [en.json](locales/en.json) and [ru.json](locales/ru.json) as UTF-8. Use one stable key per meaning and retain all named parameters. Use `tr` in Python and `TR` in C. Keep user text, executable names, CSS filenames, commands, IDs and structured output unchanged.

For another locale, copy a catalog into the same directory using a two- or three-letter lowercase code. Set `_language` to the native name and `_langid` to the Windows language identifier. Select an existing `_plural` rule only if it matches the language. Add new rules to both [the Python loader](linux/i18n.py) and [the Windows loader](src/language.h) and update the [validator](build/locales.py) when needed. Check language selectors, CLI help and shortcut labels. Test the smallest window in both themes and switch languages while an edit is pending.

The build rejects duplicate, missing, empty, unused or unknown keys and inconsistent placeholders. English is the runtime fallback. Include the results of `/usr/bin/python3 tests/localization_test.py` in localization pull requests.
