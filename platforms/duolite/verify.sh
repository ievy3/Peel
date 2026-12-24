#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
app=$(realpath "$1")
base=$(realpath "$2")
cores=$(realpath "$3")
tests=$(mktemp -d "$app/tests-XXXXXXXX")
for file in "$app"/standalone/{play.sh,run-peel} "$here/Peel Duo Lite.sh"; do sh -n "$file"; done
python3 "$here/test-launch.py" "$app"
arm=("${QEMU:-qemu-aarch64}" -cpu cortex-a53 -L /usr/aarch64-linux-gnu
     -E LD_LIBRARY_PATH=/usr/lib/aarch64-linux-gnu:"${GLES_LIBDIR:-/usr/lib/aarch64-linux-gnu}")
(cd "$app/build" && "${arm[@]}" ./library --duo-test)
if "${arm[@]}" "$app/build/peel" >"$tests/usage" 2>&1; then exit 1; fi
grep -F 'usage: peel core.so game' "$tests/usage"
gcc -I"$base/mesa/include" "$here"/{test-gl,duo-gl}.c -l:libEGL.so.1 -l:libGLESv2.so.2 -o "$tests/gl"
LIBGL_ALWAYS_SOFTWARE=1 "$tests/gl"
for name in core-test probe-test; do
    aarch64-linux-gnu-gcc -std=gnu11 -march=armv8-a -mno-outline-atomics \
        -I"$base/core/externals/libretro-common/libretro-common/include" \
        "$here/$name.c" -ldl -o "$tests/$name"
done
for core in "$cores"/{azahar_libretro,azahar_vulkan_libretro}.so; do
    "${arm[@]}" "$tests/core-test" "$core"
    if [[ ${PEEL_PROBE:-0} == 1 ]]; then
        scratch=$(mktemp -d "$tests/state-XXXXXXXX")
        (cd "$scratch" && timeout 300 "${arm[@]}" "$tests/probe-test" "$core" \
            "$app/standalone/assets/files/probe.3dsx" "$app/standalone/runtime/core-options.cfg")
    fi
done
if [[ ${PEEL_TEST_MESA:-0} == 1 ]]; then
    for renderer in gles vulkan; do
        bash "$here/test-renderers.sh" "$app" "$base" "$cores" "$renderer"
    done
fi
