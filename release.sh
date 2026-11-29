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
# The release images.
#
# Usage: ./release.sh [A.BB]
#   A.BB  version (written to version.txt); default: the current one
#
# Output: release/frank-war2_<board>_psx_A_BB.uf2 (the PSX edition) and
# release/frank-war2_<board>_pc_A_BB.uf2 (the PC edition) for every board,
# each a release build (./build.sh BOARD release): the keyboard and mouse on
# the native USB port (and PS/2 where the board has it), or on PIO-USB (FZ,
# FN, AF). Clocks: the board file's.
# No game data is included: you need your own discs (INSTALL.md).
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
    cp build-$b-release/${b}_frank-war2.uf2 release/frank-war2_${b}_psx_$VER.uf2
    cp build-$b-release/${b}_frank-war2-pc.uf2 release/frank-war2_${b}_pc_$VER.uf2
done
ls -la release/*_$VER.uf2
