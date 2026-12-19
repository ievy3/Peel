#!/usr/bin/env bash
# Build v0.2.10 with the verified r35net cores and the pinned driver from mesa/build.sh.
set -euo pipefail
td=$(cd "$(dirname "$0")" && pwd)
base=$(realpath "${1:?v0.1.0 or v0.2.0 installation ZIP}")
src=$(realpath "${2:?extracted v0.1.4 source directory}")
release=$(realpath "${3:?v0.1.4 installation ZIP}")
# runtime/ holds both cores. runtime/mesa is the complete output of mesa/build.sh.
new=$(realpath "${5:?directory with r35net cores and the built Mesa driver}")
(cd "$new" && grep '  runtime/azahar_' "$td/r35net/SHA256SUMS" | sha256sum -c -)
python3 "$td/mesa/driver.py" verify "$new/runtime/mesa"
(cd "$new/runtime/mesa" && sha256sum --strict -c "$td/mesa/SHA256SUMS")
output=$(realpath -m "${4:?new ZIP path}")
echo "97bbe5cfd9ec3884f448148fcd568ffd98803d5e86a0dbc011ad532b3d42d830  $release" | sha256sum -c -
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
cd "$tmp"
ln -s "$td" standalone
ln -s "$src/r24u" r24u
ln -s "$src/licenses" licenses
mkdir -p build/bin/Release build/runtime
unzip -q "$release" 'store/apps/peel3ds/runtime/*'
runtime=store/apps/peel3ds/runtime
cp -R "$new/runtime/mesa" build/runtime/mesa
cp "$runtime/menutrim" "$new/runtime/azahar_dynamic_libretro.so" build/
cp "$new/runtime/azahar_libretro.so" build/bin/Release/
bash "$td/r25.2/build-cli.sh" build/peel-cia
cp "$runtime/peel-runtime.json" .
bash "$td/play-card/build.sh" "$src" "$src/mesa" "$tmp/build/runtime/mesa" "$tmp/ui"
cp ui/library ui/runtime/peel build/
python3 "$td/package.py" "$base" "$tmp" "$output"
