#!/usr/bin/env bash
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
aarch64-linux-gnu-gcc -std=gnu11 -O2 -Wall -Wextra -Werror -I"$here/../include" "$here/cia/peel-cia.c" -s -o "$1"
