#!/bin/sh
# Keep launch-only options, Mesa and traps out of the replacement picker.
set -u
# Begin platform defaults
state=/data/peel
legacy=/data/3ds-dev
# End platform defaults
tmp=
cleanup() {
    if [ -n "$tmp" ]; then
        rm -f "$tmp/once.conf" "$tmp/once.play" "$tmp/once.lab" "$tmp/once.pin.png"
        rmdir "$tmp/empty" "$tmp" 2>/dev/null || :
    fi
}
trap 'cleanup; exit 143' HUP INT TERM
export PEEL_SUPERVISED=1
launch() {
    case "${PEEL_RETRY:-}" in
        safe|mods|advice|last|renderer) tmp=$(mktemp -d /run/peel-retry.XXXXXX) || return 76 ;;
        '') sh ./run-peel "$1"; return $? ;;
        *) return 76 ;;
    esac
    [ "$PEEL_RETRY" = advice ] || unset PEEL_LAB_CONTEXT
    unset PEEL_RESTORE_MODE PEEL_QUICK_LOAD PEEL_QUICK_SAVE PEEL_RESUME_SLOT
    profile=${PEEL_GAME_SETTINGS:-/dev/null}
    if [ "$PEEL_RETRY" = last ]; then
        [ -f "$profile.trial" ] && [ ! -L "$profile.trial" ] || return 76
        cp "$profile.trial" "$tmp/once.conf" || return 76
        export PEEL_GAME_SETTINGS="$tmp/once.conf"
        sh ./run-peel "$1"; return $?
    fi
    if [ -f "$profile" ]; then
        cp "$profile" "$tmp/once.conf" || return 76
    else
        : > "$tmp/once.conf" || return 76
    fi
    if [ "$profile" != /dev/null ]; then export PEEL_MAP_PROFILE="$profile"; fi
    export PEEL_GAME_SETTINGS="$tmp/once.conf"
    if [ "$PEEL_RETRY" = mods ] && [ -z "${PEEL_MOD_DIR:-}" ]; then
        sh ./run-peel "$1"; return $?
    fi
    if [ "$PEEL_RETRY" = advice ]; then
        case "${PEEL_ADVICE:-}" in
            peel_resolution=0.75|peel_resolution=1|peel_resolution=1.25|peel_resolution=1.5|peel_resolution=1.75|peel_resolution=2|peel_upscaling=off|peel_frameskip=on) ;;
            *) return 76 ;;
        esac
        [ -n "${PEEL_LAB_CONTEXT:-}" ] && [ "$profile" != /dev/null ] || return 76
        export PEEL_ADVICE_ORIGINAL="$profile"
        printf '\n%s = %s\n' "${PEEL_ADVICE%=*}" "${PEEL_ADVICE#*=}" >> "$PEEL_GAME_SETTINGS" || return 76
        sh ./run-peel "$1"
        return $?
    fi
    if [ "$PEEL_RETRY" = renderer ]; then
        case "${PEEL_RETRY_RENDERER:-}" in opengl|vulkan) ;; *) return 76 ;; esac
        printf '\npeel_renderer = %s\n' "$PEEL_RETRY_RENDERER" >> "$PEEL_GAME_SETTINGS" || return 76
        sh ./run-peel "$1"
        return $?
    fi
    if [ "$PEEL_RETRY" = safe ]; then
        cat >> "$PEEL_GAME_SETTINGS" <<'SAFE' || return 76

peel_renderer = opengl
peel_resolution = 1
peel_dynamic_scale = off
peel_upscaling = off
peel_screen_filter = off
peel_color_correction = off
peel_shader_freeze = wait
peel_accurate_mul = on
peel_texture_sampling = GameControlled
peel_frameskip = off
peel_gpu_gs = off
peel_3d_slider = off
peel_gpu_timing = off
AZAHAR_GL_HALF_SCALE_TARGETS = off
SAFE
        sh ./run-peel "$1"
        return $?
    fi
    # The current core reads peel/.active. Hide only this title's profile
    # directory in a private mount namespace, even if the child crashes.
    dir=${PEEL_MOD_DIR:-}
    case "$dir" in
        "$state"/save/Azahar/load/mods/*/peel|"$legacy"/save/Azahar/load/mods/*/peel) ;;
        *) return 76 ;;
    esac
    id=${dir%/peel}; id=${id##*/}
    case "$id" in *[!0-9A-F]*) return 76 ;; esac
    [ "${#id}" = 16 ] && [ -d "$dir" ] && [ ! -L "$dir" ] || return 76
    [ "$(readlink -f "$dir")" = "$dir" ] || return 76
    mkdir "$tmp/empty" || return 76
    command -v unshare >/dev/null || return 76
    unshare -m --propagation private sh -c '
        mount --bind "$1" "$2" || exit 76
        exec sh ./run-peel "$3"
    ' sh "$tmp/empty" "$dir" "$1"
}
# Keep temporary recovery settings scoped to a single launch. The child
# returns 87 only after the user confirms a restart and the core shuts down.
original_profile=${PEEL_GAME_SETTINGS:-}
while :; do
    if [ "${PEEL_AUTO_RESUME:-}" = fallback ]; then
        # Do not overwrite the rejected slot during the fallback session.
        unset PEEL_QUICK_LOAD PEEL_RESTORE_MODE PEEL_QUICK_SAVE
    fi
    status=0
    launch "$1" || status=$?
    cleanup
    tmp=
    case "$status:${PEEL_AUTO_RESUME:-}" in
        88:load) export PEEL_AUTO_RESUME=fallback ;;
        87:*) unset PEEL_QUICK_LOAD PEEL_RESUME_SLOT PEEL_RESTORE_MODE
              if [ "${PEEL_AUTO_RESUME:-}" != fallback ]; then unset PEEL_AUTO_RESUME; fi ;;
        *) break ;;
    esac
    # Start a fresh process with the configured scale, never a partially
    # restored core. Rebuild any one-shot profile from its original source.
    if [ -n "$original_profile" ]; then export PEEL_GAME_SETTINGS="$original_profile"
    else unset PEEL_GAME_SETTINGS; fi
done
unset PEEL_AUTO_RESUME
if [ "$status" = 0 ] && [ -z "${PEEL_RETRY:-}" ] && [ -n "${PEEL_BACKUP_TITLE:-}" ] && [ -f ./manage.py ]; then
    title=$(printf '%s' "$PEEL_BACKUP_TITLE" | tr 'A-F' 'a-f')
    if [ -f "$state/vault/$title/auto.enabled" ] && grep -q 'clean exit$' "$state/last.log"; then
        python3 -IB ./manage.py auto-save "$title" - 0 - - || echo "Automatic backup failed"
    fi
fi
unset PEEL_KEEP_GOOD PEEL_TRIAL_OK PEEL_INPUT_PROBE PEEL_TRACK_FAILURE PEEL_RENDERER_TRIED
# The library does not offer the other graphics API again right after it failed as well.
if [ "${PEEL_RETRY:-}" = renderer ] && [ "$status" != 0 ]; then export PEEL_RENDERER_TRIED=1; fi
if [ -z "${PEEL_RETRY:-}" ]; then
    case "$status" in
        0|74|75|76|79|80|81|82|83|84) ;;
        *) export PEEL_TRACK_FAILURE=1 ;;
    esac
fi
if [ "$status" = 0 ] && [ -r "$state/last.log" ] &&
   grep -q 'clean exit$' "$state/last.log" &&
   grep -qF '[session] played' "$state/last.log" &&
   ! grep -Eq '3GX launch result=[1-9]|3GX checksum rejected' "$state/last.log"; then
    case "${PEEL_RETRY:-}" in
        last) export PEEL_TRIAL_OK=1 ;;
        '') export PEEL_KEEP_GOOD=1 ;;
    esac
fi
unset PEEL_BACKUP_TITLE PEEL_3GX PEEL_PLUGIN_PATH PEEL_PLUGIN_MISSING
if [ "${PEEL_RETRY:-}" = advice ] && [ "$status" = 0 ]; then export PEEL_SHOW_ADVICE=1; fi
unset PEEL_RETRY_RENDERER PEEL_ADVICE PEEL_ADVICE_ORIGINAL PEEL_LAB_CONTEXT PEEL_LEARN_CONTEXT
unset PEEL_GAME_SETTINGS PEEL_MAP_PROFILE PEEL_MAP_TITLE PEEL_RESUME_SLOT PEEL_RESTORE_MODE PEEL_QUICK_LOAD PEEL_QUICK_SAVE PEEL_RETRY PEEL_MOD_DIR PEEL_FAILURE PEEL_SUPERVISED
if [ "$status" -ne 0 ]; then export PEEL_FAILURE="$status"; fi
# Started from the BananaOS game list: a game that ended well goes back there. After a failure the library explains it.
if [ -n "${PEEL_FROM_MENU:-}" ] && [ "$status" = 0 ]; then exit 0; fi
unset PEEL_FROM_MENU
echo 'Returning to Peel library'
exec ./library --return "$2" "$3" "$4"
