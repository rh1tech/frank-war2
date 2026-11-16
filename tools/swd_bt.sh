#!/bin/bash
# frank-war2 — a hung board's state over SWD (debug only): halt both cores,
# print their PCs and core 0's backtrace, then let them run again.
# Usage: tools/swd_bt.sh [elf]
cd "$(dirname "$0")/.."
ELF=${1:-build/m2/frank-war2.elf}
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
