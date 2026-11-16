#!/bin/bash
#
# frank-war2 — Warcraft II (PSX) for RP2350
#
# Usage: ./build.sh [hid]
#   default: USB CDC console on the native USB (development)
#   hid:     native USB is the keyboard/mouse host (no console)
# Clocks: CPU 504 MHz, PSRAM 168 MHz, flash 126 MHz (CPU=, PSRAM=, FLASH= override).
# Build dir: build/m2[-hid][-prof]. Incremental; CLEAN=1 starts over.
# PROFILE=1: PC-sampling profiler on core 0 ("~PROF~" on the console, tools/profile.py).

set -e
cd "$(dirname "$0")"

HID=OFF
SUFFIX=""
for a in "$@"; do
    case "$a" in
        hid) HID=ON; SUFFIX="$SUFFIX-hid" ;;
        *) echo "unknown option $a"; exit 1 ;;
    esac
done
CPU=${CPU:-504}
PSRAM=${PSRAM:-168}
FLASH=${FLASH:-126}

if [ -z "$PICO_SDK_PATH" ] || [ ! -f "$PICO_SDK_PATH/pico_sdk_init.cmake" ]; then
    export PICO_SDK_PATH="$HOME/pico/pico-sdk"
fi

[ -n "$PROFILE" ] && SUFFIX="$SUFFIX-prof"
DIR=build/m2$SUFFIX
[ -n "$CLEAN" ] && rm -rf "$DIR"
mkdir -p build
echo "Building frank-war2: M2 USB_HID=$HID CPU=${CPU}MHz PSRAM=${PSRAM}MHz flash=${FLASH}MHz -> $DIR"
cmake -S . -B "$DIR" -G Ninja -DCMAKE_BUILD_TYPE=Release -DPICO_PLATFORM=rp2350 \
    -DBOARD_VARIANT=M2 -DUSB_HID=$HID \
    -DW2_PROFILE=${PROFILE:-0} -DCPU_SPEED=$CPU -DPSRAM_SPEED=$PSRAM -DFLASH_SPEED=$FLASH > "$DIR.cmake.log" 2>&1 \
    || { cat "$DIR.cmake.log"; exit 1; }
rc=0
ninja -C "$DIR" ${TARGET:-} > "$DIR.build.log" 2>&1 || rc=$?
grep -E "error|FLASH:|RAM:|PSRAM:|FAILED|undefined" "$DIR.build.log" | cut -c1-300 | head -60 || true
exit $rc
