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
# a hung board's state over SWD (debug only): halt both cores,
# print their PCs and core 0's backtrace, then let them run again.
# Usage: tools/swd_bt.sh [elf]
cd "$(dirname "$0")/.."
ELF=${1:-build-m2/m2_frank-war2.elf}
openocd -f interface/cmsis-dap.cfg -c "adapter speed 1000" -f target/rp2350.cfg >/tmp/w2_openocd.log 2>&1 &
OCD=$!
sleep 2
arm-none-eabi-gdb -q -batch "$ELF" \
    -ex "target extended-remote :3333" \
    -ex "monitor halt" \
    -ex "info registers pc lr sp" \
    -ex "bt 20" \
    -ex "monitor targets rp2350.cm1" \
    -ex "monitor halt" \
    -ex "monitor reg pc" \
    -ex "monitor resume" \
    -ex "monitor targets rp2350.cm0" \
    -ex "monitor resume" \
    -ex "detach" 2>&1 | grep -v "^warning\|Remote debugging"
kill $OCD 2>/dev/null
