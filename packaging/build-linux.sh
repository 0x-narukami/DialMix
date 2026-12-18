#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
cc -std=c11 -O2 -fvisibility=hidden -Wall -Wextra -Werror -fPIC -shared -Wl,-z,relro,-z,now,-s -o linux/libdialmix.so linux/native.c
mkdir -p linux/icons
cp src/icons/*.svg linux/icons/
cp style.css dark.css linux/
chmod 755 linux/dialmix linux/dialmix-gui
