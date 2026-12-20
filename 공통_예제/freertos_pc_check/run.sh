#!/usr/bin/env bash
# Run one PC check program with a time limit.
#
#   ./run.sh w06_slicing         time limit 10 s
#   ./run.sh w06_slicing 3       time limit 3 s
#
# The POSIX port uses SIGALRM for its tick, so the limit is enforced by a
# separate watchdog process instead of alarm(). Exit status: the program's
# own status, or 124 when the watchdog stopped it.
set -u

if [ $# -lt 1 ] || [ $# -gt 2 ]; then
    echo "usage: ./run.sh program [seconds]" >&2
    exit 2
fi
PROG="$1"
LIMIT="${2:-10}"
case "$PROG" in
    */*) ;;
    *) PROG="./$PROG" ;;
esac
if [ ! -x "$PROG" ]; then
    echo "run.sh: program not found or not executable: $PROG" >&2
    echo "Build it first: ./build.sh $(basename "$PROG").c" >&2
    exit 2
fi
case "$LIMIT" in
    ''|*[!0-9]*) echo "run.sh: seconds must be a whole number" >&2; exit 2 ;;
esac

"$PROG" &
PID=$!
(
    S=""
    trap '[ -n "$S" ] && kill "$S" 2>/dev/null; exit 0' TERM
    sleep "$LIMIT" &
    S=$!
    wait "$S"
    kill -9 "$PID" 2>/dev/null
) &
WATCHDOG=$!

wait "$PID" 2>/dev/null
STATUS=$?
kill "$WATCHDOG" 2>/dev/null
wait "$WATCHDOG" 2>/dev/null

if [ "$STATUS" -eq 137 ]; then
    echo "run.sh: stopped after $LIMIT s (time limit)" >&2
    echo "run.sh: if the output ended early, run the program again" >&2
    exit 124
fi
exit "$STATUS"
