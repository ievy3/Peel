#!/usr/bin/env bash
# Rebuild both cores and menus in a fresh extraction. Keep the release driver byte for byte.
set -euo pipefail
base=$(realpath "${1:?v0.1.0 or v0.2.0 installation ZIP}")
src=$(realpath "${2:?extracted source directory with current standalone files}")
release=$(realpath "${3:?v0.2.3 installation ZIP with r29 Mesa}")
output=$(realpath -m "${4:?new ZIP path}")
cd "$src"
python3 r22/build.py --check-only
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
unzip -q "$release" 'store/apps/peel3ds/runtime/mesa/*' -d "$tmp"
mkdir -p build/runtime
cp -R "$tmp/store/apps/peel3ds/runtime/mesa" build/runtime/
(cd build && grep '  runtime/mesa/' ../standalone/r35net/SHA256SUMS | sha256sum -c -)
bash standalone/state/build-core.sh "$src" "$tmp/cores"
mkdir -p build/bin/Release
cp "$tmp/cores/azahar_libretro.so" build/bin/Release/
cp "$tmp/cores/azahar_dynamic_libretro.so" build/
bash standalone/play-card/build.sh "$src" "$src/mesa" "$src/build/runtime/mesa" "$tmp/ui"
cp "$tmp/ui/library" build/library
cp "$tmp/ui/runtime/peel" build/peel
aarch64-linux-gnu-gcc -O2 -Wall -s -o build/menutrim standalone/menutrim/menutrim.c
sh -n standalone/run-peel
bash r22/test-launcher.sh
bash standalone/play-card/test-launch.sh
bash standalone/play-card/test-loader.sh "$src"
bash standalone/r25.2/build-cli.sh build/peel-cia
python3 standalone/package.py --rebuilt "$base" "$src" "$output"
