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
if [[ ${PEEL_CHECK_ONLY:-0} == 1 ]]; then exit 0; fi
python3 - "$base/r22/rt11-build-command.json" "$base/r22/aarch64.cmake" "$out" <<'PY'
import json, os, subprocess, sys
from pathlib import Path
command = json.loads(Path(sys.argv[1]).read_text())
options = dict(command['cache'], CMAKE_TOOLCHAIN_FILE=sys.argv[2])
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
patch --batch --fuzz=0 -p1 < "$here/../play-card/dynamic-core.patch"
cp "$here/../play-card/peel_dynamic.h" src/video_core/
build_core azahar_dynamic_libretro.so
