#!/usr/bin/env bash
# Build only the two app frontends. The core and the driver belong to the caller.
set -euo pipefail
td=$(cd "$(dirname "$0")/.." && pwd)
base=$(realpath "${1:?extracted v0.1.4 source directory}")
# The state slot header is shared by the C frontend and C++ library.
export CPATH="$base/core/externals/xxHash${CPATH:+:$CPATH}"
mesa=$(realpath "${2:?Mesa sources}")
libs=$(realpath "${3:?target Mesa libraries}")
out=$(realpath -m "${4:?new output directory}")
includes=${TARGET_INCLUDE:-/usr/include}
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
(cd "$base/front"; sha256sum -c "$base/r22/front-after.sha256")
mkdir "$tmp/front"
cp -R "$base/front/." "$tmp/front"
patch -s -d "$tmp/front" -p1 < "$td/play-card/front.patch"
cd "$tmp"
ln -s "$base/core" core
ln -s "$base/zest" zest
# Mark synthesized stick presses separately from physical D-pad events.
mkdir banana
cp -R "$base/banana/ui" banana/
sed -i 's/\r$//' banana/ui/src/input.cpp
patch -s -d banana/ui/src -p1 < "$td/play-card/stick-input.patch"
sed -i 's/\r$//' banana/ui/src/kms.{h,cpp}
patch --fuzz=0 -s -d banana/ui/src -p1 < "$td/play-card/panel-reset.patch"
ln -s "$td" standalone
mkdir -p build/zest
for src in zest/light/*.comp; do
    file=$(basename "$src" .comp)
    python3 -c 'import json,pathlib,sys; print(json.dumps(pathlib.Path(sys.argv[1]).read_text()))' "$src" > "build/zest/$file.inc"
done
aarch64-linux-gnu-g++ -std=c++17 -Os -mcpu=cortex-a55 -Wall -Wextra -c "$td/play-card/card.cpp" -o build/card.o
aarch64-linux-gnu-g++ -std=c++20 -Os -mcpu=cortex-a55 -Wall -Wextra -Icore/src -Icore/externals/fmt/include -c "$td/play-card/keyboard.cpp" -o build/keyboard.o
aarch64-linux-gnu-g++ -std=c++17 -Os -mcpu=cortex-a55 -Icore/externals -Wall -Wextra -c "$td/play-card/rooms.cpp" -o build/rooms.o
# Achievements: the engine from Peel-3DS-Achievements over the offline runtime of rcheevos.
mkdir build/ach
for src in "$td"/ach/rcheevos/src/rcheevos/*.c "$td"/ach/rcheevos/src/rc_compat.c "$td"/ach/rcheevos/src/rc_util.c "$td"/ach/rcheevos/src/rhash/md5.c; do
    aarch64-linux-gnu-gcc -Os -mcpu=cortex-a55 -w -I"$td/ach/rcheevos/include" -c "$src" -o "build/ach/$(basename "$src" .c).o"
done
aarch64-linux-gnu-gcc -Os -mcpu=cortex-a55 -Wall -Wextra -I"$td/ach/rcheevos/include" -I"$td/ach/rcheevos/src/rcheevos" \
    -c "$td/ach/engine/src/trigger_check.c" -o build/ach/trigger_check.o
for file in achievements achievements_c; do
    aarch64-linux-gnu-g++ -std=c++17 -Os -mcpu=cortex-a55 -Wall -Wextra -I"$td/ach/engine/include" -I"$td/ach/rcheevos/include" \
        -I"$td/ach/shim" -Icore/externals/json -c "$td/ach/engine/src/$file.cpp" -o "build/ach/$file.o"
done
aarch64-linux-gnu-gcc -O2 -mcpu=cortex-a55 -o build/peel front/peel.c zest/light/framegen.c build/card.o build/rooms.o build/keyboard.o build/ach/*.o \
    -I"$td/play-card" -Izest -Ibuild/zest -Icore/externals/libretro-common/libretro-common/include \
    -isystem "$mesa/include" -isystem "$includes" -isystem "$includes/libdrm" -isystem "$includes/freetype2" \
    -L/usr/lib/aarch64-linux-gnu -L"$libs" -Wl,--allow-shlib-undefined -l:libGLESv2.so.2 -l:libpng16.so.16 -ldrm -lasound -ldl -lm -lpthread -lstdc++
aarch64-linux-gnu-strip build/peel
sed 's|"$here/library.cpp"|"$here/library.cpp" build/keyboard.o -ldl|' "$base/r22/build-library.sh" > build/library.sh
bash build/library.sh banana build/library
mkdir -p "$(dirname "$out")"
mkdir "$out"
mkdir "$out/runtime"
install -m755 build/peel "$out/runtime/peel"
install -m755 build/library "$out/library"
(cd "$out"; sha256sum library runtime/peel)
