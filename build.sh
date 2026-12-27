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
target=${target:-rgds}
# Only the allowlisted targets above can select a build script.
. "$root/platforms/$target/target.sh"
