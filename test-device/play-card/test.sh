#!/usr/bin/env bash
# Host checks use a disposable /data replacement and never open a game or a sound device.
set -euo pipefail
unset PEEL_KEYBOARD_PREF
td=$(cd "$(dirname "$0")/.." && pwd)
. "$td/sources.sh"
base=$(realpath "$1")
# The state slot header is shared by the C frontend and C++ library.
export CPATH="$base/core/externals/xxHash${CPATH:+:$CPATH}"
fonts=$(realpath "$2")
out=$(realpath -m "$3")
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
cd "$tmp"
stage_app "$tmp/td"
mv td/front front
mkdir platforms
cp -R "$td/../platforms/rgds" platforms/
# An assembled handheld tree has no Android app.
android=0
if [[ -d $td/../platforms/android ]]; then android=1; cp -R "$td/../platforms/android" platforms/; fi
mkdir -p data/peel/games data/peel/states/r24u data/banana
gcc -std=gnu11 -Wall -Wextra -Werror td/play-card/test-renderer.c -o test-renderer
./test-renderer
gcc -std=gnu11 -Wall -Wextra -Werror td/play-card/test-idle.c -o test-idle
./test-idle
gcc -std=gnu11 -Wall -Wextra -Werror td/play-card/test-log.c -pthread -o test-log
./test-log "$tmp/card.fifo"
cp "td/vendor/NotoSansKR-600.ttf" .
sed "s|/data/|$tmp/data/|g" td/manage.py > manage.py
mkdir vendor runtime
cp "td/vendor/pinyin.bin" "td/vendor/opendsp.cdc" "$td/whats-new.tsv" runtime/
cp "td/vendor/qrcodegen.py" vendor/
# Invented names only. test-library copies it to runtime/cheats.db for the Built-in tab checks.
if [[ -f $td/../cheats/tools/fixtures/mini.db ]]; then cp "$td/../cheats/tools/fixtures/mini.db" cheats-fixture.db; fi
# A tag-specific preview fixture. The second response is deliberately malformed.
cat > update.py <<'PY'
from pathlib import Path
import sys
assert sys.argv[1] == "notes"
data = Path("runtime/whats-new.tsv").read_text()
if sys.argv[2] == data.splitlines()[0]:
    print(data, end="")
else:
    print("restart")
PY
echo 0.1.5-dev > VERSION
printf '%s\n' 'State load result=0 1.59s RSS=124000 -> 141000 KiB' 'maxrss 498 MB' 'clean exit' >data/peel/last.log
# Keep the displayed license directory literal in Credits screenshots.
sed -i -e "/runtime\/licenses/!s|\"/data/|\"$tmp/data/|g" -e "s|/usr/share/banana/|$fonts/|g" td/*.h platforms/rgds/platform.h td/state/slots.h td/play-card/lab.h td/play-card/learning.h td/play-card/stick-calibration.h td/play-card/mii-profiles.h
sed -i "s|/run/sd2/|$tmp/mock-sd/|g" td/play-card/mii-profiles.h manage.py
sed -i "s|/data/peel/states|$tmp/data/peel/states|g" front/peel.c
sed -n '/^static void menu_run(void) {/,/^}/p' front/peel.c > front/menu-loop.inc
sed -n '/^static void keyboard_run(void) {/,/^}/p' td/play-card/keyboard-ui.h > front/keyboard-loop.inc
mkdir -p ui/src
cp "$base"/banana/ui/src/{kms.h,kms.cpp,colors.h} ui/src/
sed -i 's/\r$//' ui/src/kms.{h,cpp}
patch --fuzz=0 -s -d ui/src -p1 < td/play-card/panel-reset.patch
flags=(-Iui -O0 -ffunction-sections -fdata-sections -Itd/play-card -Itd -Ifront -Iplatforms/rgds -I"$base/banana/ui" -I/usr/include/libdrm -I/usr/include/freetype2)
if [[ ${SANITIZE:-0} == 1 ]]; then flags+=(-fsanitize=address,undefined -fno-omit-frame-pointer -no-pie); fi
g++ -std=c++17 "${flags[@]}" -I"$base/core/externals" -Wall -Wextra -c td/play-card/rooms.cpp -o rooms.o
g++ -std=c++17 "${flags[@]}" -Wall -Wextra -c td/play-card/card.cpp -o card.o
g++ -std=c++20 "${flags[@]}" -I"$base/core/src" -I"$base/core/externals/fmt/include" -Wall -Wextra -c td/play-card/test-keyboard-fixture.cpp -o keyboard.o
gcc -std=gnu11 "${flags[@]}" -I"$base/core/externals/libretro-common/libretro-common/include" -I"$base/zest" \
    -c td/play-card/test-pause.c -o pause.o
g++ -std=c++20 -O2 -Wall -Wextra -I"$base/core/src" -I"$base/core/externals/fmt/include" td/play-card/test-ime-memory.cpp -ldl -o memory-test
./memory-test
mkdir -p data/peel/mii
g++ -std=c++20 "${flags[@]}" -Wl,--gc-sections td/play-card/test-mii.cpp keyboard.o -ldl -o test-mii
./test-mii
g++ "${flags[@]}" -Wl,--gc-sections pause.o card.o rooms.o keyboard.o -lm -ldl -l:libasound.so.2 -l:libpng16.so.16 -o pause
if [[ $android == 1 ]]; then
gcc -std=gnu11 "${flags[@]}" -DPEEL_BACKGROUND_SAVE -I"$base/core/externals/libretro-common/libretro-common/include" -I"$base/zest" \
    -c td/play-card/test-pause.c -o pause-background.o
g++ "${flags[@]}" -Wl,--gc-sections pause-background.o card.o rooms.o keyboard.o -lm -ldl -l:libasound.so.2 -l:libpng16.so.16 -o pause-background
./pause-background
g++ -std=c++20 -O2 -Wall -Wextra -Werror -Iplatforms/android/host platforms/android/test/test-motion.cpp -o test-motion
./test-motion
else echo "SKIP Android checks: no platforms/android in this tree"; fi
g++ -std=c++17 "${flags[@]}" -Wl,--gc-sections td/play-card/test-library.cpp card.o keyboard.o -ldl \
    "td/vendor/rom3ds_icon.cpp" "$base/banana/ui/rnds/RndsRaster.cpp" -l:libpng16.so.16 -l:libfreetype.so.6 \
    -lzstd -l:libasound.so.2 -pthread -o library
if [[ $android == 1 ]]; then
sed -i "s|\"/storage/emulated/0/Peel|\"$tmp/android-data|g" platforms/android/platform.h
mkdir -p android-ui/src
sed 's/\r$//' platforms/android/host/src-kms.h > android-ui/src/kms.h
g++ -std=c++17 -Iandroid-ui "${flags[@]}" -DPEEL_PLATFORM_CONFIG='"platforms/android/platform.h"' -I. -Iplatforms/android -Wl,--gc-sections \
    td/play-card/test-android.cpp card.o keyboard.o -ldl "td/vendor/rom3ds_icon.cpp" "$base/banana/ui/rnds/RndsRaster.cpp" \
    -l:libpng16.so.16 -l:libfreetype.so.6 -lzstd -l:libasound.so.2 -pthread -o library-android
fi
g++ -std=c++20 -O2 "$td/state/test-slots.cpp" -lzstd -o test-slots
./test-slots
profile=$(python3 -c 'from functools import reduce;print(reduce(lambda h,b:((h^b)*1099511628211)%(1<<64),b"SD 1  /  Demo.3dsx",14695981039346656037))')
printf 'untouched = value\n' > "data/peel/games/$profile.conf"
mkdir -p lights/backlight{0,1}
echo 1666 > lights/backlight1/max_brightness
echo 1000 > lights/backlight1/brightness
echo 1000 > lights/backlight0/max_brightness
echo 300 > lights/backlight0/brightness
export PEEL_LIGHT_RESTORE="$tmp/levels"
./pause "$tmp/data/peel/games/$profile.conf" "$fonts"
# An external brightness change on the bottom screen must win on exit.
echo 400 > lights/backlight0/brightness
sed -n '/^# Only undo the last Peel/,/^fi$/p' td/run-peel | sed 's|/sys/class/backlight|lights|g' | sh -eu
test "$(cat lights/backlight1/brightness)" = 1000
test "$(cat lights/backlight0/brightness)" = 400
test ! -e "$PEEL_LIGHT_RESTORE"
echo 'PASS supervisor restores only panels still at the Peel level'
if [[ -n ${PEEL_TEST_ICON:-} ]]; then cp "$PEEL_TEST_ICON" icon.png; fi
./library
if [[ $android == 1 ]]; then (mkdir android; cd android; ln -s ../NotoSansKR-600.ttf ../runtime .; ../library-android; mv ./*.rgb ..); fi
mkdir -p "$out"
cp ./*.rgb "$out/"
