#!/usr/bin/env bash
# Compile the selection block from the patched game frontend against tiny OpenGL and Vulkan fixtures.
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
cp -R "$1/front" "$tmp/"
cd "$tmp"
patch --fuzz=0 -s -p1 -d front < "$here/front.patch"
# Startup status is not authoritative before the hardware context has run.
awk '/retro_run_p\(\);/{ran=1} /plugin_rc=plugin_start_status\(\)/{if(!ran)exit 1;seen=1} END{if(!seen)exit 1}' front/peel.c
echo 'unsigned fixed(void) { return 0; } unsigned peel_dynamic_status(void) { return 42; }' | cc -x c - -fPIC -shared -o opengl.so
echo 'unsigned fixed(void) { return 0; }' | cc -x c - -fPIC -shared -o fixed.so
echo 'unsigned fixed(void) { return 1; } unsigned peel_dynamic_status(void) { return 43; }' | cc -x c - -fPIC -shared -o vulkan.so
cat >check.c <<'C'
#include <assert.h>
#include <dlfcn.h>
#include <stdlib.h>
#include <string.h>
// The copied block also starts local wireless, which is not under test here.
static void rooms_startup(void) {}
static void say(const char *msg) {}
int main(int argc, char **argv) {
    assert(argc == 4);
    unsigned (*scale_status)(void) = NULL;
    struct { int scale_mode; } meter = {atoi(argv[2])};
C
awk '/setenv\("PEEL_DYNAMIC_SCALE",meter.scale_mode/{printing=1} /if \(!core\) die\("dlopen core:/{exit} printing' front/peel.c >> check.c
cat >>check.c <<'C'
    assert(core && meter.scale_mode == atoi(argv[3]));
    assert(!strcmp(getenv("PEEL_DYNAMIC_SCALE"),argv[3]));
    if (meter.scale_mode) assert(scale_status && scale_status() == (!strcmp(argv[1],"./vulkan.so") ? 43 : 42));
    else assert(!scale_status && dlsym(core,"fixed"));
    dlclose(core);
}
C
cc -Wall -Werror check.c -ldl -o check
for mode in 0 1 2; do
    # Ignore a stale library override from a previous launch script.
    PEEL_DYNAMIC_CORE=./vulkan.so ./check ./opengl.so "$mode" "$mode"
    PEEL_DYNAMIC_CORE=./opengl.so ./check ./vulkan.so "$mode" "$mode"
    ./check ./fixed.so "$mode" 0
done
echo 'PASS OpenGL and Vulkan fixed, bottom, dual and legacy fixed-only fallback'
