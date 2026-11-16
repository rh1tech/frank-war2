#!/bin/bash
# frank-war2 — Warcraft II (PlayStation version) for the FRANK M2 (RP2350)
# https://github.com/rh1tech/frank-war2
#
# Copyright (c) 2026 Mikhail Matveev <xtreme@rh1.tech>, https://rh1.tech
#
# This program is free software: you can redistribute it and/or modify it
# under the terms of the GNU General Public License as published by the Free
# Software Foundation, either version 3 of the License, or (at your option)
# any later version. It is distributed WITHOUT ANY WARRANTY; see the LICENSE
# file for details.
#
# SPDX-License-Identifier: GPL-3.0-or-later
#
# Usage: ./build.sh [hid]
#   default: USB CDC console on the native USB (development)
#   hid:     native USB is the keyboard/mouse host (no console)
# Clocks: CPU 504 MHz, PSRAM 168 MHz, flash 126 MHz (CPU=, PSRAM=, FLASH= override).
# Build dir: build/m2[-hid]. Incremental; CLEAN=1 starts over.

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

DIR=build/m2$SUFFIX
[ -n "$CLEAN" ] && rm -rf "$DIR"
mkdir -p build
echo "Building frank-war2: M2 USB_HID=$HID CPU=${CPU}MHz PSRAM=${PSRAM}MHz flash=${FLASH}MHz -> $DIR"
cmake -S . -B "$DIR" -G Ninja -DCMAKE_BUILD_TYPE=Release -DPICO_PLATFORM=rp2350 \
    -DBOARD_VARIANT=M2 -DUSB_HID=$HID \
    -DCPU_SPEED=$CPU -DPSRAM_SPEED=$PSRAM -DFLASH_SPEED=$FLASH > "$DIR.cmake.log" 2>&1 \
    || { cat "$DIR.cmake.log"; exit 1; }
rc=0
ninja -C "$DIR" ${TARGET:-} > "$DIR.build.log" 2>&1 || rc=$?
grep -E "error|FLASH:|RAM:|PSRAM:|FAILED|undefined" "$DIR.build.log" | cut -c1-300 | head -60 || true
exit $rc
