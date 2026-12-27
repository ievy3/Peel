#!/usr/bin/env bash
# Write the patched Mesa sources into a new directory. Everything is pinned in sources.lock.
# Usage: source.sh <new-directory>
# PEEL_MESA_GIT=<url or local repository> fetches from a mirror. The commit and tree must still match.
set -euo pipefail
here=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
td=$(dirname "$here")
out=$(realpath -m "${1:?new source directory}")
lock=$here/sources.lock
[[ ! -e $out ]] || { echo "$out already exists" >&2; exit 1; }
pin() { awk -v k="$1" '$1 == k { print $2; n++ } END { exit n != 1 }' "$lock"; }
url=${PEEL_MESA_GIT:-$(pin url)}
commit=$(pin commit)
tree=$(pin tree)
patched=$(pin patched)

# Check every patch before downloading anything.
# Older rXX inputs retain their original names in the lock and in build.json.
patch_file() {
    if [[ $td == */drivers && $1 == r*/* ]]; then
        printf '%s\n' "$td/../test-device/$1"
    else
        printf '%s\n' "$td/$1"
    fi
}
while read -r _ digest name; do
    printf '%s  %s\n' "$digest" "$(patch_file "$name")"
done < <(grep '^patch ' "$lock") | sha256sum --strict --quiet -c -

tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
git init -q "$tmp/git"
git -C "$tmp/git" -c protocol.ext.allow=never fetch -q --no-tags --depth 1 "$url" "$commit"
[[ $(git -C "$tmp/git" rev-parse 'FETCH_HEAD^{commit}') == "$commit" ]] || { echo "Wrong Mesa commit" >&2; exit 1; }
[[ $(git -C "$tmp/git" rev-parse 'FETCH_HEAD^{tree}') == "$tree" ]] || { echo "Wrong Mesa tree" >&2; exit 1; }
# The exported tree has no .git, so the driver reports "Mesa 26.3.1" like the release.
mkdir "$tmp/mesa"
git -C "$tmp/git" -c core.autocrlf=false archive "$commit" | tar -x -C "$tmp/mesa"

while read -r _ _ name; do
    if ! LC_ALL=C patch -d "$tmp/mesa" --batch --forward --fuzz=0 --no-backup-if-mismatch -p1 <"$(patch_file "$name")" >"$tmp/log" 2>&1 ||
        grep -qv '^patching file ' "$tmp/log"; then
        # Also stops on an offset. The patches fit these sources exactly.
        cat "$tmp/log" >&2
        echo "$name does not apply exactly. Stopped." >&2
        exit 1
    fi
    echo "applied $name"
done < <(grep '^patch ' "$lock")

got=$(cd "$tmp/mesa" && { find . -type f -print0 | LC_ALL=C sort -z | xargs -0 sha256sum
    find . -type l -printf '%p -> %l\n' | LC_ALL=C sort; } | sha256sum | cut -d' ' -f1)
[[ $got == "$patched" ]] || { echo "Wrong patched sources: $got, expected $patched" >&2; exit 1; }
mkdir -p "$(dirname "$out")"
mv -T -- "$tmp/mesa" "$out"
echo "Mesa $commit with ten patches: $out"
