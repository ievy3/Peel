#!/usr/bin/env bash
# Rebuild both cores and menus in a fresh extraction. Keep the release driver byte for byte.
set -euo pipefail
base=$(realpath "${1:?v0.1.0 installation ZIP}")
src=$(realpath "${2:?extracted v0.1.2 source directory}")
release=$(realpath "${3:?v0.1.2 installation ZIP}")
output=$(realpath -m "${4:?new ZIP path}")
cd "$src"
python3 r22/build.py --check-only
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
unzip -q "$release" 'store/apps/peel3ds/runtime/mesa/*' -d "$tmp"
mkdir -p build/runtime
cp -R "$tmp/store/apps/peel3ds/runtime/mesa" build/runtime/
(cd build && grep '  runtime/mesa/' ../r24u/SHA256SUMS | sha256sum -c -)
python3 r22/build.py -j "${JOBS:-6}"
aarch64-linux-gnu-strip -s build/bin/Release/azahar_libretro.so
cp -R core "$tmp/core"
patch --fuzz=0 -p1 -d "$tmp/core" < standalone/play-card/dynamic-core.patch
cp standalone/play-card/peel_dynamic.h "$tmp/core/src/video_core/"
python3 - "$tmp" <<'PY'
import json, pathlib, subprocess, sys
tmp = pathlib.Path(sys.argv[1])
opts = json.loads(pathlib.Path("r22/rt11-build-command.json").read_text())["cache"]
opts["CMAKE_TOOLCHAIN_FILE"] = str(pathlib.Path("r22/aarch64.cmake").resolve())
subprocess.run(["cmake", "-S", tmp/"core", "-B", tmp/"build", "-G", "Ninja",
                *[f"-D{k}={v}" for k, v in opts.items()]], check=True)
PY
cmake --build "$tmp/build" --target azahar_libretro --parallel "${JOBS:-6}"
aarch64-linux-gnu-strip -s -o build/azahar_dynamic_libretro.so "$tmp/build/bin/Release/azahar_libretro.so"
bash standalone/play-card/build.sh "$src" "$src/mesa" "$src/build/runtime/mesa" "$tmp/ui"
cp "$tmp/ui/library" build/library
cp "$tmp/ui/runtime/peel" build/peel
aarch64-linux-gnu-gcc -O2 -Wall -s -o build/menutrim standalone/menutrim/menutrim.c
sh -n standalone/run-peel
bash r22/test-launcher.sh
bash standalone/play-card/test-launch.sh
bash standalone/play-card/test-loader.sh "$src"
python3 packaging/package.py --rebuilt "$base" "$src" "$output"
