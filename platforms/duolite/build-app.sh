#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Usage: bash build-app.sh CACHE OUTPUT.zip [--reuse-cores RUN]
# RUN must be a trusted local build containing base/ and cores/.
set -euo pipefail
export PATH=/usr/local/bin:/usr/bin:/bin LC_ALL=C PYTHONDONTWRITEBYTECODE=1
here=$(cd "$(dirname "$0")" && pwd)
root=$(realpath "$here/../..")
td=$root/test-device
cache=$(realpath -m "$1")
zip=$(realpath -m "$2")
[[ ! -e $zip ]] || { echo "$zip already exists" >&2; exit 1; }
bash "$here/build.sh" "$cache" "$zip" --inputs-only
if [[ $# == 2 ]]; then
    run=$(mktemp -d "$cache/app-XXXXXXXX")
    echo "Building in $run"
    mkdir "$run/base"
    tar --warning=no-timestamp -xzf "$cache/peel-source-v0.2.10" -C "$run/base"
    sed -i 's/-mcpu=cortex-a55/-march=armv8-a -mtune=cortex-a73 -mno-outline-atomics/g' \
        "$run"/base/r22/{aarch64.cmake,rt11-build-command.json}
    export PEEL_PGO=0 PEEL_CONFIGURE_ONLY=0 PEEL_CHECK_ONLY=0
    JOBS=${JOBS:-4} bash "$td/state/build-core.sh" "$run/base" "$run/cores" --duolite
elif [[ $# == 4 && $3 == --reuse-cores ]]; then
    run=$(realpath "$4")
else
    exit 2
fi
cd "$run"
if ! patch --reverse --force --dry-run --fuzz=0 -s -p1 -d cores/core-src < "$here/gles-vs-block.patch"; then
    echo "Rebuild the Duo Lite OpenGL core with the matching vs_data layout." >&2
    exit 1
fi
if ! patch --reverse --force --dry-run --fuzz=0 -s -p1 -d cores/core-src < "$here/duo-graphics.patch" ||
   ! grep -aFq 'PEEL_DUO_ASYNC_GS' cores/azahar_libretro.so ||
   ! grep -aFq 'PEEL_DUO_GS_FRESH' cores/azahar_libretro.so; then
    echo "Rebuild the Duo Lite OpenGL core for the current worker and geometry checks." >&2
    exit 1
fi
if ! patch --reverse --force --dry-run --fuzz=0 -s -p1 -d cores/vulkan/core-src < "$here/duo-pipelines.patch" ||
   ! grep -aFq 'PEEL_DUO_VK_DYNAMIC' cores/azahar_vulkan_libretro.so; then
    echo "Rebuild the Duo Lite Vulkan core with matching pipeline feature negotiation." >&2
    exit 1
fi
if ! patch --reverse --force --dry-run --fuzz=0 -s -p1 -d cores/vulkan/core-src < "$here/duo-buffers.patch" ||
   ! grep -aFq 'vec4 relative{}' cores/azahar_vulkan_libretro.so; then
    echo "Rebuild the Duo Lite Vulkan core for the shorter vertex shaders." >&2
    exit 1
fi
if ! patch --reverse --force --dry-run --fuzz=0 -s -p1 -d cores/vulkan/core-src < "$here/duo-first-visit.patch" ||
   ! grep -aFq 'PEEL_VK_STANDIN' cores/azahar_vulkan_libretro.so; then
    echo "Rebuild the Duo Lite Vulkan core for first visits and file reads." >&2
    exit 1
fi
# duo-reads continues 16-romfs-reads.patch, so it is only found on a tree that has both.
for tree in cores/core-src cores/vulkan/core-src; do
    for overlay in duo-prelude duo-forward duo-shaders duo-reads; do
        patch --reverse --force --dry-run --fuzz=0 -s -p1 -d "$tree" < "$here/$overlay.patch" ||
            { echo "Rebuild both Duo Lite cores for $overlay." >&2; exit 1; }
    done
done
# Older Lite builds clamp 3x to 2x even when the frontend requests 3x.
for tree in cores/core-src cores/vulkan/core-src; do
    patch --reverse --force --dry-run --fuzz=0 -s -p1 -d "$tree" < "$here/duo-resolution.patch" ||
        { echo "Rebuild both Duo Lite cores for 3x support." >&2; exit 1; }
done
# Both cores use the frontend's profile chooser and, since 0.3.4, write emergency
# saves in the background. Older pairs pass the checks above, so reject them explicitly.
for lib in "$run"/cores/{azahar_libretro,azahar_vulkan_libretro}.so; do
    grep -aFq 'if (jmp_to <=' "$lib" ||
        { echo "Rebuild both Duo Lite cores with the current shader generator." >&2; exit 1; }
    symbols=$(aarch64-linux-gnu-readelf --dyn-syms -W "$lib")
    for name in peel_pick_mii_v1 peel_state_begin_v1 peel_state_finish_v1; do
        grep -qw "$name" <<<"$symbols" ||
            { echo "Rebuild the Duo Lite cores for 0.3.4 (missing $name in $lib)." >&2; exit 1; }
    done
    grep -aFq citra_simulate_3ds_gpu_timings "$lib" ||
        { echo "Rebuild both Duo Lite cores for 0.3.5." >&2; exit 1; }
done
# 0.3.6 brought Vert+ to Vulkan. The fixes for loading states have no text in the libraries.
grep -aFq vulkan-vert cores/azahar_vulkan_libretro.so &&
    grep -Fq 'ar >> t->MFIELD;' cores/core-src/src/core/hle/service/service.h &&
    grep -Fq 'ar >> t->MFIELD;' cores/vulkan/core-src/src/core/hle/service/service.h ||
    { echo "Rebuild both Duo Lite cores for 0.3.6." >&2; exit 1; }
ui=$(mktemp -d "$cache/ui-XXXXXXXX")
python3 "$here/stage.py" "$td" base "$cache" "$ui/app"
(cd "$ui/app" && bash "$here/frontend.sh")
bash "$here/verify.sh" "$ui/app" base cores
python3 "$here/app-package.py" "$ui/app" base "$cache" cores/azahar_libretro.so \
    cores/azahar_vulkan_libretro.so "$zip"
