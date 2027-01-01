#!/usr/bin/env bash
# Host test of the achievement engine as the frontend uses it. Needs gcc and g++ only.
set -euo pipefail
td=$(cd "$(dirname "$0")/.." && pwd)
base=$(realpath "${1:?extracted source directory}")
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
cd "$tmp"
objs=()
for c in "$td"/ach/rcheevos/src/rcheevos/*.c "$td"/ach/rcheevos/src/rc_compat.c "$td"/ach/rcheevos/src/rc_util.c "$td"/ach/rcheevos/src/rhash/md5.c; do
    o=$(basename "$c" .c).o
    gcc -O2 -w -I"$td/ach/rcheevos/include" -c "$c" -o "$o"
    objs+=("$o")
done
gcc -O2 -Wall -Wextra -Werror -I"$td/ach/rcheevos/include" -I"$td/ach/rcheevos/src/rcheevos" \
    -c "$td/ach/engine/src/trigger_check.c" -o trigger_check.o
objs+=(trigger_check.o)
for c in achievements achievements_c; do
    g++ -std=c++17 -O2 -Wall -Wextra -Werror -I"$td/ach/engine/include" -I"$td/ach/rcheevos/include" \
        -I"$td/ach/shim" -I"$base/core/externals/json" -c "$td/ach/engine/src/$c.cpp" -o "$c.o"
    objs+=("$c.o")
done
gcc -std=gnu11 -O1 -Wall -Wextra -Werror -c "$td/ach/test-front.c" -o front.o
g++ -rdynamic front.o "${objs[@]}" -ldl -o test-front
./test-front "$tmp/data"
# peel.c is also built into tests that do not link the engine.
gcc -std=gnu11 -O1 -Wall -Wextra -Werror -DNO_ENGINE -rdynamic "$td/ach/test-front.c" -ldl -o test-front-bare
./test-front-bare "$tmp/bare"
