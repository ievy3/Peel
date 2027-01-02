#!/bin/bash
# Build both renderer cores from the verified r24u base in a disposable tree.
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
overlay_script=
if (( $# > 2 )); then
    [[ $# == 3 && $3 =~ ^--[a-z0-9_-]+$ ]] || exit 2
    overlay_script="$here/../../platforms/${3#--}/core-overlay.sh"
    [[ -f $overlay_script ]] || { echo "Unknown core target: $3" >&2; exit 2; }
fi
base=$(realpath "$1")
mkdir "$2"
out=$(realpath "$2")
python3 "$base/r22/build.py" --check-only
# peel-cia, the frontend and the tests compile against include/peel_api.h, the only copy.
copies=$(cd "$here/.." && find . -name peel_api.h | LC_ALL=C sort)
[[ $copies == ./include/peel_api.h ]] ||
    { echo "peel_api.h must exist once, in include/:" $copies >&2; exit 1; }
cp -a "$base/core" "$out/core-src"
cd "$out/core-src"
# Files that are copied whole. The patches do not touch them.
cp "$here/../lcd/peel_lcd.h" src/video_core/
cp "$here"/peel_state_{core.inc,stream.h} src/citra_libretro/
cp "$here/../r29/shared-font.h" src/core/hle/service/apt/
# The feature patches, in the order of the series file, all from the core root.
if [[ $here == */standalone/state ]]; then
    patches=$here/../patches/core
    vk=$here/../vulkan
else
    patches=$here/../../patches/core
    vk=$here/../../patches/vulkan
fi
apply_series() {
    local patches=$1 name log
    diff <(cd "$patches" && printf '%s\n' *.patch) <(LC_ALL=C sort "$patches/series") ||
        { echo "patches/core/series does not list every patch exactly once" >&2; exit 1; }
    while IFS= read -r name || [[ -n $name ]]; do
        log=$(LC_ALL=C patch --batch --forward --fuzz=0 -p1 <"$patches/$name") || { echo "$log"; echo "$name does not apply" >&2; exit 1; }
        echo "$log"
        if grep -E '^Hunk .*(offset|fuzz) ' <<<"$log" >/dev/null; then
            echo "$name applies at other lines than it says. Make it again (patches/core/README.md)." >&2
            exit 1
        fi
    done <"$patches/series"
}
apply_series "$patches"
cmp "$here/../include/peel_api.h" src/citra_libretro/peel_api.h
python3 -B "$patches/tree.py" check common .
apply_dynamic() {
    patch --batch --fuzz=0 -p1 < "$patches/dynamic/dynamic-scaling.patch"
    cp "$here/../play-card/peel_dynamic.h" src/video_core/
}
apply_vulkan() {
    patch --batch --fuzz=0 -p1 < "$vk/core-0300-vulkan.patch"
    apply_dynamic
    patch --batch --fuzz=0 -p1 < "$vk/auto-scale.patch"
    patch --batch --fuzz=0 -p1 < "$vk/scanout-submit.patch"
    patch --batch --fuzz=0 -p1 < "$vk/stream-watches.patch"
    patch --batch --fuzz=0 -p1 < "$vk/kept-vertices.patch"
    patch --batch --fuzz=0 -p1 < "$vk/null-texture.patch"
    patch --batch --fuzz=0 -p1 < "$vk/pipeline-wait.patch"
    patch --batch --fuzz=0 -p1 < "$vk/clip-distance.patch"
    patch --batch --fuzz=0 -p1 < "$vk/command-memory.patch"
    patch --batch --fuzz=0 -p1 < "$vk/left-over-bindings.patch"
    patch --batch --fuzz=0 -p1 < "$vk/loop-first.patch"
    patch --batch --fuzz=0 -p1 < "$vk/shader-inputs.patch"
    patch --batch --fuzz=0 -p1 < "$vk/vert-plus.patch"
    patch --batch --fuzz=0 -p1 < "$vk/light-bounds.patch"
    patch --batch --fuzz=0 -p1 < "$vk/present-overlap.patch"
    patch --batch --fuzz=0 -p1 < "$vk/image-blocks.patch"
    patch --batch --fuzz=0 -p1 < "$vk/image-handoff.patch"
    # The file reads are renderer independent. The OpenGL series applies the same patch.
    patch --batch --fuzz=0 -p1 < "$patches/opengl/16-romfs-reads.patch"
    # So is the text of the vertex shaders.
    patch --batch --fuzz=0 -p1 < "$patches/opengl/32-plain-vertex-shaders.patch"
    cp "$vk/peel_vk_scale.h" src/video_core/renderer_vulkan/
}
# Split before applying the renderer patches. Both cores select scaling at runtime.
mkdir "$out/vulkan"
cp -a . "$out/vulkan/core-src"
apply_dynamic
# Keep the OpenGL port separate from the Vulkan source tree.
apply_series "$patches/opengl"
(cd "$out/vulkan/core-src" && apply_vulkan)
python3 -B "$patches/tree.py" check opengl .
python3 -B "$patches/tree.py" check vulkan "$out/vulkan/core-src"
# Apply the target's overlays only after all three base trees match their locks.
if [[ -n $overlay_script ]]; then bash "$overlay_script" "$out"; fi
# Optional: game memory for achievements. After the lock check, so the pinned trees stay as they are.
if [[ ${PEEL_ACH_CORE:-0} == 1 ]]; then
    for tree in . "$out/vulkan/core-src"; do
        cp "$here/../ach/peel_memory_core.inc" "$tree/src/citra_libretro/"
        printf '\n#include "peel_memory_core.inc"\n' >> "$tree/src/citra_libretro/citra_libretro.cpp"
    done
fi
if [[ ${PEEL_CHECK_ONLY:-0} == 1 ]]; then exit 0; fi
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
    # Each renderer has the counters of its own core (pgo/README.md).
    name, pinned = {
        'OFF': ('opengl', '6652545e824e7fbdc1bf82e73ee0c59cb774096e24c2613e7f6ae42f1661ffb0'),
        'ON': ('vulkan', 'cbe32ba3f6b767a253455646dc69380d65d19bdff11129042ee55e48efd5b602'),
    }[vulkan]
    archive = Path(sys.argv[1]).parents[1] / f'standalone/pgo/{name}.tar.gz'
    if hashlib.sha256(archive.read_bytes()).hexdigest() != pinned:
        raise SystemExit(f'pgo/{name}.tar.gz differs from the pinned profile')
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
(
    cd "$out/vulkan/core-src"
    place "$out/vulkan"
    configure ON
    build_core azahar_vulkan_libretro.so
)
