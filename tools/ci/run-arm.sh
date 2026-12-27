#!/usr/bin/env bash
# AArch64 checks under qemu-user against the cores, installer and probe shipped in v0.2.10.
# The test programs and manage.py come from this checkout; the AArch64 binaries come from
# the release, so a core change in a pull request is not exercised here (see cross-build.yml).
# Usage: run-arm.sh <source.tar.gz> <Peel-3DS-v0.2.10-BananaOS-aarch64.zip>
set -euo pipefail
. "$(dirname "$0")/lib.sh"
archive=$(realpath "${1:?pinned source archive}")
zip=$(realpath "${2:?pinned app ZIP}")
td=$ci_td
# The pinned v0.2.10 archive predates per-renderer packaging.
export PEEL_TEST_SECOND_CORE=azahar_dynamic_libretro.so
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT
src=$work/src
app=$work/app/store/apps/peel3ds
qemu=(qemu-aarch64 -L /usr/aarch64-linux-gnu)

unpack() {
    unpack_source "$archive" "$src"
    mkdir -p "$work/app"
    unzip -q "$zip" 'store/apps/peel3ds/*' -d "$work/app"
    # Test this checkout's library tools with the shipped installer and cores.
    cp -- "$src/standalone/manage.py" "$app/manage.py"
    PEEL_CHECK_ONLY=1 bash "$src/standalone/state/build-core.sh" "$src" "$work/core"
}
session() {
    # state/slots.h needs xxhash.h; play-card/build.sh and test.sh set the same path.
    export CPATH="$src/core/externals/xxHash${CPATH:+:$CPATH}"
    bash "$td/play-card/test-session-arm.sh" "$src" "$app/runtime"
}
flags() { bash "$td/r25.2/test-flags.sh" "$app/runtime"; }
installer_check() { QEMU=1 python3 -B "$td/r25.2/test-install.py" "$app"; }
shadow() {
    # r30/README.md, "Shadow regression check".
    local core=$work/core/core-src probe=$work/shadow
    mkdir -p "$probe"
    cd "$core"
    aarch64-linux-gnu-g++ -std=c++20 -O2 -Isrc -Iexternals/xxHash -Iexternals/fmt/include \
        -Iexternals/boost -Iexternals/boost/boost -Iexternals/nihstro/include \
        "$td/r30/test-shadow.cpp" "$app/runtime/azahar_libretro.so" -Wl,--allow-shlib-undefined -o "$probe/test-shadow"
    for lib in azahar_libretro.so azahar_dynamic_libretro.so; do
        echo "Checking $lib"
        ln -sf "$app/runtime/$lib" "$probe/azahar_libretro.so"
        "${qemu[@]}" -E LD_LIBRARY_PATH="$probe:/usr/lib/aarch64-linux-gnu" "$probe/test-shadow"
    done
}
state_core() {
    # state/README.md, "Rebuild and test": software renderer, disposable HOME, bundled probe.
    aarch64-linux-gnu-gcc -O2 -I"$src/core/externals/libretro-common/libretro-common/include" \
        "$td/state/test-core.c" -ldl -o "$work/test-core"
    # The README runs the fixed core only; the dynamic core needs the GLES variant on hardware.
    mkdir "$work/probe-home"
    cd "$work/probe-home"
    HOME="$PWD" REPEAT=1 timeout 900 "${qemu[@]}" "$work/test-core" "$app/runtime/azahar_libretro.so" "$app/probe.3dsx"
}

check "unpack source, app ZIP and patched core headers" unpack
check "play-card/test-session-arm.sh" session
check "r25.2/test-flags.sh" flags
check "r25.2/test-install.py (QEMU=1)" installer_check
check "r30/test-shadow.cpp" shadow
check "state/test-core.c (probe, software renderer)" state_core
finish "AArch64 checks under qemu-user"
