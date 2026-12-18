set -eu
cd "$(dirname "$0")/.."
python3 checks/mkstubs.py
gcc -std=gnu11 -ffreestanding -fno-strict-aliasing -fshort-wchar -mabi=ms -mno-red-zone -maccumulate-outgoing-args -Os -c checks/ui-test.c -o checks/ui-test.o
gcc checks/ui-driver.c checks/ui-test.o -o checks/ui-run
checks/ui-run
checks/ui-run start
gcc -std=gnu11 -fno-strict-aliasing -fshort-wchar -O2 -fsanitize=address,undefined -c checks/ui-test.c -o checks/test-native.o
sed 's/__attribute__((ms_abi)) //g' checks/ui-driver.c > checks/native-driver.c
gcc -fsanitize=address,undefined checks/native-driver.c checks/test-native.o -o checks/native-run
ASAN_OPTIONS=detect_leaks=${DM_LEAKS:-0}:halt_on_error=1 UBSAN_OPTIONS=halt_on_error=1 checks/native-run

ASAN_OPTIONS=detect_leaks=${DM_LEAKS:-0}:halt_on_error=1 UBSAN_OPTIONS=halt_on_error=1 checks/native-run start
gcc -DCLI_TEST -std=gnu11 -ffreestanding -fno-strict-aliasing -fshort-wchar -mabi=ms -mno-red-zone -maccumulate-outgoing-args -Os -c checks/ui-test.c -o checks/cli-test.o
gcc checks/ui-driver.c checks/cli-test.o -o checks/cli-run
checks/cli-run
