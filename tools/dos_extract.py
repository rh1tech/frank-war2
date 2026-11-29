#!/usr/bin/env python3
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
"""frank-war2: copy the PC build's files off the user's Warcraft II PC CD image.

Usage: tools/dos_extract.py IMAGE.img|.cue [--out build/dos]

The CD (Tides of Darkness, or Beyond the Dark Portal for the expansion's
art and campaigns): one MODE1/2352 data track, ISO9660, then the audio
tracks (tools/rip_music.py). Copied: MAINDAT.WAR, REZDAT.WAR, STRDAT.WAR,
SFXDAT.SUD and SNDDAT.WAR (the briefings' speech), wherever they are on the
disc.
"""
import argparse
import os
import struct
import sys

SECTOR, DATA = 2352, 16  # MODE1: 16-byte header, 2048 bytes of data
WANTED = {"MAINDAT.WAR", "REZDAT.WAR", "STRDAT.WAR", "SFXDAT.SUD", "SNDDAT.WAR"}


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("image")
    ap.add_argument("--out", default=os.path.join(os.path.dirname(os.path.abspath(__file__)), "../build/dos"))
    o = ap.parse_args()
    img = o.image
    if img.lower().endswith(".cue"):
        for line in open(img, encoding="latin-1"):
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
        sys.exit("not an ISO9660 MODE1/2352 image")
    os.makedirs(o.out, exist_ok=True)
    found = {}

    def walk(lba, size, depth):
        d = sectors(lba, (size + 2047) // 2048)
        i = 0
        while i < len(d):
            ln = d[i]
            if ln == 0:
                i = (i // 2048 + 1) * 2048
                continue
            flba, fsize = struct.unpack_from("<I", d, i + 2)[0], struct.unpack_from("<I", d, i + 10)[0]
            name = d[i + 33 : i + 33 + d[i + 32]].decode("latin-1").split(";")[0].upper()
            if name not in ("\0", "\1"):
                if d[i + 25] & 2:
                    if depth < 8:
                        walk(flba, fsize, depth + 1)
                elif name in WANTED and name not in found:
                    open(os.path.join(o.out, name), "wb").write(sectors(flba, (fsize + 2047) // 2048)[:fsize])
                    found[name] = fsize
            i += ln

    root = pvd[156:190]
    walk(struct.unpack_from("<I", root, 2)[0], struct.unpack_from("<I", root, 10)[0], 0)
    for name in sorted(found):
        print(f"{o.out}/{name}: {found[name]} bytes")
    missing = WANTED - set(found)
    if missing:
        sys.exit("not on this disc: " + ", ".join(sorted(missing)))


if __name__ == "__main__":
    main()
