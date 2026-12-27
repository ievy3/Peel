#!/usr/bin/env bash
# Host checks that need only this repository, Python 3, GCC and the ALSA headers.
# The cheat database checks run in cheats-check.yml and are not repeated here.
set -euo pipefail
. "$(dirname "$0")/lib.sh"
td=$ci_td
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT

launcher() {
    # r22/test-launcher.sh reads standalone/... relative to the working directory.
    cd "$work"
    bash "$td/r22/test-launcher.sh"
}
shell_syntax() {
    sh -n "$work/standalone/run-peel"
    sh -n "$work/standalone/play.sh"
    sh -n "$work/platforms/rgds/Peel 3DS.sh"
}
stage_sources() {
    bash "$td/sources.sh" "$work/standalone"
    ln -s "$ci_repo/platforms" "$work/platforms"
}
renderer() {
    gcc -std=gnu11 -Wall -Wextra -Werror "$work/standalone/play-card/test-renderer.c" -o "$work/test-renderer"
    cd "$work"
    ./test-renderer
}
rec_avi() {
    cc -O2 -std=gnu11 -Wall -Wextra "$work/standalone/play-card/test-rec-avi.c" -o "$work/test-rec-avi"
    mkdir -p "$work/avi"
    "$work/test-rec-avi" "$work/avi"
}
rec() {
    cc -O2 -std=gnu11 -DREC_FAKE_ENCODER -DREC_AVI_LIMIT=1500000 "$work/standalone/play-card/test-rec.c" \
        -lm -lpthread -o "$work/test-rec"
    printf R >"$work/r.jpg"
    printf G >"$work/g.jpg"
    printf B >"$work/b.jpg"
    "$work/test-rec" "$work/r.jpg" "$work/g.jpg" "$work/b.jpg" "$work/recout"
}
menu() {
    g++ -std=c++17 -I"$work/standalone" "$td/r22/menu-test.cpp" -l:libasound.so.2 -pthread -o "$work/menu-test"
    "$work/menu-test" "$work/menu-new"
}
clean_tree() {
    # The tests above must not write into the checkout.
    local dirty
    dirty=$(git -C "$ci_repo" status --porcelain --untracked-files=all -- test-device src tests platforms drivers patches vendor)
    if [[ -n $dirty ]]; then
        echo "$dirty"
        return 1
    fi
}

check "test-manage.py" python3 -B "$ci_repo/tests/test-manage.py"
check "test-update.py" python3 -B "$ci_repo/tests/test-update.py"
check "mesa/test-driver.py" python3 -B "$ci_repo/drivers/mesa/test-driver.py"
check "assets/test-bundle.py" python3 -B "$td/assets/test-bundle.py"
check "RG DS runtime defaults" python3 -B "$ci_repo/platforms/common/runtime.py" --check
check "tools/build/test-build.py" python3 -B "$ci_repo/tools/build/test-build.py"
check "tools/build/test-apt.py (made-up apt settings)" python3 -B "$ci_repo/tools/build/test-apt.py"
check "stage shared app sources" stage_sources
check "play-card/test-launch.sh" bash "$work/standalone/play-card/test-launch.sh"
check "play-card/test-recovery.sh" bash "$td/play-card/test-recovery.sh"
check "r22/test-launcher.sh" launcher
check "launcher scripts parse (sh -n)" shell_syntax
check "play-card/test-renderer.c" renderer
check "play-card/test-rec-avi.c" rec_avi
check "play-card/test-rec.c" rec
check "r22/menu-test.cpp" menu
check "checkout left clean" clean_tree
finish "Host checks"
