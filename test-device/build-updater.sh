#!/usr/bin/env bash
# Build a package with the verified r35net cores and the pinned driver from mesa/build.sh.
set -euo pipefail
td=$(cd "$(dirname "$0")" && pwd)
(($# == 3)) || { echo "Usage: build-updater.sh <v0.1.4 source directory> <new ZIP> <input directory>" >&2; exit 2; }
src=$(realpath "${1:?extracted v0.1.4 source directory}")
output=$(realpath -m "${2:?new ZIP path}")
# runtime/ holds one core per renderer. runtime/mesa is the complete output of mesa/build.sh.
# runtime/vulkan-driver has the binaries listed in vulkan/driver/SHA256SUMS and malisx2/lib/libvulkan_malisx2.so.
new=$(realpath "${3:?directory with r35net cores, the built Mesa driver and runtime/vulkan-driver}")
(cd "$new" && grep -E '  runtime/azahar_(vulkan_)?libretro\.so$' "$td/r35net/SHA256SUMS" | sha256sum -c -)
drivers=$td
if [[ $td != */standalone ]]; then drivers=$td/../drivers; fi
python3 "$drivers/mesa/driver.py" verify "$new/runtime/mesa"
(cd "$new/runtime/mesa" && sha256sum --strict -c "$drivers/mesa/SHA256SUMS")
# The base manifest. package.py adds everything newer than v0.1.4.
echo "fd5f917b63bfa8dad53f7eb89d869967ed8ca6ae35575358e1621bce72d054f3  $src/peel-runtime.json" | sha256sum -c -
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
cd "$tmp"
bash "$td/sources.sh" "$tmp/standalone"
ln -s "$src/r24u" r24u
ln -s "$src/licenses" licenses
mkdir -p build/bin/Release build/runtime
cp -R "$new/runtime/mesa" build/runtime/mesa
aarch64-linux-gnu-gcc -O2 -Wall -s -o build/menutrim "$td/menutrim/menutrim.c"
cp "$new/runtime/azahar_vulkan_libretro.so" build/
cp -R "$new/runtime/vulkan-driver" build/
cp "$new/runtime/azahar_libretro.so" build/bin/Release/
bash "$td/r25.2/build-cli.sh" build/peel-cia
cp "$src/peel-runtime.json" .
bash "$td/play-card/build.sh" "$src" "$src/mesa" "$tmp/build/runtime/mesa" "$tmp/ui"
cp ui/library ui/runtime/peel build/
python3 "$td/package.py" "$tmp" "$output"
