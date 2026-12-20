#!/usr/bin/env bash
# Build one PC check example with the FreeRTOS POSIX port.
#
#   export FREERTOS_KERNEL="$HOME/eai/w05/deps/freertos"
#   ./build.sh w06_slicing.c            -> ./w06_slicing
#   ./build.sh w06_slicing.c my_prog    -> ./my_prog
#
# FREERTOS_KERNEL is the FreeRTOS-Kernel V11.1.0 folder (it holds tasks.c).
# CC selects the C compiler (default: cc). Works on Linux, macOS and WSL 2.
set -eu

if [ -z "${FREERTOS_KERNEL:-}" ]; then
    echo "build.sh: FREERTOS_KERNEL is not set." >&2
    echo "Set it to the FreeRTOS-Kernel V11.1.0 folder first, e.g." >&2
    echo '  export FREERTOS_KERNEL="$HOME/eai/w05/deps/freertos"' >&2
    exit 2
fi
if [ $# -lt 1 ] || [ $# -gt 2 ]; then
    echo "usage: ./build.sh example.c [output]" >&2
    exit 2
fi

K="${FREERTOS_KERNEL%/}"
POSIX="$K/portable/ThirdParty/GCC/Posix"
if [ ! -f "$K/tasks.c" ] || [ ! -f "$POSIX/port.c" ]; then
    echo "build.sh: kernel sources not found under FREERTOS_KERNEL:" >&2
    echo "  $K" >&2
    echo "Expected $K/tasks.c and $POSIX/port.c" >&2
    exit 2
fi

SRC="$1"
if [ ! -f "$SRC" ]; then
    echo "build.sh: example not found: $SRC" >&2
    exit 2
fi
OUT="${2:-$(basename "$SRC" .c)}"
KIT="$(cd "$(dirname "$0")" && pwd)"
CC="${CC:-cc}"

KERNEL_SRCS=(
    "$K/tasks.c"
    "$K/queue.c"
    "$K/list.c"
    "$K/timers.c"
    "$K/event_groups.c"
    "$K/stream_buffer.c"
    "$K/portable/MemMang/heap_3.c"
    "$POSIX/port.c"
    "$POSIX/utils/wait_for_event.c"
)

# -w hides kernel warnings; the kit folder comes first so its
# FreeRTOSConfig.h is the one the kernel sees.
"$CC" -O1 -g -w \
    -I"$KIT" -I"$K/include" -I"$POSIX" -I"$POSIX/utils" \
    "$SRC" "${KERNEL_SRCS[@]}" -o "$OUT" -lpthread

echo "build.sh: built $OUT"
