#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Run ARM64 Mesa on the host via qemu-user. Never install these drivers on the SD.
# $1 staged app, $2 base, $3 cores, $4 gles or vulkan.
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
app=$(realpath "$1")
base=$(realpath "$2")
cores=$(realpath "$3")
tmp=$(mktemp -d "$app/render-XXXXXXXX")
cd "$tmp"
driver=${ARM_MESA_LIBDIR:-/usr/lib/aarch64-linux-gnu}
libdir=${GLES_LIBDIR:-/usr/lib/aarch64-linux-gnu}
libraries="$driver:$libdir:${ARM_MESA_DEPS:-/usr/lib/aarch64-linux-gnu}:/usr/lib/aarch64-linux-gnu"
q=("${QEMU:-qemu-aarch64}" -cpu cortex-a53 -L /usr/aarch64-linux-gnu
   -E LD_LIBRARY_PATH="$libraries" -E LP_NUM_THREADS=2 -E HOME="$tmp"
   -E MESA_SHADER_CACHE_DISABLE=true -E LIBGL_ALWAYS_SOFTWARE=1)
cc=(aarch64-linux-gnu-gcc -std=gnu11 -O2 -march=armv8-a -mno-outline-atomics
    -I"$base/core/externals/libretro-common/libretro-common/include"
    -I"$base/mesa/include" -I"$base/core/externals/vulkan-headers/include"
    "$here/probe-test.c" -ldl -pthread -L"$driver" -L"$libdir" -Wl,--allow-shlib-undefined -o probe)
case "$4" in
    gles)
        "${cc[@]}" -I"$app/standalone/include" -DPROBE_GLES -l:libEGL.so.1 -l:libGLESv2.so.2
        python3 "$here/test-launch.py" "$app" "$tmp/options"
        while IFS= read -r -d '' pair; do export "$pair"; done < options
        q+=(-E LIBGL_DRIVERS_PATH="$driver/dri"
            -E __EGL_VENDOR_LIBRARY_FILENAMES="${ARM_EGL_JSON:-/usr/share/glvnd/egl_vendor.d/50_mesa.json}")
        q+=(-E DUO_EXPECT_ASYNC=2 -E PEEL_DUO_ASYNC_GS=1)
        core=$cores/azahar_libretro.so
        ;;
    vulkan)
        "${cc[@]}" -DPROBE_VULKAN -l:libvulkan.so.1
        unset PEEL_VK_DIRECT PEEL_VK_DECODER AZAHAR_VK_BRIDGE
        q+=(-E VK_DRIVER_FILES="${ARM_LVP_JSON:-/usr/share/vulkan/icd.d/lvp_icd.json}")
        core=$cores/azahar_vulkan_libretro.so
        ;;
    *) exit 2;;
esac
ulimit -c 0
run_probe() {
    timeout 360 "${q[@]}" "$@" "$tmp/probe" "$core" "$app/standalone/assets/files/probe.3dsx" "$app/standalone/runtime/core-options.cfg"
}
run_probe
if [[ $4 == gles ]]; then
    mkdir sync
    (cd sync && run_probe -E MESA_GLES_VERSION_OVERRIDE=3.2 -E PEEL_DUO_ASYNC_GS=0 -E DUO_EXPECT_ASYNC=0)
fi
