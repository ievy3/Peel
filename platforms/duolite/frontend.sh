#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Run inside the Linux directory created by stage.py.
set -euo pipefail
export PATH=/usr/local/bin:/usr/bin:/bin LC_ALL=C
here=$(cd "$(dirname "$0")" && pwd)
export CPATH=$PWD/core/externals/xxHash
export PKG_CONFIG_LIBDIR=/usr/lib/aarch64-linux-gnu/pkgconfig
read -ra ui <<<"$(pkg-config --cflags --libs freetype2 libdrm libpng)"
cpu=(-DPEEL_PLATFORM_CONFIG='"platform.h"'
     -I"$here" -march=armv8-a -mtune=cortex-a73 -mno-outline-atomics)
cxx=(aarch64-linux-gnu-g++ "${cpu[@]}" -Os -Wall -Wextra)
if [[ ${1:-all} != game ]]; then
    "${cxx[@]}" -std=c++20 -Icore/src -Icore/externals/fmt/include -c standalone/play-card/keyboard.cpp -o build/keyboard.o
    "${cxx[@]}" -std=c++17 -s -Ibanana/ui standalone/library.cpp build/keyboard.o standalone/vendor/rom3ds_icon.cpp \
        banana/ui/src/{kms,colors,input}.cpp banana/ui/rnds/RndsRaster.cpp "${ui[@]}" -L/usr/lib/aarch64-linux-gnu \
        -l:libzstd.a -lasound -pthread -ldl -o build/library
    aarch64-linux-gnu-gcc "${cpu[@]}" -O2 -Wall -s -Istandalone/include standalone/r25.2/cia/peel-cia.c -o build/peel-cia
    cp standalone/vendor/NotoSansKR-600.ttf standalone/assets/files/{logo,icon}.png build/
fi
if [[ ${1:-all} == library ]]; then exit 0; fi
"${cxx[@]}" -std=c++17 -c standalone/play-card/card.cpp -o build/card.o
"${cxx[@]}" -std=c++17 -Icore/externals -c standalone/play-card/rooms.cpp -o build/rooms.o
# Achievements: the engine from Peel-Achievements over the offline runtime of rcheevos.
a=standalone/ach; r=$a/rcheevos; mkdir -p build/ach
for src in $r/src/rcheevos/*.c $r/src/rc_compat.c $r/src/rc_util.c $r/src/rhash/md5.c; do
    aarch64-linux-gnu-gcc "${cpu[@]}" -Os -w -I$r/include -c "$src" -o "build/ach/$(basename "$src" .c).o"
done
aarch64-linux-gnu-gcc "${cpu[@]}" -Os -Wall -Wextra -I$r/include -I$r/src/rcheevos -c $a/engine/src/trigger_check.c -o build/ach/trigger_check.o
for file in achievements achievements_c; do
    "${cxx[@]}" -std=c++17 -I$a/engine/include -I$r/include -I$a/shim -Icore/externals/json -c $a/engine/src/$file.cpp -o build/ach/$file.o
done
aarch64-linux-gnu-gcc "${cpu[@]}" -O2 -Wall -s -o build/peel front/peel.c zest/light/framegen.c "$here/duo-gl.c" \
    build/{card,rooms,keyboard}.o build/ach/*.o -Istandalone/play-card -Izest -Ibuild/zest \
    -Icore/externals/libretro-common/libretro-common/include -isystem mesa/include -isystem /usr/include \
    -isystem /usr/include/libdrm -isystem /usr/include/freetype2 -L/usr/lib/aarch64-linux-gnu \
    -L"${GLES_LIBDIR:-/usr/lib/aarch64-linux-gnu}" -Wl,--allow-shlib-undefined \
    -Wl,--export-dynamic-symbol=peel_vk_scanout_acquire_v2,--export-dynamic-symbol=peel_vk_scanout_submit_v2 \
    -Wl,--export-dynamic-symbol=peel_pick_mii_v1,--export-dynamic-symbol=peel_vk_overlay_v1,--export-dynamic-symbol=peel_vk_failed_v1 \
    -l:libGLESv2.so.2 -l:libpng16.so.16 -ldrm -lasound -ldl -lm -lpthread -lstdc++
