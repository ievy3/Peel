#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Configure and build a core with the NDK, for build.sh.
#   work=<directory> [RENDERER=vulkan] build-core.sh [jobs]
# $work/core-src is the patched core source (tree.lock of the OpenGL core) plus core-android.patch.
# $work/vk/core-src is the one of the Vulkan core plus core-android.patch and core-vulkan-android.patch.
# $work/build-command.json is the recorded configuration of the handhelds' core.
# PEEL_ACH_CORE=1 adds the functions that read the game's memory for achievements to that source (test-device/ach).
set -euo pipefail
: "${work:=/d/PeelAndroidBuild}" "${SDK:=/d/Android/Sdk}" "${ABI:=arm64-v8a}"
case $ABI in arm64-v8a) flags='-march=armv8-a+crypto -mtune=cortex-a76' suffix= ;; x86_64) flags='-msse4.2' suffix=-x86_64 ;; esac
native() { if command -v cygpath >/dev/null; then cygpath -m "$1"; else echo "$1"; fi; }
cmake=$(ls -d "$SDK"/cmake/*/bin | sort -V | tail -n 1)
case ${RENDERER:=opengl} in
    opengl) source=$work/core-src build=$work/build-gl$suffix vulkan=OFF ;;
    vulkan) source=$work/vk/core-src build=$work/build-vk$suffix vulkan=ON ;;
esac
if [[ ${PEEL_ACH_CORE:-0} == 1 ]]; then
    inc=$(cd "$(dirname "${BASH_SOURCE[0]}")/../../test-device/ach" && pwd)/peel_memory_core.inc lib=$source/src/citra_libretro
    cmp -s "$inc" "$lib/peel_memory_core.inc" || cp "$inc" "$lib/"
    grep -q '"peel_memory_core.inc"' "$lib/citra_libretro.cpp" || printf '\n#include "peel_memory_core.inc"\n' >> "$lib/citra_libretro.cpp"
fi
if [[ ! -f $build/build.ninja ]]; then
    python - "$(native "$work/build-command.json")" "$(native "$cmake")" "$(native "$(ls -d "$SDK"/ndk/27.* | tail -n 1)")" \
        "$(native "$source")" "$(native "$build")" "$ABI" "$flags" "$vulkan" <<'PY'
import json, os, subprocess, sys
record, cmake, ndk, src, build, abi, flags, vulkan = sys.argv[1:]
exe = '.exe' if os.name == 'nt' else ''
options = dict(json.load(open(record))['cache'])
options.update(
    CMAKE_TOOLCHAIN_FILE=ndk + '/build/cmake/android.toolchain.cmake', ANDROID_ABI=abi, ANDROID_PLATFORM='android-28',
    ANDROID_STL='c++_shared', CMAKE_MAKE_PROGRAM=f'{cmake}/ninja{exe}', CMAKE_C_FLAGS=flags, CMAKE_CXX_FLAGS=flags,
    CITRA_USE_PRECOMPILED_HEADERS='OFF', ENABLE_VULKAN=vulkan,
    CMAKE_SHARED_LINKER_FLAGS='-Wl,-z,max-page-size=16384')
subprocess.run([f'{cmake}/cmake{exe}', '-S', src, '-B', build, '-G', 'Ninja'] +
               [f'-D{k}={v}' for k, v in options.items()], check=True)
PY
fi
nice -n 10 "$cmake"/ninja* -C "$build" -j "${1:-6}" azahar_libretro
