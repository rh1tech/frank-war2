#!/usr/bin/env python3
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
"""frank-war2: copy the game's files off the user's PSX disc image.

Usage: tools/disc_extract.py IMAGE.bin|.cue [--out build/disc]

The disc: Warcraft II: The Dark Saga (USA, SLUS-00480), one MODE2/2352 data
track, ISO9660. The game's archives are ordinary (form 1) files; the padding
file ZZZZZZ.ZZZ is skipped. Movie and music streams (MUDDAT.CUD, REDDAT.WAR)
are copied as their form-1 view and are not used by the simulation.
"""
import argparse
import os
import struct
import sys

SECTOR, DATA = 2352, 24  # MODE2 form 1: 24-byte header, 2048 bytes of data


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("image")
    ap.add_argument("--out", default=os.path.join(os.path.dirname(os.path.abspath(__file__)), "../build/disc"))
    o = ap.parse_args()
    img = o.image
    if img.lower().endswith(".cue"):
        for line in open(img):
            if line.strip().upper().startswith("FILE"):
                img = os.path.join(os.path.dirname(img), line.split('"')[1])
                break
    f = open(img, "rb")

    def sectors(n, cnt=1):
        out = bytearray()
        for k in range(cnt):
            f.seek((n + k) * SECTOR + DATA)
            out += f.read(2048)
        return bytes(out)

    pvd = sectors(16)
    if pvd[1:6] != b"CD001":
        sys.exit("not an ISO9660 MODE2/2352 image")
    root = pvd[156:190]
    lba, size = struct.unpack_from("<I", root, 2)[0], struct.unpack_from("<I", root, 10)[0]
    d = sectors(lba, (size + 2047) // 2048)
    os.makedirs(o.out, exist_ok=True)
    i, n = 0, 0
    while i < len(d):
        ln = d[i]
        if ln == 0:
            i = (i // 2048 + 1) * 2048
            continue
        flba, fsize = struct.unpack_from("<I", d, i + 2)[0], struct.unpack_from("<I", d, i + 10)[0]
        name = d[i + 33 : i + 33 + d[i + 32]].decode("latin-1").split(";")[0]
        if name not in ("\0", "\1", "ZZZZZZ.ZZZ") and not d[i + 25] & 2:
            open(os.path.join(o.out, name), "wb").write(sectors(flba, (fsize + 2047) // 2048)[:fsize])
            n += 1
        i += ln
    print(f"{o.out}: {n} files")


if __name__ == "__main__":
    main()
