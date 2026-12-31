#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Direct tests read the checkout. In an extracted source bundle the same files
# already live under standalone/, as expected by the pinned r22 build scripts.
app_dir=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
if [[ $app_dir == */standalone ]]; then
    app_frontend=$app_dir/front
    app_library=$app_dir
else
    app_frontend=$app_dir/../src/frontend
    app_library=$app_dir/../src/library
fi

# Both targets build from a fresh copy. Never overlay a stale source tree.
stage_app() {
    local dest=$1
    [[ ! -e $dest && ! -L $dest ]] || { echo "Already exists: $dest" >&2; return 1; }
    cp -a -- "$app_dir" "$dest"
    if [[ $app_library == "$app_dir" ]]; then return 0; fi
    cp -a -- "$app_frontend" "$dest/front"
    cp -a -- "$app_library/library.cpp" "$app_library"/*.h "$dest/"
    # Preserve the paths recorded in the source locks and installed manifests.
    local root=$app_dir/.. runtime=$app_dir/../src/runtime
    cp -a -- "$root"/drivers/{mesa,vulkan} "$root/vendor" "$dest/"
    mkdir -p "$dest/patches"
    cp -a -- "$root/patches/core" "$dest/patches/"
    cp -a -- "$root/patches/vulkan/." "$dest/vulkan/"
    cp -a -- "$root/patches/malisx2" "$dest/vulkan/malisx2/patches"
    cp -a -- "$root/patches/ui/"*.patch "$dest/play-card/"
    cp -a -- "$app_dir"/../src/menu/*.{cpp,h} "$runtime"/*.h "$dest/play-card/"
    cp -a -- "$runtime"/{play.sh,run-peel,manage.py} "$dest/"
    mkdir -p "$dest/runtime"
    cp -a -- "$runtime/core-options.cfg" "$dest/runtime/"
}

if [[ ${BASH_SOURCE[0]} == "$0" ]]; then
    set -euo pipefail
    stage_app "${1:?expected a new standalone directory}"
fi
