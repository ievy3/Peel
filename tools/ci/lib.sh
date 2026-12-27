# Shared helpers for tools/ci/run-*.sh. Source it, do not run it.
# Every check runs even when an earlier one failed, so one run shows all failures.
# Each check runs in its own subshell with errexit on, so a failing command inside a
# multi-command check fails that check.

ci_repo=$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)
ci_td=$ci_repo/test-device
ci_failed=0
ci_rows=()

# check <name> <command> [args...]: the command may be a shell function.
check() {
    local name=$1 rc start
    shift
    start=$SECONDS
    [[ -n ${GITHUB_ACTIONS:-} ]] && echo "::group::$name"
    set +e
    (
        set -euo pipefail
        "$@"
    )
    rc=$?
    set -e
    [[ -n ${GITHUB_ACTIONS:-} ]] && echo "::endgroup::"
    local took=$((SECONDS - start))
    if ((rc)); then
        ci_failed=1
        ci_rows+=("| $name | FAIL (exit $rc) | ${took} s |")
        [[ -n ${GITHUB_ACTIONS:-} ]] && echo "::error title=$name::failed with exit code $rc"
        echo "FAIL $name (exit $rc, ${took} s)"
    else
        ci_rows+=("| $name | pass | ${took} s |")
        echo "ok   $name (${took} s)"
    fi
}

# finish <title>: print the table, add it to the job summary, and set the exit status.
finish() {
    local table
    table=$(printf '### %s\n\n| Check | Result | Time |\n|---|---|---|\n' "$1"; printf '%s\n' "${ci_rows[@]}")
    echo "$table"
    if [[ -n ${GITHUB_STEP_SUMMARY:-} ]]; then echo "$table" >>"$GITHUB_STEP_SUMMARY"; fi
    return "$ci_failed"
}

# unpack_source <source.tar.gz> <dir>: extract the release source and put this
# checkout's test-device where the archive keeps its own copy (standalone/).
unpack_source() {
    mkdir -p "$2"
    # The archive stores fixed timestamps that can be a few hours ahead of the runner clock.
    tar --warning=no-timestamp -xzf "$1" -C "$2"
    rm -rf -- "$2/standalone"
    cp -a -- "$ci_td" "$2/standalone"
    mkdir -p "$2/platforms"
    cp -a -- "$ci_repo/platforms/rgds" "$2/platforms/"
}
