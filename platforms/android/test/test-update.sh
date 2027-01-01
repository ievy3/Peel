#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# The choice of the newest APK, on a PC.
#   test-update.sh [<saved answer of the GitHub API> <installed version>]
set -euo pipefail
here=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
: "${SDK:=/d/Android/Sdk}" "${JAVA_HOME:=/d/Android/jdk-17}"
jar=$(ls "$SDK"/platforms/*/android.jar | tail -n 1)
out=$(mktemp -d); trap 'rm -rf -- "$out"' EXIT
sep=:
if command -v cygpath >/dev/null; then here=$(cygpath -m "$here") jar=$(cygpath -m "$jar") classes=$(cygpath -m "$out") sep=';'; else classes=$out; fi
"$JAVA_HOME/bin/javac" -nowarn -encoding UTF-8 -cp "$jar" -d "$classes" "$here"/org/json/*.java \
    "$here/io/github/ievy3/peel/UpdateCheckTest.java" "$here/../app/java/io/github/ievy3/peel/UpdateCheck.java"
"$JAVA_HOME/bin/java" -cp "$classes$sep$jar" io.github.ievy3.peel.UpdateCheckTest "$@"
