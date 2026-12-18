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
cmp "$here/../r35net/peel_api.h" src/citra_libretro/peel_api.h
if [[ ${PEEL_CHECK_ONLY:-0} == 1 ]]; then exit 0; fi
python3 - "$base/r22/rt11-build-command.json" "$base/r22/aarch64.cmake" "$out" <<'PY'
import json, os, subprocess, sys
from pathlib import Path
command = json.loads(Path(sys.argv[1]).read_text())
options = dict(command['cache'], CMAKE_TOOLCHAIN_FILE=sys.argv[2])
if os.environ.get('PEEL_PGO') == '1':
    import tarfile
    profile = Path(sys.argv[3]) / 'profile'
    profile.mkdir()
    # GCC embeds the absolute object path in each counter filename.
    with tarfile.open(Path(sys.argv[1]).parents[1] / 'standalone/r25.2/pgo-profile.tar.gz') as tar:
        prefix = '#root#build#peel-r22-9467905#build#'
        new = str(Path(sys.argv[3]) / 'build').replace('/', '#') + '#'
        for item in tar:
            if not item.isfile():
                continue
            name = Path(item.name).name
            assert name.startswith(prefix) and name.endswith('.gcda'), name
            (profile / (new + name[len(prefix):])).write_bytes(tar.extractfile(item).read())
    flags = (f'-mcpu=cortex-a55 -fprofile-use={profile} -fprofile-partial-training '
             '-fprofile-correction -Wno-missing-profile -Wno-error=coverage-mismatch')
    options.update(ENABLE_LTO='ON', CMAKE_C_FLAGS=flags, CMAKE_CXX_FLAGS=flags)
if options['ENABLE_BUILTIN_KEYBLOB'] != 'OFF':
    raise SystemExit('unexpected keyblob configuration')
build = sys.argv[3] + '/build'
subprocess.run(['cmake', '-S', '.', '-B', build, '-G', command['generator'],
                *[f'-D{k}={v}' for k,v in options.items()]], check=True)
PY
if [[ ${PEEL_CONFIGURE_ONLY:-0} == 1 ]]; then exit 0; fi
build_core() {
    cmake --build "$out/build" --target azahar_libretro --parallel "${JOBS:-6}"
    aarch64-linux-gnu-strip -s -o "$out/$1" "$out/build/bin/Release/azahar_libretro.so"
    aarch64-linux-gnu-readelf --dyn-syms -W "$out/$1" | grep -w peel_state_v1
    sha256sum "$out/$1"
}
build_core azahar_libretro.so
patch --batch --fuzz=0 -p1 < "$here/../r25.2/dynamic-core-r25.patch"
cp "$here/../play-card/peel_dynamic.h" src/video_core/
build_core azahar_dynamic_libretro.so
