#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
out=$1
overlay() { patch --batch --forward --fuzz=0 -p1 -d "$1" < "$2.patch"; }
# Duo Lite keeps its own first visits (duo-first-visit). The looped light shaders of RG DS and the
# patches on top of them change the same code, so take them out, last one first. What was only tried
# on the Mali of RG DS (image-handoff, image-blocks, present-overlap) stays out as well.
for name in image-handoff image-blocks present-overlap light-bounds shader-inputs loop-first; do
    patch --batch --reverse --fuzz=0 -p1 -d "$out/vulkan/core-src" < "$here/../../patches/vulkan/$name.patch"
done
# Duo Lite has its own text for forward jumps (duo-forward) and has not been tried with the plain one.
plain=$here/../../patches/core/opengl
patch --batch --reverse --fuzz=0 -p1 -d "$out/core-src" < "$plain/33-plain-cache-name.patch"
for tree in "$out/core-src" "$out/vulkan/core-src"; do
    patch --batch --reverse --fuzz=0 -p1 -d "$tree" < "$plain/32-plain-vertex-shaders.patch"
done
# Apply the common Lite overlays to both renderer trees.
for tree in "$out/core-src" "$out/vulkan/core-src"; do
    for name in duo-resolution duo-prelude duo-forward duo-shaders; do overlay "$tree" "$here/$name"; done
done
# What only the Vulkan renderer needs.
for name in duo-pipelines duo-first-visit duo-buffers; do overlay "$out/vulkan/core-src" "$here/$name"; done
# Both trees read files the same way from here on.
for tree in "$out/core-src" "$out/vulkan/core-src"; do overlay "$tree" "$here/duo-reads"; done
for name in gles-vs-block duo-graphics; do overlay "$out/core-src" "$here/$name"; done
