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

/* frank-war2 engine front end: the map view: terrain and fog
 *. */
#include "view.h"
#include "render.h"
#include "ids.h"
#include "map.h"
#include "prilist.h"
#include "tables.h"
#include "world.h"
#include "panel.h"
#include "hud.h"
#include "minimap.h"
#include "menus.h"

#include <string.h>

#define CELL 16
#define HIDDEN 16
#define CH_SHOW_MAP 0x01u

static const uint16_t era_grh[4] = {1382, 1397, 1412, 1427};
enum { GRH_OTHER = 3, GRH_CURSOR = 4, GRH_MISSILES = 5, GRH_TILES = 6, GRH_FOG = 7, GRH_FONT = 8, GRH_BAR = 9, GRH_DIALOG = 10, GRH_FONT16 = 11 };
#define FOREST_BASE 1382
#define SHADOW_GROUP 12
#define SHADOW_FRAME 2
#define SHADOW_DROP 42
#define NONE 0xFFFF
#define MISSILE_TYPES 29
#define MAX_FILES 16

static w2_grh files[MAX_FILES];
static unsigned file_ids[MAX_FILES], nfiles;
static w2_group tiles, fog, shadow;
w2_group w2_ui_cursor, w2_ui_font, w2_ui_bar, w2_ui_font16;
static w2_group dialog_tiles;
static w2_group sprite[W2_SPRITE_GROUPS], missile[MISSILE_TYPES];
static uint8_t has_sprite[W2_SPRITE_GROUPS], has_missile[MISSILE_TYPES], has_shadow;

static const w2_grh *grh(unsigned id) {
    for (unsigned i = 0; i < nfiles; i++)
        if (file_ids[i] == id) return &files[i];
    if (nfiles == MAX_FILES || w2_grh_load(&files[nfiles], id)) return NULL;
    file_ids[nfiles] = id;
    return &files[nfiles++];
}

static int group_of(unsigned id, unsigned k, w2_group *out) {
    const w2_grh *g = grh(id);
    return g ? w2_grh_group(g, k, out) : -1;
}

static void forget_tiles(void);

int w2_view_load(int era) {
    unsigned base = era_grh[era & 3];
    forget_tiles();
    const uint16_t *const era_table[4] = {w2_groups_forest, w2_groups_winter, w2_groups_waste, w2_groups_swamp};
    nfiles = 0;
    if (w2_vram_load_era(era)) return -1;
    if (group_of(base + GRH_TILES, 0, &tiles) || group_of(base + GRH_FOG, 0, &fog)) return -1;
    has_shadow = !group_of(base + GRH_OTHER, SHADOW_GROUP, &shadow);
    if (group_of(base + GRH_CURSOR, 0, &w2_ui_cursor) || group_of(base + GRH_FONT, 0, &w2_ui_font) ||
        group_of(base + GRH_BAR, 0, &w2_ui_bar) || group_of(base + GRH_FONT16, 0, &w2_ui_font16) ||
        group_of(base + GRH_DIALOG, 0, &dialog_tiles))
        return -1;
    w2_dialog_load(&dialog_tiles, &w2_ui_font, &w2_ui_font16);
    for (int t = 0; t < MISSILE_TYPES; t++) has_missile[t] = !group_of(base + GRH_MISSILES, (unsigned)t, &missile[t]);
    for (int g = 0; g < W2_SPRITE_GROUPS; g++) {
        unsigned k = era_table[era & 3][g] != NONE ? era_table[era & 3][g] : w2_groups_any[g];
        has_sprite[g] = k != NONE && w2_group_file[g] && !group_of(w2_group_file[g] + (base - FOREST_BASE), k & 0x7FFF, &sprite[g]);
    }
    if (w2_minimap_load(era)) return -1;
    if (w2_hud_load()) return -1;
    return w2_panel_load(base);
}

int w2_view_all; /* draw everything, ignoring fog (a display option, not the cheat) */

static int reveal(void) { return w2_view_all || (w2_cheats & CH_SHOW_MAP); }

static int inside(int x, int y) { return x >= 0 && y >= 0 && x < w2_map_size && y < w2_map_size; }

static void fog_cell(int sx, int sy, int l, int g) {
    if (l == 0) return;
    if (l == HIDDEN) {
        if (g == HIDDEN) w2_fill(sx, sy, CELL, CELL, 0);
        else if (g == 0) w2_draw_frame(&fog, HIDDEN, sx, sy, 0, W2_DRAW_SEMI);
        else {
            w2_draw_frame(&fog, g, sx, sy, 0, 0);
            w2_draw_frame(&fog, HIDDEN, sx, sy, 0, W2_DRAW_SEMI);
        }
        return;
    }
    if (g != l && g != 0 && g != HIDDEN) {
        w2_draw_frame(&fog, g, sx, sy, 0, 0);
        w2_draw_frame(&fog, l, sx, sy, 0, W2_DRAW_SEMI);
    } else {
        w2_draw_frame(&fog, l, sx, sy, 0, g == l ? 0 : W2_DRAW_SEMI);
    }
}

static const uint8_t face_column[8] = {0, 1, 2, 3, 4, 3, 2, 1};
static const uint8_t palette_of[16] = {7, 6, 0, 4, 3, 2, 1, 5, 7, 7, 7, 7, 7, 7, 7, 5};

static int translated(const w2_group *g, int k) { return g->trans[2 * k] | g->trans[2 * k + 1] << 8; }

/* the sprite of a w × h-cell thing at simulation pixel (px, py) */
static void place(const w2_group *g, int k, int face, int px, int py, int w, int h, int lift, int pal, int vx, int vy) {
    int f = translated(g, k);
    if (f < 0 || f >= g->frames) return;
    const uint8_t *fr = g->frame + 8 * f;
    int flip = face >= 5;
    int x = ((px + 16 * w - g->cut_w) >> 1) - vx, y = ((py - lift + 16 * h - g->cut_h) >> 1) - vy;
    (void)fr;
    w2_draw_frame(g, f, x, y, pal, flip ? W2_DRAW_FLIP : 0);
}

static int shown_to_local(const w2_unit *u) {
    uint8_t bit = (uint8_t)(1u << w2_local_slot);
    if (u->sflags & (SFB_DEAD | SFB_FREE | SFB_HIDDEN)) return 0;
    return w2_view_all || (!(u->masked & bit) && (u->seen_by & bit));
}

/* the placement ghost, frame 0 of the type's group, half-transparent, its frame
 * offset counted half, at screen cell position (sx, sy) */
void w2_view_ghost(int type, int sx, int sy) {
    if (type >= W2_SPRITE_GROUPS || !has_sprite[type]) return;
    const w2_group *g = &sprite[type];
    int f = translated(g, 0);
    if (f < 0 || f >= g->frames) return;
    const uint8_t *fr = g->frame + 8 * f;
    w2_point sz = w2_size[type];
    int x = (2 * sx + 16 * sz.x + fr[0] - g->cut_w) / 2, y = (2 * sy + 16 * sz.y + fr[1] - g->cut_h) / 2;
    w2_draw_frame(g, f, x - fr[0], y - fr[1], palette_of[w2_local_slot & 15], W2_DRAW_SEMI);
}

static void draw_buildings(int vx, int vy) {
    uint8_t bit = (uint8_t)(1u << w2_local_slot);
    for (int i = 0; i < w2_pri_count; i++) {
        const w2_unit *u = w2_pri[i];
        if (!(w2_type_flags[u->type] & TFB_BUILDING) || (u->sflags & (SFB_DEAD | SFB_FREE | SFB_HIDDEN))) continue;
        int frame = u->anim.frame, group = u->group;
        if ((u->masked & bit) && !reveal()) {
            if (u->task.bldg.fog_frame == 0xFF) continue;
            frame = u->task.bldg.fog_frame, group = u->task.bldg.fog_group;
        }
        if (group >= W2_SPRITE_GROUPS || !has_sprite[group]) continue;
        w2_point sz = w2_size[u->type];
        place(&sprite[group], frame, 0, u->anim.pix.x, u->anim.pix.y, sz.x, sz.y, 0, palette_of[u->creator & 15], vx, vy);
    }
}

enum { MEN_SUBS, MEN_GROUND, MEN_AIR };
static void draw_men(int which, int vx, int vy) {
    for (int i = 0; i < w2_pri_count; i++) {
        const w2_unit *u = w2_pri[i];
        if ((w2_type_flags[u->type] & TFB_BUILDING) || !shown_to_local(u) || u->group >= W2_SPRITE_GROUPS) continue;
        int air = (u->uflags & UFB_AIR_MAP) != 0, sub = (w2_type_flags[u->type] & TFB_SUB) != 0;
        if ((which == MEN_AIR) != air || (which == MEN_SUBS) != (sub && !air)) continue;
        if (!has_sprite[u->group]) continue;
        w2_point sz = w2_size[u->type];
        if (air && has_shadow)
            place(&shadow, SHADOW_FRAME, 0, u->anim.pix.x, u->anim.pix.y, sz.x, sz.y, -(u->anim.bob + SHADOW_DROP), 0, vx, vy);
        place(&sprite[u->group], u->anim.frame + face_column[u->anim.face & 7], u->anim.face & 7, u->anim.pix.x,
              u->anim.pix.y, sz.x, sz.y, u->anim.bob, palette_of[u->creator & 15], vx, vy);
    }
}

static void draw_fires(int vx, int vy) {
    for (int i = 0; i < w2_pri_count; i++) {
        const w2_unit *u = w2_pri[i];
        if (!(w2_type_flags[u->type] & TFB_BUILDING) || !shown_to_local(u) || !u->task.bldg.fire) continue;
        const w2_missile *m = &w2_missiles[u->task.bldg.fire - 1];
        if (m->type >= MISSILE_TYPES || !has_missile[m->type]) continue;
        int mod = u->task.bldg.fire == 1 ? 6 : 10;
        int k = (m->anim.frame + face_column[m->anim.face & 7] + u->task.bldg.fire_frame) % mod;
        place(&missile[m->type], k, 0, m->anim.pix.x, m->anim.pix.y, 0, 0, 0, 0, vx, vy);
    }
}

static int missile_masked(const w2_missile *m) {
    uint8_t bit = (uint8_t)(1u << w2_local_slot);
    int mx = m->anim.pix.x >> 5, my = m->anim.pix.y >> 5;
    for (int j = -1; j <= 1; j++)
        for (int i = -1; i <= 1; i++) {
            int x = mx + i, y = my + j;
            if (inside(x, y) && !(w2_fog_all[y * w2_map_size + x] & bit)) return 0;
        }
    return 1;
}

static void draw_missiles(int vx, int vy) {
    for (int s = 2; s < W2_MISSILE_SLOTS; s++) {
        const w2_missile *m = &w2_missiles[s];
        if ((m->flags & 0x03) || m->type >= MISSILE_TYPES || !has_missile[m->type]) continue;
        if (!reveal() && missile_masked(m)) continue;
        place(&missile[m->type], m->anim.frame + face_column[m->anim.face & 7], m->anim.face & 7, m->anim.pix.x,
              m->anim.pix.y, 0, 0, 0, 0, vx, vy);
    }
}

/* the map tiles, decoded once (a board build may place them in fast memory): direct-mapped by the
 * tile number, cleared when the era's art is loaded */
#define TILE_CACHE 128
#ifndef W2_TILE_SECTION
#define W2_TILE_SECTION
#endif
W2_TILE_SECTION static uint16_t tile_px[TILE_CACHE][CELL * CELL];
static int16_t tile_tag[TILE_CACHE];

static void forget_tiles(void) {
    for (int e = 0; e < TILE_CACHE; e++) tile_tag[e] = -1;
}

static void draw_tile(int t, int x, int y) {
    int e = t & (TILE_CACHE - 1);
    if (tile_tag[e] != t) {
        memset(tile_px[e], 0, sizeof tile_px[e]);
        w2_draw_frame_into(tile_px[e], CELL, CELL, CELL, &tiles, t, 0, 0, 0, 0);
        tile_tag[e] = (int16_t)t;
    }
    for (int r = 0; r < CELL; r++) memcpy(&w2_screen[y + r][x], &tile_px[e][r * CELL], sizeof tile_px[e][0] * CELL);
}

void w2_view_draw(int vx, int vy) {
    int cx = vx / CELL, cy = vy / CELL;
    w2_fill(0, 0, W2_SCREEN_W, W2_SCREEN_H, 0);
    for (int j = 0; j < W2_VIEW_CELLS_Y; j++)
        for (int i = 0; i < W2_VIEW_CELLS_X; i++) {
            int x = cx + i, y = cy + j;
            if (!inside(x, y)) continue;
            int k = y * w2_map_size + x;
            int l = w2_fog_local[k], g = w2_fog_grey[k];
            if (reveal() || !(l == HIDDEN && g == HIDDEN)) draw_tile(w2_cells[k] & 0x07FF, i * CELL, j * CELL);
        }
    draw_buildings(vx, vy);
    draw_men(MEN_SUBS, vx, vy);
    draw_men(MEN_GROUND, vx, vy);
    draw_fires(vx, vy);
    draw_missiles(vx, vy);
    draw_men(MEN_AIR, vx, vy);
    if (w2_view_all) return;
    for (int j = 0; j < W2_VIEW_CELLS_Y; j++)
        for (int i = 0; i < W2_VIEW_CELLS_X; i++) {
            int x = cx + i, y = cy + j, l = HIDDEN, g = HIDDEN;
            if (inside(x, y)) {
                if (reveal()) continue; /* the show-map cheat: only the outside */
                l = w2_fog_local[y * w2_map_size + x], g = w2_fog_grey[y * w2_map_size + x];
            }
            fog_cell(i * CELL, j * CELL, l, g);
        }
}
