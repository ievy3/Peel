#!/bin/bash
# Build a matched pair from the verified r24u base in a disposable tree.
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
base=$(realpath "$1")
mkdir "$2"
out=$(realpath "$2")
python3 "$base/r22/build.py" --check-only
cp -a "$base/core" "$out/core-src"
cd "$out/core-src"
patch --batch --fuzz=0 -p1 < "$here/sparse.patch"
cp "$here"/peel_state_{core.inc,stream.h} src/citra_libretro/
printf '\n#include "peel_state_core.inc"\n' >> src/citra_libretro/citra_libretro.cpp
printf '\ntarget_include_directories(citra_libretro PRIVATE "${PROJECT_SOURCE_DIR}/externals/zstd/lib")\n' >> src/citra_libretro/CMakeLists.txt
patch --batch --fuzz=0 -p1 < "$here/../r25.2/peel-core-r25.patch"
patch --batch --fuzz=0 -p1 < "$here/../r25.2/distribution.patch"
patch --batch --fuzz=0 -p1 < "$here/../r25.3/fastforward-r25.3.patch"
cmp "$here/../r25.2/cia/peel_api.h" src/citra_libretro/peel_api.h
patch --batch --fuzz=0 -p1 < "$here/../r26/render-r26.patch"
cmp "$here/../r26/peel_api.h" src/citra_libretro/peel_api.h
patch --batch --fuzz=0 -p1 < "$here/../r27/mods-language-r27.patch"
patch --batch --fuzz=0 -p1 < "$here/../r28/core-r28.patch"
patch --batch --fuzz=0 -p1 < "$here/../r29/core-r29.patch"
patch --batch --fuzz=0 -p1 < "$here/../r29/shared-font.patch"
cp "$here/../r29/shared-font.h" src/core/hle/service/apt/
cmp "$here/../r27/peel_api.h" src/citra_libretro/peel_api.h
patch --batch --fuzz=0 -p1 < "$here/../r30/core-r30.patch"
patch --batch --fuzz=0 -p1 < "$here/../r30/shadow-image.patch"
patch --batch --fuzz=0 -p1 < "$here/../r31/core-r31.patch"
patch --batch --fuzz=0 -p1 < "$here/../r34/core-27-ff-govern.patch"
patch --batch --fuzz=0 -p1 < "$here/../r34/core-29-ff-audio.patch"
patch --batch --fuzz=0 -d src -p1 < "$here/../r35net/core-r35net.patch"
patch --batch --fuzz=0 -d src -p1 < "$here/../r35net/core-r35net.1-state-guard.patch"
patch --batch --fuzz=0 -d src -p1 < "$here/../r35net/core-43-texture-narrow.patch"
patch --batch --fuzz=0 -d src -p1 < "$here/../r35net/core-43-format-guard.patch"
patch --batch --fuzz=0 -d src -p1 < "$here/../r35net/core-49-gpugs-background.patch"
cmp "$here/../r30/peel_api.h" src/citra_libretro/peel_api.h
patch --batch --fuzz=0 -d src -p1 < "$here/../r35net/core-0210-stability.patch"
# These patches also address files outside src/ and use paths from the core root.
patch --batch --fuzz=0 -p1 < "$here/../r35net/core-0211-memgrowth.patch"
patch --batch --fuzz=0 -p1 < "$here/../r35net/core-0211-dlp.patch"
patch --batch --fuzz=0 -p1 < "$here/../lcd/core-lcd.patch"
cp "$here/../lcd/peel_lcd.h" src/video_core/
cmp "$here/../r35net/peel_api.h" src/citra_libretro/peel_api.h
apply_dynamic() {
    patch --batch --fuzz=0 -p1 < "$here/../r25.2/dynamic-core-r25.patch"
    cp "$here/../play-card/peel_dynamic.h" src/video_core/
}
apply_vulkan() {
    patch --batch --fuzz=0 -p1 < "$here/../vulkan/core-0300-vulkan.patch"
    apply_dynamic
    patch --batch --fuzz=0 -p1 < "$here/../vulkan/auto-scale.patch"
    cp "$here/../vulkan/peel_vk_scale.h" src/video_core/renderer_vulkan/
}
if [[ ${PEEL_CHECK_ONLY:-0} == 1 ]]; then
    mkdir "$out/vulkan"
    cp -a . "$out/vulkan/core-src"
    (cd "$out/vulkan/core-src" && apply_vulkan)
    exit 0
fi
# Use the fixed c0211c build time for every variant (2026-12-19 20:21:07 UTC).
export SOURCE_DATE_EPOCH=1797711667
# Build in $1, which has the sources in core-src. GCC sees them at the paths of the release build.
place() {
    dir=$1 at=()
    mkdir "$dir/build"
    source=$dir/core-src build=$dir/build
    if [[ ${PEEL_PGO:-0} == 1 ]]; then
        at=(bash "$here/release-path.sh" "$dir")
        source=/root/build/peel-r22-9467905/core build=/root/build/peel-r22-9467905/build
    fi
}
# The Vulkan renderer is part of the core when $1 is ON.
configure() {
python3 - "$base/r22/rt11-build-command.json" "$base/r22/aarch64.cmake" "$dir" "$source" "$build" "$1" "${at[@]}" <<'PY'
import json, os, subprocess, sys
from pathlib import Path
command = json.loads(Path(sys.argv[1]).read_text())
options = dict(command['cache'], CMAKE_TOOLCHAIN_FILE=sys.argv[2])
out, source, build, vulkan, at = sys.argv[3], sys.argv[4], sys.argv[5], sys.argv[6], sys.argv[7:]
if vulkan == 'ON':
    options['ENABLE_VULKAN'] = 'ON'
release = '/root/build/peel-r22-9467905'
if os.environ.get('PEEL_PGO') == '1':
    import hashlib, tarfile
    # GCC finds a counter file by the absolute object path in its name, the one of the release build.
    profile = Path(out) / 'profile'
    profile.mkdir()
    archive = Path(sys.argv[1]).parents[1] / 'standalone/r25.2/pgo-profile.tar.gz'
    if hashlib.sha256(archive.read_bytes()).hexdigest() != '2ff9401854b2c002c268e8a6b929958249c742d808bfb8401833a0eb4b6ce75e':
        raise SystemExit('pgo-profile.tar.gz differs from the pinned profile')
    with tarfile.open(archive) as tar:
        prefix = '#root#build#peel-r22-9467905#build#'
        for item in tar:
            if not item.isfile():
                continue
            name = Path(item.name).name
            assert name.startswith(prefix) and name.endswith('.gcda'), name
            (profile / name).write_bytes(tar.extractfile(item).read())
    flags = (f'-mcpu=cortex-a55 -fprofile-use={profile} -fprofile-partial-training '
             '-fprofile-correction -Wno-missing-profile -Wno-error=coverage-mismatch')
    options.update(ENABLE_LTO='ON', CMAKE_C_FLAGS=flags, CMAKE_CXX_FLAGS=flags)
else:
    # Messages in the core name source files. Use the release path in them for every build directory.
    for name in ('CMAKE_C_FLAGS', 'CMAKE_CXX_FLAGS'):
        options[name] += f' -ffile-prefix-map={source}={release}/core -ffile-prefix-map={build}={release}/build'
if options['ENABLE_BUILTIN_KEYBLOB'] != 'OFF':
    raise SystemExit('unexpected keyblob configuration')
subprocess.run([*at, 'cmake', '-S', source, '-B', build, '-G', command['generator'],
                *[f'-D{k}={v}' for k,v in options.items()]], check=True)
PY
}
place "$out"
configure OFF
if [[ ${PEEL_CONFIGURE_ONLY:-0} == 1 ]]; then exit 0; fi
build_core() {
    "${at[@]}" cmake --build "$build" --target azahar_libretro --parallel "${JOBS:-6}"
    aarch64-linux-gnu-strip -s -o "$out/$1" "$dir/build/bin/Release/azahar_libretro.so"
    aarch64-linux-gnu-readelf --dyn-syms -W "$out/$1" | grep -w peel_state_v1
    sha256sum "$out/$1"
}
build_core azahar_libretro.so
# The Vulkan core is a build of its own from the same tree, so the two OpenGL cores stay as they were.
mkdir "$out/vulkan"
cp -a . "$out/vulkan/core-src"
(
    cd "$out/vulkan/core-src"
    apply_vulkan
    place "$out/vulkan"
    configure ON
    build_core azahar_vulkan_libretro.so
)
apply_dynamic
build_core azahar_dynamic_libretro.so
