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

/* frank-war2 engine front end: the minimap. */
#include "minimap.h"
#include "archive.h"
#include "ids.h"
#include "map.h"
#include "render.h"
#include "tables.h"
#include "world.h"

#include <stdlib.h>
#include <string.h>

#define BOX_X 238
#define BOX_Y 32
#define BOX 66
#define AREA 64
#define BLACK 231
#define WATER 214
#define TILE_MASK 0x07FF
#define CRITTER 57
#define TILES 512 /* at most: the era's table is as long as it has tiles */
enum { C_OIL = 231, C_CRITTER = 247, C_HIT = 3, C_OWN = 250, C_VIEW = 255 };

static const uint16_t era_org[4] = {1011, 1035, 1023, 1252}; /* the era VRAM images' ORG tables */
static const uint8_t team[16] = {0xD0, 0x01, 0xD8, 0xDC, 0xE0, 0xE4, 0xFF, 0x02,
                                 0xD0, 0xD0, 0xD0, 0xD0, 0xD0, 0xD0, 0xD0, 0xFB};
static uint16_t colour[256];
static uint16_t border[BOX][BOX];
static uint8_t tile_index[TILES];
static int tiles; /* the table's length */
static uint8_t pic[BOX][BOX]; /* the area's indices; the ring is the border */
int w2_minimap_shown = 1, w2_minimap_held;

/* the PSX's texture modulation by 180; 0 stays 0 (transparent) */
static uint16_t bright(uint16_t c) {
    if (!c) return 0;
    int r = (c & 31) * 180 / 128, g = ((c >> 5) & 31) * 180 / 128, b = ((c >> 10) & 31) * 180 / 128;
    r = r > 31 ? 31 : r, g = g > 31 ? 31 : g, b = b > 31 ? 31 : b;
    return (uint16_t)(r | g << 5 | b << 10 | 0x8000);
}

int w2_minimap_load(int era) {
    int o[4];
    if (w2_org(era_org[era & 3], 1, o)) return -1;
    int32_t n = w2_arc_size(1378 + (unsigned)(era & 3));
    tiles = n < 0 ? 0 : n > TILES ? TILES : (int)n;
    if (!tiles || w2_arc_read(1378 + (unsigned)(era & 3), 0, tile_index, (size_t)tiles) != (size_t)tiles) return -1;
    for (int k = 0; k < 256; k++) colour[k] = o[2] + k < W2_VRAM_W && o[3] < W2_VRAM_H ? bright(w2_vram[o[3]][o[2] + k]) : 0;
    for (int y = 0; y < BOX; y++)
        for (int x = 0; x < BOX; x++) {
            int k = o[1] + y < W2_VRAM_H ? (w2_vram[o[1] + y][o[0] + x / 2] >> (8 * (x & 1))) & 0xFF : 0;
            border[y][x] = colour[k];
        }
    return 0;
}

/* the scale s / n and the view's extra a by the map width */
static void scale(int *s, int *n, int *a) {
    switch (w2_map_size) {
    case 32: *s = 2, *n = 1, *a = 0; break;
    case 64: *s = 1, *n = 1, *a = 0; break;
    case 96: *s = 2, *n = 3, *a = 2; break;
    default: *s = 1, *n = 2, *a = 1; break;
    }
}

static void rect(int x, int y, int w, int h, uint8_t c) {
    for (int j = y; j < y + h; j++)
        for (int i = x; i < x + w; i++)
            if (i >= 0 && j >= 0 && i < BOX && j < BOX) pic[j][i] = c;
}

static uint8_t unit_colour(const w2_unit *u) {
    if (u->type == TYPE_OIL_PATCH) return C_OIL;
    if (u->type == CRITTER) return C_CRITTER;
    if (u->sflags & SFB_UNDER_ATTACK) return C_HIT;
    if (u->creator != w2_local_slot) return team[u->creator & 15];
    return C_OWN;
}

void w2_minimap_draw(int vx, int vy) {
    if (!w2_minimap_shown || w2_minimap_held || !w2_map_size) return;
    int s, n, a, reveal = (w2_cheats & CHEATB_SHOW_MAP) != 0;
    uint8_t bit = (uint8_t)(1u << w2_local_slot);
    scale(&s, &n, &a);
    for (int j = 0; j < AREA; j++)
        for (int i = 0; i < AREA; i++) {
            int k = (j * w2_map_size / AREA) * w2_map_size + i * w2_map_size / AREA;
            int fog = ((i + j) & 1) ? w2_fog_local[k] : w2_fog_grey[k];
            uint8_t c = BLACK;
            if (reveal || !fog) {
                unsigned t = w2_cells[k] & TILE_MASK;
                c = (int)t < tiles ? tile_index[t] : BLACK;
                if (c == BLACK) c = WATER;
            }
            pic[1 + j][1 + i] = c;
        }
    for (int p = W2_PLAYER_SLOTS - 1; p >= 0; p--)
        for (const w2_unit *u = w2_unit_list[p]; u; u = u->next) {
            if (u->sflags & (SFB_NEAR_DEAD | SFB_HIDDEN)) continue;
            if (w2_type_flags[u->type] & TFB_BUILDING) {
                if (!reveal && u->task.bldg.fog_frame == 0xFF) continue;
            } else if (u->masked & bit) {
                continue;
            }
            if (!(u->seen_by & bit)) continue;
            w2_point sz = w2_size[u->type];
            int x = u->at.x * s / n + 1, y = u->at.y * s / n + 1;
            int w = sz.x * s / n, h = sz.y * s / n;
            w = w < 2 ? 2 : w, h = h < 2 ? 2 : h;
            if (x + w > 1 + AREA) w--;
            if (y + h > 1 + AREA) h--;
            rect(x, y, w, h, unit_colour(u));
        }
    int x = vx / 16 * s / n + 1, y = vy / 16 * s / n + 1;
    int w = (20 * s + a) / n, h = (15 * s + a) / n;
    rect(x, y, w, 1, C_VIEW), rect(x, y + h - 1, w, 1, C_VIEW), rect(x, y, 1, h, C_VIEW), rect(x + w - 1, y, 1, h, C_VIEW);
    for (int j = 0; j < BOX; j++)
        for (int i = 0; i < BOX; i++) {
            int ring = i == 0 || j == 0 || i == BOX - 1 || j == BOX - 1;
            uint16_t c = ring ? border[j][i] : colour[pic[j][i]];
            if (c) w2_screen[BOX_Y + j][BOX_X + i] = c & 0x7FFF;
        }
}

int w2_minimap_cell(int mx, int my, int *cx, int *cy) {
    if (!w2_minimap_shown || !w2_map_size) return 0;
    int i = mx - BOX_X - 1, j = my - BOX_Y - 1, s, n, a;
    if (i < 0 || j < 0 || i >= AREA || j >= AREA) return 0;
    scale(&s, &n, &a);
    *cx = i * n / s, *cy = j * n / s;
    if (*cx >= w2_map_size) *cx = w2_map_size - 1;
    if (*cy >= w2_map_size) *cy = w2_map_size - 1;
    return 1;
}
