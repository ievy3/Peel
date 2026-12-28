#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
app=$(realpath "$1")
base=$(realpath "$2")
cores=$(realpath "$3")
tests=$(mktemp -d "$app/tests-XXXXXXXX")
for file in "$app"/standalone/{play.sh,run-peel} "$here/Peel Duo Lite.sh"; do sh -n "$file"; done
gcc -std=c11 -O2 -Wall -Wextra -Werror "$here/test-menu.c" -o "$tests/menu"
"$tests/menu"
python3 "$here/test-launch.py" "$app"
# Exercise both wait policies from the production frame loop.
sed -n '/^static double repeat_slack(/,/^}/p' "$app/front/peel.c" >"$tests/pacing.c"
cat >>"$tests/pacing.c" <<'EOF'
#include <assert.h>
int main(void) {
#ifdef PEEL_DUOLITE
    assert(repeat_slack(16,4,12)==2);
    assert(repeat_slack(16,15,12)==0);
    assert(repeat_slack(16,4,5)==0);
#else
    assert(repeat_slack(16,15,12)==2);
    assert(repeat_slack(16,2,20)==0);
#endif
    assert(repeat_slack(16,12,1)==0);
    assert(repeat_slack(16,17,4)==0);
}
EOF
for board in -DPEEL_DUOLITE -UPEEL_DUOLITE; do
    gcc -std=c11 -Wall -Werror "$board" "$tests/pacing.c" -o "$tests/pacing"
    "$tests/pacing"
done
for tree in "$cores"/{,vulkan/}core-src; do
    g++ -std=c++17 -DPEEL_DUOLITE -I"$tree/src" -I"$app/standalone/play-card" \
        "$here/test-resolution.cpp" -o "$tests/resolution"
    "$tests/resolution"
done
arm=("${QEMU:-qemu-aarch64}" -cpu cortex-a53 -L /usr/aarch64-linux-gnu
     -E LD_LIBRARY_PATH=/usr/lib/aarch64-linux-gnu:"${GLES_LIBDIR:-/usr/lib/aarch64-linux-gnu}")
(cd "$app/build" && "${arm[@]}" ./library --duo-test)
if "${arm[@]}" "$app/build/peel" >"$tests/usage" 2>&1; then exit 1; fi
grep -F 'usage: peel core.so game' "$tests/usage"
aarch64-linux-gnu-readelf --dyn-syms -W "$app/build/peel" | grep -w peel_pick_mii_v1
gcc -I"$base/mesa/include" "$here"/{test-gl,duo-gl}.c -l:libEGL.so.1 -l:libGLESv2.so.2 -o "$tests/gl"
LIBGL_ALWAYS_SOFTWARE=1 "$tests/gl"
# Probe the block emitted by the actual core generator, including the non-wide vertex path.
gen="$cores/core-src/src/video_core/shader/generator/glsl_shader_gen.cpp"
sed -n '/^constexpr std::string_view VSUniformBlockHead/,/^\/\/\/ The depth of the PICA/p' "$gen" >"$tests/block.inc"
g++ -std=c++17 -I"$tests" -I"$base/mesa/include" "$here/test-shader.cpp" \
    -l:libEGL.so.1 -l:libGLESv2.so.2 -o "$tests/link"
LIBGL_ALWAYS_SOFTWARE=1 "$tests/link"
for name in core-test probe-test; do
    aarch64-linux-gnu-gcc -std=gnu11 -march=armv8-a -mno-outline-atomics \
        -I"$base/core/externals/libretro-common/libretro-common/include" \
        "$here/$name.c" -ldl -o "$tests/$name"
done
for core in "$cores"/{azahar_libretro,azahar_vulkan_libretro}.so; do
    "${arm[@]}" "$tests/core-test" "$core"
    if [[ ${PEEL_PROBE:-0} == 1 ]]; then
        scratch=$(mktemp -d "$tests/state-XXXXXXXX")
        (cd "$scratch" && timeout 300 "${arm[@]}" "$tests/probe-test" "$core" \
            "$app/standalone/assets/files/probe.3dsx" "$app/standalone/runtime/core-options.cfg")
    fi
done
if [[ ${PEEL_TEST_MESA:-0} == 1 ]]; then
    for renderer in gles vulkan; do
        bash "$here/test-renderers.sh" "$app" "$base" "$cores" "$renderer"
    done
fi
