#!/usr/bin/env bash
# Host checks use a disposable /data replacement and never open a game or a sound device.
set -euo pipefail
td=$(cd "$(dirname "$0")/.." && pwd)
base=$(realpath "$1")
fonts=$(realpath "$2")
out=$(realpath -m "$3")
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
cd "$tmp"
cp -R "$base/front" .
mkdir -p td/play-card data/peel/games data/banana
cp "$td"/*.h "$td"/library.cpp td/
cp "$td"/play-card/*.{h,cpp,c} td/play-card/
cp "$td/vendor/NotoSansKR-600.ttf" .
patch -s -d front -p1 < "$td/play-card/front.patch"
sed -i -e "s|/data/|$tmp/data/|g" -e "s|/usr/share/banana/|$fonts/|g" td/*.h td/play-card/lab.h
sed -n '/^static void menu_run(void) {/,/^}/p' front/peel.c > front/menu-loop.inc
flags=(-O0 -ffunction-sections -fdata-sections -Itd/play-card -Itd -Ifront -I"$base/banana/ui" -I/usr/include/libdrm -I/usr/include/freetype2)
if [[ ${SANITIZE:-0} == 1 ]]; then flags+=(-fsanitize=address,undefined -fno-omit-frame-pointer -no-pie); fi
g++ -std=c++17 "${flags[@]}" -Wall -Wextra -c td/play-card/card.cpp -o card.o
gcc -std=gnu11 "${flags[@]}" -I"$base/core/externals/libretro-common/libretro-common/include" -I"$base/zest" \
    -c td/play-card/test-pause.c -o pause.o
g++ "${flags[@]}" -Wl,--gc-sections pause.o card.o -lm -ldl -l:libasound.so.2 -o pause
g++ -std=c++17 "${flags[@]}" -Wl,--gc-sections td/play-card/test-library.cpp card.o \
    "$td/vendor/rom3ds_icon.cpp" "$base/banana/ui/rnds/RndsRaster.cpp" -l:libpng16.so.16 -l:libfreetype.so.6 \
    -lzstd -l:libasound.so.2 -pthread -o library
profile=$(python3 -c 'from functools import reduce;print(reduce(lambda h,b:((h^b)*1099511628211)%(1<<64),b"SD 1  /  Demo.3dsx",14695981039346656037))')
printf 'untouched = value\n' > "data/peel/games/$profile.conf"
./pause "$tmp/data/peel/games/$profile.conf" "$fonts"
./library
mkdir -p "$out"
cp ./*.rgb "$out/"
