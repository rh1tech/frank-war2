#!/usr/bin/env python3
# FRANK War2 — Warcraft II, reimplemented: RP2350 boards, macOS, Windows
# https://github.com/rh1tech/frank-war2
#
# Copyright (c) 2026 Mikhail Matveev <xtreme@rh1.tech>, https://rh1.tech
# SPDX-License-Identifier: GPL-3.0-or-later
#
# The desktop programs' icon (desktop/mac/frank-war2.icns, desktop/win/frank-war2.ico):
# a "W" in the New Rocker font (SIL Open Font License 1.1, Impallari Type),
# as bevelled gold-to-orange metal with a dark rim, on a dark stone tile with
# a bronze edge. Drawn from scratch: nothing of the game's art.
#
# Usage: desktop/mac/mkicon.py NewRocker-Regular.ttf   (Pillow, numpy; macOS's iconutil for the .icns)
import os
import subprocess
import sys
import tempfile

import numpy as np
from PIL import Image, ImageChops, ImageDraw, ImageFilter, ImageFont

N = 1024


def glyph_mask(ttf, box):
    """the W, filled, as large as fits box (x0, y0, x1, y1) and centred in it, as an L image of N x N"""
    m = Image.new("L", (N, N), 0)
    d = ImageDraw.Draw(m)
    l, t, r, b = d.textbbox((0, 0), "W", font=ImageFont.truetype(ttf, 100))
    size = int(100 * min((box[2] - box[0]) / (r - l), (box[3] - box[1]) / (b - t)))
    f = ImageFont.truetype(ttf, size)
    l, t, r, b = d.textbbox((0, 0), "W", font=f)
    x = (box[0] + box[2]) / 2 - (l + r) / 2
    y = (box[1] + box[3]) / 2 - (t + b) / 2
    d.text((x, y), "W", font=f, fill=255)
    # centred by its weight, not its box: the W's right side has a spike that
    # widens the box more than it adds to what the eye sees; and a little low,
    # as type sets pointed shapes: its two points at the bottom read as less
    # than the long line of serifs at the top
    a = np.asarray(m, dtype=np.float32)
    cx = (a.sum(axis=0) * np.arange(N)).sum() / a.sum()
    cy = (a.sum(axis=1) * np.arange(N)).sum() / a.sum()
    dx = (box[0] + box[2]) / 2 - cx
    dy = (box[1] + box[3]) / 2 - cy + N * 0.015
    return ImageChops.offset(m, int(round(dx)), int(round(dy)))


def metal(mask):
    """the glyph as bevelled metal: RGBA"""
    a = np.asarray(mask, dtype=np.float32) / 255
    # height: the mask blurred twice (a soft distance to the edge), flat on top
    h = np.asarray(mask.filter(ImageFilter.GaussianBlur(N / 70)), dtype=np.float32) / 255
    h = np.minimum(h * 1.6, 1.0) ** 0.8
    gy, gx = np.gradient(h * N / 22)
    nz = 1 / np.sqrt(gx * gx + gy * gy + 1)
    nx, ny = -gx * nz, -gy * nz
    lx, ly, lz = -0.55, -0.65, 0.52  # light from the top left
    ln = np.sqrt(lx * lx + ly * ly + lz * lz)
    lam = np.clip((nx * lx + ny * ly + nz * lz) / ln, 0, 1)
    spec = np.clip(lam, 0, 1) ** 24
    yy = np.linspace(0, 1, N, dtype=np.float32)[:, None] * np.ones((1, N), np.float32)
    top, mid, bot = np.array([255, 236, 120]), np.array([246, 170, 40]), np.array([186, 70, 14])
    t = np.clip((yy - 0.18) / 0.66, 0, 1)[..., None]
    base = np.where(t < 0.5, top + (mid - top) * (t * 2), mid + (bot - mid) * ((t - 0.5) * 2))
    shade = (0.35 + 0.85 * lam)[..., None]
    rgb = np.clip(base * shade + 255 * spec[..., None] * 0.65, 0, 255)
    out = np.dstack([rgb, a[..., None] * 255]).astype(np.uint8)
    return Image.fromarray(out, "RGBA")


def squircle(inset, half, dy=0.0):
    """Apple's icon shape (a superellipse, |x|^5 + |y|^5 = 1) of half-size `half`,
    `inset` pixels inside it, as an antialiased L image of N x N"""
    k = 4
    yy, xx = np.mgrid[0:N * k, 0:N * k].astype(np.float32) / k
    c = N / 2
    h = half - inset
    v = np.abs((xx - c) / h) ** 5 + np.abs((yy - c - dy) / h) ** 5
    a = (v <= 1).astype(np.float32).reshape(N, k, N, k).mean(axis=(1, 3))
    return Image.fromarray((a * 255).astype(np.uint8), "L")


def ring(img, shape_at, inset0, inset1, colour):
    """a band between two insets of the tile's shape"""
    band = ImageChops.subtract(shape_at(inset0), shape_at(inset1))
    layer = Image.new("RGBA", (N, N), colour)
    layer.putalpha(band)
    img.alpha_composite(layer)


def tile(mac):
    """the stone tile: Apple's squircle on its icon grid (mac), or a rounded full square"""
    img = Image.new("RGBA", (N, N), (0, 0, 0, 0))
    m = N * 100 // 1024 if mac else N * 24 // 1024
    r = N * 150 // 1024
    box = (m, m, N - m, N - m)
    half = (N - 2 * m) / 2
    if mac:
        shape_at = lambda inset: squircle(inset, half)
        sh = Image.new("RGBA", (N, N), (0, 0, 0, 0))
        sh.putalpha(squircle(0, half, N / 64).point(lambda p: p * 0.5))
        img.alpha_composite(sh.filter(ImageFilter.GaussianBlur(N // 60)))
    else:
        def shape_at(inset):
            s = Image.new("L", (N, N), 0)
            ImageDraw.Draw(s).rounded_rectangle((m + inset, m + inset, N - m - inset, N - m - inset), max(r - inset, 1), fill=255)
            return s
    rng = np.random.default_rng(7)
    noise = rng.normal(0, 1, (N // 8, N // 8)).astype(np.float32)
    noise = np.asarray(Image.fromarray(noise).resize((N, N), Image.BICUBIC), dtype=np.float32)
    yy, xx = np.mgrid[0:N, 0:N].astype(np.float32) / N
    v = 1 - 0.55 * ((xx - 0.5) ** 2 + (yy - 0.42) ** 2) * 2.4  # lighter in the middle
    stone = np.dstack([46 * v + 6 * noise, 50 * v + 6 * noise, 62 * v + 7 * noise])
    stone = Image.fromarray(np.clip(stone, 0, 255).astype(np.uint8), "RGB").convert("RGBA")
    img.paste(stone, (0, 0), shape_at(0))
    # the rim, kept clear of the edge: the system's own mask then never cuts it
    w = N // 40
    o = N // 100 if mac else 0
    ring(img, shape_at, o, o + w, (92, 58, 22, 255))
    ring(img, shape_at, o + w // 3, o + 2 * w // 3, (210, 150, 60, 255))
    ring(img, shape_at, o + w, o + w + w // 3, (20, 16, 18, 255))
    return img, box


def icon(ttf, mac):
    img, box = tile(mac)
    pad = (box[2] - box[0]) * 0.11
    mask = glyph_mask(ttf, (box[0] + pad, box[1] + pad, box[2] - pad, box[3] - pad))
    rim = mask.filter(ImageFilter.MaxFilter(2 * (N // 90) + 1))
    shadow = Image.new("RGBA", (N, N), (0, 0, 0, 0))
    shadow.putalpha(rim.filter(ImageFilter.GaussianBlur(N // 45)).point(lambda p: p * 0.85))
    img.alpha_composite(ImageChops.offset(shadow, N // 120, N // 60))
    dark = Image.new("RGBA", (N, N), (40, 16, 6, 255))
    dark.putalpha(rim)
    img.alpha_composite(dark)
    img.alpha_composite(metal(mask))
    return img


def main():
    if len(sys.argv) != 2:
        sys.exit("usage: mkicon.py NewRocker-Regular.ttf")
    here = os.path.dirname(os.path.abspath(__file__))
    mac, win = icon(sys.argv[1], True), icon(sys.argv[1], False)
    with tempfile.TemporaryDirectory() as tmp:
        iconset = os.path.join(tmp, "frank-war2.iconset")
        os.mkdir(iconset)
        for size in (16, 32, 128, 256, 512):
            for scale in (1, 2):
                px = size * scale
                name = "icon_%dx%d%s.png" % (size, size, "@2x" if scale == 2 else "")
                mac.resize((px, px), Image.LANCZOS).save(os.path.join(iconset, name))
        subprocess.run(["iconutil", "-c", "icns", iconset, "-o", os.path.join(here, "frank-war2.icns")], check=True)
    mac.save(os.path.join(here, "frank-war2.png"))
    win.save(os.path.join(here, "..", "win", "frank-war2.ico"),
             sizes=[(16, 16), (24, 24), (32, 32), (48, 48), (64, 64), (128, 128), (256, 256)])
    win.save(os.path.join(here, "..", "win", "frank-war2.png"))
    # the Windows installer's pictures: the side of its first and last pages
    # (164 x 314) and the header of the others (150 x 57), the stone and the W
    side = Image.new("RGB", (164, 314), (22, 22, 28))
    stone, _ = tile(False)
    side.paste(stone.convert("RGB").resize((314, 314)).crop((75, 0, 239, 314)))
    w = mac.resize((132, 132), Image.LANCZOS)
    side.paste(w, (16, 40), w)
    side.save(os.path.join(here, "..", "win", "installer-side.bmp"))
    head = Image.new("RGB", (150, 57), (255, 255, 255))
    w = mac.resize((54, 54), Image.LANCZOS)
    head.paste(w, (94, 2), w)
    head.save(os.path.join(here, "..", "win", "installer-head.bmp"))
    print(os.path.join(here, "frank-war2.icns"))


if __name__ == "__main__":
    main()
