#!/usr/bin/env bash
# Resolve every library and symbol of the frontend, the library and both cores against a freshly
# built Mesa driver, under qemu-user. Then open the driver. There is no GPU, so nothing is drawn.
# Usage: mesa-load.sh <mesa-directory> <directory with peel, library and both cores>
set -euo pipefail
mesa=$(realpath "${1:?built Mesa directory}")
bin=$(realpath "${2:?directory with the built programs}")
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT
loader=/lib/ld-linux-aarch64.so.1
[[ -e $loader ]] || loader=/usr/aarch64-linux-gnu/lib/ld-linux-aarch64.so.1
path=$mesa:/usr/lib/aarch64-linux-gnu:/usr/aarch64-linux-gnu/lib
for file in "$mesa/libgallium-26.3.1.so" "$mesa/libEGL.so.1" "$mesa/libGLESv2.so.2" "$mesa/libgbm.so.1" \
    "$mesa/gbm/dri_gbm.so" "$bin/peel" "$bin/library" "$bin/azahar_libretro.so" "$bin/azahar_dynamic_libretro.so"; do
    echo "== ${file##*/}"
    # What ldd -r does: list the libraries and report every symbol that stays unresolved.
    qemu-aarch64 -E LD_TRACE_LOADED_OBJECTS=1 -E LD_WARN=yes -E LD_BIND_NOW=yes -E LD_LIBRARY_PATH="$path" \
        "$loader" "$file" >"$work/log" 2>&1 || { cat "$work/log"; exit 1; }
    grep -F "$mesa/" "$work/log" || true
    grep -q '=>' "$work/log" || { cat "$work/log"; echo "no libraries listed" >&2; exit 1; }
    if grep -E 'not found|undefined symbol|symbol lookup error' "$work/log"; then exit 1; fi
done
cat >"$work/open.c" <<'C'
#include <dlfcn.h>
#include <stdio.h>
int main(int argc, char** argv) {
    for (int i = 1; i < argc; i++) {
        if (!dlopen(argv[i], RTLD_NOW | RTLD_GLOBAL)) { fprintf(stderr, "%s\n", dlerror()); return 1; }
        printf("opened %s\n", argv[i]);
    }
    const char* (*query)(void*, int) = (const char* (*)(void*, int))dlsym(RTLD_DEFAULT, "eglQueryString");
    const char* text = query ? query(0, 0x3055) : 0; /* EGL_EXTENSIONS without a display */
    if (!text) { fprintf(stderr, "eglQueryString failed\n"); return 1; }
    puts(text);
    return 0;
}
C
aarch64-linux-gnu-gcc -O2 -Wall -o "$work/open" "$work/open.c" -ldl
for core in azahar_libretro.so azahar_dynamic_libretro.so; do
    qemu-aarch64 -E LD_LIBRARY_PATH="$path" "$loader" "$work/open" "$mesa/libgallium-26.3.1.so" "$mesa/libEGL.so.1" \
        "$mesa/libGLESv2.so.2" "$mesa/libgbm.so.1" "$mesa/gbm/dri_gbm.so" "$bin/$core"
done
