#!/usr/bin/env bash
# Build the v0.1.4 picker against the matching, already-released r24u runtime.
set -euo pipefail
td=$(cd "$(dirname "$0")" && pwd)
base=$(realpath "${1:?v0.1.0 installation ZIP}")
src=$(realpath "${2:?extracted v0.1.3 source directory}")
release=$(realpath "${3:?v0.1.3 installation ZIP}")
output=$(realpath -m "${4:?new ZIP path}")
echo "4b99e04ebf9eae0fdad8629420a1ea0303509ed31dd463b633fe5cb1889592ae  $release" | sha256sum -c -
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
cd "$tmp"
ln -s "$td" standalone
ln -s "$src/banana" banana
ln -s "$src/r24u" r24u
ln -s "$src/licenses" licenses
mkdir -p build/bin/Release build/runtime
bash "$src/r22/build-library.sh" banana build/library
unzip -q "$release" 'store/apps/peel3ds/runtime/*'
runtime=store/apps/peel3ds/runtime
cp -a "$runtime/mesa" build/runtime/
cp "$runtime"/{menutrim,peel,azahar_dynamic_libretro.so} build/
cp "$runtime/azahar_libretro.so" build/bin/Release/
sed 's/"release": "v0.1.3"/"release": "v0.1.4"/' "$runtime/peel-runtime.json" > peel-runtime.json
python3 "$td/package.py" "$base" "$tmp" "$output"
