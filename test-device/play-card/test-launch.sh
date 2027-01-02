#!/usr/bin/env bash
# Exercise the real supervisor and option layering with isolated data and a stub game.
set -euo pipefail
td=$(cd "$(dirname "$0")/.." && pwd)
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
cd "$tmp"
if [[ $td != */standalone ]]; then
    bash "$td/sources.sh" "$tmp/standalone"
    td=$tmp/standalone
fi
mkdir -p runtime/mesa data/peel/games data/banana run
cp "$td/play.sh" .
sed -e "s|/data/|$tmp/data/|g" -e "s|/run/peel-options|$tmp/run/peel-options|g" -e "s|/run/peel-index|$tmp/run/peel-index|g" "$td/run-peel" > run-peel
cp "$td/runtime/core-options.cfg" "$td/vulkan/vulkan.sh" runtime/
# A working marker and directory must not flush other mounted cards.
# A missing marker must still use the compatibility fallback.
(
    vulkan_mark="$tmp/data/peel/vulkan-failed"
    sync() { echo fallback >> sync.calls; }
    sed -n '/^ *python3 -ISB - "\$vulkan_mark"/,/^PY$/p' run-peel > marker.sh
    test -s marker.sh
    echo key > "$vulkan_mark"
    source marker.sh
    test ! -e sync.calls
    grep -Fxq key "$vulkan_mark"
    rm "$vulkan_mark"
    source marker.sh
    grep -Fxq fallback sync.calls
)
echo 'PASS Vulkan marker sync and fallback'

# A cold cache should not allocate all the default database parts on SD.
# A sparse older cache can still contain entries beyond the new limit.
(
    MESA_SHADER_CACHE_DIR="$tmp/cache"
    unset MESA_DISK_CACHE_DATABASE MESA_DISK_CACHE_DATABASE_NUM_PARTS
    sed -n '/^export MESA_DISK_CACHE_DATABASE=/,/^fi$/p' run-peel > parts.sh
    source parts.sh
    test "$MESA_DISK_CACHE_DATABASE_NUM_PARTS" = 16
    unset MESA_DISK_CACHE_DATABASE_NUM_PARTS
    mkdir -p "$db/part0" "$db/part15"
    source parts.sh
    test "$MESA_DISK_CACHE_DATABASE_NUM_PARTS" = 16
    unset MESA_DISK_CACHE_DATABASE_NUM_PARTS
    mkdir "$db/part49"
    source parts.sh
    test -z "${MESA_DISK_CACHE_DATABASE_NUM_PARTS+x}"
    MESA_DISK_CACHE_DATABASE_NUM_PARTS=8
    source parts.sh
    test "$MESA_DISK_CACHE_DATABASE_NUM_PARTS" = 8
    unset MESA_DISK_CACHE_DATABASE_NUM_PARTS
    MESA_DISK_CACHE_DATABASE=0
    MESA_SHADER_CACHE_DIR="$tmp/other"
    source parts.sh
    test -z "${MESA_DISK_CACHE_DATABASE_NUM_PARTS+x}"
)
echo 'PASS cold Mesa layout, existing sparse cache and environment overrides'

# The list of known shaders is in memory while a game runs, the shaders themselves stay on the card.
(
    export MESA_SHADER_CACHE_DIR="$tmp/index-cache" MESA_DISK_CACHE_DATABASE=1 MESA_DISK_CACHE_DATABASE_NUM_PARTS=16
    sed -n "/^index_dir=''/,/^# PAN_JM_OVERLAP/p" run-peel > index.sh
    source index.sh
    card=$MESA_SHADER_CACHE_DIR/mesa_shader_cache_db
    index_in_memory
    live=$index_dir/mesa_shader_cache_db
    test -d "$live/part15/" && test ! -e "$live/index"
    echo shaders > "$live/part3/mesa_cache.db"; echo one > "$live/index"
    index_to_card
    test ! -e "${live%/*}" && test -z "$index_dir"
    grep -Fxq shaders "$card/part3/mesa_cache.db" && grep -Fxq one "$card/index"
    index_in_memory
    grep -Fxq one "$index_live/index"
    echo two > "$index_live/index"
    grep -Fxq one "$card/index"
    index_to_card
    grep -Fxq two "$card/index" && test ! -e "$card/index.new"
    # An index that never came to be leaves the old one alone
    index_in_memory; rm "$index_live/index"; index_to_card
    grep -Fxq two "$card/index"
    # Older caches with more parts, and the layout without a database, stay on the card
    unset MESA_DISK_CACHE_DATABASE_NUM_PARTS; index_in_memory; test -z "$index_dir"
    MESA_DISK_CACHE_DATABASE_NUM_PARTS=16 MESA_DISK_CACHE_DATABASE=0
    index_in_memory; test -z "$index_dir"
    # No room for it: the game uses the card
    MESA_DISK_CACHE_DATABASE=1; rm -r "$card"; echo > "$card"
    index_in_memory; test -z "$index_dir"
    test -z "$(ls -d "$tmp"/run/peel-index.* 2>/dev/null)"
)
echo 'PASS the list of known shaders in memory and back on the card'

# Check the early read hint against a fake clock and fake memory samples.
sed -n '/python3 -ISB - "\$hint_core"/,/^PY$/p' run-peel | sed '1d;$d' > hint.py
test -s hint.py
python3 -ISB - <<'PY'
import io, os, sys, tempfile, time
from unittest.mock import patch
code = compile(open("hint.py").read(), "hint.py", "exec")
with tempfile.NamedTemporaryFile() as f:
    sys.argv = ["hint.py", f.name]
    def simulate(kib, length, tick):
        f.truncate(length)
        calls = []
        def advise(fd, offset, size, why):
            assert why == os.POSIX_FADV_WILLNEED and size <= 256*1024
            assert offset == sum(calls) and offset+size <= length
            calls.append(size)
        with patch("os.posix_fadvise", advise), patch("time.monotonic", side_effect=tick):
            try:
                exec(code, {"open":lambda p, *a: io.StringIO("MemAvailable: %d kB\n" % kib)
                            if p == "/proc/meminfo" else open(p, *a)})
            except SystemExit as e:
                assert e.code == 0
        return sum(calls)
    assert simulate(120000, 500000, [0]) == 0
    assert simulate(400000, 500000, [0,0,0]) == 500000
    assert simulate(400000, 20000000, [0]*41) == 10*1024*1024
    assert simulate(400000, 500000, [0,0,1]) == 256*1024
PY
echo 'PASS low memory, short core, early read budget and timeout'

touch runtime/azahar_libretro.so Demo.3dsx
export PEEL_LAB_CONTEXT=18645 PEEL_GAME_SETTINGS="$tmp/data/peel/games/123.conf"
export BANANA_DATA="$tmp/data/banana"
echo 'peel_screen_fit = aspect' > data/banana/settings.conf
printf 'peel_resolution = 2\npeel_ff_limit = 1.5\npeel_fps = on\n' > data/peel/settings.conf
cat > "$PEEL_GAME_SETTINGS" <<'SETTINGS'
peel_ff_limit = 3
peel_theme = dark
peel_fps = temp
peel_resolution = 0.75
peel_screen_fit = crop
peel_upscaling = sgsr1
peel_sharpness = 150
peel_texture_sampling = Linear
SETTINGS
cat > runtime/peel <<'GAME'
#!/bin/sh
set -eu
test "$PEEL_LAB_CONTEXT" = 18645
test "${PEEL_GL_GPU_GS:-default}" = "${expected_gpu:-default}"
test "$PEEL_RUN_DIAGNOSTICS:$PEEL_VOLUME_INDICATOR" = "${expected_notices:-1:1}"
test "$PEEL_SCREEN_OFF" = "${expected_screen_off:-5}"
test "${PEEL_ACHIEVEMENTS:-unset}" = "${expected_achievements:-unset}"
test "${PEEL_SHARED_FONT:-}" = "${expected_font:-}"
test "$1" = "$PWD/runtime/azahar_libretro.so"
test "$PEEL_GL_GENERAL_FS:$PEEL_GL_SHADER_AHEAD:$PEEL_GLSL_TIDY_VS" = "1:${expected_ahead:-1}:1"
test -f "$PEEL_GAME_SETTINGS"
test "$PEEL_VERT_PLUS" = "${expected_vert:-off}"
test "$PEEL_SCREEN_FIT" = "${expected_fit:-crop}"
test "$PEEL_FF_LIMIT:$PEEL_FPS" = "${expected_ff_fps:-3:2}"
test "${PEEL_GL_FRAMESKIP:-0}" = "${expected_skip:-1}"
test "$PEEL_SCREEN_FILTER:$PEEL_FILTER_STRENGTH:$PEEL_FILTER_SCREEN:$PEEL_COLOR_CORRECTION" = "${expected_filter:-:::}"
case "$PEEL_SCREEN_FILTER" in
    off|'') if grep -q '^citra_output_resolution_factor =' "$PEEL_OPTS"; then exit 1; fi ;;
    *) grep -Fxq 'citra_output_resolution_factor = "2"' "$PEEL_OPTS" ;;
esac
test "${PEEL_FF_AUDIO:-game}" = "${expected_audio:-game}"
test "${PEEL_R2_TILT:-0}" = "${expected_tilt:-0}"
grep -Fxq 'citra_enable_motion = "enabled"' "$PEEL_OPTS"
grep -Fxq 'citra_motion_sensitivity = "1.0"' "$PEEL_OPTS"
test "$PEEL_TILT_DEADZONE" = "${expected_zone:-15}"
grep -Fxq "citra_analog_deadzone = \"$PEEL_TILT_DEADZONE\"" "$PEEL_OPTS"
grep -Fxq "citra_resolution_factor = \"${expected_res:-0.75}\"" "$PEEL_OPTS"
grep -Fxq 'citra_screen_upscaling = "sgsr1"' "$PEEL_OPTS"
grep -Fxq 'citra_screen_upscaling_sharpness = "150"' "$PEEL_OPTS"
grep -Fxq 'citra_texture_sampling = "Linear"' "$PEEL_OPTS"
grep -Fxq "citra_analog_function = \"$expected_stick\"" "$PEEL_OPTS"
test "$(grep -c '^citra_resolution_factor ' "$PEEL_OPTS")" = 1
test "$PEEL_THEME" = "$expected_theme"
test "$PEEL_RIGHT_STICK_OFF" = "${expected_off:-0}"
test "$(grep -c '^citra_language_value ' "$PEEL_OPTS")" = 1
test "$(grep -c '^citra_region_value ' "$PEEL_OPTS")" = 1
grep -Fxq "citra_language_value = \"$expected_lang\"" "$PEEL_OPTS"
grep -Fxq "citra_region_value = \"$expected_region\"" "$PEEL_OPTS"
grep -Fxq "citra_factor_3d = \"${expected_slider:-0}\"" "$PEEL_OPTS"
test "$(grep -c '^citra_simulate_3ds_gpu_timings = "enabled"$' "$PEEL_OPTS")" = "${expected_timing:-0}"
touch "$PEEL_LOG"
touch game-ran
GAME
cat > library <<'PICKER'
#!/bin/sh
set -eu
test "$1" = --return
test "$3" = 123
test -f game-ran
test -z "${PEEL_RESTORE_MODE:-}"
touch picker-returned
PICKER
chmod +x runtime/peel library
export expected_lang=English expected_region=Auto
export expected_theme=dark
export expected_stick=c_stick
sh ./play.sh Demo.3dsx 0 123 ""
grep -Fxq '[launcher] exit=0 memory_guard=0' data/peel/last.log
cp data/peel/settings.conf before-filter
cp "$PEEL_GAME_SETTINGS" before-ahead
echo 'peel_shader_freeze = skip' >> data/peel/settings.conf
expected_ahead=0 sh ./run-peel Demo.3dsx
PEEL_GAME_LOOKAHEAD=1 sh ./run-peel Demo.3dsx
echo 'peel_shader_lookahead = off' >> data/peel/settings.conf
PEEL_GAME_LOOKAHEAD=1 expected_ahead=0 sh ./run-peel Demo.3dsx
echo 'peel_shader_lookahead = on' >> "$PEEL_GAME_SETTINGS"
sh ./run-peel Demo.3dsx
PEEL_GL_SHADER_AHEAD=0 expected_ahead=0 sh ./run-peel Demo.3dsx
echo 'peel_shader_lookahead = off' >> "$PEEL_GAME_SETTINGS"
PEEL_GAME_LOOKAHEAD=1 expected_ahead=0 sh ./run-peel Demo.3dsx
cp before-filter data/peel/settings.conf
sh ./run-peel Demo.3dsx
cp before-ahead "$PEEL_GAME_SETTINGS"
echo "PASS skip lookahead default, overrides, environment opt-out and unchanged wait mode"
# What a game starts with stands above the global value and below the game's own.
export PEEL_GAME_PRESET='peel_3d_slider = on
peel_gpu_timing = on
'
expected_slider=1 expected_timing=1 sh ./run-peel Demo.3dsx
printf 'peel_3d_slider = off\npeel_gpu_timing = off\n' >> data/peel/settings.conf
expected_slider=1 expected_timing=1 sh ./run-peel Demo.3dsx
echo 'peel_3d_slider = off' >> "$PEEL_GAME_SETTINGS"
expected_timing=1 sh ./run-peel Demo.3dsx
PEEL_GAME_PRESET='peel_gpu_timing = yes' sh ./run-peel Demo.3dsx
# A value for MaliSX2 needs that driver, and Vulkan.
export PEEL_GAME_PRESET='peel_3d_slider = with-malisx2
'
cp "$PEEL_GAME_SETTINGS" before-malisx2
sed -i '/^peel_3d_slider/d;/^peel_vulkan_driver/d;/^peel_renderer/d' "$PEEL_GAME_SETTINGS"
sh ./run-peel Demo.3dsx
echo 'peel_vulkan_driver = malisx2' >> "$PEEL_GAME_SETTINGS"
echo 'peel_renderer = opengl' >> "$PEEL_GAME_SETTINGS"
sh ./run-peel Demo.3dsx
cp before-malisx2 "$PEEL_GAME_SETTINGS"
unset PEEL_GAME_PRESET
sh ./run-peel Demo.3dsx
printf 'peel_3d_slider = on\npeel_gpu_timing = on\n' >> "$PEEL_GAME_SETTINGS"
expected_slider=1 expected_timing=1 sh ./run-peel Demo.3dsx
cp before-filter data/peel/settings.conf
cp before-ahead "$PEEL_GAME_SETTINGS"
echo "PASS starting values of a game, invalid ones, global and own overrides"
cp "$PEEL_GAME_SETTINGS" before-game
PEEL_RESTORE_MODE=2 PEEL_QUICK_LOAD=rescue expected_res=1 sh ./play.sh Demo.3dsx 0 123 ""
PEEL_RESTORE_MODE=1 PEEL_QUICK_LOAD=1 expected_res=1 sh ./run-peel Demo.3dsx
PEEL_RESTORE_MODE=2 PEEL_RESUME_SLOT=3 expected_res=1 sh ./run-peel Demo.3dsx
PEEL_RESTORE_MODE=0 PEEL_QUICK_LOAD=rescue sh ./run-peel Demo.3dsx
PEEL_RESTORE_MODE=2 sh ./run-peel Demo.3dsx
cmp "$PEEL_GAME_SETTINGS" before-game
echo "PASS restore-only scale ceiling, unchanged profile and normal launch"
printf 'peel_screen_filter = soft\npeel_filter_strength = 75\npeel_filter_screen = both\npeel_color_correction = on\n' >> data/peel/settings.conf
expected_filter=soft:75:both:on sh ./run-peel Demo.3dsx
printf 'peel_screen_filter = rgb\npeel_filter_strength = 999\npeel_filter_screen = bottom\n' >> "$PEEL_GAME_SETTINGS"
expected_filter=rgb:75:bottom:on sh ./run-peel Demo.3dsx
echo 'peel_screen_filter = off' >> "$PEEL_GAME_SETTINGS"
expected_filter=off:75:bottom:on sh ./run-peel Demo.3dsx
echo 'peel_vert_plus = auto' >> data/peel/settings.conf
expected_vert=auto expected_filter=off:75:bottom:on sh ./run-peel Demo.3dsx
echo 'peel_vert_plus = on' >> "$PEEL_GAME_SETTINGS"
expected_vert=on expected_filter=off:75:bottom:on sh ./run-peel Demo.3dsx
echo 'peel_vert_plus = off' >> "$PEEL_GAME_SETTINGS"
expected_filter=off:75:bottom:on sh ./run-peel Demo.3dsx
cp before-filter data/peel/settings.conf
cp before-game "$PEEL_GAME_SETTINGS"
echo "PASS filter off, global, per-game, invalid strength and independent color correction"
echo 'peel_ff_audio = normal' >> data/peel/settings.conf
expected_audio=normal sh ./run-peel Demo.3dsx
echo 'peel_ff_audio = game' >> "$PEEL_GAME_SETTINGS"
PEEL_FF_AUDIO=normal sh ./run-peel Demo.3dsx
echo 'peel_ff_audio = normal' >> "$PEEL_GAME_SETTINGS"
expected_audio=normal sh ./run-peel Demo.3dsx
echo 'peel_ff_audio = game' >> "$PEEL_GAME_SETTINGS"
echo "PASS fast-forward audio default and per-title overrides"
echo 'peel_theme = light' >> data/peel/settings.conf
export expected_theme=light
echo "peel_right_stick = c_stick_and_touchscreen" >> "$PEEL_GAME_SETTINGS"
export expected_stick=c_stick_and_touchscreen
test -f picker-returned
cmp "$td/runtime/core-options.cfg" runtime/core-options.cfg
echo "PASS launch context, five game overrides, intact base options and return to picker"
printf 'language = ko\npeel_language = Spanish\npeel_region = Europe\n' >> data/peel/settings.conf
export expected_lang=Spanish expected_region=Europe
sh ./run-peel Demo.3dsx
cp "$PEEL_GAME_SETTINGS" saved.conf
echo "peel_right_stick = off" >> "$PEEL_GAME_SETTINGS"
expected_off=1 expected_stick=touchscreen_pointer sh ./run-peel Demo.3dsx
cp saved.conf "$PEEL_GAME_SETTINGS"
echo "peel_right_stick = off" >> data/peel/settings.conf
sh ./run-peel Demo.3dsx
sed '/^peel_right_stick = /d' saved.conf > "$PEEL_GAME_SETTINGS"
expected_off=1 expected_stick=touchscreen_pointer sh ./run-peel Demo.3dsx
sed -i '/^peel_right_stick = /d' data/peel/settings.conf
cp saved.conf "$PEEL_GAME_SETTINGS"
echo "PASS right stick Off, global inheritance and explicit per-game override"
printf 'peel_language = English\npeel_region = USA\n' >> "$PEEL_GAME_SETTINGS"
expected_lang=English expected_region=USA sh ./run-peel Demo.3dsx
cp saved.conf "$PEEL_GAME_SETTINGS"
printf 'peel_language = invalid\npeel_region = outdated\n' >> "$PEEL_GAME_SETTINGS"
sh ./run-peel Demo.3dsx
cp saved.conf "$PEEL_GAME_SETTINGS"
# Unknown per-game values fall back to the global ones, as in the library.
sed -e 's/^peel_resolution = .*/peel_resolution = 9/' -e 's/^peel_ff_limit = .*/peel_ff_limit = 9/' \
    -e 's/^peel_fps = .*/peel_fps = bogus/' -e 's/^peel_screen_fit = .*/peel_screen_fit = wide/' saved.conf > "$PEEL_GAME_SETTINGS"
expected_res=2 expected_ff_fps=1.5:1 expected_fit=aspect sh ./run-peel Demo.3dsx
# Only the last line of a file counts: an earlier valid line does not hide a later invalid one.
printf 'peel_resolution = 1\npeel_resolution = 9\n' >> "$PEEL_GAME_SETTINGS"
expected_res=2 expected_ff_fps=1.5:1 expected_fit=aspect sh ./run-peel Demo.3dsx
cp saved.conf "$PEEL_GAME_SETTINGS"
echo "PASS invalid per-game values fall back to the global ones"
sh ./run-peel Demo.3dsx
cp data/peel/settings.conf defaults.conf
PEEL_GL_GPU_GS=2 expected_gpu=2 sh ./run-peel Demo.3dsx
PEEL_GAME_CPU_GS=1 expected_gpu=0 sh ./run-peel Demo.3dsx
PEEL_GAME_CPU_GS=1 PEEL_GL_GPU_GS=2 expected_gpu=2 sh ./run-peel Demo.3dsx
echo "peel_gpu_gs = on" >> data/peel/settings.conf
PEEL_GAME_CPU_GS=1 sh ./run-peel Demo.3dsx
echo "peel_gpu_gs = off" >> data/peel/settings.conf
expected_gpu=0 sh ./run-peel Demo.3dsx
echo "peel_gpu_gs = on" >> "$PEEL_GAME_SETTINGS"
PEEL_GL_GPU_GS=0 sh ./run-peel Demo.3dsx
cp defaults.conf data/peel/settings.conf
cp saved.conf "$PEEL_GAME_SETTINGS"
echo "peel_gpu_gs = off" >> "$PEEL_GAME_SETTINGS"
expected_gpu=0 sh ./run-peel Demo.3dsx
cp saved.conf "$PEEL_GAME_SETTINGS"
echo "PASS GPU geometry default, compare mode, global and per-game overrides"
printf 'peel_r2_tilt = on\npeel_deadzone = 20\n' >> data/peel/settings.conf
export expected_zone=20
expected_tilt=1 sh ./run-peel Demo.3dsx
echo 'peel_r2_tilt = off' >> "$PEEL_GAME_SETTINGS"
PEEL_R2_TILT=1 sh ./run-peel Demo.3dsx
echo 'peel_deadzone = 0' >> "$PEEL_GAME_SETTINGS"
expected_zone=0 sh ./run-peel Demo.3dsx
echo 'peel_r2_tilt = on' >> "$PEEL_GAME_SETTINGS"
expected_tilt=1 expected_zone=0 sh ./run-peel Demo.3dsx
echo 'peel_r2_tilt = l2' >> "$PEEL_GAME_SETTINGS"
expected_tilt=2 expected_zone=0 sh ./run-peel Demo.3dsx
unset expected_zone
cp defaults.conf data/peel/settings.conf
cp saved.conf "$PEEL_GAME_SETTINGS"
echo "PASS tilt off by default, R2 or L2, global and per-title precedence, motion options and stick dead zone"
cmp "$td/runtime/core-options.cfg" runtime/core-options.cfg
echo "PASS English to Spanish, region, per-game priority, invalid legacy value and reset"

# Simulate the platform and use an inert helper. Never access the real home menu.
mkdir -p platform bin
printf '%s\n' rgds-plus > platform/board
printf '%s\n' 0.7.0 > platform/version
sed -i "s|/etc/banana/|$tmp/platform/|g" run-peel
printf '%s\n' '#!/bin/sh' 'echo 1234' > bin/pidof
printf '%s\n' '#!/bin/sh' 'echo "$1" >> "$PWD/attempts"' > runtime/menutrim
chmod +x bin/pidof runtime/menutrim
export PATH="$PWD/bin:$PATH"
unset PEEL_MENU_TRIM
sh ./run-peel Demo.3dsx
grep -Fxq 1234 attempts
grep -Fxq '[menu-trim] status=requested' data/peel/last.log
echo 'peel_menu_trim = off' >> data/peel/settings.conf
sh ./run-peel Demo.3dsx
test "$(wc -l < attempts)" = 1
grep -Fxq '[menu-trim] status=off' data/peel/last.log
echo 'peel_menu_trim = on' >> "$PEEL_GAME_SETTINGS"
sh ./run-peel Demo.3dsx
PEEL_MENU_TRIM=0 sh ./run-peel Demo.3dsx
echo 'other' > platform/board
sh ./run-peel Demo.3dsx
echo rgds-plus > platform/board
echo 0.8.0 > platform/version
sh ./run-peel Demo.3dsx
grep -Fxq '[menu-trim] status=requested' data/peel/last.log
test "$(wc -l < attempts)" = 3
cp saved.conf "$PEEL_GAME_SETTINGS"
sh ./run-peel Demo.3dsx
grep -Fxq '[menu-trim] status=off' data/peel/last.log
cp defaults.conf data/peel/settings.conf
sh ./run-peel Demo.3dsx
grep -Fxq '[menu-trim] status=requested' data/peel/last.log
# Spaces and quotes around keys and values are trimmed as in the library.
printf 'peel_frameskip = on\npeel_menu_trim = on\n' >> data/peel/settings.conf
printf 'peel_frameskip = " off "\npeel_menu_trim = " off "\n"peel_resolution" = " 1.5 "\n' >> "$PEEL_GAME_SETTINGS"
expected_skip=0 expected_res=1.5 sh ./run-peel Demo.3dsx
grep -Fxq '[menu-trim] status=off' data/peel/last.log
cp saved.conf "$PEEL_GAME_SETTINGS"
cp defaults.conf data/peel/settings.conf
echo "PASS quoted values with spaces match the library"
PEEL_MENU_TRIM=0 sh ./run-peel Demo.3dsx
grep -Fxq '[menu-trim] status=off' data/peel/last.log
echo rgds > platform/board
sh ./run-peel Demo.3dsx
grep -Fxq '[menu-trim] status=unsupported_board' data/peel/last.log
echo rgds-plus > platform/board
echo 0.8.1 > platform/version
sh ./run-peel Demo.3dsx
grep -Fxq '[menu-trim] status=requested' data/peel/last.log
test "$(wc -l < attempts)" = 5
echo 0.8.2-rc2 > platform/version
sh ./run-peel Demo.3dsx
grep -Fq '[platform] os=0.8.2-rc2 ' data/peel/last.log
grep -Fxq '[menu-trim] status=unsupported_os' data/peel/last.log
echo 0.8.2 > platform/version
sh ./run-peel Demo.3dsx
test "$(wc -l < attempts)" = 5
grep -Fxq '[menu-trim] status=unsupported_os' data/peel/last.log
# Since 0.8.3 the menu frees its own memory, in later versions too.
for v in 0.8.3 0.8.10-rc1 0.9.0 0.9.0-beta 1.0.0; do
    echo $v > platform/version
    sh ./run-peel Demo.3dsx
    grep -Fxq '[menu-trim] status=system' data/peel/last.log
done
test "$(wc -l < attempts)" = 5
# The BananaOS game list names only the file. The library prepares the launch, unless a tool asks for a direct start.
mv library picker; profile=$PEEL_GAME_SETTINGS
cat > library <<'LIBRARY'
#!/bin/sh
echo "$PWD|$*" >> prepared
[ -z "${unknown:-}" ] || { export PEEL_DIRECT=1 PEEL_GAME_SETTINGS="$unknown"; exec sh ./run-peel "$2"; }
LIBRARY
chmod +x library
(cd / && env -u PEEL_GAME_SETTINGS sh "$tmp/run-peel" "$tmp/Demo.3dsx")
grep -Fxq "$(pwd -P)|--start $(readlink -f Demo.3dsx)" prepared
rm game-ran
env -u PEEL_GAME_SETTINGS unknown="$profile" sh ./run-peel Demo.3dsx
test -f game-ran
test "$(wc -l < prepared)" = 2
PEEL_DIRECT=1 sh ./run-peel Demo.3dsx
env -u PEEL_GAME_SETTINGS PEEL_DIRECT=1 sh ./run-peel Demo.3dsx || :
env -u PEEL_GAME_SETTINGS PEEL_SUPERVISED=1 sh ./run-peel Demo.3dsx || :
test "$(wc -l < prepared)" = 2
# A game that ended well goes back to BananaOS. One that failed goes to the library, which explains it.
mv picker library; rm -f picker-returned
PEEL_FROM_MENU=1 sh ./play.sh Demo.3dsx 0 123 ""
test ! -e picker-returned
expected_fit=wrong PEEL_FROM_MENU=1 sh ./play.sh Demo.3dsx 0 123 ""
test -e picker-returned
rm prepared
echo 'PASS start from the BananaOS game list'
# Use fixture data and a disposable child. Never put the host under pressure.
sed -e 's|/proc/meminfo|./fake-meminfo|g' -e '/^guard_stop=0/a touch "$PEEL_LOG"' run-peel > guard-test
printf 'MemAvailable: 55200 kB\nSwapFree: 0 kB\n' > fake-meminfo
status=0
PEEL_SUPERVISED=1 sh ./guard-test Demo.3dsx || status=$?
test "$status" = 77
grep -Fxq '[memory-guard] available_kib=55200 swap_free_kib=0' data/peel/last.log
printf 'MemAvailable: 55200 kB\nSwapFree: 20000 kB\n' > fake-meminfo
sh ./guard-test Demo.3dsx
grep -Fxq '[launcher] exit=0 memory_guard=0' data/peel/last.log
: > fake-meminfo
sh ./guard-test Demo.3dsx
grep -Fxq '[launcher] exit=0 memory_guard=0' data/peel/last.log
echo "PASS menu memory default, global, game, environment, model and OS guards"
# A frontend that ignores the stop request must not keep the supervisor forever.
cp runtime/peel peel.ok
cat > runtime/peel <<'SH'
#!/bin/sh
echo '[peel    1.234] Sleep shutdown quick save begin available_kib=78000' > "$PEEL_LOG"
if [ -f saved ]; then
    echo '[peel    5.234] Sleep shutdown quick save result=0 elapsed=4.000 available_kib=77000' >> "$PEEL_LOG"
fi
exit 142
SH
status=0
sh ./guard-test Demo.3dsx || status=$?
test "$status" = 142
grep -Fxq '[sleep-save] interrupted reason=watchdog start_available_kib=78000' data/peel/last.log
touch saved
status=0
sh ./guard-test Demo.3dsx || status=$?
test "$status" = 142
if grep -Fq '[sleep-save]' data/peel/last.log; then exit 1; fi
rm saved
echo 'PASS watchdog distinguishes interrupted sleep save from core teardown'
printf '%s\n' '#!/bin/sh' "trap '' TERM" 'touch "$PEEL_LOG"' 'exec sleep 30' > runtime/peel
printf 'MemAvailable: 55200 kB\nSwapFree: 0 kB\n' > fake-meminfo
sed -e 's/stop_base=40/stop_base=4/' -e 's/stop_base=130/stop_base=40/' -e 's/stop_base + 146/stop_base + 10/' \
    -e 's/stop_ticks + 17/stop_ticks + 3/' \
    -e 's/sleep 0.5/sleep 0.1/' \
    -e '/^guard_stop=0/a sleep 0.1' guard-test > hang-test
grep -Fxq 'stop_base=4' hang-test
grep -Fq 'stop_base=40' hang-test
grep -Fq 'stop_base + 10' hang-test
grep -Fq 'stop_ticks + 3' hang-test
status=0
sh ./hang-test Demo.3dsx || status=$?
test "$status" = 137
grep -Fxq '[launcher] exit=137 memory_guard=1' data/peel/last.log
grep -Fq 'Peel did not stop, ending it' data/peel/guard.log
printf '%s\n' '#!/bin/sh' "trap '' TERM" 'exec 3>Peel-test.avi' 'touch "$PEEL_LOG"' 'sleep 0.8' 'echo closed >&3' > runtime/peel
sh ./hang-test Demo.3dsx
grep -Fxq closed Peel-test.avi
printf '%s\n' '#!/bin/sh' "trap '' TERM" 'exec 3>Peel-test.avi' 'touch "$PEEL_LOG"' 'exec sleep 30' > runtime/peel
status=0
sh ./hang-test Demo.3dsx || status=$?
test "$status" = 137
echo 'PASS recorder has extra time to close, with a bounded wait'
# A quick save at exit outlasts the short limit. It must finish, and a hang is still ended.
printf '%s\n' '#!/bin/sh' "trap '' TERM" 'touch "$PEEL_LOG"' 'sleep 2' 'echo saved > quick-state' > runtime/peel
rm -f quick-state
PEEL_QUICK_SAVE=1 sh ./hang-test Demo.3dsx
grep -Fxq saved quick-state
rm -f quick-state
status=0
sh ./hang-test Demo.3dsx || status=$?
test "$status" = 137
test ! -e quick-state
printf '%s\n' '#!/bin/sh' "trap '' TERM" 'touch "$PEEL_LOG"' 'exec sleep 30' > runtime/peel
status=0
PEEL_QUICK_SAVE=1 sh ./hang-test Demo.3dsx || status=$?
test "$status" = 137
echo 'PASS quick save at exit has time to finish, with a bounded wait'
cp peel.ok runtime/peel
: > fake-meminfo
echo 'PASS unresponsive frontend is ended after a memory stop'
# Failed title recovery only blocks an installed title.
printf '%s\n' '#!/bin/sh' 'exit 9' > runtime/peel-cia
chmod +x runtime/peel-cia
rm -f game-ran
sh ./run-peel Demo.3dsx
test -f game-ran
grep -Fxq '[title-recovery] failed' data/peel/last.log
grep -Fxq '[launcher] exit=0 memory_guard=0' data/peel/last.log
mkdir -p "sd/Nintendo 3DS/0/0/title/00040000/00123400/content"
touch "sd/Nintendo 3DS/0/0/title/00040000/00123400/content/00000000.app"
rm -f game-ran
status=0
sh ./run-peel "sd/Nintendo 3DS/0/0/title/00040000/00123400/content/00000000.app" || status=$?
test "$status" = 1
test ! -e game-ran
rm runtime/peel-cia
echo 'PASS failed title recovery stops only installed titles'
# Temporary state files from an interrupted save are removed. States are kept.
mkdir -p data/peel/states/r24u/quick-0
touch data/peel/states/r24u/0123456789abcdef.ps1 data/peel/states/r24u/0123456789abcdef.ps1.thumb \
    data/peel/states/r24u/0123456789abcdef.ps1.tmp.Ab12Cd data/peel/states/r24u/quick-0/0123456789abcdef.ps1.thumb.Zz99zz \
    data/peel/states/r24u/quick-0/0123456789abcdef.ps1
sh ./run-peel Demo.3dsx
test "$(find data/peel/states -type f | sort | tr '\n' ' ')" = "data/peel/states/r24u/0123456789abcdef.ps1 data/peel/states/r24u/0123456789abcdef.ps1.thumb data/peel/states/r24u/quick-0/0123456789abcdef.ps1 "
echo 'PASS interrupted state files are removed at launch'
echo 'peel_shared_font = fonts/global.bin' >> data/peel/settings.conf
PEEL_SHARED_FONT=shared_font.bin sh ./run-peel Demo.3dsx
echo 'peel_shared_font = fonts/Two words.bin' >> "$PEEL_GAME_SETTINGS"
expected_font="fonts/Two words.bin" sh ./run-peel Demo.3dsx
echo 'peel_shared_font = shared_font.bin' >> "$PEEL_GAME_SETTINGS"
expected_font=shared_font.bin sh ./run-peel Demo.3dsx
test -d data/peel/save/Azahar/sysdata/fonts
echo 'peel_screen_fit = 16:10' >> "$PEEL_GAME_SETTINGS"
expected_fit=16:10 expected_font=shared_font.bin sh ./run-peel Demo.3dsx
echo 'PASS font scope, no inherited or global selection, spaces and legacy filename'
printf '%s\n' 'peel_volume_indicator = off' 'peel_run_diagnostics = off' >> data/peel/settings.conf
expected_fit=16:10 expected_font=shared_font.bin expected_notices=0:0 sh ./run-peel Demo.3dsx
if grep -Eq '^\[(menu-trim|memory-guard)\]' data/peel/last.log;then exit 1; fi
echo 'PASS optional diagnostics and volume indicator'
echo 'peel_achievements = off' >> data/peel/settings.conf
expected_achievements=0 expected_fit=16:10 expected_font=shared_font.bin expected_notices=0:0 sh ./run-peel Demo.3dsx
sed -i 's/^peel_achievements = off$/peel_achievements = on/' data/peel/settings.conf
expected_fit=16:10 expected_font=shared_font.bin expected_notices=0:0 sh ./run-peel Demo.3dsx
echo 'PASS achievements switch'
for n in 'off 0' '15 15' '7 5' '1 1'; do
    set -- $n
    echo "peel_screen_off = $1" >> data/peel/settings.conf
    expected_screen_off=$2 expected_fit=16:10 expected_font=shared_font.bin expected_notices=0:0 sh ./run-peel Demo.3dsx
done
echo 'PASS idle screen minutes'
# Vulkan: a pretend GPU under $tmp. The host's modules, devices and /sys are never touched.
cp defaults.conf data/peel/settings.conf
cp saved.conf "$PEEL_GAME_SETTINGS"
unset expected_zone
g=$tmp/gpu; mkdir -p "$g/modules/panfrost" "$g/devfreq" "$g/arm/0.0.9/lib" "$g/arm/0.0.4/lib"
echo simple_ondemand > "$g/devfreq/governor"
mkdir -p "$g/attach/fde60000.gpu"
sed -i -e "s|^drivers=.*|drivers=$g/arm|" -e "s|^system=.*|system=$g/system.ko|" -e "s|^gpu=.*|gpu=$g/devfreq|" -e "s|^policy=.*|policy=$g/policy|" \
    -e "s|^modules=.*|modules=$g/modules|" -e "s|^attach=.*|attach=$g/attach|" -e "s|^owner=.*|owner=$g/owner|" -e "s|^kept=.*|kept=$g/kept|" runtime/vulkan.sh
sed -i "s|/run/peel-picture|$tmp/run/peel-picture|" run-peel
for n in rmmod:'rm -f "$g/policy"; rmdir "$g/modules/$1"' insmod:'[ ! -e "$g/broken" ] && mkdir "$g/modules/mali_kbase" && { [ -e "$g/unbound" ] || (sleep 0.3; echo coarse_demand > "$g/policy") & }' \
         modprobe:'mkdir "$g/modules/$1"' fuser:'[ ! -e "$g/busy" ] || echo 1' uname:'echo 7.2.7-test' sync:':'; do
    printf '#!/bin/sh\n%s\n' "${n#*:}" > "bin/${n%%:*}"; chmod +x "bin/${n%%:*}"
done
export g
mv runtime/peel peel.gles
cat > runtime/peel <<'GAME'
#!/bin/sh
set -eu
echo "$1 ${PEEL_VK_DIRECT:-0}:${PEEL_VK_DECODER:-0} ${VK_DRIVER_FILES:-} ${PEEL_RENDERER_NOTE:-} $(ls "$g/modules") $(cat "$g/devfreq/governor") ${PEEL_LAB_CONTEXT:+lab}$(sed "s/^/ /" "$g/policy" 2>/dev/null)" |
    sed "s|$PWD/||g" >> runs
grep '^citra_factor_3d' "$PEEL_OPTS" > slider || :
echo "${MESA_SHADER_CACHE_DIR%.*}" > cache-dir
case "$MESA_SHADER_CACHE_DIR" in */peel-index.*) echo seen > "$MESA_SHADER_CACHE_DIR/mesa_shader_cache_db/index" ;; esac
echo started > "$PEEL_LOG"
if [ "${check_lcd:-0}" = 1 ]; then
    test "$PEEL_SCREEN_FILTER:$PEEL_FILTER_STRENGTH:$PEEL_FILTER_SCREEN" = classic:50:both
    grep -Fxq 'citra_output_resolution_factor = "2"' "$PEEL_OPTS"
    grep -Fxq 'citra_resolution_factor = "1.75"' "$PEEL_OPTS"
fi
if [ "${PEEL_VK_DIRECT:-0}" = 1 ]; then
    case ":$LD_LIBRARY_PATH:" in "$PWD/runtime/mesa":*) exit 9 ;; *"/lib:") ;; *) exit 9 ;; esac
    [ ! -e "$g/no-picture" ] || exit 2
fi
[ ! -e "$g/bad-game" ] || exit 2
[ -z "${PEEL_RENDERER_MARK:-}" ] || rm "$PEEL_RENDERER_MARK"
GAME
chmod +x runtime/peel
game() { rm -f runs; status=0; sh ./run-peel Demo.3dsx || status=$?; }
restored() { test "$(ls "$g/modules"):$(cat "$g/devfreq/governor")" = panfrost:simple_ondemand; test ! -e "$g/owner"; test ! -e "$g/kept"; }
used() { grep -Fxq "[renderer] requested=vulkan used=$1 reason=$2" data/peel/last.log; restored; }
game; grep -Fq "runtime/azahar_libretro.so 0:0" runs
grep -Fxq "$tmp/run/peel-index" cache-dir
test -z "$(ls -d "$tmp"/run/peel-index.* 2>/dev/null)"
grep -Fxq seen data/peel/mesa/mesa_shader_cache_db/index
if grep -q '^\[renderer\]' data/peel/last.log; then exit 1; fi
echo 'peel_renderer = vulkan' >> data/peel/settings.conf
game; used opengl no_core; grep -Fq 'azahar_libretro.so 0:0  no_core panfrost' runs
if grep -Fq ' lab' runs; then exit 1; fi
touch runtime/azahar_vulkan_libretro.so
game; used opengl no_driver
# A different launcher has the GPU, or took it after pick.
echo 123 > "$g/owner"
if sh runtime/vulkan.sh load "$g/arm" 456 2>/dev/null; then exit 1; fi
if sh runtime/vulkan.sh restore 456; then exit 1; fi
grep -Fxq 123 "$g/owner"
rm "$g/owner"
# BananaOS loaded panfrost before Arm's driver had let go of the GPU: attached now, or left for another try.
rmdir "$g/attach/fde60000.gpu"
mkdir "$g/modules/mali_kbase" "$g/attach/bind"
echo 456 > "$g/owner"
if sh runtime/vulkan.sh restore 456 2>/dev/null; then exit 1; fi
grep -Fxq 456 "$g/owner"
rmdir "$g/attach/bind"
sh runtime/vulkan.sh restore 456
grep -Fxq fde60000.gpu "$g/attach/bind"
restored
rm "$g/attach/bind"; mkdir "$g/attach/fde60000.gpu"
echo 456 > "$g/owner"; sh runtime/vulkan.sh restore 456
test ! -e "$g/attach/bind"
echo 'PASS GPU attached again after an early launcher exit'
mkdir "$g/modules/mali_kbase"
if reason=$(sh runtime/vulkan.sh pick); then exit 1; fi
test "$reason" = unexpected_gpu
if sh runtime/vulkan.sh load "$g/arm" 456; then exit 1; fi
rmdir "$g/modules/mali_kbase"
restored
for v in 4 9; do echo '{}' > "$g/arm/0.0.$v/lib/mali.json"; echo "x vermagic=7.2.$v-test SMP y" > "$g/arm/0.0.$v/mali_kbase.ko"; done
game; used opengl other_kernel
echo "x vermagic=7.2.7-test SMP y" > "$g/arm/0.0.4/mali_kbase.ko"
game; used opengl incomplete_driver
fake_elf() {
    # A minimal ELF64 header with a caller-supplied e_type and EM_AARCH64.
    printf '\177ELF\002\001\001\000\000\000\000\000\000\000\000\000%b\000\267\000' "$2" > "$1"
    truncate -s 64 "$1"
}
fake_driver() {
    fake_elf "$1/mali_kbase.ko" '\001'
    echo "vermagic=7.2.7-test SMP" >> "$1/mali_kbase.ko"
    fake_elf "$1/lib/libvulkan.so.1" '\003'
    fake_elf "$1/lib/libmali.so.1" '\003'
    printf '{"ICD":{"library_path":"./%s"}}\n' "$2" > "$1/lib/mali.json"
}
fake_driver "$g/arm/0.0.4" libMaliVulkan.so.1
game; used opengl incomplete_driver
echo truncated > "$g/arm/0.0.4/lib/libMaliVulkan.so.1"
game; used opengl incomplete_driver
fake_elf "$g/arm/0.0.4/lib/libMaliVulkan.so.1" '\003'
touch "$g/busy"; game; used opengl gpu_busy; rm "$g/busy"
game; used vulkan ok; test "$(wc -l < runs)" = 1
grep -Fxq "runtime/azahar_vulkan_libretro.so 1:1 gpu/arm/0.0.4/lib/mali.json  mali_kbase performance lab always_on" runs
grep -Fq "always_on" runs; test ! -e data/peel/vulkan-failed
mkdir -p "runtime/vulkan/a/lib"; echo '{}' > "runtime/vulkan/a/lib/mali.json"; echo "x vermagic=7.2.8-test SMP y" > "runtime/vulkan/a/mali_kbase.ko"
game; used vulkan ok; grep -Fq ' gpu/arm/0.0.4/lib/mali.json ' runs
echo "x vermagic=7.2.7-test SMP y" > "runtime/vulkan/a/mali_kbase.ko"
# An incomplete bundled driver must not mask the working alternative.
game; used vulkan ok; grep -Fq ' gpu/arm/0.0.4/lib/mali.json ' runs
fake_driver runtime/vulkan/a libmali.so.1
echo '{"ICD":{"library_path":"./wrong.so"}}' > runtime/vulkan/a/lib/mali.json
game; used vulkan ok; grep -Fq ' gpu/arm/0.0.4/lib/mali.json ' runs
fake_driver runtime/vulkan/a libmali.so.1
game; used vulkan ok; grep -Fq ' runtime/vulkan/a/lib/mali.json ' runs
grep -Fq 'selected=bundled renderer=vulkan' data/peel/last.log
mv "$g/arm" "$g/arm.off"; game; used vulkan ok; grep -Fq ' runtime/vulkan/a/lib/mali.json ' runs
mv "$g/arm.off" "$g/arm"
# BananaOS 0.8.3 and later: its module of the same driver release stands in for one of another kernel.
mv "$g/arm" "$g/arm.off"; cp runtime/vulkan/a/mali_kbase.ko own.ko
old() { fake_elf runtime/vulkan/a/mali_kbase.ko '\001'; printf 'version=r54p2-11eac0\0vermagic=7.2.6-test SMP\n' >> runtime/vulkan/a/mali_kbase.ko; }
sys() { fake_elf "$g/system.ko" '\001'; printf 'version=%s\0vermagic=%s SMP\n' "$1" "$2" >> "$g/system.ko"; }
cp bin/insmod insmod.plain; sed -i '2i echo "$1" > "$g/inserted"' bin/insmod
old; game; used opengl other_kernel
sys r54p2-11eac0 7.2.8-test; game; used opengl other_kernel
sys r53p0-00eac0 7.2.7-test; game; used opengl other_kernel
sys r54p2-11eac0 7.2.7-test; game; used vulkan ok
grep -Fq ' runtime/vulkan/a/lib/mali.json ' runs; grep -Fxq "$g/system.ko" "$g/inserted"
echo 'version=r54p2-11eac0 vermagic=7.2.7-test SMP' > "$g/system.ko"; game; used opengl incomplete_driver
# The bundled module is used whenever it fits.
sys r54p2-11eac0 7.2.7-test; cp own.ko runtime/vulkan/a/mali_kbase.ko
game; used vulkan ok; grep -q 'runtime/vulkan/a/mali_kbase.ko$' "$g/inserted"
cp insmod.plain bin/insmod; chmod +x bin/insmod; rm "$g/system.ko" "$g/inserted"; mv "$g/arm.off" "$g/arm"
echo 'PASS GPU module of the running system'
# MaliSX2 replaces only the library. Without it, or after a start without a picture, Vulkan stays on Arm's driver.
driver() { grep -Fxq "[vulkan-driver] requested=malisx2 reason=$1" data/peel/last.log; }
if grep -Fq '[vulkan-driver]' data/peel/last.log; then exit 1; fi
echo 'peel_vulkan_driver = malisx2' >> "$PEEL_GAME_SETTINGS"
game; used vulkan ok; driver missing; grep -Fq ' runtime/vulkan/a/lib/mali.json arm_driver ' runs
mkdir -p runtime/vulkan/malisx2/lib
printf '{"ICD":{"library_path":"./libvulkan_malisx2.so"}}\n' > runtime/vulkan/malisx2/lib/malisx2.json
echo truncated > runtime/vulkan/malisx2/lib/libvulkan_malisx2.so
game; used vulkan ok; driver missing
fake_elf runtime/vulkan/malisx2/lib/libvulkan_malisx2.so '\003'
game; used vulkan ok; driver ok; grep -Fq ' runtime/vulkan/malisx2/lib/malisx2.json  mali_kbase ' runs
grep -Fxq 'citra_factor_3d = "0"' slider
export PEEL_GAME_PRESET='peel_3d_slider = with-malisx2'
game; driver ok; grep -Fxq 'citra_factor_3d = "1"' slider
cp "$PEEL_GAME_SETTINGS" with-malisx2; echo 'peel_3d_slider = off' >> "$PEEL_GAME_SETTINGS"
game; driver ok; grep -Fxq 'citra_factor_3d = "0"' slider
cp with-malisx2 "$PEEL_GAME_SETTINGS"
# A game can start with this driver. An own choice of Arm wins.
sed -i '/^peel_vulkan_driver/d' "$PEEL_GAME_SETTINGS"; export PEEL_GAME_PRESET='peel_vulkan_driver = malisx2'
game; used vulkan ok; driver ok; grep -Fxq 'citra_factor_3d = "0"' slider
echo 'peel_vulkan_driver = arm' >> "$PEEL_GAME_SETTINGS"
game; used vulkan ok; if grep -Fq '[vulkan-driver]' data/peel/last.log; then exit 1; fi
cp with-malisx2 "$PEEL_GAME_SETTINGS"; unset PEEL_GAME_PRESET; game; driver ok
grep -Fq 'selected=malisx2 renderer=vulkan' data/peel/last.log; test ! -e data/peel/malisx2-failed
touch "$g/no-picture"; game; used opengl no_picture; rm "$g/no-picture"
test -s data/peel/malisx2-failed; test ! -e data/peel/vulkan-failed
game; used vulkan ok; driver failed_before; grep -Fq ' runtime/vulkan/a/lib/mali.json arm_driver ' runs
test -s data/peel/malisx2-failed; rm data/peel/malisx2-failed
echo 'peel_renderer = opengl' >> "$PEEL_GAME_SETTINGS"; game; grep -Fq 'azahar_libretro.so 0:0   panfrost' runs
if grep -Fq '[vulkan-driver]' data/peel/last.log; then exit 1; fi
cp saved.conf "$PEEL_GAME_SETTINGS"
echo 'PASS MaliSX2 choice, missing files and a failed start that leaves Vulkan on the Arm driver'
rm -r runtime/vulkan
printf 'peel_resolution = 1.75\npeel_dynamic_scale = off\npeel_screen_filter = classic\npeel_filter_strength = 50\npeel_filter_screen = both\n' >> "$PEEL_GAME_SETTINGS"
export check_lcd=1
game; used vulkan ok; test "$status" = 0
echo 'peel_dynamic_scale = dual' >> "$PEEL_GAME_SETTINGS"
game; used vulkan ok; test "$status" = 0
touch "$g/busy"; game; used opengl gpu_busy; test "$status" = 0
grep -Fq 'runtime/azahar_libretro.so 0:0  gpu_busy panfrost simple_ondemand' runs
rm "$g/busy"
unset check_lcd
cp saved.conf "$PEEL_GAME_SETTINGS"
echo 'PASS LCD and dual auto scale with a 1.75x ceiling stay on Vulkan, driver fallback keeps unified OpenGL'
echo 'PASS Vulkan finds the driver for this kernel and gives the GPU back'
echo 'peel_renderer = opengl' >> "$PEEL_GAME_SETTINGS"; game; grep -Fq 'azahar_libretro.so 0:0   panfrost' runs
cp saved.conf "$PEEL_GAME_SETTINGS"
printf 'peel_resolution = 1\npeel_dynamic_scale = bottom\n' >> "$PEEL_GAME_SETTINGS"; game; used vulkan ok; test "$status" = 0
cp saved.conf "$PEEL_GAME_SETTINGS"
for n in broken unbound; do touch "$g/$n"; game; used opengl driver_error; grep -Fq " panfrost simple_ondemand" runs; rm "$g/$n"; done
touch "$g/no-picture"; game; used opengl no_picture; test "$status:$(wc -l < runs)" = 0:2
test -s data/peel/vulkan-failed; test -f data/peel/vulkan.log
game; used opengl failed_before; test "$(wc -l < runs)" = 1
rm "$g/no-picture" data/peel/vulkan-failed
touch "$g/bad-game"; game; test "$status" = 2; used opengl no_picture; test ! -e data/peel/vulkan-failed; rm "$g/bad-game"
echo 'PASS Vulkan falls back to OpenGL, remembers a failed start and does not blame a bad game'
# The launcher is killed: the watcher ends the orphan's use of the GPU and puts the driver back.
printf '%s\n' '#!/bin/sh' 'rm "$PEEL_RENDERER_MARK"; echo $$ > "$g/pid"; exec sleep 30' > runtime/peel
sh ./run-peel Demo.3dsx & launcher=$!
for _ in $(seq 100); do [ ! -s "$g/pid" ] || break; sleep 0.1; done
kill -KILL $launcher; wait $launcher 2>/dev/null || :
for _ in $(seq 100); do [ -e "$g/owner" ] || break; sleep 0.1; done
kill "$(cat "$g/pid")" 2>/dev/null || :
restored
echo 'PASS a killed launcher still gives the GPU back'
mv peel.gles runtime/peel
