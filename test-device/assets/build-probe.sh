#!/usr/bin/env bash
# Build the input test probe.3dsx from probe.c and compare it with the pinned file.
# Usage: build-probe.sh <new-output-file>
# Needs devkitPro. The pinned file comes from devkitarm-gcc 16.1.0-1, devkitarm-binutils 2.46.0-1,
# devkitarm-newlib 4.6.0.20260123-5, devkitarm-crtls 1.2.6-1, libctru 2.7.0-1 and 3dstools 1.3.1-3.
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
out=$(realpath -m "${1:?new output file}")
[[ ! -e $out ]] || { echo "$out already exists" >&2; exit 1; }
export DEVKITPRO=${DEVKITPRO:-/opt/devkitpro}
export DEVKITARM=${DEVKITARM:-$DEVKITPRO/devkitARM}
export PATH="$DEVKITPRO/tools/bin:$DEVKITARM/bin:$PATH"
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
arch=(-march=armv6k -mtune=mpcore -mfloat-abi=hard -mtp=soft)
arm-none-eabi-gcc "${arch[@]}" -O2 -Wall -Wextra -D__3DS__ -mword-relocations -I"$DEVKITPRO/libctru/include" \
    -specs=3dsx.specs "$here/../probe.c" -L"$DEVKITPRO/libctru/lib" -lctru -lm -o "$tmp/probe.elf"
3dsxtool "$tmp/probe.elf" "$tmp/probe.3dsx"
cp -- "$tmp/probe.3dsx" "$out"
sha256sum -- "$out"
if cmp -s -- "$out" "$here/files/probe.3dsx"; then
    echo "Same as files/probe.3dsx."
else
    echo "Differs from files/probe.3dsx. Compare the tool versions:" >&2
    arm-none-eabi-gcc --version | head -1 >&2
    exit 1
fi
