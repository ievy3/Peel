#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Sourced by build.sh after argument and environment validation.
[[ -z $reuse ]] || usage
unset QEMU GLES_LIBDIR PEEL_PROBE PEEL_TEST_MESA ARM_MESA_LIBDIR ARM_MESA_DEPS ARM_EGL_JSON ARM_LVP_JSON
[[ -z ${MESA_DRIVER:-} ]] || MESA_DRIVER=$(realpath -e "$MESA_DRIVER")
[[ -z ${GPU_DRIVER:-} ]] || GPU_DRIVER=$(realpath -e "$GPU_DRIVER")

meson=$(realpath -m "${PEEL_MESON:-$HOME/.local/share/peel-3ds/meson}")
export PATH="$meson/bin:$PATH" JOBS=${JOBS:-$(nproc)}
# From here on no settings from the home directory (git, curl, CMake, Python) reach the build.
export HOME=/nonexistent
[[ -z ${TMPDIR:-} ]] || TMPDIR=$(realpath -e "$TMPDIR")
umask 022
python3 -B "$root/platforms/common/runtime.py" --check
python3 "$root/tools/build/toolchain.py" check "${strict[@]}"
((fast)) || bash "$root/test-device/state/release-path.sh" --check
# Ask before making any file. The output and TMPDIR can be inside the checkout.
# Without the settings of this PC, such as a list of files to ignore, the answer is the same for everyone.
state=$(GIT_CONFIG_NOSYSTEM=1 GIT_ATTR_NOSYSTEM=1 python3 "$root/tools/build/toolchain.py" state "$root")

stage='' work=''
trap 'rm -rf -- ${stage:+"$stage"} ${work:+"$work"}' EXIT
work=$(mktemp -d)
# Everything is collected next to the output, so that the last step is a rename.
mkdir -p "$(dirname "$out")"
stage=$(mktemp -d "$(dirname "$out")/.peel-build.XXXXXX")
# Some tools want a home directory that exists.
mkdir "$work/home"
export HOME=$work/home
cache=${PEEL_CI_CACHE:-}
if [[ -n $source ]]; then
    cache=$work/cache
    mkdir "$cache"
    ln -s "$source" "$cache/peel-source-v0.2.10"
fi
PEEL_CI_CACHE=$cache bash "$root/tools/ci/fetch-inputs.sh" "$work" peel-source-v0.2.10
. "$root/tools/ci/lib.sh"
src=$work/src
unpack_source "$work/peel-source-v0.2.10" "$src"
# The cheat database is checked against the sources of this checkout.
rm -rf -- "$src/cheats"
cp -a -- "$root/cheats" "$src/cheats"

mkdir "$stage/out"
((fast)) || export PEEL_PGO=1
bash "$src/standalone/build.sh" "$src" "$stage/out/Peel-3DS-local.zip"
cp -R -- "$src/build/runtime/mesa" "$stage/out/mesa"
for name in bin/Release/azahar_libretro.so azahar_vulkan_libretro.so peel library peel-cia menutrim; do
    cp -- "$src/build/$name" "$stage/out/"
done
python3 "$root/tools/build/toolchain.py" record "$root" "$stage/out" "$([[ $fast == 1 ]] && echo fast || echo release)" "$state"
[[ ! -e $out ]] || { echo "$out appeared during the build" >&2; exit 1; }
mv -T -- "$stage/out" "$out"
cat -- "$out/SHA256SUMS"
echo "Built $out/Peel-3DS-local.zip"
