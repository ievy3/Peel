#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Arm's GPU driver for one Vulkan game: the one in the vulkan folder beside this file, or the one of an installed
# EasyPSP when only that was built for the running kernel (after a BananaOS update). Since 0.8.3 BananaOS brings the
# kernel module built for its own kernel. It takes the place of a folder's module of another kernel. The kernel
# has one GPU driver at a time, so panfrost, which everything else uses, is put back when the game ends.
#   vulkan.sh pick          prints the driver folder, or the reason on stdout with exit code 1. Changes nothing.
#   vulkan.sh malisx2       prints the ICD file of the MaliSX2 driver, which runs on the same mali_kbase.ko, or fails
#   vulkan.sh load DIR PID  swaps panfrost for DIR's driver on behalf of the launcher PID
#   vulkan.sh restore PID   puts panfrost back for this launcher
#   vulkan.sh watch PID     waits until the launcher PID is gone, however it ended, and restores for it if needed
own=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)/vulkan
drivers=/data/banana/easypsp/runtime
system=/usr/lib/banana/mali/mali_kbase.ko
gpu=/sys/class/devfreq/fde60000.gpu
policy=/sys/devices/platform/fde60000.gpu/power_policy
modules=/sys/module
attach=/sys/bus/platform/drivers/panfrost
owner=/run/peel-gpu
kept=/run/peel-gpu-governor

restore() {
    if [ -d $modules/mali_kbase ]; then
        i=0
        while [ $i -lt 40 ] && [ -d $modules/mali_kbase ]; do
            rmmod mali_kbase 2>/dev/null
            [ -d $modules/mali_kbase ] || break
            sleep 0.25; i=$((i+1))
        done
    fi
    [ -d $modules/panfrost ] || modprobe panfrost || return 1
    # When the launcher dies before the game, BananaOS loads panfrost while Arm's driver still has the
    # GPU. Panfrost is loaded then, but not attached, and nothing could draw until a restart.
    if [ -d $attach ] && [ ! -e $attach/fde60000.gpu ]; then
        echo fde60000.gpu > $attach/bind || return 1
    fi
    if [ -f $kept ]; then cat $kept > $gpu/governor; rm -f $kept; fi
    rm -f $owner
}
# Start time of a process, so a reused PID is not taken for the launcher
born() { sed 's/.*) //' /proc/"$1"/stat 2>/dev/null | cut -d' ' -f20; }
mine() { [ -n "$1" ] && [ "$(cat "$owner" 2>/dev/null)" = "$1" ]; }

# Never take over a driver another launcher (or BananaOS) has activated.
switchable() {
    [ -d "$modules/panfrost" ] && [ ! -d "$modules/mali_kbase" ] && [ -e "$gpu/governor" ]
}

# The module that can run a folder's library on this kernel: the folder's own, else the system's. The library talks to
# the module over a versioned interface, so the system's has to be the same release of Arm's driver.
module() {
    fits="vermagic=$(uname -r) "
    if grep -aqF "$fits" "$1/mali_kbase.ko"; then echo "$1/mali_kbase.ko"; return 0; fi
    release=$(grep -ao 'version=r[0-9][0-9a-z-]*' "$1/mali_kbase.ko" | head -n 1)
    [ -n "$release" ] && grep -aqF "$fits" "$system" 2>/dev/null || return 1
    [ "$(grep -ao 'version=r[0-9][0-9a-z-]*' "$system" | head -n 1)" = "$release" ] && echo "$system"
}

# Check the selected bundle before taking Panfrost down. Both known ICDs
# refer to a sibling library; the EasyPSP shim also needs libmali.
usable() {
    python3 -ISB - "$@" 2>/dev/null <<'PY'
import json, os, sys

# Inspect files without loading them or running any code from the bundle.
def check(path, kind):
    with open(path, "rb") as f:
        header = f.read(64)
    # Little-endian ELF64, ET_REL (module) or ET_DYN (library), AArch64.
    if (len(header) != 64 or header[:7] != b"\x7fELF\x02\x01\x01"
            or header[16:20] != bytes((kind, 0, 183, 0))):
        sys.exit(1)

os.chdir(sys.argv[1])
malisx2 = sys.argv[2:] == ["malisx2"]
if not malisx2:
    check(sys.argv[2], 1)
os.chdir("lib")
icd = "malisx2.json" if malisx2 else "mali.json"
if os.stat(icd).st_size > 16384:
    sys.exit(1)
with open(icd, encoding="utf-8") as f:
    library = json.load(f)["ICD"]["library_path"]
if malisx2:
    if library != "./libvulkan_malisx2.so":
        sys.exit(1)
    check(library, 3)
    sys.exit(0)
if library not in ("./libmali.so.1", "./libMaliVulkan.so.1"):
    sys.exit(1)
check("libvulkan.so.1", 3)
check("libmali.so.1", 3)
if library == "./libMaliVulkan.so.1":
    check(library, 3)
PY
}

case "${1:-}" in
pick)
    switchable || { echo unexpected_gpu; exit 1; }
    [ ! -e "$owner" ] || { echo gpu_busy; exit 1; }
    found='' seen='' incomplete=''
    for dir in $drivers/*/ $own/*/; do   # the last match wins
        dir=${dir%/}
        [ -r "$dir/mali_kbase.ko" ] || continue
        seen=1
        ko=$(module "$dir") || continue
        if [ -r "$dir/lib/mali.json" ] && usable "$dir" "$ko"; then
            found=$dir
        else
            incomplete=1
        fi
    done
    if [ -z "$found" ]; then
        if [ -n "$incomplete" ]; then echo incomplete_driver
        elif [ -n "$seen" ]; then echo other_kernel
        else echo no_driver; fi
        exit 1
    fi
    [ -z "$(fuser /dev/dri/renderD* 2>/dev/null)" ] || { echo gpu_busy; exit 1; }
    echo "$found" ;;
malisx2)
    # Only the library: the module, the loader and the switch are those of the folder that pick chose.
    usable "$own/malisx2" malisx2 || exit 1
    echo "$own/malisx2/lib/malisx2.json" ;;
load)
    case "$3" in ''|*[!0-9]*) exit 1 ;; esac
    switchable && ko=$(module "$2") || exit 1
    (set -C; echo "$3" > "$owner") || exit 1
    cat $gpu/governor > $kept
    if ! rmmod panfrost || ! insmod "$ko"; then restore; exit 1; fi
    # Arm's driver sleeps between frames otherwise, and waking it costs more than a frame can spare.
    echo performance > $gpu/governor
    # The module starts the GPU in the background. Without this file it could not, and no driver is left for OpenGL.
    i=0; while [ $i -lt 50 ] && [ ! -e $policy ]; do sleep 0.1; i=$((i+1)); done
    if [ ! -e $policy ] || ! echo always_on > $policy; then restore; exit 1; fi ;;
restore)
    mine "$2" && restore ;;
watch)
    start=$(born "$2")
    while [ -n "$start" ] && [ "$(born "$2")" = "$start" ]; do sleep 0.5; done
    i=0
    while [ $i -lt 40 ] && mine "$2"; do
        users=$(fuser /dev/mali0 2>/dev/null)
        [ -n "$users" ] || break
        for pid in $users; do
            case "$(readlink /proc/"$pid"/exe)" in */peel) ;; *) continue ;; esac
            [ $i -ne 2 ] || { kill -TERM "$pid"; kill -CONT "$pid"; }
            [ $i -ne 24 ] || kill -KILL "$pid"
        done
        sleep 0.25; i=$((i+1))
    done
    ! mine "$2" || restore ;;
*) exit 2 ;;
esac
