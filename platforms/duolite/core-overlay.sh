#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
out=$1
cd "$out/core-src"
# The standalone Lite port can request 3x on either renderer.
for tree in "$out/core-src" "$out/vulkan/core-src"; do
    patch --batch --forward --fuzz=0 -p1 -d "$tree" < "$here/duo-resolution.patch"
done
for overlay in gles-vs-block duo-graphics; do
    patch --batch --forward --fuzz=0 -p1 < "$here/$overlay.patch"
done
