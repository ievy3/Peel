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
# Use the same KMS fallback and audio thresholds as the device build.
sed -n '/^static int duo_submit(/,$p' "$here/duo-output.h" >"$tests/flip.inc"
gcc -std=c11 -Wall -Wextra -Werror -I"$tests" "$here/test-flip.c" -o "$tests/flip"
"$tests/flip"
sed -n '/^static int duo_width(/,/^static uint32_t duo_background(/{/^static uint32_t duo_background(/d;p}' \
    "$here/duo-output.h" >"$tests/layout.inc"
gcc -std=c11 -Wall -Wextra -Werror -I"$tests" "$here/test-layout.c" -lm -o "$tests/layout"
"$tests/layout"
sed -n -e '/^static void audio_window(/,/^}/p' -e '/^static long audio_start_threshold(/,/^}/p' \
    "$app/front/peel.c" >"$tests/audio.inc"
cat >"$tests/audio.c" <<'EOF'
#include <assert.h>
static int a_short;
static unsigned long a_buf;
static long a_target,a_low;
#include "audio.inc"
int main(void) {
    a_buf=8160;
    audio_window(80);
    assert(a_target==80*48);
#ifdef EXPECT_DUO
    assert(a_low==64*48 && audio_start_threshold(0,a_buf)==a_target);
    assert(audio_start_threshold(0,7680)==a_target);
#else
    assert(a_low==52*48 && audio_start_threshold(0,a_buf)==1);
#endif
    a_short=1;
    audio_window(80);
    assert(a_low==52*48 && audio_start_threshold(1,a_buf)==1);
    audio_window(48);
    assert(a_low==32*48 && a_target==48*48);
    a_short=0;
    a_buf=4096;
    audio_window(80);
    assert(a_low==1280 && a_target==2048 && audio_start_threshold(0,a_buf)==1);
}
EOF
sed -n '/^static int repeat_hold_ms(/,/^}/p' "$app/front/peel.c" >"$tests/hold.c"
cat >>"$tests/hold.c" <<'EOF'
#include <assert.h>
int main(void) {
    assert(repeat_hold_ms(.016,.004,.010)==13);
    assert(repeat_hold_ms(.016,.016,.020)==1);
    assert(!repeat_hold_ms(.016,.017,.020));
    assert(!repeat_hold_ms(.016,.003,.034));
    assert(!repeat_hold_ms(.016,-.001,.005));
}
EOF
gcc -std=c11 -Wall -Wextra -Werror "$tests/hold.c" -o "$tests/hold"
"$tests/hold"
# Exercise both wait policies from the production frame loop.
sed -n '/^static double repeat_slack(/,/^}/p' "$app/front/peel.c" >"$tests/pacing.c"
cat >>"$tests/pacing.c" <<'EOF'
#include <assert.h>
int main(void) {
#ifdef EXPECT_DUO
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
for board in rgds duolite; do
    flags=(-include "$here/../$board/platform.h")
    if [[ $board == duolite ]]; then flags+=(-DEXPECT_DUO); fi
    gcc -std=c11 -Wall -Wextra -Werror "${flags[@]}" "$tests/audio.c" -o "$tests/audio"
    "$tests/audio"
    gcc -std=c11 -Wall -Werror "${flags[@]}" "$tests/pacing.c" -o "$tests/pacing"
    "$tests/pacing"
done
gcc -std=gnu11 -Wall -Wextra -Werror -Wno-unused-function -I"$app/standalone/play-card" -I"$here" "$here/test-idle.c" -o "$tests/idle"
mkdir -p "$tests"/lights/{backlight,serial0-0}
# The launcher must restore the level from before the game in both cases.
for leave in '' 1; do (
    cd "$tests"
    for panel in backlight serial0-0; do echo 255 >lights/$panel/max_brightness; echo 200 >lights/$panel/brightness; done
    export PEEL_LIGHT_RESTORE="$tests/levels"
    LEAVE_DIM=$leave ./idle 2>&1 || exit 1
    sed -n '/^# Only undo the last Peel/,/^fi$/p' "$app/standalone/run-peel" | sed 's|/sys/class/backlight|lights|g' | sh -eu
    test "$(cat lights/serial0-0/brightness)" = 100
    test "$(cat lights/backlight/brightness)" = 200
); done
for tree in "$cores"/{,vulkan/}core-src; do
    g++ -std=c++17 -I"$here" -DPEEL_PLATFORM_CONFIG='"platform.h"' -I"$tree/src" -I"$app/standalone/play-card" \
        "$here/test-resolution.cpp" -o "$tests/resolution"
    "$tests/resolution"
done
# The shader generator is shared. Exercise the exact source used by both cores.
src="$cores/core-src"
genpath=src/video_core/shader/generator/glsl_shader_decompiler.cpp
cmp "$src/$genpath" "$cores/vulkan/core-src/$genpath"
g++ -std=c++20 -DNDEBUG -DFMT_HEADER_ONLY -I"$src/src" -I"$src/externals/boost" \
    -I"$src/externals/fmt/include" -I"$src/externals/nihstro/include" -I"$src/externals/xxHash" \
    "$here/test-branches.cpp" "$src/$genpath" -o "$tests/branches"
"$tests/branches"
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
