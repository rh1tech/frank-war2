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
# flash, whatever state the board is in: "~BOOT~" over the CDC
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
