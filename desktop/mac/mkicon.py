#!/usr/bin/env python3
# FRANK War2 — Warcraft II for the FRANK boards (RP2350)
# https://github.com/rh1tech/frank-war2
#
# Copyright (c) 2026 Mikhail Matveev <xtreme@rh1.tech>, https://rh1.tech
# SPDX-License-Identifier: GPL-3.0-or-later
#
# The desktop apps' icon (desktop/mac/frank-war2.icns, desktop/win/frank-war2.ico): "WAR II" in the Cinzel
# font (SIL Open Font License 1.1) on a dark tile with a gold rim. Drawn
# from scratch: nothing of the game's art.
#
# Usage: desktop/mac/mkicon.py Cinzel[wght].ttf   (needs Pillow and macOS's iconutil)
import os
import subprocess
import sys
import tempfile

from PIL import Image, ImageDraw, ImageFilter, ImageFont

GOLD, GOLD_DARK, INK = (236, 190, 92), (150, 104, 36), (18, 16, 22)


def font(path, size, weight):
    f = ImageFont.truetype(path, size)
    try:
        f.set_variation_by_axes([weight])
    except Exception:
        pass
    return f


def icon(ttf, n=1024):
    img = Image.new("RGBA", (n, n), (0, 0, 0, 0))
    m = n * 100 // 1024  # macOS's grid: an 824-pixel tile in 1024
    box = (m, m, n - m, n - m)
    r = n * 185 // 1024
    shadow = Image.new("RGBA", (n, n), (0, 0, 0, 0))
    ImageDraw.Draw(shadow).rounded_rectangle((m, m + n // 64, n - m, n - m + n // 64), r, fill=(0, 0, 0, 120))
    img.alpha_composite(shadow.filter(ImageFilter.GaussianBlur(n // 60)))
    tile = Image.new("RGBA", (n, n), (0, 0, 0, 0))
    d = ImageDraw.Draw(tile)
    for y in range(m, n - m):  # a dark red-brown, lighter at the top
        t = (y - m) / (n - 2 * m)
        c = (int(96 - 60 * t), int(30 - 16 * t), int(24 - 12 * t), 255)
        d.line((m, y, n - m, y), fill=c)
    mask = Image.new("L", (n, n), 0)
    ImageDraw.Draw(mask).rounded_rectangle(box, r, fill=255)
    img.paste(tile, (0, 0), mask)
    d = ImageDraw.Draw(img)
    w = n // 56
    d.rounded_rectangle(box, r, outline=GOLD_DARK, width=w)
    d.rounded_rectangle((m + w, m + w, n - m - w, n - m - w), r - w, outline=GOLD, width=w // 2)

    def text(s, size, weight, cy, spacing=0):
        f = font(ttf, size, weight)
        widths = [d.textlength(ch, font=f) for ch in s]
        total = sum(widths) + spacing * (len(s) - 1)
        x = (n - total) / 2
        for ch, cw in zip(s, widths):
            for dx, dy, col in ((n // 128, n // 96, INK), (0, 0, GOLD)):
                d.text((x + dx, cy + dy), ch, font=f, fill=col, anchor="lm")
            x += cw + spacing

    text("WAR", n * 150 // 1024, 900, n * 330 // 1024, spacing=n // 40)
    text("II", n * 420 // 1024, 900, n * 600 // 1024, spacing=n // 30)
    return img


def main():
    if len(sys.argv) != 2:
        sys.exit(__doc__ or "usage: mkicon.py Cinzel.ttf")
    big = icon(sys.argv[1])
    here = os.path.dirname(os.path.abspath(__file__))
    with tempfile.TemporaryDirectory() as tmp:
        iconset = os.path.join(tmp, "frank-war2.iconset")
        os.mkdir(iconset)
        for size in (16, 32, 128, 256, 512):
            for scale in (1, 2):
                px = size * scale
                name = "icon_%dx%d%s.png" % (size, size, "@2x" if scale == 2 else "")
                big.resize((px, px), Image.LANCZOS).save(os.path.join(iconset, name))
        subprocess.run(["iconutil", "-c", "icns", iconset, "-o", os.path.join(here, "frank-war2.icns")], check=True)
    big.save(os.path.join(here, "frank-war2.png"))
    # Windows: the same, square sizes in one .ico
    big.save(os.path.join(here, "..", "win", "frank-war2.ico"),
             sizes=[(16, 16), (24, 24), (32, 32), (48, 48), (64, 64), (128, 128), (256, 256)])
    print(os.path.join(here, "frank-war2.icns"))


if __name__ == "__main__":
    main()
