#!/usr/bin/env bash
# Local test build. Supply the release runtime tarball and a BananaLinux v0.7.0 source tree.
set -euo pipefail
archive=$(realpath "${1:?path to peel-8.6-runtime.tar.gz}")
banana=$(realpath "${2:?path to BananaLinux v0.7.0}")
output=$(realpath -m "${3:?output ZIP path}")
here=$(cd "$(dirname "$0")" && pwd)
expected=35f24ca3ecb3f9bb53f193340371180e0daba504184afee8a13f3152332ddcec
printf '%s  %s\n' "$expected" "$archive" | sha256sum --check -
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT
app="$work/package/store/apps/peel3ds"
tiles="$work/package/store/tiles"
mkdir -p "$app/runtime" "$tiles/media/box" "$tiles/media/label" "$work/probe"
tar -xzf "$archive" -C "$work"
src="$work/peel-8.6-runtime"
# The card may be exFAT. Ship real files for the Mesa sonames.
cp -LR "$src"/{peel,azahar_libretro.so,core-options.cfg,peel-runtime.json,licenses,mesa} "$app/runtime/"
cp "$banana/LICENSE" "$app/runtime/licenses/BananaLinux.txt"
cp "$here/../assets/icon.png" "$app/icon.png"
cp "$here/vendor/NotoSansKR-600.ttf" "$app/"
cp "$here/vendor/"*.txt "$app/runtime/licenses/"
# The Apps shelf renders a large box on top and cartridge art below. Without
# an explicit label, BananaOS strips the white left edge as a DS cover spine.
for kind in box label; do
  cp "$here/../assets/logo.png" "$tiles/media/$kind/Peel 3DS.png"
done
cp "$here/play.sh" "$app/"
sh -n "$app/play.sh"
cp "$here/Peel 3DS.sh" "$tiles/"
python3 - "$src" "$app" <<'PY'
import hashlib, json, sys
from pathlib import Path
src, app = map(Path, sys.argv[1:])
runtime = app / 'runtime'
manifest = json.loads((runtime / 'peel-runtime.json').read_text())
if manifest['version'] != 'r20' or manifest['builtin_keyblob'] is not False:
    sys.exit('Unexpected runtime')
for path, expected in [('peel', manifest['frontend_sha256']['light']),
                       ('azahar_libretro.so', manifest['core_sha256']),
                       ('mesa/libgallium-26.3.1.so', manifest['mesa']['libgallium_sha256'])]:
    if hashlib.sha256((runtime / path).read_bytes()).hexdigest() != expected:
        sys.exit(f'Invalid component: {path}')
launcher = (src / 'run-peel').read_text()
old = 'runtime=/usr/lib/peel'
if launcher.count(old) != 1:
    sys.exit('Unknown launcher')
launcher = launcher.replace(old, 'runtime=$(CDPATH= cd -- "$(dirname -- "$0")/runtime" && pwd) || exit 1')
# r20 uses the last occurrence of each key. Keep OS language/settings
# as the base and layer the app defaults and selected game on top.
guard = 'if [ -r "$settings" ]; then'
if launcher.count(guard) != 1 or launcher.count("' \"$settings\"") != 2:
    sys.exit("Unexpected settings parser")
launcher = launcher.replace("' \"$settings\"", "' \"$settings\" \"$defaults\" \"$profile\"")
launcher = launcher.replace(guard, """
defaults=$state/settings.conf
profile=${PEEL_GAME_SETTINGS:-/dev/null}
[ -r "$settings" ] || settings=/dev/null
[ -r "$defaults" ] || defaults=/dev/null
[ -r "$profile" ] || profile=/dev/null
if [ -r "$settings" ]; then""")
# Preserve r20's low-memory guard without changing system-wide memory settings.
start = launcher.index('if [ -c /dev/zram0 ]')
end = launcher.index('\nfi\n', start) + 4
(app / 'run-peel').write_text(launcher[:start] + launcher[end:])
PY

export PKG_CONFIG_LIBDIR=${PKG_CONFIG_LIBDIR:-/usr/lib/aarch64-linux-gnu/pkgconfig}
pkg_flags=$(pkg-config --cflags --libs freetype2 libdrm libpng)
read -ra flags <<<"$pkg_flags"
"${CXX:-aarch64-linux-gnu-g++}" -std=c++17 -Os -s -Wall -Wextra -I"$banana/ui" \
  "$here/library.cpp" "$here/vendor/rom3ds_icon.cpp" "$banana"/ui/src/{kms,colors,input}.cpp "$banana/ui/rnds/RndsRaster.cpp" \
  "${flags[@]}" -l:libzstd.a -pthread -o "$app/library"

export DEVKITPRO=${DEVKITPRO:-/opt/devkitpro}
export DEVKITARM=${DEVKITARM:-$DEVKITPRO/devkitARM}
export PATH="$DEVKITPRO/tools/bin:$DEVKITARM/bin:$PATH"
arch=(-march=armv6k -mtune=mpcore -mfloat-abi=hard -mtp=soft)
arm-none-eabi-gcc "${arch[@]}" -O2 -Wall -Wextra -D__3DS__ -mword-relocations -I"$DEVKITPRO/libctru/include" \
  -specs=3dsx.specs "$here/probe.c" -L"$DEVKITPRO/libctru/lib" -lctru -lm -o "$work/probe/test.elf"
3dsxtool "$work/probe/test.elf" "$app/probe.3dsx"
chmod 755 "$app/library" "$app/runtime/peel" "$app/run-peel" "$tiles/Peel 3DS.sh"
sh -n "$app/run-peel"
sh -n "$tiles/Peel 3DS.sh"
mkdir -p "$(dirname "$output")"
(cd "$work/package" && python3 -m zipfile -c "$work/test.zip" store)
python3 -m zipfile -t "$work/test.zip"
cp "$work/test.zip" "$output"
sha256sum "$output"
