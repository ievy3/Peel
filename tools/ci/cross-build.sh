#!/usr/bin/env bash
# Cross-compile the AArch64 programs from this checkout and the pinned source archive:
# the Mesa driver, both cores (no PGO, no LTO), the game frontend, the library, peel-cia and menutrim.
# This proves that the sources build. The results are not the release binaries: the release
# cores use PGO and LTO. Mesa comes from the pinned upstream commit and the patches in this
# checkout (test-device/mesa). The last step packages these files with package.py --rebuilt.
# No release ZIP is an input.
# Usage: cross-build.sh <source.tar.gz> <output-dir>
set -euo pipefail
. "$(dirname "$0")/lib.sh"
archive=$(realpath "${1:?pinned source archive}")
out=$(realpath -m "${2:?new output directory}")
td=$ci_td
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT
src=$work/src
export JOBS=${JOBS:-$(nproc)}

unpack() {
    unpack_source "$archive" "$src"
    mkdir -p "$out"
}
mesa() {
    bash "$td/mesa/build.sh" "$out/mesa"
    python3 "$td/mesa/driver.py" verify "$out/mesa"
}
cores() {
    unset PEEL_PGO
    bash "$src/standalone/state/build-core.sh" "$src" "$work/cores"
    cp -- "$work/cores/azahar_libretro.so" "$work/cores/azahar_dynamic_libretro.so" "$out/"
}
frontend() {
    bash "$src/standalone/play-card/build.sh" "$src" "$src/mesa" "$out/mesa" "$work/ui"
    cp -- "$work/ui/runtime/peel" "$work/ui/library" "$out/"
}
installer() { bash "$td/r25.2/build-cli.sh" "$out/peel-cia"; }
menutrim() { aarch64-linux-gnu-gcc -O2 -Wall -s -o "$out/menutrim" "$td/menutrim/menutrim.c"; }
exports() {
    local lib
    for lib in azahar_libretro.so azahar_dynamic_libretro.so; do
        # Consume the entire symbol table. An early grep -q can cause SIGPIPE
        # in readelf and fail a valid build under pipefail.
        aarch64-linux-gnu-nm -D --defined-only --format=posix "$out/$lib" >"$work/$lib.exports"
        echo "Checking $lib"
        grep -E '^peel_state_v1 [TW] ' "$work/$lib.exports"
    done
    grep -E '^peel_dynamic_status [TW] ' "$work/azahar_dynamic_libretro.so.exports"
}
loading() { bash "$(dirname "$ci_td")/tools/ci/mesa-load.sh" "$out/mesa" "$out"; }
package() {
    # The layout that test-device/build.sh makes, from the files built above.
    local dir=$work/package
    mkdir -p "$dir/build/bin/Release" "$dir/build/runtime"
    ln -s "$src/standalone" "$src/r24u" "$src/licenses" "$src/peel-runtime.json" "$dir/"
    python3 "$td/mesa/driver.py" install "$out/mesa" "$dir/build/runtime/mesa"
    cp -- "$out/azahar_libretro.so" "$dir/build/bin/Release/"
    cp -- "$out/azahar_dynamic_libretro.so" "$out/peel" "$out/library" "$out/peel-cia" "$out/menutrim" "$dir/build/"
    python3 -B "$td/package.py" --rebuilt "$dir" "$out/Peel-3DS-ci.zip"
    python3 -m zipfile -l "$out/Peel-3DS-ci.zip"
}
hashes() {
    (cd "$out" && sha256sum -- mesa/libgallium-26.3.1.so mesa/libEGL.so.1 mesa/libGLESv2.so.2 mesa/libgbm.so.1 mesa/gbm/dri_gbm.so \
        azahar_libretro.so azahar_dynamic_libretro.so peel library peel-cia menutrim) \
        >"$work/sums"
    mv -- "$work/sums" "$out/SHA256SUMS.ci"
    cat -- "$out/SHA256SUMS.ci"
    if [[ -n ${GITHUB_STEP_SUMMARY:-} ]]; then
        printf '\nSHA-256 of this build (the release cores use PGO and LTO, so theirs differ):\n\n```\n%s\n```\n' \
            "$(cat "$out/SHA256SUMS.ci")" >>"$GITHUB_STEP_SUMMARY"
    fi
}

check "unpack source archive" unpack
check "Mesa driver from source (mesa/build.sh)" mesa
check "fixed and dynamic cores (state/build-core.sh, no PGO)" cores
check "game frontend and library (play-card/build.sh)" frontend
check "peel-cia (r25.2/build-cli.sh)" installer
check "menutrim" menutrim
check "core exports" exports
check "driver, frontend and cores load (qemu-user)" loading
check "package without a release ZIP (package.py --rebuilt)" package
check "output hashes" hashes
finish "AArch64 cross build"
