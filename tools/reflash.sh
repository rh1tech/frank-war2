#!/bin/bash
# frank-war2 — flash, whatever state the board is in: "~BOOT~" over the CDC
# console first (flash.sh), SWD into BOOTSEL if the firmware does not answer.
# Usage: tools/reflash.sh [target] [build dir]
cd "$(dirname "$0")/.."
in_bootsel() { timeout 5 picotool info >/dev/null 2>&1; }
if ! in_bootsel; then
    python3 tools/console.py bootsel >/dev/null 2>&1
    for _ in $(seq 1 8); do in_bootsel && break; sleep 1; done
fi
in_bootsel || tools/swd_bootsel.sh | tail -1
exec ./flash.sh "$@"
