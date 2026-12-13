#!/bin/sh
set -eu
app=/data/store/apps/peel3ds
work=/data/peel/updates
mkdir -p /data/peel
exec > /data/peel/standalone.log 2>&1
# The new picker acknowledges a successful first frame. A power interruption
# or loader failure before then leaves the known-good picker available here.
if [ -f "$work/pending" ]; then
    if [ -x "$work/previous/library" ]; then
        if [ -d "$app" ]; then
            mv "$app" "$work/failed-$(date +%s)-$$"
        fi
        mv "$work/previous" "$app"
        echo "Restored the previous Peel 3DS installation"
    fi
    [ -x "$app/library" ] && rm -f "$work/pending"
fi
cd "$app"
exec ./library
