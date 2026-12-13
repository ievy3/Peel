#!/bin/sh
set -eu
cd /data/store/apps/peel3ds
mkdir -p /data/peel
exec > /data/peel/standalone.log 2>&1
echo 'Peel 3DS v0.1.2 library'
exec ./library
