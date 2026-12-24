#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
set -eu
umask 077
if [ "$(cat /etc/banana/board 2>/dev/null)" != duolite ] &&
   ! grep -aq 'retroidpocket,duolite' /proc/device-tree/compatible; then
    echo "Peel Duo Lite requires Retroid Pocket Duo Lite BananaOS." >&2
    exit 1
fi
cd /data/store/apps/peel-duolite
test -f runtime/duolite || exit 1
mkdir -p /data/peel-duolite
exec >/data/peel-duolite/standalone.log 2>&1
export BANANA_TOP=DSI-1 BANANA_BOTTOM=DP-1 BANANA_TOP_ROTATION=270
export BANANA_TOUCH=4c80000.i2c BANANA_TOUCH_TOP=4a88000.i2c BANANA_SERIAL_MODESET=1
export HOME=/data/peel-duolite XDG_CACHE_HOME=/data/peel-duolite/cache
unset GBM_BACKENDS_PATH MESA_LOADER_DRIVER_OVERRIDE VK_DRIVER_FILES VK_ICD_FILENAMES
for bin in library runtime/peel runtime/peel-cia; do
    if [ ! -x "$bin" ]; then chmod +x "$bin"; fi
done
exec ./library
