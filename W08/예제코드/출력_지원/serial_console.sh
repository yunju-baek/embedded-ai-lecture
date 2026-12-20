#!/usr/bin/env bash
set -eu
if [ "$#" -ne 1 ]; then
    echo 'usage: bash serial_console.sh /dev/cu.usbmodemXXXX' >&2
    exit 2
fi
serial_device="$1"
if [ "$(uname -s)" = Darwin ]; then
    stty -f "$serial_device" raw -echo 115200 cs8 -parenb -cstopb -crtscts -ixon -ixoff
else
    stty -F "$serial_device" raw -echo 115200 cs8 -parenb -cstopb -crtscts -ixon -ixoff
fi
echo "Listening on $serial_device at 115200 8-N-1. Press Ctrl+C to stop." >&2
cat "$serial_device"
