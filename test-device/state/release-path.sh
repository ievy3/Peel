#!/usr/bin/env bash
# Run a command that sees DIR/core-src and DIR/build at the paths of the release build.
# GCC matches part of a PGO profile by the path of the source file, so a build in another place
# gets less out of the profile. The mounts exist only for this command and its children.
# Usage: release-path.sh --check | release-path.sh DIR command [args...]
set -euo pipefail
release=/root/build/peel-r22-9467905
# Second call, in a mount namespace of its own.
if [[ ${1:-} == --inside ]]; then
    dir=$2 ids=$3
    shift 3
    mount --make-rprivate /
    # /root is closed to other users, and their files are not in it.
    [[ $ids == root ]] || mount -t tmpfs -o mode=755 tmpfs /root
    mkdir -p "$release/core" "$release/build"
    mount --bind "$dir/core-src" "$release/core"
    mount --bind "$dir/build" "$release/build"
    cd "$release/build"
    case $ids in
        root | user) exec "$@" ;;
        *) exec setpriv --reuid "${ids%:*}" --regid "${ids#*:}" --init-groups -- "$@" ;;
    esac
fi
if ((EUID == 0)); then
    run=(unshare --mount) ids=root
elif unshare --map-root-user --mount mount -t tmpfs tmpfs /root 2>/dev/null; then
    run=(unshare --map-root-user --mount) ids=user
elif command -v sudo >/dev/null && sudo -v; then
    run=(sudo unshare --mount) ids=$(id -u):$(id -g)
else
    echo "A build with PGO needs a mount namespace: allow user namespaces, or use root or sudo" >&2
    exit 1
fi
[[ ${1:-} != --check ]] || { "${run[@]}" true; exit 0; }
dir=$(realpath -e "${1:?directory with core-src and build}")
shift
(($#)) || { echo "name a command" >&2; exit 2; }
# sudo drops the environment, so hand over what the build uses.
pass=()
for name in PATH HOME LC_ALL TZ JOBS TMPDIR SOURCE_DATE_EPOCH; do
    [[ -z ${!name:-} ]] || pass+=("$name=${!name}")
done
# Directories that this run makes in the real /root are removed again.
made=()
if [[ $ids == root ]]; then
    for path in /root/build "$release" "$release/core" "$release/build"; do
        [[ -e $path ]] || made=("$path" "${made[@]}")
    done
fi
trap '((${#made[@]} == 0)) || rmdir -- "${made[@]}" 2>/dev/null || true' EXIT
"${run[@]}" bash "$(realpath "${BASH_SOURCE[0]}")" --inside "$dir" "$ids" env "${pass[@]}" "$@"
