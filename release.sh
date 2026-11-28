#!/bin/bash
# FRANK War2 — Warcraft II for the FRANK boards (RP2350)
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
# The release images.
#
# Usage: ./release.sh [A.BB]
#   A.BB  version (written to version.txt); default: the current one
#
# Output: release/<board>_frank-war2_A_BB.uf2 (the PSX edition) and
# release/<board>_frank-war2-pc_A_BB.uf2 (the PC edition) for every board,
# each a release build (./build.sh BOARD release): the keyboard and mouse on
# the native USB port, or on PIO-USB (FZ, FN, AF). Sound over HDMI or the
# board's analog output (the settings, F12). Clocks: the board file's.
# No game data is included: you need your own discs (README.md).
set -euo pipefail
cd "$(dirname "$0")"

if [ -n "${1:-}" ]; then
    MAJOR=${1%%.*}
    MINOR=$((10#${1#*.}))
    echo "$MAJOR $MINOR" > version.txt
fi
read -r MAJOR MINOR < version.txt
VER=$(printf "%d_%02d" "$MAJOR" "$MINOR")

mkdir -p release
for B in M2 NA NB FZ FN PC TW OL AF; do
    b=$(echo $B | tr A-Z a-z)
    ./build.sh $B release -clean > /dev/null
    for T in frank-war2 frank-war2-pc; do
        cp build-$b-release/${b}_$T.uf2 release/${b}_${T}_$VER.uf2
    done
done
ls -la release/*_$VER.uf2
