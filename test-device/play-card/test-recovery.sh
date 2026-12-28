#!/usr/bin/env bash
# Synthetic launcher test. No connection to a device, network or real game library.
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
sed -e "s|/data/|$tmp/data/|g" -e "s|/run/peel-|$tmp/run/peel-|g" "$td/play.sh" >play.sh
sed -e "s|/data/|$tmp/data/|g" -e "s|/run/peel-|$tmp/run/peel-|g" "$td/run-peel" >run-peel
cp "$td/runtime/core-options.cfg" runtime/
touch runtime/azahar_libretro.so Session.3dsx
export PEEL_GAME_SETTINGS="$tmp/data/peel/games/123.conf" BANANA_DATA="$tmp/data/banana"
export PEEL_MOD_DIR="$tmp/data/peel/save/Azahar/load/mods/0004000000123400/peel"
mkdir -p "$PEEL_MOD_DIR"
echo custom > "$PEEL_MOD_DIR/.active"
printf '%s\n' 'peel_resolution = 2' 'peel_fps = detail' 'peel_dynamic_scale = dual' 'peel_screen_filter = classic' 'peel_color_correction = on' > "$PEEL_GAME_SETTINGS"
cp "$PEEL_GAME_SETTINGS" original
echo 'Session.3dsx = off' > "$BANANA_DATA/peel-per-game-accmul.conf"
cat > runtime/peel <<'GAME'
#!/bin/sh
set -eu
test "$PEEL_FPS" = 3
test "${PEEL_3GX:-}" = "${expected_plugin:-}"
case "${PEEL_RETRY:-}" in
    advice)
        test "$PEEL_ADVICE_ORIGINAL" = "$PWD/data/peel/games/123.conf"
        test "$PEEL_LAB_CONTEXT" = measure
        test -z "${PEEL_QUICK_SAVE:-}"
        case "$PEEL_ADVICE" in
            peel_resolution=1.25) grep -Fxq 'citra_resolution_factor = "1.25"' "$PEEL_OPTS" ;;
            peel_frameskip=on) test "$PEEL_GL_FRAMESKIP" = 1 ;;
            peel_upscaling=off) grep -Fxq 'citra_screen_upscaling = "off"' "$PEEL_OPTS" ;;
            *) exit 90 ;;
        esac
        echo advice > ran ;;
    last)
        test -z "${PEEL_QUICK_LOAD:-}"
        grep -Fxq 'peel_resolution = 1.5' "$PEEL_GAME_SETTINGS"
        echo last > ran ;;
    safe)
        test "$PEEL_GL_GPU_GS" = 0
        test "$PEEL_SCREEN_FILTER:$PEEL_COLOR_CORRECTION" = off:off
        grep -Fxq 'citra_resolution_factor = "1"' "$PEEL_OPTS"
        grep -Fxq 'citra_shaders_accurate_mul = "enabled"' "$PEEL_OPTS"
        test -z "${PEEL_QUICK_SAVE:-}"
        echo temp >> "$PEEL_GAME_SETTINGS"
        echo safe > ran ;;
    renderer)
        # One launch: the last line wins, and no state is loaded or written on its own.
        test "$(sed -n 's/^peel_renderer = //p' "$PEEL_GAME_SETTINGS" | tail -1)" = "$PEEL_RETRY_RENDERER"
        test -z "${PEEL_QUICK_SAVE:-}${PEEL_QUICK_LOAD:-}${PEEL_RESUME_SLOT:-}${PEEL_RESTORE_MODE:-}"
        echo renderer > ran ;;
    mods)
        test ! -e "$PEEL_MOD_DIR/.active"
        echo mods > ran ;;
    *)
        echo normal > ran
        if [ -n "${scenario:-}" ]; then
            echo "${PEEL_AUTO_RESUME:-}:${PEEL_QUICK_LOAD:-}:${PEEL_QUICK_SAVE:-}:${PEEL_RESTORE_MODE:-}" >> attempts
            if [ "$(wc -l <attempts)" = 1 ]; then exit "$scenario"; fi
        else test "$PEEL_QUICK_SAVE" = 1; fi ;;
esac
echo "$log_line" > "$PEEL_LOG"
exit "$rc"
GAME
cat >library <<'PICKER'
#!/bin/sh
set -eu
test "$1" = --return && test "$3" = 123
test -z "${PEEL_GAME_SETTINGS:-}${PEEL_QUICK_SAVE:-}${PEEL_MOD_DIR:-}${PEEL_RETRY:-}"
if grep -Fxq advice ran; then test "${PEEL_SHOW_ADVICE:-0}" = 1;fi
test -z "${PEEL_ADVICE_ORIGINAL:-}${PEEL_ADVICE:-}${PEEL_RETRY_RENDERER:-}"
test "${PEEL_RENDERER_TRIED:-0}" = "${expect_tried:-0}"
test -z "${PEEL_3GX:-}${PEEL_PLUGIN_PATH:-}${PEEL_PLUGIN_MISSING:-}"
test "${PEEL_KEEP_GOOD:-0}" = "${expect_good:-0}"
test "${PEEL_TRIAL_OK:-0}" = "${expect_trial:-0}"
test "${PEEL_TRACK_FAILURE:-0}" = "${expect_failure:-0}"
printf '%s\n' "${PEEL_FAILURE:-0}" > returned
PICKER
chmod +x library runtime/peel
export rc=0 log_line=clean PEEL_QUICK_SAVE=1
check() {
    echo none >ran
    sh ./play.sh Session.3dsx 0 123 ""
    grep -Fxq "$1" returned
    grep -Fxq "$2" ran
    cmp original "$PEEL_GAME_SETTINGS"
    grep -Fxq custom "$PEEL_MOD_DIR/.active"
    test -z "$(find run -name 'peel-retry.*' -print -quit)"
}
check 0 normal
for scenario in 88 87; do
    : >attempts
    PEEL_AUTO_RESUME=load PEEL_QUICK_LOAD=1 PEEL_RESTORE_MODE=2 scenario=$scenario check 0 normal
    test "$(wc -l <attempts)" = 2
    grep -Fxq 'load:1:1:2' attempts
    if [ "$scenario" = 88 ]; then grep -Fxq 'fallback:::' attempts
    else grep -Fxq '::1:' attempts; fi
done
unset scenario
PEEL_QUICK_LOAD=rescue rc=74 check 74 normal
PEEL_AUTO_RESUME=load PEEL_QUICK_LOAD=1 rc=74 check 74 normal
echo "PASS auto fallback, clean restart, explicit emergency restore"
plugin="$tmp/plugin choice.3gx"
PEEL_3GX=stale check 0 normal
PEEL_PLUGIN_PATH="$plugin" expected_plugin="$plugin" check 0 normal
PEEL_PLUGIN_PATH="$plugin" PEEL_RETRY=safe check 0 safe
PEEL_PLUGIN_PATH="$plugin" log_line='3GX checksum rejected' expect_failure=1 expected_plugin="$plugin" check 78 normal
echo "PASS 3GX exact selection, stale environment, compatibility bypass and late rejection"
PEEL_INPUT_PROBE='sd2 short' check 80 none
PEEL_INPUT_PROBE='sd2 unreadable' check 79 none
PEEL_INPUT_PROBE='sd2 readable' check 0 normal
grep -Fxq '[input] sd2 readable' data/peel/last.log
grep -Fxq '[input-size] 0' data/peel/last.log
PEEL_RETRY=last check 76 none
printf '%s\n' 'peel_resolution = 1.5' 'peel_fps = detail' > "$PEEL_GAME_SETTINGS.trial"
PEEL_RETRY=last check 0 last
played='[session] played
clean exit'
log_line="$played" expect_good=1 check 0 normal
log_line="$played" PEEL_RETRY=last expect_trial=1 check 0 last
log_line="$played" PEEL_RETRY=safe check 0 safe
log_line="3GX launch result=7
$played" check 0 normal
log_line='clean exit' check 0 normal
log_line="$played" rc=2 expect_failure=1 check 2 normal
log_line="$played" rc=2 PEEL_RETRY=last check 2 last
echo "PASS only completed play remembers settings, trial and failure flags isolated"
export PEEL_LAB_CONTEXT=measure
for opt in peel_resolution=1.25 peel_frameskip=on peel_upscaling=off;do
    PEEL_RETRY=advice PEEL_ADVICE="$opt" check 0 advice
done
PEEL_RETRY=advice PEEL_ADVICE=bad check 76 none
echo "PASS isolated one-launch advice for resolution, frame skip and upscaling, invalid input refused"
rc=74 check 74 normal
rc=75 check 75 normal
expect_failure=1 log_line='Not started: mod code patch: damaged' check 73 normal
expect_failure=1 log_line='[core-exit] phase=1 category=2 status=1 events=1' check 72 normal
for entry in 1:79 2:80 3:81 4:82 5:84 6:85 7:86 8:79; do
    flag=0
    case "$entry" in 6:*|7:*) flag=1 ;; esac
    expect_failure="$flag" log_line="[core-exit] phase=1 category=2 status=1 events=0
[load-check] stage=${entry%:*} plain=0 errno=0" check "${entry#*:}" normal
done
log_line='[core-exit] phase=1 category=2 status=1 events=0
[load-check] stage=5 plain=1 errno=0' check 83 normal
echo "PASS r30 load reasons and inconsistent encryption flag"
PEEL_RETRY=safe check 0 safe
for api in opengl vulkan; do
    PEEL_QUICK_LOAD=1 PEEL_RESTORE_MODE=1 PEEL_RETRY=renderer PEEL_RETRY_RENDERER=$api check 0 renderer
    PEEL_RETRY=renderer PEEL_RETRY_RENDERER=$api rc=2 expect_tried=1 check 2 renderer
done
PEEL_RENDERER_TRIED=1 rc=2 expect_failure=1 check 2 normal
PEEL_RETRY=renderer PEEL_RETRY_RENDERER=other expect_tried=1 check 76 none
echo "PASS other graphics API for one launch, no states, settings unchanged, no second offer"
PEEL_RETRY=invalid check 76 none
echo "PASS Detailed launch, status routing, temporary compatibility override and unchanged settings"
if unshare -m --propagation private true 2>/dev/null; then
    PEEL_PLUGIN_PATH="$plugin" PEEL_RETRY=mods rc=2 check 2 mods
    echo "PASS private mod retry, original selection survives launch failure"
fi
