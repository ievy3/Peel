#!/usr/bin/env bash
# Build the shared-font fork ZIP from the pinned v0.1.10 inputs.
#
# Usage:
#   bash test-device/build-sharedfont.sh \
#     <Peel-3DS-v0.1.0-BananaOS-aarch64.zip> \
#     <Peel-3DS-v0.1.10-source.tar.gz> \
#     <Peel-3DS-v0.1.10-BananaOS-aarch64.zip> \
#     <output.zip>
#
# The cross build environment is the one described in test-device/README.md.
# Set PEEL_BUILD_ENV to a script to configure a local toolchain or adapt the
# extracted source tree before the build. Set WORKDIR to keep the work tree.
set -euo pipefail

here=$(cd "$(dirname "$0")" && pwd)

usage() {
    sed -n '2,14p' "$0" >&2
    exit 2
}

[ "$#" -eq 4 ] || usage

base=$(realpath "${1:?v0.1.0 installation ZIP}")
source_tar=$(realpath "${2:?v0.1.10 source archive}")
release=$(realpath "${3:?v0.1.10 installation ZIP}")
output=$(realpath -m "${4:?output ZIP path}")

check() {
    local expected=$1 file=$2 actual
    actual=$(sha256sum "$file" | awk '{print $1}')
    if [ "$actual" != "$expected" ]; then
        echo "Wrong input: $file" >&2
        echo "  expected $expected" >&2
        echo "  actual   $actual" >&2
        exit 1
    fi
}
check 67aed5d08e4b8726b73de32de7618e2a9dad2c15bf5ceb9636e08f3253967b5e "$base"
check ff0cbc0735157c229ee71d539b868531f4452bb4fa6aea3d4958e5becacc66e3 "$source_tar"
check cba79019f503d27e5bf3831a09b36d9a7ca293d73b5615d71bbdc86c84a4c194 "$release"

[ ! -e "$output" ] || { echo "Output already exists: $output" >&2; exit 2; }

cleanup=
if [ -n "${WORKDIR:-}" ]; then
    work=$(realpath -m "$WORKDIR")
    [ ! -e "$work" ] || { echo "WORKDIR already exists: $work" >&2; exit 2; }
    mkdir -p "$work"
else
    work=$(mktemp -d)
    cleanup=$work
fi

cleanup_work() {
    [ -z "$cleanup" ] || rm -rf -- "$cleanup"
}
trap cleanup_work EXIT

tar -xzf "$source_tar" -C "$work"

# The core is not in this repository. Put the fork app tree into the extracted
# source package's standalone directory, as the release build expects.
rm -rf "$work/standalone"
cp -a "$here" "$work/standalone"
test -f "$work/standalone/r28/shared-font-r28.patch"
grep -Fq 'r28/shared-font-r28.patch' "$work/standalone/state/build-core.sh"

if [ -n "${PEEL_BUILD_ENV:-}" ]; then
    # The hook may export cross-build paths or adapt the extracted tree.
    # shellcheck disable=SC1090
    . "$PEEL_BUILD_ENV"
fi

: "${PEEL_PGO:=1}"
export PEEL_PGO
bash "$work/standalone/build.sh" "$base" "$work" "$release" "$output"
