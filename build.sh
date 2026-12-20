#!/usr/bin/env bash
# Build the app package from this checkout: the Mesa driver, both cores, the menus and the ZIP.
# Run tools/setup-ubuntu.sh once before. See docs/build.md.
set -euo pipefail
usage() {
    cat >&2 <<'T'
Usage: build.sh [options] <new output directory>
  --fast            build the cores without PGO and LTO, to check that the sources build
  --source <file>   take the pinned source archive from this file instead of downloading it
  --strict          stop if a build tool has another version than tools/build/toolchain.lock
Environment: JOBS limits the jobs. MESA_DRIVER=<directory> takes a finished mesa/build.sh output.
T
    exit 2
}
fast=0 strict=() source='' out=''
while (($#)); do
    case $1 in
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
[[ -z ${MESA_DRIVER:-} ]] || MESA_DRIVER=$(realpath -e "$MESA_DRIVER")

# The same tools, settings and flags for everyone: Ubuntu's own programs come before others in PATH.
unset CFLAGS CXXFLAGS CPPFLAGS LDFLAGS CPATH C_INCLUDE_PATH CPLUS_INCLUDE_PATH LIBRARY_PATH TARGET_INCLUDE
unset PEEL_CHECK_ONLY PEEL_CONFIGURE_ONLY PEEL_PGO
export LC_ALL=C.UTF-8 TZ=UTC JOBS=${JOBS:-$(nproc)}
umask 022
export PATH="${PEEL_MESON:-$HOME/.local/share/peel-3ds/meson}/bin:/usr/bin:$PATH"
python3 "$root/tools/build/toolchain.py" check "${strict[@]}"
((fast)) || bash "$root/test-device/state/release-path.sh" --check

# Everything is collected next to the output, so that the last step is a rename.
mkdir -p "$(dirname "$out")"
stage=$(mktemp -d "$(dirname "$out")/.peel-build.XXXXXX")
work=$(mktemp -d)
trap 'rm -rf -- "$stage" "$work"' EXIT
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
for name in bin/Release/azahar_libretro.so azahar_dynamic_libretro.so peel library peel-cia menutrim; do
    cp -- "$src/build/$name" "$stage/out/"
done
python3 "$root/tools/build/toolchain.py" record "$root" "$stage/out" "$([[ $fast == 1 ]] && echo fast || echo release)"
[[ ! -e $out ]] || { echo "$out appeared during the build" >&2; exit 1; }
mv -T -- "$stage/out" "$out"
cat -- "$out/SHA256SUMS"
echo "Built $out/Peel-3DS-local.zip"
