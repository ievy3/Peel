#!/usr/bin/env bash
# Host check for the settings card. Needs only g++; data goes to a temporary directory.
set -euo pipefail
td=$(cd "$(dirname "$0")/.." && pwd)
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
mkdir -p "$tmp/td/play-card" "$tmp/data/peel/games" "$tmp/data/banana"
cp "$td"/*.h "$tmp/td/"
cp "$td"/play-card/*.h "$td/play-card/test-share.cpp" "$tmp/td/play-card/"
sed -i "s|/data/|$tmp/data/|g" "$tmp"/td/*.h "$tmp"/td/play-card/*.h
printf 'x' > "$tmp/game.3ds"
# The run context stamps the core, frontend and driver beside the working directory.
mkdir -p "$tmp/runtime/mesa"
touch "$tmp/runtime/azahar_libretro.so" "$tmp/runtime/peel" "$tmp/runtime/mesa/libGLESv2.so.2"
cd "$tmp"
g++ -std=c++17 -O0 -Wall -Wextra -I"$tmp/td" -I"$tmp/td/play-card" "$tmp/td/play-card/test-share.cpp" -o "$tmp/share"
"$tmp/share" "$tmp/game.3ds"
