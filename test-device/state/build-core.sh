#!/bin/bash
# Build three matched cores from the verified r24u base in a disposable tree.
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
base=$(realpath "$1")
mkdir "$2"
out=$(realpath "$2")
python3 "$base/r22/build.py" --check-only
# Other programs still compile against an older peel_api.h (peel-cia, the performance panel).
(cd "$here/.." && sha256sum -c --quiet patches/core/headers.sha256) ||
    { echo "a peel_api.h copy differs from patches/core/headers.sha256" >&2; exit 1; }
cp -a "$base/core" "$out/core-src"
cd "$out/core-src"
# Files that are copied whole. The patches do not touch them.
cp "$here/../lcd/peel_lcd.h" src/video_core/
cp "$here"/peel_state_{core.inc,stream.h} src/citra_libretro/
cp "$here/../r29/shared-font.h" src/core/hle/service/apt/
# The feature patches, in the order of the series file, all from the core root.
patches=$here/../patches/core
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
cmp "$here/../r35net/peel_api.h" src/citra_libretro/peel_api.h
python3 -B "$patches/tree.py" check fixed .
apply_dynamic() {
    patch --batch --fuzz=0 -p1 < "$patches/dynamic/dynamic-scaling.patch"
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
