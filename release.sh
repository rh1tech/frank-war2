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
# Warcraft II (PSX) for RP2350: release firmware.
#
# Usage: ./release.sh [A.BB]
#   A.BB  version (written to version.txt); default: the current one
#
# Output: release/m2_frank-war2_A_BB.uf2: native USB is the keyboard/mouse
# host (USB_HID=ON), sound over HDMI or the I2S DAC (settings, F12).
# Clocks: 504 MHz CPU / 168 MHz PSRAM / 126 MHz flash.
# No game data is included: tools/mkdata builds it from the player's own
# files (README.md).
set -e
cd "$(dirname "$0")"

if [ -n "$1" ]; then
    MAJOR=${1%%.*}
    MINOR=${1#*.}
    MINOR=$((10#$MINOR))
    echo "$MAJOR $MINOR" > version.txt
fi
read -r MAJOR MINOR < version.txt
VER=$(printf "%d_%02d" "$MAJOR" "$MINOR")

CLEAN=1 ./build.sh hid
mkdir -p release
cp build/m2-hid/frank-war2.uf2 "release/m2_frank-war2_${VER}.uf2"
ls -la "release/m2_frank-war2_${VER}.uf2"
