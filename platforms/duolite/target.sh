#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Invoked by the repository build entry point. Never modify the caller's cache.
# Sourced by build.sh after argument and environment validation.
here=$root/platforms/$target
[[ -z ${MESA_DRIVER:-} && -z ${GPU_DRIVER:-} ]] || {
    echo "Duo Lite uses system Mesa. Unset MESA_DRIVER and GPU_DRIVER." >&2
    exit 2
}
if ((${#strict[@]})); then python3 "$root/tools/build/toolchain.py" check --strict; fi
umask 022
mkdir -p "$(dirname "$out")"
stage=$(mktemp -d "$(dirname "$out")/.peel-duolite.XXXXXXXX")
trap 'rm -rf -- "$stage"' EXIT
cache=$stage/inputs
mkdir -p "$stage/out" "$cache/vendor/ui/src" "$stage/home"
export HOME=$stage/home
if [[ -n ${PEEL_CI_CACHE:-} ]]; then
    inputs=$(realpath -e "$PEEL_CI_CACHE")
    for name in peel-source-v0.2.10 vendor/ui/src/kms.{cpp,h} scanout.h plane-selection.h touch_geometry.h donor-license display.patch; do
        if [[ $name == peel-source-v0.2.10 && -n $source ]]; then continue; fi
        if [[ -f $inputs/$name ]]; then ln -s "$inputs/$name" "$cache/$name"; fi
    done
fi
if [[ -n $source ]]; then ln -s "$source" "$cache/peel-source-v0.2.10"; fi
args=()
if [[ -n $reuse ]]; then args=(--reuse-cores "$(realpath -e "$reuse")"); fi
zip=Peel-DuoLite-local.zip
bash "$here/build-app.sh" "$cache" "$stage/out/$zip" "${args[@]}"
(cd "$stage/out" && sha256sum "$zip" >SHA256SUMS)
[[ ! -e $out ]] || { echo "$out appeared during the build" >&2; exit 1; }
mv -T -- "$stage/out" "$out"
cat "$out/SHA256SUMS"
echo "Built $out/$zip"
