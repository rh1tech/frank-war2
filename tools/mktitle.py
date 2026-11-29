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
"""frank-war2: the PC build's welcome-screen title (src/engine_rp2350/pc_title.h).

The two title lines are drawn once from the Cinzel font (SIL Open Font
License 1.1, https://github.com/google/fonts/tree/main/ofl/cinzel). They are
shaded like metal: a gradient, a bevel from the letters' blurred height, and
smoothed edges. They are kept as pictures of the shell's palette parts: per
pixel 0 = clear, 1 = the drop shadow, 2 = the outline, 3 + n = shade n of the
line's ramp.

Usage: tools/mktitle.py Cinzel[wght].ttf > src/engine_rp2350/pc_title.h
"""
import sys

from PIL import Image, ImageChops, ImageDraw, ImageFilter, ImageFont

SS = 4  # supersampling


def line(font_path, text, size, weight, stretch, shades, spacing):
    font = ImageFont.truetype(font_path, size * SS)
    font.set_variation_by_name(weight)
    l, t, r, b = font.getbbox(text)
    w = r - l + spacing * SS * len(text) + 16 * SS
    big = Image.new("L", (w, b - t + 16 * SS), 0)
    d = ImageDraw.Draw(big)
    x = 8 * SS
    for ch in text:  # letter by letter, for the spacing
        d.text((x - l, 8 * SS - t), ch, font=font, fill=255)
        x += font.getlength(ch) + spacing * SS
    big = big.crop((0, 0, int(x) + 8 * SS, big.height))
    gw, gh = big.width // SS, int(big.height * stretch) // SS
    alpha = big.resize((gw, gh), Image.LANCZOS)
    a = alpha.load()
    # the height for the bevel: the letters blurred, lit from the top left
    hgt = alpha.filter(ImageFilter.GaussianBlur(2.2)).load()
    outline = alpha.point(lambda v: 255 if v > 24 else 0).filter(ImageFilter.MaxFilter(5))
    shadow = ImageChops.offset(outline, 3, 4)
    o, s = outline.load(), shadow.load()
    out = []
    for y in range(gh):
        row = []
        for x in range(gw):
            v = a[x, y]
            if v >= 40:
                f = y / max(1, gh - 1)
                # metal: bright at the top, a dark band below the middle, a lighter rim at the foot
                g = 1.0 - 1.15 * f if f < 0.58 else 0.33 + (f - 0.58) * 1.1
                gx = hgt[min(gw - 1, x + 1), y] - hgt[max(0, x - 1), y]
                gy = hgt[x, min(gh - 1, y + 1)] - hgt[x, max(0, y - 1)]
                g += (gx + gy) / 255.0 * 0.9  # lit from the top left
                g *= 0.45 + 0.55 * v / 255.0  # the edges darken into the outline
                n = max(0, min(shades - 1, round(g * (shades - 1))))
                row.append(3 + n)
            elif o[x, y]:
                row.append(2)
            elif s[x, y]:
                row.append(1)
            else:
                row.append(0)
        out.append(row)
    return gw, gh, out


def emit(name, w, h, rows):
    print(f"#define {name.upper()}_W {w}\n#define {name.upper()}_H {h}")
    print(f"static const uint8_t {name}[{h}][{w}] = {{")
    for r in rows:
        print("    {" + ",".join(str(v) for v in r) + "},")
    print("};")


def main():
    path = sys.argv[1]
    print("/* the welcome screen's title: made by tools/mktitle.py from the Cinzel font")
    print(" * (SIL Open Font License 1.1). 0 clear, 1 shadow, 2 outline, 3 + n shade n. */")
    print("#include <stdint.h>")
    emit("title_main", *line(path, "WARCRAFT II", 76, "Black", 1.18, 32, 2))
    emit("title_sub", *line(path, "TIDES OF DARKNESS", 30, "Bold", 1.1, 16, 3))


main()
