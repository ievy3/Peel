#!/usr/bin/env bash
# Fetch pinned inputs from inputs.lock into a directory and check size and SHA-256.
# Usage: fetch-inputs.sh <dest-dir> <name>...
# PEEL_CI_CACHE=<dir> takes files named after the lock entries from a local directory
# instead of downloading them. They are checked the same way.
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
dest=${1:?destination directory}
shift
(($#)) || { echo "name at least one input from $here/inputs.lock" >&2; exit 2; }
mkdir -p "$dest"
for want in "$@"; do
    line=$(awk -v n="$want" '$1 == n && $0 !~ /^#/ { print; exit }' "$here/inputs.lock")
    [[ -n $line ]] || { echo "unknown input: $want" >&2; exit 2; }
    read -r name size sha url <<<"$line"
    [[ $url == https://* ]] || { echo "$name: only https URLs are allowed" >&2; exit 2; }
    file=$dest/$name
    rm -f -- "$file.part"
    if [[ -n ${PEEL_CI_CACHE:-} && -f $PEEL_CI_CACHE/$name ]]; then
        cp -- "$PEEL_CI_CACHE/$name" "$file.part"
    else
        curl -fsSL --proto '=https' --tlsv1.2 --retry 4 --retry-delay 5 --max-filesize "$size" \
            -o "$file.part" "$url"
    fi
    got=$(stat -c %s -- "$file.part")
    if [[ $got != "$size" ]]; then
        echo "$name: size $got, expected $size" >&2
        rm -f -- "$file.part"
        exit 1
    fi
    if ! echo "$sha  $file.part" | sha256sum -c --quiet -; then
        echo "$name: SHA-256 mismatch, expected $sha" >&2
        rm -f -- "$file.part"
        exit 1
    fi
    mv -f -- "$file.part" "$file"
    echo "ok $name ($size bytes)"
done
