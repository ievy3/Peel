#!/usr/bin/env bash
# Install what build.sh needs on Ubuntu 24.04. Needs root or sudo. CI uses the same script.
# It adds Ubuntu's arm64 package source if there is none (see build/apt_arm64.py), installs the
# packages in tools/build/toolchain.lock and puts the pinned Meson into a directory of its own (PEEL_MESON, default ~/.local/share/peel-3ds/meson).
# Usage: setup-ubuntu.sh [extra package...]
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
. /etc/os-release
[[ ${ID:-}:${VERSION_ID:-} == ubuntu:24.04 ]] || { echo "This script is for Ubuntu 24.04" >&2; exit 1; }
[[ $(dpkg --print-architecture) == amd64 ]] || { echo "This script needs a 64-bit x86 PC" >&2; exit 1; }
sudo=()
((EUID == 0)) || sudo=(sudo)
# This changes only Ubuntu's own entries in the apt sources. If others are in the way, it stops here.
command -v python3 >/dev/null || { echo "Install python3 first" >&2; exit 1; }
"${sudo[@]}" python3 "$here/build/apt_arm64.py" apply
"${sudo[@]}" dpkg --add-architecture arm64
mapfile -t packages < <(awk -F'\t' '$0 !~ /^#/ && NF == 2 { print $1 }' "$here/build/toolchain.lock")
"${sudo[@]}" apt-get update -q
"${sudo[@]}" apt-get install -y -q --no-install-recommends "${packages[@]}" \
    ca-certificates curl g++ git python3 python3-venv "$@"
meson=${PEEL_MESON:-$HOME/.local/share/peel-3ds/meson}
python3 -m venv --system-site-packages "$meson"
"$meson/bin/pip" install -q --ignore-installed --no-deps --require-hashes -r "$here/../test-device/mesa/requirements.txt"
"$meson/bin/meson" --version
python3 "$here/build/toolchain.py" check
