#!/usr/bin/env bash
# play-card/test.sh: the pause menu and library programs on the host, with a disposable
# /data replacement. Needs the pinned source archive and three BananaOS UI fonts.
# Usage: run-menu-library.sh <source.tar.gz> <inter-medium.ttf> <inter-semibold.ttf> <fusion-pixel.ttf> [panel-dir]
set -euo pipefail
. "$(dirname "$0")/lib.sh"
archive=$(realpath "${1:?pinned source archive}")
medium=$(realpath "${2:?Inter-Medium.ttf}")
semibold=$(realpath "${3:?Inter-SemiBold.ttf}")
pixel=$(realpath "${4:?fusion-pixel-12px-proportional-zh_hans.ttf}")
panels=$(realpath -m "${5:-$PWD/panels}")
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT

unpack() { unpack_source "$archive" "$work/src"; }
fonts() {
    # The same layout as /usr/share/banana on the device.
    mkdir -p "$work/fonts/banana/fonts" "$work/fonts/rnds/fonts"
    cp -- "$medium" "$work/fonts/banana/fonts/Inter-Medium.ttf"
    cp -- "$semibold" "$work/fonts/banana/fonts/Inter-SemiBold.ttf"
    cp -- "$pixel" "$work/fonts/rnds/fonts/fusion-pixel-12px-proportional-zh_hans.ttf"
}
menu_library() { bash "$ci_td/play-card/test.sh" "$work/src" "$work/fonts" "$panels"; }

check "unpack source archive" unpack
check "font directory" fonts
check "play-card/test.sh (pause menu, library)" menu_library
finish "Menu and library host test"
