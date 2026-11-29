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
# build the engine's front end (engine/front, SDL2) and play in a window:
#   tools/front.sh                       title, menus, campaigns and custom games
#   tools/front.sh build                 build only
# Headless checks (no window): W2_FRONT_SHOT=<frames>[,x,y] plays one test game
# (W2_GAME_MODE, W2_GAME_MAP, ...; x = -1: centred on the local player's first unit);
# W2_FRONT_FLOW=<frames> runs the screens; both take W2_FRONT_INPUT and write $W2_FRONT_OUT.
set -e
cd "$(dirname "$0")/.."
mkdir -p build/engine/obj
FLAGS="-std=c11 -O2 -Wall -Wextra -Werror -DW2_HOST_NO_MAIN -DW2_SAVE_SECTIONS -Iengine/include -Iengine/host"
# the engine's state (the simulation and the data but the archive reader) in its own sections, for
# saved games
STATE=$(ls engine/sim/*.c engine/data/*.c | grep -v /archive.c)
OTHER="$(ls engine/data/archive.c engine/common/*.c engine/ui/*.c) engine/host/host.c engine/front/main.c"
for f in $STATE; do echo "$f -include engine/include/simsection.h"; done > build/engine/obj/list
for f in $OTHER; do echo "$f $(sdl2-config --cflags)"; done >> build/engine/obj/list
while read -r f extra; do
    o=build/engine/obj/$(echo "$f" | tr / _).o
    if [ ! -f "$o" ] || [ "$f" -nt "$o" ] || [ -n "$(find engine/include engine/host -newer "$o" -name '*.h' | head -1)" ]; then
        echo "cc $FLAGS $extra -c $f -o $o"
    fi
done < build/engine/obj/list | xargs -P 8 -I{} sh -c '{}'
cc -o build/engine/w2-front build/engine/obj/*.o $(sdl2-config --libs)
[ "${1:-}" = build ] && exit 0
W2_DATA=${W2_DATA:-build/disc} W2_GAME_TRACE=${W2_GAME_TRACE:-build/engine/front.trace} \
    exec build/engine/w2-front "$@"
