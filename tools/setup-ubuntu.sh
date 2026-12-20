#!/usr/bin/env bash
# Install what build.sh needs on Ubuntu 24.04. Needs root or sudo. CI uses the same script.
# It adds Ubuntu's arm64 package source, installs the packages in tools/build/toolchain.lock and
# puts the pinned Meson into a directory of its own (PEEL_MESON, default ~/.local/share/peel-3ds/meson).
# Usage: setup-ubuntu.sh [extra package...]
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
. /etc/os-release
[[ ${ID:-}:${VERSION_ID:-} == ubuntu:24.04 ]] || { echo "This script is for Ubuntu 24.04" >&2; exit 1; }
[[ $(dpkg --print-architecture) == amd64 ]] || { echo "This script needs a 64-bit x86 PC" >&2; exit 1; }
sudo=()
((EUID == 0)) || sudo=(sudo)
"${sudo[@]}" dpkg --add-architecture arm64
# Ubuntu serves arm64 from another host. Keep the existing sources to amd64.
if ! grep -rqs 'ports.ubuntu.com' /etc/apt/sources.list /etc/apt/sources.list.d; then
    for f in /etc/apt/sources.list.d/*.sources; do
        [[ -e $f ]] || continue
        grep -q '^Architectures:' "$f" || "${sudo[@]}" sed -i '/^Types:/a Architectures: amd64' "$f"
    done
    "${sudo[@]}" tee /etc/apt/sources.list.d/arm64-ports.sources >/dev/null <<'T'
Types: deb
URIs: http://ports.ubuntu.com/ubuntu-ports
Suites: noble noble-updates noble-security
Components: main universe
Architectures: arm64
Signed-By: /usr/share/keyrings/ubuntu-archive-keyring.gpg
T
fi
mapfile -t packages < <(awk -F'\t' '$0 !~ /^#/ && NF == 2 { print $1 }' "$here/build/toolchain.lock")
"${sudo[@]}" apt-get update -q
"${sudo[@]}" apt-get install -y -q --no-install-recommends "${packages[@]}" \
    ca-certificates curl g++ git python3 python3-venv "$@"
meson=${PEEL_MESON:-$HOME/.local/share/peel-3ds/meson}
python3 -m venv --system-site-packages "$meson"
"$meson/bin/pip" install -q --ignore-installed --no-deps --require-hashes -r "$here/../test-device/mesa/requirements.txt"
"$meson/bin/meson" --version
python3 "$here/build/toolchain.py" check
