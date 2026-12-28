#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
out=$1
overlay() { patch --batch --forward --fuzz=0 -p1 -d "$1" < "$2.patch"; }
# Apply the common Lite overlays to both renderer trees.
for tree in "$out/core-src" "$out/vulkan/core-src"; do
    for name in duo-resolution duo-prelude duo-forward duo-shaders; do overlay "$tree" "$here/$name"; done
done
# The file reads the OpenGL core has already, then what only the Vulkan renderer needs.
overlay "$out/vulkan/core-src" "$here/../../patches/core/opengl/16-romfs-reads"
for name in duo-pipelines duo-first-visit duo-buffers; do overlay "$out/vulkan/core-src" "$here/$name"; done
# Both trees read files the same way from here on.
for tree in "$out/core-src" "$out/vulkan/core-src"; do overlay "$tree" "$here/duo-reads"; done
for name in gles-vs-block duo-graphics; do overlay "$out/core-src" "$here/$name"; done
