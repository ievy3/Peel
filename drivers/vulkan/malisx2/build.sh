#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Cross-compile the MaliSX2 driver of the package from its pinned sources and Peel's patches.
# Usage: build.sh <new-output-directory>
# Needs Meson 1.7 or later, Ninja, bindgen, the AArch64 GCC, rustc 1.85 or later with the standard library for
# aarch64-unknown-linux-gnu, Python with mako and yaml, and libdrm and libgbm development files for arm64.
# SYSROOT=<directory> names a tree with usr/include and usr/lib/aarch64-linux-gnu when those two are not installed.
# MALISX2_GIT and MESA_GIT replace the addresses with local clones. JOBS limits the jobs.
set -euo pipefail
here=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
patches=$here/../../../patches/malisx2
[[ -d $patches ]] || patches=$here/patches      # the source archive
patches=$(realpath "$patches")
out=$(realpath -m "${1:?new output directory}")
[[ ! -e $out ]] || { echo "$out already exists" >&2; exit 1; }
unset CFLAGS CXXFLAGS CPPFLAGS LDFLAGS RUSTFLAGS CPATH C_INCLUDE_PATH CPLUS_INCLUDE_PATH LIBRARY_PATH DESTDIR
sysroot=${SYSROOT:+$(realpath "$SYSROOT")}
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT

fetch() {   # directory, address, commit
    git init -q "$1"
    git -C "$1" fetch -q --depth 1 "$2" "$3"
    git -C "$1" -c advice.detachedHead=false checkout -q FETCH_HEAD
    [[ $(git -C "$1" rev-parse HEAD) == "$3" ]]
}
fetch "$work/malisx2" "${MALISX2_GIT:-https://github.com/bmdhacks/malisx2.git}" 62af14b8d4261a481ffad920789edbf94a1e792c
fetch "$work/malisx2/mesa" "${MESA_GIT:-https://github.com/bmdhacks/armsx2-turnip.git}" d0364bdf33542e372a6233e6582bf3c5061dcc7e
for patch in "$patches"/0*.patch; do patch -d "$work/malisx2" -p1 --fuzz=0 --no-backup-if-mismatch < "$patch"; done

# The paths of this build stay out of the library.
flags="'-mcpu=cortex-a55', '-ffile-prefix-map=$work=.'"
include=''; pkg=/usr/lib/aarch64-linux-gnu/pkgconfig
if [[ -n $sysroot ]]; then include=", '-I$sysroot/usr/include'"; pkg="$sysroot/usr/lib/aarch64-linux-gnu/pkgconfig', '$pkg"; fi
rustc=$(command -v rustc)
cat > "$work/cross.ini" <<INI
[binaries]
c = 'aarch64-linux-gnu-gcc'
cpp = 'aarch64-linux-gnu-g++'
ar = 'aarch64-linux-gnu-gcc-ar'
strip = 'aarch64-linux-gnu-strip'
rust = ['$rustc', '--target', 'aarch64-unknown-linux-gnu', '-C', 'linker=aarch64-linux-gnu-gcc', '--remap-path-prefix', '$work=.']
pkg-config = 'pkg-config'
[properties]
pkg_config_libdir = ['$pkg', '/usr/share/pkgconfig']
bindgen_clang_arguments = ['-I/usr/aarch64-linux-gnu/include']
[built-in options]
c_args = [$flags$include]
cpp_args = [$flags]
[host_machine]
system = 'linux'
kernel = 'linux'
cpu_family = 'aarch64'
cpu = 'cortex-a55'
endian = 'little'
INI
printf "[binaries]\nrust = ['%s']\n" "$rustc" > "$work/native.ini"
cd "$work"
meson setup build malisx2 --buildtype=release --prefix=/usr --libdir=lib --cross-file cross.ini --native-file native.ini -Dpoly=disabled
ninja -C build -j "${JOBS:-$(nproc)}"
# Installing clears the run paths that point into the build directory.
DESTDIR="$work/install" meson install -C build --no-rebuild --quiet
lib=$(find "$work/install" -name libvulkan_malisx2.so -type f)
aarch64-linux-gnu-strip -s "$lib"
if grep -aqF "$work" "$lib" || aarch64-linux-gnu-readelf -d "$lib" | grep -Eq 'RPATH|RUNPATH'; then
    echo "The library names the build directory" >&2; exit 1
fi
mkdir -p "$(dirname "$out")"
mkdir "$out"
cp -- "$lib" "$out/"
(cd "$out" && sha256sum libvulkan_malisx2.so)
