#!/usr/bin/env bash
# Compile the actual built-in sources from a patched core tree.
set -euo pipefail
video=$(realpath "$1/src/video_core")
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT
cd "$work"
cat > generate.cpp <<'CPP'
#include <iostream>
#include <iterator>
#include "peel_lcd.h"
int main(int argc, char** argv) {
    if (argc != 3) return 1;
    using namespace VideoCore::LCD;
    const std::string source{std::istreambuf_iterator<char>(std::cin), {}};
    const auto backend = std::string_view(argv[1]) == "opengl" ? Backend::OpenGL : Backend::Vulkan;
    std::cout << Present(source, backend, argv[2]);
}
CPP
g++ -std=c++17 -Wall -Wextra -Werror -I"$video" generate.cpp -o generate
count=0
for api in opengl vulkan; do
    variants=(plain sgsr1 edge)
    if [[ $api == vulkan ]]; then variants+=(light cubic); fi
    for variant in "${variants[@]}"; do
        suffix=_$variant
        output=color_out
        if [[ $variant == plain ]]; then suffix=; output=color; fi
        if [[ $variant == edge ]]; then suffix=_sgsr1; fi
        file="$video/host_shaders/${api}_present$suffix.frag"
        export PEEL_SCREEN_FILTER=off PEEL_COLOR_CORRECTION=off
        ./generate "$api" "$output" < "$file" | cmp - "$file"
        for spec in 'soft 25 both off' 'classic 50 top on' 'rgb 100 bottom off' 'off 75 both on'; do
            read -r PEEL_SCREEN_FILTER PEEL_FILTER_STRENGTH PEEL_FILTER_SCREEN PEEL_COLOR_CORRECTION <<< "$spec"
            export PEEL_FILTER_STRENGTH PEEL_FILTER_SCREEN
            ./generate "$api" "$output" < "$file" > body
            grep -q 'void PeelSample()' body
            if [[ $PEEL_FILTER_SCREEN != both ]]; then
                if [[ $api == opengl ]]; then grep -q 'uniform bool peel_bottom' body
                else grep -q 'screen_id_l == 2' body; fi
            fi
            defines=()
            if [[ $variant == edge ]]; then defines+=(-DEDGE_DIRECTION); fi
            if [[ $api == opengl ]]; then
                for version in 310 320; do
                    printf '#version %s es\nprecision highp float;\nprecision highp int;\n' "$version" > test.frag
                    cat body >> test.frag
                    glslangValidator -l "${defines[@]}" test.frag > result || { cat result; exit 1; }
                    ((++count))
                done
            else
                for dynamic in '' -DARRAY_DYNAMIC_INDEX; do
                    glslangValidator -V "${defines[@]}" $dynamic -S frag body > result || { cat result; exit 1; }
                    ((++count))
                done
            fi
        done
    done
done
echo "PASS $count GLSL variants and unchanged disabled shaders"
