.PHONY: assets locales linux windows packages deb rpm appimage source test check-win check-packages bundle
assets:
	python3 build/assets.py
locales:
	python3 build/locales.py
linux: locales
	sh packaging/build-linux.sh
windows: assets locales
	python3 build/package.py
	python3 build/verify.py
	python3 build/verify.py console
	python3 build/verify.py setup
	python3 packaging/release.py windows
packages: linux
	python3 packaging/release.py linux
deb: linux
	python3 packaging/release.py deb
appimage: linux
	python3 packaging/AppImage.py
rpm:
	sh packaging/build-rpm.sh
source: locales
	python3 packaging/release.py source
check-win: assets locales
	gcc -O2 -fno-strict-aliasing -fshort-wchar src/tests.c -o build/audio-test
	build/audio-test
	gcc -O2 -Wall -Wextra -Werror -Isrc tests/order_property.c -o build/order-test
	build/order-test
	gcc -O2 -ffunction-sections -Wl,--gc-sections -fshort-wchar tests/setup_test.c -o build/setup-test
	build/setup-test
	sh src/checks/test.sh
test: linux check-win
	/usr/bin/python3 tests/linux_test.py
	/usr/bin/python3 tests/desktop_test.py
	/usr/bin/python3 tests/regressions.py
	/usr/bin/python3 tests/localization_test.py
check-packages:
	/usr/bin/python3 tests/rpm_test.py
	/usr/bin/python3 tests/packages.py
bundle:
	python3 packaging/bundle.py
