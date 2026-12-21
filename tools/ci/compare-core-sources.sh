#!/usr/bin/env bash
# Prove that two commits give the compiler the same core sources and the same CMake options.
# Each commit's own build-core.sh runs in a clean directory. Stand-ins for cmake, strip and
# readelf record what a real build would get, so both the fixed and the dynamic core are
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
cp -- "$repo/test-device/patches/core/tree.py" "$work/tree.py"
mkdir "$work/bin"
cat >"$work/bin/cmake" <<'STUB'
#!/usr/bin/env bash
set -euo pipefail
printf '%s\n' "$@" "SOURCE_DATE_EPOCH=${SOURCE_DATE_EPOCH:-unset}" | sed "s#$SIDE#SIDE#g" >>"$SIDE/cmake.txt"
[[ $1 == --build ]] || exit 0
number=$(find "$SIDE" -maxdepth 1 -name 'tree-*.txt' | wc -l)
python3 -B "$TREE" list "$SIDE/out/core-src" >"$SIDE/tree-$((number + 1)).txt"
STUB
printf '#!/usr/bin/env bash\n[[ $1 == -s && $2 == -o ]] && : >"$3"\n' >"$work/bin/aarch64-linux-gnu-strip"
printf '#!/usr/bin/env bash\necho peel_state_v1\n' >"$work/bin/aarch64-linux-gnu-readelf"
chmod +x "$work/bin/"*

prepare() {
    local side=$work/$1
    mkdir -p "$side/src" "$side/app"
    tar --warning=no-timestamp -xzf "$archive" -C "$side/src"
    git -C "$repo" archive --format=tar "$2" test-device | tar -xf - -C "$side/app"
    rm -rf -- "$side/src/standalone"
    mv -- "$side/app/test-device" "$side/src/standalone"
    if ! env -u PEEL_PGO -u PEEL_CHECK_ONLY -u PEEL_CONFIGURE_ONLY JOBS=1 SIDE="$side" TREE="$work/tree.py" \
        PATH="$work/bin:$PATH" bash "$side/src/standalone/state/build-core.sh" "$side/src" "$side/out" >"$side/log" 2>&1; then
        tail -40 "$side/log" >&2
        echo "build-core.sh of the $1 commit failed" >&2
        return 1
    fi
    [[ -s $side/tree-1.txt && -s $side/tree-2.txt && ! -e $side/tree-3.txt ]] ||
        { echo "the $1 commit did not build two cores" >&2; return 1; }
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
same "fixed core sources" tree-1.txt
same "dynamic core sources" tree-2.txt
same "CMake arguments" cmake.txt
if cmp -s "$work/new/tree-1.txt" "$work/new/tree-2.txt"; then
    echo "the fixed and the dynamic tree must not be the same" >&2
    failed=1
fi
exit "$failed"
