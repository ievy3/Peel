#!/bin/sh
# The picker execs this small supervisor. Keep Mesa, traps and HOME changes
# inside run-peel so the new picker inherits the original Store session.
set -u
trap 'exit 143' HUP INT TERM
sh ./run-peel "$1" || exit "$?"
unset PEEL_GAME_SETTINGS PEEL_RESUME_SLOT
echo 'Returning to Peel library'
exec ./library --return "$2" "$3" "$4"
