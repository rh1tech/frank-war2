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

/* frank-war2 engine front end: VRAM, sprite groups and frame drawing. */
#ifndef W2_RENDER_H
#define W2_RENDER_H

#include <stdint.h>

#define W2_SCREEN_W 320
#define W2_SCREEN_H 240
#define W2_VRAM_W 1024
#define W2_VRAM_H 512

extern uint16_t w2_vram[W2_VRAM_H][W2_VRAM_W];
/* the picture being built: BGR555, row by row */
extern uint16_t w2_screen[W2_SCREEN_H][W2_SCREEN_W];

/* one sprite group of a GRH entry */
typedef struct w2_group {
    uint16_t frames, cut_w, cut_h;
    uint8_t flags, palettes;
    const uint8_t *frame;  /* frames × 8 bytes */
    const uint8_t *cluts;  /* palettes × u16 */
    const uint8_t *trans;  /* translation table */
} w2_group;

/* a GRH entry held in memory */
typedef struct w2_grh {
    uint8_t *data;
    uint32_t size, count;
} w2_grh;

/* a VRAM image with its ORG table at id + 1; 0 or -1 */
int w2_vram_load(unsigned id);
int w2_vram_load_era(int era);                         /* the era image at row 0; 0 or -1 */
int w2_grh_load(w2_grh *g, unsigned id);               /* 0 or -1 */
int w2_grh_group(const w2_grh *g, unsigned k, w2_group *out); /* 0 or -1 */

enum { W2_DRAW_SEMI = 1, W2_DRAW_FLIP = 2 };
/* frame f of g at screen (x, y) with palette p */
void w2_draw_frame(const w2_group *g, int f, int x, int y, int p, int how);
/* the same into another picture (dw x dh, row pitch in pixels), e.g. a part of VRAM */
void w2_draw_frame_into(uint16_t *dst, int dw, int dh, int pitch, const w2_group *g, int f, int x, int y, int p,
                        int how);
void w2_fill(int x, int y, int w, int h, uint16_t colour);
/* a colour at brightness b (0..128); entry k of ORG table `id` (x, y, cx, cy),
 * 0 or -1; an 8-bit VRAM texture w x h at screen (x, y), colour 0 transparent */
uint16_t w2_bright(uint16_t c, int b);
int w2_org(unsigned id, int k, int out[4]);
void w2_draw_vram8(int vx, int vy, int cx, int cy, int w, int h, int x, int y, int b);

/* flat quads (x1, y1 excluded; semi: blend mode 0 with the screen), lines and
 * outlines (both ends included) */
void w2_quad(int x0, int y0, int x1, int y1, uint16_t colour, int semi);
void w2_hline(int x0, int y0, int x1, int y1, uint16_t colour);
void w2_outline(int x0, int y0, int x1, int y1, uint16_t colour);
#define W2_RGB(r, g, b) ((uint16_t)(((r) >> 3) | ((g) >> 3) << 5 | ((b) >> 3) << 10))

#endif
