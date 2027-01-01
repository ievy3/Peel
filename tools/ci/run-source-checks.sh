#!/usr/bin/env bash
# Checks against the pinned release source archive: source hashes, every core patch at
# fuzz 0, the complete patched trees against patches/core/tree.lock, and host tests that
# compile against that source.
# Usage: run-source-checks.sh <Peel-3DS-v0.2.10-source.tar.gz>
set -euo pipefail
. "$(dirname "$0")/lib.sh"
archive=$(realpath "${1:?pinned source archive}")
td=$ci_td
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT
src=$work/src

unpack() { unpack_source "$archive" "$src"; }
source_hashes() {
    cd "$src"
    python3 -B r22/build.py --check-only
    (cd front && sha256sum -c --quiet ../r22/front-after.sha256)
}
core_patches() {
    # Applies patches/core with --fuzz=0, compares peel_api.h and checks the hash of
    # the whole tree. PEEL_CHECK_ONLY stops before any compiler runs.
    PEEL_CHECK_ONLY=1 bash "$src/standalone/state/build-core.sh" "$src" "$work/core"
}
core_probes() {
    python3 -B "$ci_repo/patches/core/core-probe.py" "$work/core/core-src" "$work/core-probe" \
        --vulkan-tree "$work/core/vulkan/core-src"
    timeout 30 "$work/core-probe"
}
patch_rules() { python3 -B "$ci_repo/patches/core/test-tree.py" "$src"; }
changed_profile() {
    # A PGO build must stop before it configures anything when the profile is not the pinned one.
    local copy=$work/changed log=$work/changed.log
    mkdir "$copy"
    cp -a "$src/." "$copy"
    printf x >>"$copy/standalone/pgo/opengl.tar.gz"
    if PEEL_PGO=1 PEEL_CONFIGURE_ONLY=1 bash "$copy/standalone/state/build-core.sh" "$copy" "$work/changed-core" >"$log" 2>&1; then
        echo "a changed profile was accepted"
        return 1
    fi
    grep -F "differs from the pinned profile" "$log" || { tail "$log"; return 1; }
    [[ -z $(ls -A "$work/changed-core/build") ]]
    rm -rf "$copy" "$work/changed-core"
}
scale() {
    local core=$work/core/core-src
    g++ -std=c++20 -O1 -g -no-pie -fsanitize=undefined,address -fno-omit-frame-pointer \
        -I"$core/src" -I"$core/externals/fmt/include" "$td/play-card/test-scale.cpp" -o "$work/test-scale"
    UBSAN_OPTIONS=halt_on_error=1 "$work/test-scale"
}
vulkan_scale() {
    local core=$work/core/vulkan/core-src mode
    g++ -std=c++20 -O1 -g -no-pie -fsanitize=undefined,address -fno-omit-frame-pointer \
        -I"$core/src" -I"$core/externals/fmt/include" "$ci_repo/patches/vulkan/test-scale.cpp" -o "$work/test-vk-scale"
    for mode in 0 1 2; do
        PEEL_DYNAMIC_SCALE=$mode UBSAN_OPTIONS=halt_on_error=1 "$work/test-vk-scale"
    done
}
loader() { bash "$td/play-card/test-loader.sh" "$src"; }
stream() {
    g++ -O2 -std=c++20 -I"$src/core/externals/xxHash" -I"$td/state" "$td/state/test-stream.cpp" -lzstd -o "$work/test-stream"
    mkdir -p "$work/stream"
    cd "$work/stream"
    "$work/test-stream"
}
boost_archive() {
    # The binary archives of Boost for the two checks below.
    local boost=$work/core/core-src/externals/boost
    [[ ! -d $work/boost ]] || return 0
    mkdir "$work/boost"
    cd "$work/boost"
    find "$boost/libs/serialization/src" -name '*.cpp' ! -name '*w*' ! -name 'xml*' \
        ! -name 'codecvt*' ! -name 'utf8*' ! -name 'polymorphic*' ! -name 'text*' -print0 |
        xargs -0 -n 4 -P "$(nproc)" g++ -O2 -std=c++20 -I"$boost" -c
}
archive_bytes() {
    # The fast path for the page tables must write the same bytes as the plain archive.
    local core=$work/core/core-src
    boost_archive
    g++ -O2 -std=c++20 -I"$core/src" -I"$core/externals/boost" -I"$core/externals/fmt/include" \
        "$td/state/test-archive.cpp" "$work"/boost/*.o -o "$work/test-archive"
    "$work/test-archive"
}
construct() {
    # Loads objects that lead back to each other. Both renderers have the same code for it.
    local core=$work/core/core-src/src tree=$work/construct service=core/hle/service/service.h
    local arbiter=core/hle/kernel/address_arbiter.cpp
    cmp "$core/$service" "$work/core/vulkan/core-src/src/$service"
    cmp "$core/$arbiter" "$work/core/vulkan/core-src/src/$arbiter"
    boost_archive
    mkdir "$tree"
    sed -n '/^#define SERVICE_SERIALIZATION(/,/construct_access;/p' "$core/$service" >"$tree/service-macro.inc"
    sed -n '/^class AddressArbiter::Callback/,/^};/p' "$core/$arbiter" >"$tree/arbiter-callback.inc"
    sed -n '/^namespace boost::serialization {/,$p' "$core/$arbiter" >"$tree/arbiter-construct.inc"
    g++ -O1 -g -std=c++20 -fsanitize=address,undefined -fno-omit-frame-pointer -I"$tree" -I"$core" \
        -I"$core/../externals/boost" -I"$core/../externals/fmt/include" \
        "$td/state/test-construct.cpp" "$work"/boost/*.o -o "$tree/test"
    UBSAN_OPTIONS=halt_on_error=1 "$tree/test"
}
slots() {
    g++ -O2 -std=c++20 -I"$src/core/externals/xxHash" -I"$td/state" "$td/state/test-slots.cpp" -lzstd -o "$work/test-slots"
    mkdir -p "$work/slots"
    cd "$work/slots"
    "$work/test-slots"
}

check "unpack source archive" unpack
check "source hashes (r22/build.py --check-only, front-after)" source_hashes
check "core patches at fuzz 0 (state/build-core.sh, check only)" core_patches
check "Core save, viewport, reads, shader jobs and depth sampling on both renderers" core_probes
check "patches/core/test-tree.py" patch_rules
check "changed PGO profile is refused" changed_profile
check "play-card/test-scale.cpp (ASan, UBSan)" scale
check "vulkan/test-scale.cpp (ASan, UBSan)" vulkan_scale
check "play-card/test-loader.sh" loader
check "state/test-stream.cpp" stream
check "state/test-archive.cpp" archive_bytes
check "state/test-construct.cpp (ASan, UBSan)" construct
check "state/test-slots.cpp" slots
finish "Source checks against v0.2.10"
