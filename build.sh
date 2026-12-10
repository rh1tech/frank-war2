#!/bin/bash
# FRANK War2 — Warcraft II, reimplemented: RP2350 boards, macOS, Windows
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
# Usage: ./build.sh [BOARD] [release] [-clean] [cmake options...]
#   BOARD    M2 NA NB FZ FN PC TW OL AF (default M2)
#   release  the native USB port is the keyboard/mouse host (M2, PC: no
#            console; NA, NB, TW, OL: the UART console). Without it, the
#            development build: the USB CDC console on the native port
#            ("~BOOT~", tools/console.py get / put), keyboard and mouse on PS/2.
#            FZ, FN, AF are the same either way: the console on the native
#            port, the keyboard and mouse on PIO-USB.
#   -clean   start the build directory over
# Clocks are the board file's (frank-sdk boards/<board>.yaml; M2: CPU 504 MHz,
# PSRAM 168 MHz, flash 126 MHz); -DW2_MHZ=252 (or 504) another clock.
# Output: build-<board>[-release]/<board>_frank-war2.uf2 and <board>_frank-war2-pc.uf2
# FRANK_SDK may point at another frank-sdk checkout (default: ./frank-sdk).
set -euo pipefail
cd "$(dirname "$0")"
BOARD=M2; REL=OFF; CLEAN=0; OPTS=()
for a in "$@"; do
    case $a in
        release) REL=ON ;;
        -clean) CLEAN=1 ;;
        -D*) OPTS+=("$a") ;;
        -h|--help) sed -n 15,27p "$0"; exit 0 ;;
        *) BOARD=$(echo "$a" | tr a-z A-Z) ;;
    esac
done
B=build-$(echo "$BOARD" | tr A-Z a-z)
[ $REL = ON ] && B=$B-release
[ $CLEAN = 1 ] && rm -rf "$B"
# The shell may export a stale PICO_SDK_PATH; use it only if it exists.
[ -d "${PICO_SDK_PATH:-}" ] || PICO_SDK_PATH="$HOME/pico/pico-sdk"
cmake -S . -B "$B" -G Ninja -DCMAKE_BUILD_TYPE=Release -DFRANK_BOARD="$BOARD" -DW2_RELEASE=$REL \
    -DPICO_SDK_PATH="$PICO_SDK_PATH" ${FRANK_SDK:+-DFRANK_SDK_PATH=$FRANK_SDK} ${OPTS[@]+"${OPTS[@]}"} \
    > "$B.cmake.log" 2>&1 || { tail -20 "$B.cmake.log"; exit 1; }
grep "frank-war2 [0-9]" "$B.cmake.log" | sed 's/^-- //'
if ! ninja -C "$B" > "$B.build.log" 2>&1; then
    grep -E "error|FAILED|undefined|overflow" "$B.build.log" | cut -c1-300 | head -20
    echo "build failed: $B.build.log" >&2; exit 1
fi
grep -E "warning:" "$B.build.log" | grep -v "pico-sdk/\|frank-sdk/" || true
grep -E "^ +(RAM|PSRAM):" "$B.build.log" | sed 's/^ */  /'
ls -1 "$B"/*.uf2
