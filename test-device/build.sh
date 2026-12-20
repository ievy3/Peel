#!/usr/bin/env bash
# Rebuild the Mesa driver, both cores and menus in a fresh extraction.
# MESA_DRIVER=<directory> takes a finished mesa/build.sh output instead of building the driver again.
# GPU_DRIVER=<directory> adds the Vulkan driver binaries of vulkan/driver/SHA256SUMS. Without it the
# package has no Vulkan driver of its own.
set -euo pipefail
(($# == 2)) || { echo "Usage: build.sh <source directory> <new ZIP>" >&2; exit 2; }
src=$(realpath "${1:?extracted source directory with current standalone files}")
output=$(realpath -m "${2:?new ZIP path}")
driver=${MESA_DRIVER:+$(realpath "$MESA_DRIVER")}
gpu_driver=${GPU_DRIVER:+$(realpath "$GPU_DRIVER")}
cd "$src"
python3 r22/build.py --check-only
# These need no build output, so a failure shows before the long steps.
sh -n standalone/run-peel
bash r22/test-launcher.sh
bash standalone/play-card/test-launch.sh
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
if [[ -z $driver ]]; then
    driver=$tmp/mesa
    bash standalone/mesa/build.sh "$driver"
fi
# MESA_DRIVER may already be build/runtime/mesa. The input is never removed.
python3 standalone/mesa/driver.py install "$driver" build/runtime/mesa
bash standalone/state/build-core.sh "$src" "$tmp/cores"
mkdir -p build/bin/Release
rm -rf build/vulkan-driver
[[ -z $gpu_driver ]] || cp -R "$gpu_driver" build/vulkan-driver
cp "$tmp/cores/azahar_libretro.so" build/bin/Release/
cp "$tmp/cores/azahar_dynamic_libretro.so" "$tmp/cores/azahar_vulkan_libretro.so" build/
bash standalone/play-card/build.sh "$src" "$src/mesa" "$src/build/runtime/mesa" "$tmp/ui"
cp "$tmp/ui/library" build/library
cp "$tmp/ui/runtime/peel" build/peel
aarch64-linux-gnu-gcc -O2 -Wall -s -o build/menutrim standalone/menutrim/menutrim.c
bash standalone/play-card/test-loader.sh "$src"
bash standalone/r25.2/build-cli.sh build/peel-cia
python3 standalone/package.py --rebuilt "$src" "$output"
