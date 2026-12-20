#!/usr/bin/env bash
# Build the app package from this checkout and the pinned source archive with build.sh --fast:
# the Mesa driver, both cores (no PGO, no LTO), the game frontend, the library, peel-cia and menutrim.
# Then check the results. This proves that the sources build. The cores are not the release ones,
# which use PGO and LTO. No release ZIP is an input.
# Usage: cross-build.sh <source.tar.gz> <new output directory>
set -euo pipefail
. "$(dirname "$0")/lib.sh"
archive=$(realpath "${1:?pinned source archive}")
out=$(realpath -m "${2:?new output directory}")
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT

build() {
    bash "$ci_repo/build.sh" --fast --source "$archive" "$out"
    python3 "$ci_td/mesa/driver.py" verify "$out/mesa"
}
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
package() { python3 -m zipfile -l "$out/Peel-3DS-local.zip"; }
hashes() {
    (cd "$out" && sha256sum --strict -c SHA256SUMS)
    cat -- "$out/SHA256SUMS" "$out/build.json"
    if [[ -n ${GITHUB_STEP_SUMMARY:-} ]]; then
        printf '\nSHA-256 of this build (the release cores use PGO and LTO, so theirs differ):\n\n```\n%s\n```\n' \
            "$(cat "$out/SHA256SUMS")" >>"$GITHUB_STEP_SUMMARY"
    fi
}

check "build.sh --fast (driver, cores without PGO, programs, package)" build
check "core exports" exports
check "driver, frontend and cores load (qemu-user)" loading
check "package files" package
check "output hashes" hashes
finish "AArch64 cross build"
