#!/usr/bin/env bash
# Cross-compile the AArch64 programs from this checkout and the pinned source archive:
# both cores (no PGO, no LTO), the game frontend, the library, peel-cia and menutrim.
# This proves that the sources build. The results are not the release binaries: the release
# cores use PGO and LTO. Mesa is not built; the frontend links against the Mesa libraries in
# the pinned app ZIP.
# Usage: cross-build.sh <source.tar.gz> <app.zip> <output-dir>
set -euo pipefail
. "$(dirname "$0")/lib.sh"
archive=$(realpath "${1:?pinned source archive}")
zip=$(realpath "${2:?pinned app ZIP}")
out=$(realpath -m "${3:?new output directory}")
td=$ci_td
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT
src=$work/src
export JOBS=${JOBS:-$(nproc)}

unpack() {
    unpack_source "$archive" "$src"
    mkdir -p "$work/app" "$out"
    # The frontend links against the shipped Mesa libraries. The ZIP is pinned by SHA-256;
    # this also compares libgallium with r35net/SHA256SUMS, as build.sh does.
    unzip -q "$zip" 'store/apps/peel3ds/runtime/mesa/*' -d "$work/app"
    (cd "$work/app/store/apps/peel3ds" && grep '  runtime/mesa/' "$td/r35net/SHA256SUMS" | sha256sum -c --quiet -)
}
cores() {
    unset PEEL_PGO
    bash "$src/standalone/state/build-core.sh" "$src" "$work/cores"
    cp -- "$work/cores/azahar_libretro.so" "$work/cores/azahar_dynamic_libretro.so" "$out/"
}
frontend() {
    bash "$src/standalone/play-card/build.sh" "$src" "$src/mesa" "$work/app/store/apps/peel3ds/runtime/mesa" "$work/ui"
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
hashes() {
    (cd "$out" && sha256sum -- azahar_libretro.so azahar_dynamic_libretro.so peel library peel-cia menutrim) \
        >"$work/sums"
    mv -- "$work/sums" "$out/SHA256SUMS.ci"
    cat -- "$out/SHA256SUMS.ci"
    if [[ -n ${GITHUB_STEP_SUMMARY:-} ]]; then
        printf '\nSHA-256 of this build (not comparable with the release, which uses PGO and LTO):\n\n```\n%s\n```\n' \
            "$(cat "$out/SHA256SUMS.ci")" >>"$GITHUB_STEP_SUMMARY"
    fi
}

check "unpack source archive and shipped Mesa" unpack
check "fixed and dynamic cores (state/build-core.sh, no PGO)" cores
check "game frontend and library (play-card/build.sh)" frontend
check "peel-cia (r25.2/build-cli.sh)" installer
check "menutrim" menutrim
check "core exports" exports
check "output hashes" hashes
finish "AArch64 cross build"
