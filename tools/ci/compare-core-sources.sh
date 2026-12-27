#!/usr/bin/env bash
# Prove that two commits give the compiler the same core sources and the same CMake options.
# Each commit's own build-core.sh runs in a clean directory. Stand-ins for cmake, strip and
# readelf record what a real build would get, so all packaged cores are
# compared: every path, file content, mode and link. Nothing is left out and nothing is compiled.
# Usage: compare-core-sources.sh <v0.2.10 source archive> <old commit> [new commit]
set -euo pipefail
archive=$(realpath "${1:?pinned source archive}")
repo=$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)
old=$(git -C "$repo" rev-parse --verify "${2:?old commit}^{commit}")
new=$(git -C "$repo" rev-parse --verify "${3:-HEAD}^{commit}")
umask 022
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT

# One tool lists both trees, so it cannot hide a difference.
cp -- "$repo/patches/core/tree.py" "$work/tree.py"
mkdir "$work/bin"
cat >"$work/bin/cmake" <<'STUB'
#!/usr/bin/env bash
set -euo pipefail
printf '%s\n' "$@" "SOURCE_DATE_EPOCH=${SOURCE_DATE_EPOCH:-unset}" | sed "s#$SIDE#SIDE#g" >>"$SIDE/cmake.txt"
if [[ $1 == -S && $3 == -B ]]; then
    # Vulkan has its own build directory. Both OpenGL builds reuse the first one.
    printf '%s\n' "$2" >"$4/source.txt"
elif [[ $1 == --build ]]; then
    python3 -B "$TREE" list "$(<"$2/source.txt")" >"$2/tree.txt"
else
    exit 1
fi
STUB
cat >"$work/bin/aarch64-linux-gnu-strip" <<'STUB'
#!/usr/bin/env bash
set -euo pipefail
# Associate each snapshot with the actual output name, independent of build order.
[[ $1 == -s && $2 == -o && ! -e $3 ]]
mv -- "${4%/bin/Release/*}/tree.txt" "$3.txt"
: >"$3"
STUB
printf '#!/usr/bin/env bash\necho peel_state_v1\n' >"$work/bin/aarch64-linux-gnu-readelf"
chmod +x "$work/bin/"*

prepare() {
    local side=$work/$1
    mkdir -p "$side/src" "$side/app"
    tar --warning=no-timestamp -xzf "$archive" -C "$side/src"
    rm -rf -- "$side/src/standalone"
    if git -C "$repo" cat-file -e "$2:patches/core/series" 2>/dev/null; then
        git -C "$repo" archive "$2" test-device src drivers patches vendor | tar -xf - -C "$side/app"
        bash "$side/app/test-device/sources.sh" "$side/src/standalone"
    else
        # Older commits kept every core build input under test-device.
        git -C "$repo" archive "$2" test-device | tar -xf - -C "$side/app"
        mv -- "$side/app/test-device" "$side/src/standalone"
    fi
    if ! env -u PEEL_PGO -u PEEL_CHECK_ONLY -u PEEL_CONFIGURE_ONLY JOBS=1 SIDE="$side" TREE="$work/tree.py" \
        PATH="$work/bin:$PATH" bash "$side/src/standalone/state/build-core.sh" "$side/src" "$side/out" >"$side/log" 2>&1; then
        tail -40 "$side/log" >&2
        echo "build-core.sh of the $1 commit failed" >&2
        return 1
    fi
    # With per-renderer source pins the dynamic .so is only an updater marker.
    # Older revisions built a real library at the same path.
    local manifest=$side/src/standalone/package-files.txt
    local lock=$side/src/standalone/patches/core/tree.lock
    local trees=("$side"/out/*.so.txt) expected=0 name
    for name in azahar_libretro.so azahar_dynamic_libretro.so azahar_vulkan_libretro.so; do
        if [[ $name == azahar_dynamic_libretro.so && -f $lock ]] && grep -q '^opengl[[:space:]]' "$lock"; then
            continue
        fi
        if grep -Fxq "store/apps/peel3ds/runtime/$name" "$manifest"; then
            [[ -s $side/out/$name.txt ]] ||
                { echo "the $1 commit did not build $name" >&2; return 1; }
            expected=$((expected + 1))
        fi
    done
    [[ $expected -ge 2 && -s $side/out/azahar_libretro.so.txt && ${#trees[@]} == "$expected" ]] ||
        { echo "the $1 core outputs do not match package-files.txt" >&2; return 1; }
    [[ $(sha256sum "${trees[@]}" | cut -d' ' -f1 | sort -u | wc -l) == "$expected" ]] ||
        { echo "the $1 core trees must be distinct" >&2; return 1; }
}
prepare old "$old" & first=$!
prepare new "$new" & second=$!
failed=0
wait "$first" || failed=1
wait "$second" || failed=1
((failed == 0)) || exit 1

same() {
    if ! diff -u "$work/old/$2" "$work/new/$2" >"$work/diff"; then
        head -60 "$work/diff"
        echo "DIFFERENT: $1" >&2
        failed=1
        return
    fi
    echo "same: $1 ($(wc -l <"$work/new/$2") entries, $(sha256sum <"$work/new/$2" | cut -c1-16))"
}
echo "old $old"
echo "new $new"
same "OpenGL core sources" out/azahar_libretro.so.txt
if [[ -f $work/old/out/azahar_vulkan_libretro.so.txt || -f $work/new/out/azahar_vulkan_libretro.so.txt ]]; then
    same "Vulkan core sources" out/azahar_vulkan_libretro.so.txt
fi
if [[ -f $work/old/out/azahar_dynamic_libretro.so.txt || -f $work/new/out/azahar_dynamic_libretro.so.txt ]]; then
    same "dynamic core sources" out/azahar_dynamic_libretro.so.txt
fi
same "CMake arguments" cmake.txt
exit "$failed"
