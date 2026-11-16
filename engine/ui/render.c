/*
 * frank-war2 — Warcraft II (PlayStation version) for the FRANK M2 (RP2350)
 * https://github.com/rh1tech/frank-war2
 *
 * Copyright (c) 2026 Mikhail Matveev <xtreme@rh1.tech>, https://rh1.tech
 *
 * This program is free software: you can redistribute it and/or modify it
 * under the terms of the GNU General Public License as published by the Free
 * Software Foundation, either version 3 of the License, or (at your option)
 * any later version. It is distributed WITHOUT ANY WARRANTY; see the LICENSE
 * file for details.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

/* frank-war2 engine front end: VRAM, sprite groups and frame drawing
 *. */
#include "render.h"
#include "archive.h"

#include <stdlib.h>
#include <string.h>

#define SCREEN_ROWS 480 /* the two screen buffers */
static const uint16_t era_image[4] = {1010, 1034, 1022, 1251};

uint16_t w2_vram[W2_VRAM_H][W2_VRAM_W];
/* a board build may place the frame in fast memory */
#ifndef W2_SCREEN_SECTION
#define W2_SCREEN_SECTION
#endif
W2_SCREEN_SECTION uint16_t w2_screen[W2_SCREEN_H][W2_SCREEN_W];

static uint16_t u16(const uint8_t *p) { return (uint16_t)(p[0] | p[1] << 8); }
static uint32_t u32(const uint8_t *p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }

int w2_vram_load_era(int era) { return w2_vram_load(era_image[era & 3]); }

int w2_vram_load(unsigned id) {
    uint8_t org[8];
    int32_t n = w2_arc_size(id);
    if (n <= 0 || w2_arc_read(id + 1, 0, org, sizeof org) != sizeof org) return -1;
    int sx = u16(org), sy = u16(org + 2); /* the screen buffers' area, left out of the image */
    uint8_t *raw = malloc((size_t)n);
    if (!raw || w2_arc_read(id, 0, raw, (size_t)n) != (size_t)n) {
        free(raw);
        return -1;
    }
    size_t at = 0;
    for (int y = 0; y < W2_VRAM_H; y++)
        for (int x = 0; x < W2_VRAM_W; x++) {
            if (y >= sy && y < sy + SCREEN_ROWS && x >= sx && x < sx + W2_SCREEN_W) continue;
            if (at + 2 > (size_t)n) break;
            w2_vram[y][x] = u16(raw + at);
            at += 2;
        }
    free(raw);
    return 0;
}

int w2_grh_load(w2_grh *g, unsigned id) {
    int32_t n = w2_arc_size(id);
    if (n < 4) return -1;
    free(g->data);
    g->data = malloc((size_t)n);
    if (!g->data || w2_arc_read(id, 0, g->data, (size_t)n) != (size_t)n) return -1;
    g->size = (uint32_t)n;
    g->count = u32(g->data);
    return 0;
}

int w2_grh_group(const w2_grh *g, unsigned k, w2_group *out) {
    if (!g->data || k >= g->count || 4 + 20 * (k + 1) > g->size) return -1;
    const uint8_t *h = g->data + 4 + 20 * k;
    out->frames = u16(h), out->cut_w = u16(h + 2), out->cut_h = u16(h + 4);
    out->flags = h[6], out->palettes = h[7];
    uint32_t fo = u32(h + 8), co = u32(h + 12), to = u32(h + 16);
    if (fo + 8u * out->frames > g->size || co > g->size || to > g->size) return -1;
    out->frame = g->data + fo, out->cluts = g->data + co, out->trans = g->data + to;
    return 0;
}


static uint16_t blend(uint16_t back, uint16_t c, int mode) {
    int out = 0;
    for (int sh = 0; sh <= 10; sh += 5) {
        int b = (back >> sh) & 31, f = (c >> sh) & 31, v;
        switch (mode) {
        case 0: v = (b + f) / 2; break;
        case 1: v = b + f; break;
        case 2: v = b - f; break;
        default: v = b + f / 4; break;
        }
        v = v < 0 ? 0 : v > 31 ? 31 : v;
        out |= v << sh;
    }
    return (uint16_t)out;
}

void w2_draw_frame_into(uint16_t *dst, int dw, int dh, int pitch, const w2_group *g, int f, int x, int y, int p,
                        int how) {
    if (f < 0 || f >= g->frames) return;
    const uint8_t *fr = g->frame + 8 * f;
    int dx = fr[0], dy = fr[1], w = fr[2], h = fr[3];
    uint16_t page = u16(fr + 4);
    int u0 = fr[6], v0 = fr[7], depth = (page >> 7) & 3, mode = (page >> 5) & 3;
    int px = (page & 0x0F) * 64, py = ((page >> 4) & 1) * 256;
    uint16_t clut = g->palettes ? u16(g->cluts + 2 * (p < g->palettes ? p : 0)) : 0;
    int cx = 16 * (clut & 0x3F);
    const uint16_t *pal = w2_vram[(clut >> 6) & (W2_VRAM_H - 1)];
    int flip = (how & W2_DRAW_FLIP) != 0, semi = (how & W2_DRAW_SEMI) != 0;
    int base = x + (flip ? g->cut_w - dx - w : dx); /* the screen x of i = 0 (flipped: of i = w - 1) */
    /* the drawn part, clipped once: rows j0..j1 - 1, columns i0..i1 - 1 */
    int j0 = y + dy < 0 ? -(y + dy) : 0, j1 = y + dy + h > dh ? dh - (y + dy) : h;
    int i0 = flip ? (base + w - dw > 0 ? base + w - dw : 0) : (base < 0 ? -base : 0);
    int i1 = flip ? (base + w < w ? base + w : w) : (base + w > dw ? dw - base : w);
    for (int j = j0; j < j1; j++) {
        const uint16_t *row = w2_vram[(py + v0 + j) & (W2_VRAM_H - 1)];
        uint16_t *out = dst + (y + dy + j) * pitch;
        for (int i = i0; i < i1; i++) {
            int u = u0 + i;
            uint16_t c;
            if (depth == 0) c = pal[(cx + ((row[(px + (u >> 2)) & (W2_VRAM_W - 1)] >> (4 * (u & 3))) & 0x0F)) & (W2_VRAM_W - 1)];
            else if (depth == 1) c = pal[(cx + ((row[(px + (u >> 1)) & (W2_VRAM_W - 1)] >> (8 * (u & 1))) & 0xFF)) & (W2_VRAM_W - 1)];
            else c = row[(px + u) & (W2_VRAM_W - 1)];
            if (!c) continue;
            uint16_t *d = &out[base + (flip ? w - 1 - i : i)];
            *d = (semi && (c & 0x8000)) ? blend(*d, c, mode) : (uint16_t)(c & 0x7FFF);
        }
    }
}

void w2_draw_frame(const w2_group *g, int f, int x, int y, int p, int how) {
    w2_draw_frame_into(&w2_screen[0][0], W2_SCREEN_W, W2_SCREEN_H, W2_SCREEN_W, g, f, x, y, p, how);
}

uint16_t w2_bright(uint16_t c, int b) {
    if (b >= 128) return c;
    int r = (c & 31) * b / 128, g = ((c >> 5) & 31) * b / 128, l = ((c >> 10) & 31) * b / 128;
    return (uint16_t)(r | g << 5 | l << 10 | (c & 0x8000));
}

int w2_org(unsigned id, int k, int out[4]) {
    uint8_t e[8];
    if (w2_arc_read(id, 8u * (unsigned)k, e, sizeof e) != sizeof e) return -1;
    for (int i = 0; i < 4; i++) out[i] = u16(e + 2 * i);
    return 0;
}

void w2_draw_vram8(int vx, int vy, int cx, int cy, int w, int h, int x, int y, int b) {
    for (int j = 0; j < h; j++) {
        int sy = y + j;
        if (sy < 0 || sy >= W2_SCREEN_H || vy + j >= W2_VRAM_H) continue;
        for (int i = 0; i < w; i++) {
            int sx = x + i, hx = vx + i / 2;
            if (sx < 0 || sx >= W2_SCREEN_W || hx >= W2_VRAM_W) continue;
            unsigned t = (w2_vram[vy + j][hx] >> (8 * (i & 1))) & 0xFF;
            uint16_t c = cx + (int)t < W2_VRAM_W ? w2_vram[cy][cx + (int)t] : 0;
            if (c) w2_screen[sy][sx] = w2_bright((uint16_t)(c & 0x7FFF), b);
        }
    }
}

void w2_fill(int x, int y, int w, int h, uint16_t colour) {
    for (int j = y < 0 ? 0 : y; j < y + h && j < W2_SCREEN_H; j++)
        for (int i = x < 0 ? 0 : x; i < x + w && i < W2_SCREEN_W; i++) w2_screen[j][i] = colour;
}

/* conventions: flat quads cover x0..x1-1, y0..y1-1; outlines include both corners */
void w2_quad(int x0, int y0, int x1, int y1, uint16_t colour, int semi) {
    for (int y = y0 < 0 ? 0 : y0; y < y1 && y < W2_SCREEN_H; y++)
        for (int x = x0 < 0 ? 0 : x0; x < x1 && x < W2_SCREEN_W; x++)
            w2_screen[y][x] = semi ? blend(w2_screen[y][x], colour, 0) : colour;
}

void w2_hline(int x0, int y0, int x1, int y1, uint16_t colour) { /* horizontal or vertical */
    if (x0 > x1) { int t = x0; x0 = x1; x1 = t; }
    if (y0 > y1) { int t = y0; y0 = y1; y1 = t; }
    w2_quad(x0, y0, x1 + 1, y1 + 1, colour, 0);
}

void w2_outline(int x0, int y0, int x1, int y1, uint16_t colour) {
    w2_hline(x0, y0, x1, y0, colour), w2_hline(x0, y1, x1, y1, colour);
    w2_hline(x0, y0, x0, y1, colour), w2_hline(x1, y0, x1, y1, colour);
}
