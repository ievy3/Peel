#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# The layout of a single game and the list of the game folders, on a PC.
set -euo pipefail
here=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
: "${SDK:=/d/Android/Sdk}" "${JAVA_HOME:=/d/Android/jdk-17}"
jar=$(ls "$SDK"/platforms/*/android.jar | tail -n 1)
out=$(mktemp -d); trap 'rm -rf -- "$out"' EXIT
sep=: dir=$out
if command -v cygpath >/dev/null; then here=$(cygpath -m "$here") jar=$(cygpath -m "$jar") dir=$(cygpath -m "$out") sep=';'; fi
java=$here/../app/java/io/github/ievy3/peel
"$JAVA_HOME/bin/javac" -nowarn -encoding UTF-8 -cp "$jar" -d "$dir" "$here/io/github/ievy3/peel/ScreensTest.java" \
    "$java/Screens.java" "$java/GameFolders.java"
"$JAVA_HOME/bin/java" -cp "$dir$sep$jar" io.github.ievy3.peel.ScreensTest "$dir"
