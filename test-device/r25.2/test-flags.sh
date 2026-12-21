#!/usr/bin/env bash
# Verify that a caller cannot opt out of hashing by using the raw core ABI.
set -euo pipefail
runtime=$(realpath "$1")
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
cat > "$tmp/test.c" <<'C'
#include <dlfcn.h>
#include <stdint.h>
#include <stdio.h>
#include <unistd.h>
#include "peel_api.h"
int main(int argc, char** argv) {
    if (argc != 2) return 1;
    void* core = dlopen(argv[1], RTLD_NOW);
    if (!core) { fprintf(stderr, "%s\n", dlerror()); return 2; }
    __typeof__(&peel_cia_install_v1) install = dlsym(core, "peel_cia_install_v1");
    if (!install) return 3;
    _exit(install("/missing.cia", 1, NULL, NULL) == PEEL_BAD_ARGUMENT ? 0 : 4);
}
C
aarch64-linux-gnu-gcc -std=gnu11 -Werror -I"$(dirname "$0")/../include" "$tmp/test.c" -ldl -o "$tmp/check"
for file in azahar_libretro.so "${PEEL_TEST_SECOND_CORE:-azahar_vulkan_libretro.so}"; do
    qemu-aarch64 -L /usr/aarch64-linux-gnu "$tmp/check" "$runtime/$file"
    echo "PASS $file rejects nonzero install flags"
done
