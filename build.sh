#!/usr/bin/env bash
# Build the app package from this checkout: the Mesa driver, both cores, the menus and the ZIP.
# Run tools/setup-ubuntu.sh once before. See docs/build.md.
set -euo pipefail
# Programs and settings are the same for everyone. Of the caller's environment only these are kept.
# All others go, such as CC, CMAKE_CXX_COMPILER_LAUNCHER, PKG_CONFIG_PATH and SOURCE_DATE_EPOCH.
# This comes first, since an exported name can also be one that this script uses.
unset -f $(compgen -A function) 2>/dev/null || true
for name in $(compgen -e); do
    case $name in
        HOME | TMPDIR | JOBS | MESA_DRIVER | GPU_DRIVER | PEEL_MESON | PEEL_MESA_GIT | PEEL_CI_CACHE) ;;
        QEMU | GLES_LIBDIR | PEEL_PROBE | PEEL_TEST_MESA | ARM_MESA_LIBDIR | ARM_MESA_DEPS | ARM_EGL_JSON | ARM_LVP_JSON) ;;
        http_proxy | https_proxy | all_proxy | no_proxy | HTTP_PROXY | HTTPS_PROXY | ALL_PROXY | NO_PROXY) ;;
        # Bash does not let go of its own read-only variables, but it can stop passing them on.
        *) unset "$name" 2>/dev/null || export -n "$name" ;;
    esac
done
export PATH=/usr/bin:/bin:/usr/sbin:/sbin LC_ALL=C.UTF-8 TZ=UTC
usage() {
    cat >&2 <<'T'
Usage: build.sh [options] <new output directory>
  --target <board>  rgds (default) or duolite (experimental, no PGO/LTO, system Mesa)
  --reuse-cores DIR trusted Duo Lite build directory with base/ and cores/ (Duo Lite only)
  --fast            build the cores without PGO and LTO, to check that the sources build
  --source <file>   take the pinned source archive from this file instead of downloading it
  --strict          stop if a build tool has another version than tools/build/toolchain.lock
Environment: JOBS limits the jobs. MESA_DRIVER=<directory> takes a finished mesa/build.sh output.
GPU_DRIVER=<directory> adds the Vulkan driver, see test-device/vulkan/BUILD.md.
Other settings from the environment are dropped, except those listed in docs/build.md.
T
    exit 2
}
fast=0 strict=() source='' out='' target='' reuse=''
while (($#)); do
    case $1 in
        --target) [[ -z $target && $# -ge 2 ]] || usage
            case $2 in rgds|duolite) target=$2;; *) usage;; esac; shift ;;
        --reuse-cores) [[ -z $reuse && -n ${2:-} && $2 != -* ]] || usage; reuse=$2; shift ;;
        --fast) fast=1 ;;
        --strict) strict=(--strict) ;;
        --source) source=${2:-}; [[ -n $source ]] || usage; shift ;;
        -*) usage ;;
        *) [[ -z $out && -n $1 ]] || usage; out=$1 ;;
    esac
    shift
done
[[ -n $out ]] || usage
root=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
out=$(realpath -m "$out")
[[ ! -e $out ]] || { echo "$out already exists" >&2; exit 1; }
[[ -z $source ]] || source=$(realpath -e "$source")
if [[ $target == duolite ]]; then
    [[ -z ${MESA_DRIVER:-} && -z ${GPU_DRIVER:-} ]] || {
        echo "Duo Lite uses system Mesa. Unset MESA_DRIVER and GPU_DRIVER." >&2
        exit 2
    }
    if ((${#strict[@]})); then python3 "$root/tools/build/toolchain.py" check --strict; fi
    exec bash "$root/platforms/duolite/target.sh" "$out" "$source" "$reuse"
fi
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
