#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
sh packaging/build-linux.sh
if ! command -v rpmbuild >/dev/null 2>&1; then exec python3 packaging/rpm_v4.py; fi
python3 packaging/release.py linux
out=$(mktemp -d)
trap 'rm -rf "$out"' EXIT
mkdir -p "$out/SOURCES"
cp dist/DialMix-4.2-Linux-x86_64.tar.gz "$out/SOURCES/"
rpmbuild --define "_topdir $out" -bb packaging/dialmix.spec
cp "$out"/RPMS/x86_64/dialmix-*.rpm dist/dialmix-4.2-1.x86_64.rpm
rpm -qp --qf '%{LICENSE}\n' dist/dialmix-4.2-1.x86_64.rpm | grep -Fx MIT
