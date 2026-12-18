#!/usr/bin/env bash
# Host checks use a disposable /data replacement and never open a game or a sound device.
set -euo pipefail
unset PEEL_KEYBOARD_PREF
td=$(cd "$(dirname "$0")/.." && pwd)
base=$(realpath "$1")
# The state slot header is shared by the C frontend and C++ library.
export CPATH="$base/core/externals/xxHash${CPATH:+:$CPATH}"
fonts=$(realpath "$2")
out=$(realpath -m "$3")
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
cd "$tmp"
mkdir front
cp -R "$base/front/." front
mkdir -p td/r25.2/cia td/r29
cp "$td/r29/shared-font.h" "$td/r29/test-font.h" td/r29/
cp "$td/r25.2/cia/peel_api.h" td/r25.2/cia/
mkdir -p td/play-card td/state data/peel/games data/peel/states/r24u data/banana
cp "$td/state/slots.h" td/state/
cp "$td"/*.h "$td"/library.cpp td/
cp "$td"/play-card/*.{h,cpp,c} td/play-card/
# peel.c includes ../ach/ach-front.h. The engine itself is not linked into these tests.
mkdir -p ach/engine/include
cp "$td"/ach/*.h ach/
cp -R "$td/ach/engine/include/peel" ach/engine/include/
gcc -std=gnu11 -Wall -Wextra -Werror td/play-card/test-renderer.c -o test-renderer
./test-renderer
cp "$td/vendor/NotoSansKR-600.ttf" .
sed "s|/data/|$tmp/data/|g" "$td/manage.py" > manage.py
mkdir vendor runtime
cp "$td/vendor/pinyin.bin" "$td/vendor/opendsp.cdc" "$td/whats-new.tsv" runtime/
cp "$td/vendor/qrcodegen.py" vendor/
# A tag-specific preview fixture. The second response is deliberately malformed.
# The achievement set row gets the line in ach-reply. Without that file there is no connection.
cat > update.py <<'PY'
from pathlib import Path
import sys
if sys.argv[1] == "ach-set":
    assert sys.argv[2:] == ["0004000000123400"]
    reply = Path("ach-reply")
    sys.stdout.buffer.write(reply.read_bytes() if reply.exists() else b"error network\n")
    sys.exit()
assert sys.argv[1] == "notes"
if sys.argv[2] == "v0.2.8":
    data = Path("runtime/whats-new.tsv").read_text()
    print("v0.2.8", data.split("\n",1)[1], sep="\n", end="")
else:
    print("restart")
PY
echo 0.1.5-dev > VERSION
printf '%s\n' 'State load result=0 1.59s RSS=124000 -> 141000 KiB' 'maxrss 498 MB' 'clean exit' >data/peel/last.log
patch -s -d front -p1 < "$td/play-card/front.patch"
# Keep the displayed license directory literal in Credits screenshots.
sed -i -e "/runtime\/licenses/!s|/data/|$tmp/data/|g" -e "s|/usr/share/banana/|$fonts/|g" td/*.h td/state/slots.h td/play-card/lab.h td/play-card/learning.h td/play-card/stick-calibration.h
sed -i "s|/data/peel/states|$tmp/data/peel/states|g" front/peel.c
sed -n '/^static void menu_run(void) {/,/^}/p' front/peel.c > front/menu-loop.inc
sed -n '/^static void keyboard_run(void) {/,/^}/p' td/play-card/keyboard-ui.h > front/keyboard-loop.inc
mkdir -p ui/src
cp "$base"/banana/ui/src/{kms.h,kms.cpp,colors.h} ui/src/
sed -i 's/\r$//' ui/src/kms.{h,cpp}
patch --fuzz=0 -s -d ui/src -p1 < "$td/play-card/panel-reset.patch"
flags=(-Iui -O0 -ffunction-sections -fdata-sections -Itd/play-card -Itd -Ifront -I"$base/banana/ui" -I/usr/include/libdrm -I/usr/include/freetype2)
if [[ ${SANITIZE:-0} == 1 ]]; then flags+=(-fsanitize=address,undefined -fno-omit-frame-pointer -no-pie); fi
g++ -std=c++17 "${flags[@]}" -I"$base/core/externals" -Wall -Wextra -c td/play-card/rooms.cpp -o rooms.o
g++ -std=c++17 "${flags[@]}" -Wall -Wextra -c td/play-card/card.cpp -o card.o
g++ -std=c++20 "${flags[@]}" -I"$base/core/src" -I"$base/core/externals/fmt/include" -Wall -Wextra -c td/play-card/test-keyboard-fixture.cpp -o keyboard.o
gcc -std=gnu11 "${flags[@]}" -I"$base/core/externals/libretro-common/libretro-common/include" -I"$base/zest" \
    -c td/play-card/test-pause.c -o pause.o
g++ -std=c++20 -O2 -Wall -Wextra -I"$base/core/src" -I"$base/core/externals/fmt/include" td/play-card/test-ime-memory.cpp -ldl -o memory-test
./memory-test
g++ "${flags[@]}" -Wl,--gc-sections pause.o card.o rooms.o keyboard.o -lm -ldl -l:libasound.so.2 -l:libpng16.so.16 -o pause
g++ -std=c++17 "${flags[@]}" -Wl,--gc-sections td/play-card/test-library.cpp card.o keyboard.o -ldl \
    "$td/vendor/rom3ds_icon.cpp" "$base/banana/ui/rnds/RndsRaster.cpp" -l:libpng16.so.16 -l:libfreetype.so.6 \
    -lzstd -l:libasound.so.2 -pthread -o library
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
sed -n '/^# Only undo the last Peel/,/^fi$/p' "$td/run-peel" | sed 's|/sys/class/backlight|lights|g' | sh -eu
test "$(cat lights/backlight1/brightness)" = 1000
test "$(cat lights/backlight0/brightness)" = 400
test ! -e "$PEEL_LIGHT_RESTORE"
echo 'PASS supervisor restores only panels still at the Peel level'
if [[ -n ${PEEL_TEST_ICON:-} ]]; then cp "$PEEL_TEST_ICON" icon.png; fi
./library
mkdir -p "$out"
cp ./*.rgb "$out/"
