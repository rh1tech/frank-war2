#!/bin/bash
#
# frank-war2 — Warcraft II (PSX) for RP2350: release firmware.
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
