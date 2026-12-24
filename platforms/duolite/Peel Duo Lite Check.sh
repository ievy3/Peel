#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
set -eu
umask 077
cd /data/store/apps/peel-duolite-check
mkdir -p /data/peel-duolite-check
exec > /data/peel-duolite-check/last.log 2>&1
if [ "$(cat /etc/banana/board 2>/dev/null)" != duolite ] &&
   ! grep -aq 'retroidpocket,duolite' /proc/device-tree/compatible; then
    echo "This build only supports Retroid Pocket Duo Lite."
    exit 1
fi
export BANANA_TOP=DSI-1 BANANA_BOTTOM=DP-1 BANANA_TOP_ROTATION=270
export BANANA_TOUCH=4c80000.i2c BANANA_TOUCH_TOP=4a88000.i2c BANANA_SERIAL_MODESET=1
# Keep Mesa caches separate from any existing Peel installation.
export XDG_CACHE_HOME=/data/peel-duolite-check
if [ ! -x ./check ]; then chmod +x ./check; fi
exec ./check
