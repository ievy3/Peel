#!/usr/bin/env bash
# Cross-compile the r29 Mesa driver from the pinned sources. No release ZIP is used.
# Usage: build.sh <new-output-directory>
# The output holds the files of runtime/mesa and build.json, which records how they were made.
# MESA_WORK=<directory> keeps the sources and build directories there. JOBS limits the jobs.
set -euo pipefail
here=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
td=$(dirname "$here")
if [[ $td == */drivers ]]; then td=$td/../test-device; fi
out=$(realpath -m "${1:?new output directory}")
[[ ! -e $out ]] || { echo "$out already exists" >&2; exit 1; }
meson=$(meson --version) || { echo "Install Meson first: see $here/README.md" >&2; exit 1; }
[[ $meson == 1.12.1 ]] || { echo "Expected Meson 1.12.1, found $meson" >&2; exit 1; }
# Flags come only from the files in this repository.
unset CFLAGS CXXFLAGS CPPFLAGS LDFLAGS CPATH C_INCLUDE_PATH CPLUS_INCLUDE_PATH LIBRARY_PATH DESTDIR
jobs=${JOBS:-$(nproc)}
# Collect the result next to the output, so that the last step is a rename. Only directories made
# by this run are removed.
own=()
trap '((${#own[@]} == 0)) || rm -rf -- "${own[@]}"' EXIT
mkdir -p "$(dirname "$out")"
stage=$(mktemp -d "$(dirname "$out")/.mesa-build.XXXXXX")
own+=("$stage")
if [[ -n ${MESA_WORK:-} ]]; then
    work=$(realpath -m "$MESA_WORK")
    mkdir -p "$work"
else
    work=$(mktemp -d)
    own+=("$work")
fi
bash "$here/source.sh" "$work/mesa"
cd "$work"

# Mesa compiles its internal GPU programs at build time, with tools from the same sources.
meson setup host-build mesa --buildtype=release --prefix="$work/host" \
    -Dgallium-drivers= -Dvulkan-drivers=panfrost -Dplatforms= -Dglx=disabled -Degl=disabled \
    -Dgles1=disabled -Dgles2=disabled -Dopengl=false -Dgbm=disabled -Dllvm=enabled \
    -Dmesa-clc=enabled -Dinstall-mesa-clc=true -Dinstall-precomp-compiler=true -Dvideo-codecs= -Dtools=
host=src/compiler/clc/mesa_clc\ src/compiler/spirv/vtn_bindgen2\ src/panfrost/clc/panfrost_compile
# shellcheck disable=SC2086
ninja -C host-build -j "$jobs" $host
mkdir -p host/bin
for tool in $host; do cp -- "host-build/$tool" host/bin/; done

mapfile -t options < <(awk '/^\[properties\]/ { exit } / =/ { print "-D" $1 "=" $3 }' "$td/r24u/mesa-settings.ini")
PATH="$work/host/bin:$PATH" meson setup mesa/build-gl mesa --cross-file "$td/r24u/cross-aarch64.ini" "${options[@]}"
PATH="$work/host/bin:$PATH" ninja -C mesa/build-gl -j "$jobs"
# Installing clears the run paths that point into the build directory.
DESTDIR="$work/install" meson install -C mesa/build-gl --no-rebuild --quiet
prefix=$(awk '$1 == "prefix" { print $3 }' "$td/r24u/mesa-settings.ini")
lib=$work/install$prefix/lib

tmp=$stage/mesa
mkdir -p "$tmp/gbm"
# The app folder is on exFAT, which has no symbolic links, so every name is a full copy.
copy() {
    local name
    for name in "${@:2}"; do
        cp -L -- "$lib/$1" "$tmp/$name"
        aarch64-linux-gnu-strip -s "$tmp/$name"
    done
}
copy libgallium-26.3.1.so libgallium-26.3.1.so
copy libEGL.so.1.0.0 libEGL.so libEGL.so.1 libEGL.so.1.0.0
copy libGLESv2.so.2.0.0 libGLESv2.so libGLESv2.so.2 libGLESv2.so.2.0.0
copy libgbm.so.1.0.0 libgbm.so libgbm.so.1 libgbm.so.1.0.0
copy gbm/dri_gbm.so gbm/dri_gbm.so
python3 "$here/driver.py" record "$tmp" "$work/host/bin"
[[ ! -e $out ]] || { echo "$out appeared during the build" >&2; exit 1; }
mv -T -- "$tmp" "$out"
