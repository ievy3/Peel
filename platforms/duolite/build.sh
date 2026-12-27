#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Build outside the checkout on a Linux filesystem. No root privileges needed.
set -euo pipefail
export PATH=/usr/local/bin:/usr/bin:/bin LC_ALL=C
here=$(cd "$(dirname "$0")" && pwd)
root=$(realpath "$here/../..")
td=$root/test-device
work=$(realpath -m "${1:?usage: build.sh WORK OUTPUT.zip [--configure-cores|--build-cores]}")
zip=$(realpath -m "${2:?missing output ZIP path}")
mode=${3:-}
case "$mode" in ""|--inputs-only|--configure-cores|--build-cores) ;; *) exit 2;; esac
mkdir -p "$work" "$(dirname "$zip")"
cd "$work"
fetch() {
    local file=$1 url=$2 hash=$3
    if [[ ! -f $file ]]; then
        curl --retry 2 -fsSL "$url" -o "$file.part"
        echo "$hash  $file.part" | sha256sum -c -
        mv "$file.part" "$file"
    fi
    echo "$hash  $file" | sha256sum -c -
}
read -r key size hash url < <(grep '^peel-source-v0.2.10 ' "$root/tools/ci/inputs.lock")
fetch "$key" "${url/Peel-3DS/Peel}" "$hash"
banana=https://raw.githubusercontent.com/Bananalinux/BananaLinux/54123092f4cb8195d01b82ad12c880d35de059d0
duo=https://raw.githubusercontent.com/rzrbld/bananaos_duo/3abcbcdd57b2da5f85d7cf4a56ed97a124f7d90d
mkdir -p vendor/ui/src
fetch vendor/ui/src/kms.cpp "$banana/ui/src/kms.cpp" 9c31201fc77e9e357fb1c705c4a58d7ccc531a1200d439196ffd335093a23051
fetch vendor/ui/src/kms.h "$banana/ui/src/kms.h" 54c6112fabaa7244b2e804c4dcfdc0ee950703374b7b90e04107e2d3174729d8
fetch scanout.h "$duo/overlay/ui/src/scanout.h" 39397414bbbb1981f7d2188f5e6fd0b80a92a4a92857e06527dd595955445d89
fetch plane-selection.h "$duo/overlay/ui/src/plane-selection.h" 2017411c3c6d16009bd47220ae7b8723c20ebeab67048268172f7c3fa754f3b9
fetch touch_geometry.h "$duo/overlay/ui/src/touch_geometry.h" c8ad970370a31a7935d0d345770250bb6b4e0bf7b050b361a63f7b21b2d186e4
fetch donor-license "$duo/LICENSE" 48ad28a2cef4b65c06a68b318eb22f17affd8b186e0a43218b4f69dc88f38e9c
if [[ ! -f display.patch ]]; then
    curl --retry 2 -fsSL "$duo/patches/0001-duo-lite.patch" |
        awk '/^diff --git /{ok=($3~/^a\/ui\/src\/kms\./)} ok' >display.patch
fi
echo 'c32f125e4e51503323c1df569ed26303e48c1e9b9914ba26f9fad3476f773027  display.patch' | sha256sum -c -
if [[ $mode == --inputs-only ]]; then exit 0; fi
run=$(mktemp -d "$work/run-XXXXXXXX")
echo "Build directory $run"
app=$run/standalone
bash "$td/sources.sh" "$app"
tar --warning=no-timestamp -xzf "$key" -C "$run" ./banana/ui ./mesa/include ./core/externals/xxHash
cp vendor/ui/src/kms.{cpp,h} scanout.h plane-selection.h touch_geometry.h "$run/banana/ui/src"
patch --batch --fuzz=0 -p1 -d "$run/banana" <display.patch
cd "$run"
# Use the same declarations and helpers as the real picker, before its launch loop.
sed -n '1,/^#include "view.h"/p' "$app/library.cpp" >view-base.h
grep -qx '#include "view.h"' view-base.h
sed -n '/^static int key_bit(int code) {/,/^}/p' "$app/front/peel.c" >key-map.h
flags=(-DPEEL_PLATFORM_CONFIG='"platform.h"' -I"$here" -std=c++17 -Os -march=armv8-a -mno-outline-atomics -ffunction-sections -fdata-sections
       -I. -Ibanana/ui -I"$app" -Icore/externals/xxHash -Imesa/include
       -I/usr/include/libdrm -I/usr/include/freetype2 -I/usr/include)
aarch64-linux-gnu-g++ "${flags[@]}" "$here/check.cpp" "$here/gpu.cpp" banana/ui/src/{kms,colors}.cpp \
    banana/ui/rnds/RndsRaster.cpp -L/usr/lib/aarch64-linux-gnu -s -Wl,--gc-sections \
    -ldrm -lfreetype -lpng16 -ldl -lpthread -o check
cp "$app/vendor/NotoSansKR-600.ttf" "$td"/assets/files/{logo,icon}.png .
"${QEMU:-qemu-aarch64}" -cpu cortex-a53 -L /usr/aarch64-linux-gnu -E LD_LIBRARY_PATH=/usr/lib/aarch64-linux-gnu ./check --self-test
sh -n "$here/Peel Duo Lite Check.sh"
python3 "$here/package.py" "$zip" "$work/donor-license"
if [[ -n $mode ]]; then
    mkdir base
    tar --warning=no-timestamp -xzf "$work/$key" -C base
    sed -i 's/-mcpu=cortex-a55/-march=armv8-a -mtune=cortex-a73 -mno-outline-atomics/g' base/r22/{aarch64.cmake,rt11-build-command.json}
    export PEEL_PGO=0 PEEL_CONFIGURE_ONLY=0 PEEL_CHECK_ONLY=0
    if [[ $mode == --configure-cores ]]; then export PEEL_CONFIGURE_ONLY=1; fi
    bash "$td/state/build-core.sh" base cores --duolite
fi
