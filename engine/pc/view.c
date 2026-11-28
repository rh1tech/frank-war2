/*
 * FRANK War2 — Warcraft II for the FRANK boards (RP2350)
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

/* frank-war2 PC interface: the map view at the simulation's own scale (32
 * pixels a cell): the PC tileset's terrain, the PC sprites, the fog. */
#include "pc.h"
#include "archive.h"
#include "ids.h"
#include "map.h"
#include "mapload.h"
#include "prilist.h"
#include "tables.h"
#include "world.h"

#include <stdlib.h>
#include <string.h>

#define CELL 32
#define HALF 16
#define HIDDEN 16
#define CH_SHOW_MAP 0x01u
#define NONE 0xFFFF
#define MISSILE_TYPES 29
#define FIRST_MISSILE 324 /* missile type t is MAINDAT 324 + t */
#define SHADOWS 353       /* the flyers' shadows, small to large */
#define SHADOW_FRAME 2
#define SHADOW_DROP 42
#define UNIT_TABLE 472    /* the expansion's unit table: the sprite blocks of all four eras */
#define TILE_GROUPS 158
#define GROUP_BYTES 42
#define BLACK 0
#define CORPSE_GROUP 105
#define WRECK_FRAME 30 /* the simulation's wreck frames 30, 35, 40: the PC set has the first only */

/* per era: the tileset's first entry (palette, megatiles, minitiles, groups follow) */
static const uint16_t tileset[4] = {2, 18, 10, 438};
/* the unit table's sprite blocks: always, then forest, winter, wasteland; swamp after the table */
static const uint16_t block_at[5] = {220, 474, 728, 982, 5694};

static int era = -1;
static uint8_t *mega;       /* composed 32 x 32 megatiles */
static uint8_t *mega_colour; /* each megatile's mean colour, as the nearest palette entry */
static unsigned megas;
static uint8_t *groups;     /* the tile group table */
static uint16_t *dos_tile;  /* per cell: the megatile the map was drawn with */
static uint16_t *start_mtx; /* per cell: the simulation's matrix number at the start */

/* the sprite sets in memory, by MAINDAT entry */
#define MAX_SETS 144 /* 97 unit and building sets, 29 missiles, the shadows */
static struct {
    uint16_t entry;
    uint8_t *data;
    pc_grp grp;
} sets[MAX_SETS];
static int nsets;
static const pc_grp *sprite[W2_SPRITE_GROUPS], *missile[MISSILE_TYPES], *shadow;

int pc_view_all;
void (*pc_view_overlay)(void);
int pc_view_era(void) { return era; }

static const pc_grp *set(unsigned entry) {
    for (int i = 0; i < nsets; i++)
        if (sets[i].entry == entry) return &sets[i].grp;
    if (nsets == MAX_SETS) return NULL;
    uint32_t n;
    uint8_t *d = pc_dat_load(PC_MAIN, entry, &n);
    if (!d) return NULL;
    if (pc_grp_init(&sets[nsets].grp, d, n)) {
        free(d);
        return NULL;
    }
    sets[nsets].entry = (uint16_t)entry, sets[nsets].data = d;
    return &sets[nsets++].grp;
}

/* the megatiles on screen, copied into fast memory as they are drawn: found by tag, replaced in
 * turn */
#ifndef PC_SRAM
#define PC_SRAM
#endif
#define HOT 40
PC_SRAM static uint8_t hot[HOT][CELL * CELL] __attribute__((aligned(4)));
static int16_t hot_tag[HOT] = {[0 ... HOT - 1] = -1};
static int hot_next;

static const uint8_t *tile_pixels(unsigned m) {
    if (m >= megas) m = 0;
    for (int i = 0; i < HOT; i++)
        if (hot_tag[i] == (int16_t)m) return hot[i];
    int i = hot_next;
    hot_next = (hot_next + 1) % HOT;
    memcpy(hot[i], mega + (size_t)m * CELL * CELL, CELL * CELL);
    hot_tag[i] = (int16_t)m;
    return hot[i];
}

static void forget(void) {
    for (int i = 0; i < HOT; i++) hot_tag[i] = -1;
    for (int i = 0; i < nsets; i++) free(sets[i].data);
    nsets = 0;
    free(mega), free(groups), free(mega_colour), mega = groups = mega_colour = NULL, megas = 0;
    memset(sprite, 0, sizeof sprite), memset(missile, 0, sizeof missile), shadow = NULL;
    era = -1;
}

static unsigned le16(const uint8_t *p) { return p[0] | p[1] << 8; }

/* every megatile drawn once: 16 minitiles of 8 x 8, bit 0 of a reference flips top to bottom,
 * bit 1 left to right */
static int compose(unsigned base) {
    uint32_t nm, nt;
    uint8_t *refs = pc_dat_load(PC_MAIN, base + 1, &nm), *mini = pc_dat_load(PC_MAIN, base + 2, &nt);
    int ok = refs && mini;
    if (ok) {
        megas = nm / 32;
        mega = malloc((size_t)megas * CELL * CELL);
        ok = mega != NULL;
    }
    for (unsigned m = 0; ok && m < megas; m++)
        for (int q = 0; q < 16; q++) {
            unsigned ref = le16(refs + 32 * m + 2 * q), k = ref >> 2;
            if ((k + 1) * 64 > nt) k = 0;
            const uint8_t *src = mini + 64 * k;
            uint8_t *dst = mega + (size_t)m * CELL * CELL + (q / 4) * 8 * CELL + (q % 4) * 8;
            for (int y = 0; y < 8; y++)
                for (int x = 0; x < 8; x++)
                    dst[y * CELL + x] = src[(ref & 1 ? 7 - y : y) * 8 + (ref & 2 ? 7 - x : x)];
        }
    free(refs), free(mini);
    return ok ? 0 : -1;
}

/* the minimap's colours: each megatile's mean, the nearest of the terrain's palette entries */
static void mean_colours(void) {
    mega_colour = malloc(megas ? megas : 1);
    if (!mega_colour) return;
    for (unsigned m = 0; m < megas; m++) {
        const uint8_t *t = mega + (size_t)m * CELL * CELL;
        long r = 0, g = 0, b = 0;
        for (int i = 0; i < CELL * CELL; i++) r += pc_palette[t[i]][0], g += pc_palette[t[i]][1], b += pc_palette[t[i]][2];
        r /= CELL * CELL, g /= CELL * CELL, b /= CELL * CELL;
        long best = 1L << 30;
        for (int c = 1; c < 208; c++) { /* not black, not the player colours and the interface's */
            long dr = pc_palette[c][0] - r, dg = pc_palette[c][1] - g, db = pc_palette[c][2] - b;
            long d = dr * dr + dg * dg + db * db;
            if (d < best) best = d, mega_colour[m] = (uint8_t)c;
        }
    }
}

static uint8_t era_pal[768]; /* the tileset's palette: set again by every game (a menu changed it) */

int pc_view_load(int e) {
    e &= 3;
    if (e == era) {
        pc_set_palette(era_pal, 0, 256);
        return 0;
    }
    forget();
    unsigned base = tileset[e];
    uint32_t n;
    uint8_t *pal = pc_dat_load(PC_MAIN, base, &n);
    if (!pal || n < 768) {
        free(pal);
        return -1;
    }
    memcpy(era_pal, pal, sizeof era_pal);
    pc_set_palette(pal, 0, 256);
    free(pal);
    groups = pc_dat_load(PC_MAIN, base + 3, &n);
    if (!groups || n < TILE_GROUPS * GROUP_BYTES || compose(base)) {
        forget();
        return -1;
    }
    mean_colours();
    uint8_t *table = pc_dat_load(PC_MAIN, UNIT_TABLE, &n);
    if (!table || n < block_at[4] + 2u * W2_SPRITE_GROUPS) {
        free(table);
        forget();
        return -1;
    }
    for (int g = 0; g < W2_SPRITE_GROUPS; g++) {
        unsigned id = le16(table + block_at[e + 1] + 2 * g);
        if (id == NONE) id = le16(table + block_at[0] + 2 * g);
        if (id != NONE && (id & 0x7FFF) >= 1000) sprite[g] = set((id & 0x7FFF) - 1000);
    }
    free(table);
    for (int t = 0; t < MISSILE_TYPES; t++) missile[t] = set(FIRST_MISSILE + (unsigned)t);
    shadow = set(SHADOWS);
    era = e;
    return 0;
}

/* the map's own tile codes give each cell its megatile; the simulation's matrix numbers say
 * which cells changed since (trees cut, walls and rocks broken): those are matrix + 15. The
 * matrix numbers at the start come from the map's codes through the era's conversion table, as
 * the simulation made them, so a restored game shows its own changes */
#define CHANGED_OFFSET 15
#define CV4_BLOCK 42
static const uint16_t cv4_entry[4] = {1005, 1029, 1017, 1246};

int pc_view_map(unsigned map_id) {
    int cells = w2_map_size * w2_map_size;
    free(dos_tile), free(start_mtx);
    dos_tile = calloc((size_t)cells, 2), start_mtx = calloc((size_t)cells, 2);
    int32_t n = w2_arc_size(map_id);
    uint8_t *pud = n > 0 ? malloc((size_t)n) : NULL;
    int32_t ncv = w2_arc_size(cv4_entry[w2_era & 3]);
    uint8_t *cv4 = ncv > 0 ? malloc((size_t)ncv) : NULL;
    if (!dos_tile || !start_mtx || !pud || w2_arc_read(map_id, 0, pud, (size_t)n) != (size_t)n || !groups || !cv4 ||
        w2_arc_read(cv4_entry[w2_era & 3], 0, cv4, (size_t)ncv) != (size_t)ncv) {
        free(pud), free(cv4);
        return -1;
    }
    const uint8_t *mtxm = NULL;
    for (int32_t at = 0; at + 8 <= n;) {
        uint32_t len = pud[at + 4] | pud[at + 5] << 8 | pud[at + 6] << 16 | (uint32_t)pud[at + 7] << 24;
        if (!memcmp(pud + at, "MTXM", 4) && len >= 2u * (uint32_t)cells) mtxm = pud + at + 8;
        if (len > (uint32_t)(n - at - 8)) break;
        at += 8 + (int32_t)len;
    }
    for (int k = 0; k < cells; k++) {
        unsigned code = mtxm ? le16(mtxm + 2 * k) : 0x50, g = code >> 4;
        unsigned m = g < TILE_GROUPS ? le16(groups + g * GROUP_BYTES + 2 * (code & 15)) : 0;
        dos_tile[k] = (uint16_t)(m < megas ? m : 0);
        uint32_t at = (code >> 4) * CV4_BLOCK + 2 * (code & 15);
        start_mtx[k] = mtxm && at + 2 <= (uint32_t)ncv ? (uint16_t)(le16(cv4 + at) & 0x07FF) : w2_cells[k] & 0x07FF;
    }
    free(pud), free(cv4);
    return 0;
}

static unsigned cell_tile(int k) {
    unsigned t = w2_cells[k] & 0x07FF;
    return t == start_mtx[k] ? dos_tile[k] : t + CHANGED_OFFSET;
}

uint8_t pc_view_cell_colour(int k) {
    unsigned m = cell_tile(k);
    return mega_colour && m < megas ? mega_colour[m] : BLACK;
}

const pc_grp *pc_view_sprite(int group) { return group >= 0 && group < W2_SPRITE_GROUPS ? sprite[group] : NULL; }

static int reveal(void) { return pc_view_all || (w2_cheats & CH_SHOW_MAP); }
static int inside(int x, int y) { return x >= 0 && y >= 0 && x < w2_map_size && y < w2_map_size; }

static void draw_mega(unsigned m, int x, int y) {
    const uint8_t *src = tile_pixels(m);
    int a = x < pc_clip.x0 ? pc_clip.x0 - x : 0, b = x + CELL > pc_clip.x1 ? pc_clip.x1 - x : CELL;
    int r0 = y < pc_clip.y0 ? pc_clip.y0 - y : 0, r1 = y + CELL > pc_clip.y1 ? pc_clip.y1 - y : CELL;
    if (b <= a) return;
    for (int r = r0; r < r1; r++) memcpy(&pc_dst[y + r][x + a], src + r * CELL + a, (size_t)(b - a));
}


/* the hidden quarters of a mask value: 1 top left, 2 top right, 4 bottom left, 8 bottom right */
static const uint8_t quarters[17] = {0, 7, 3, 11, 5, 0, 10, 13, 12, 14, 1, 2, 4, 8, 9, 6, 15};

/* a quarter at (x, y): black, or every other pixel black (seen before, not now) */
static void shade(int x, int y, int dither) {
    int a = x < pc_clip.x0 ? pc_clip.x0 - x : 0, b = x + HALF > pc_clip.x1 ? pc_clip.x1 - x : HALF;
    int r0 = y < pc_clip.y0 ? pc_clip.y0 - y : 0, r1 = y + HALF > pc_clip.y1 ? pc_clip.y1 - y : HALF;
    for (int r = r0; r < r1; r++) {
        uint8_t *row = &pc_dst[y + r][x];
        if (!dither) {
            if (b > a) memset(row + a, BLACK, (size_t)(b - a));
            continue;
        }
        int c = a;
        for (; c + 4 <= b; c += 4) { /* every other pixel black (0): four at a time */
            uint32_t w;
            memcpy(&w, row + c, 4);
            w &= (x + c + y + r) & 1 ? 0x00FF00FFu : 0xFF00FF00u;
            memcpy(row + c, &w, 4);
        }
        for (; c < b; c++)
            if (!((x + c + y + r) & 1)) row[c] = BLACK;
    }
}

static void fog_cell(int x, int y, int l, int g) {
    int hl = quarters[l > HIDDEN ? HIDDEN : l], hg = quarters[g > HIDDEN ? HIDDEN : g];
    for (int q = 0; q < 4; q++) {
        if (!(hl & 1 << q)) continue;
        shade(x + (q & 1) * HALF, y + (q >> 1) * HALF, !(hg & 1 << q));
    }
}

/* ---- sprites ---- */

static const uint8_t face_column[8] = {0, 1, 2, 3, 4, 3, 2, 1};

/* the frame's sprites, in drawing order, those on the view only: gathered once, then drawn
 * band by band */
typedef struct item {
    const pc_grp *g;
    const uint8_t *remap;
    int16_t f, x, y;
    uint8_t mirror;
} item;
#define ITEMS 1200
static item items[ITEMS];
static int nitems;

/* a w x h-cell thing at simulation pixel (px, py), its box centred on the footprint */
static void place(const pc_grp *g, int f, int mirror, int px, int py, int w, int h, int lift, const uint8_t *remap,
                  int ox, int oy) {
    if (!g || nitems == ITEMS) return;
    int x = ox + px + HALF * w - g->w / 2, y = oy + py - lift + HALF * h - g->h / 2;
    if (x >= PC_VIEW_X + PC_VIEW_W || y >= PC_VIEW_Y + PC_VIEW_H || x + g->w <= PC_VIEW_X || y + g->h <= PC_VIEW_Y) return;
    items[nitems++] = (item){g, remap, (int16_t)f, (int16_t)x, (int16_t)y, (uint8_t)mirror};
}

static void draw_items(int y0, int y1) {
    for (int i = 0; i < nitems; i++) {
        const item *it = &items[i];
        if (it->y >= y1 || it->y + it->g->h <= y0) continue;
        pc_blit(it->g, it->f, it->x, it->y, it->mirror, it->remap);
    }
}

static int shown_to_local(const w2_unit *u) {
    uint8_t bit = (uint8_t)(1u << w2_local_slot);
    if (u->sflags & (SFB_DEAD | SFB_FREE | SFB_HIDDEN)) return 0;
    return pc_view_all || (!(u->masked & bit) && (u->seen_by & bit));
}

static void draw_buildings(int ox, int oy) {
    uint8_t bit = (uint8_t)(1u << w2_local_slot);
    for (int i = 0; i < w2_pri_count; i++) {
        const w2_unit *u = w2_pri[i];
        if (!(w2_type_flags[u->type] & TFB_BUILDING) || (u->sflags & (SFB_DEAD | SFB_FREE | SFB_HIDDEN))) continue;
        int frame = u->anim.frame, group = u->group;
        if ((u->masked & bit) && !reveal()) {
            if (u->task.bldg.fog_frame == 0xFF) continue;
            frame = u->task.bldg.fog_frame, group = u->task.bldg.fog_group;
        }
        if (group >= W2_SPRITE_GROUPS) continue;
        w2_point sz = w2_size[u->type];
        place(sprite[group], frame, 0, u->anim.pix.x, u->anim.pix.y, sz.x, sz.y, 0, pc_player_remap(u->creator), ox,
              oy);
    }
}

enum { MEN_SUBS, MEN_GROUND, MEN_AIR };
static void draw_men(int which, int ox, int oy) {
    for (int i = 0; i < w2_pri_count; i++) {
        const w2_unit *u = w2_pri[i];
        if ((w2_type_flags[u->type] & TFB_BUILDING) || !shown_to_local(u) || u->group >= W2_SPRITE_GROUPS) continue;
        int air = (u->uflags & UFB_AIR_MAP) != 0, sub = (w2_type_flags[u->type] & TFB_SUB) != 0;
        if ((which == MEN_AIR) != air || (which == MEN_SUBS) != (sub && !air)) continue;
        w2_point sz = w2_size[u->type];
        int face = u->anim.face & 7, frame = u->anim.frame;
        if (u->group == CORPSE_GROUP && frame > WRECK_FRAME) frame = WRECK_FRAME;
        if (air)
            place(shadow, SHADOW_FRAME, 0, u->anim.pix.x, u->anim.pix.y, sz.x, sz.y, -(u->anim.bob + SHADOW_DROP), NULL,
                  ox, oy);
        place(sprite[u->group], frame + face_column[face], face >= 5, u->anim.pix.x, u->anim.pix.y, sz.x, sz.y,
              u->anim.bob, pc_player_remap(u->creator), ox, oy);
    }
}

static void draw_fires(int ox, int oy) {
    for (int i = 0; i < w2_pri_count; i++) {
        const w2_unit *u = w2_pri[i];
        if (!(w2_type_flags[u->type] & TFB_BUILDING) || !shown_to_local(u) || !u->task.bldg.fire) continue;
        const w2_missile *m = &w2_missiles[u->task.bldg.fire - 1];
        if (m->type >= MISSILE_TYPES) continue;
        int mod = u->task.bldg.fire == 1 ? 6 : 10;
        int k = (m->anim.frame + face_column[m->anim.face & 7] + u->task.bldg.fire_frame) % mod;
        place(missile[m->type], k, 0, m->anim.pix.x, m->anim.pix.y, 0, 0, 0, NULL, ox, oy);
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

static void draw_missiles(int ox, int oy) {
    for (int s = 2; s < W2_MISSILE_SLOTS; s++) {
        const w2_missile *m = &w2_missiles[s];
        if ((m->flags & 0x03) || m->type >= MISSILE_TYPES) continue;
        if (!reveal() && missile_masked(m)) continue;
        int face = m->anim.face & 7;
        place(missile[m->type], m->anim.frame + face_column[face], face >= 5, m->anim.pix.x, m->anim.pix.y, 0, 0, 0,
              NULL, ox, oy);
    }
}

#define BAND 32

/* the view in bands of BAND rows, each band whole (terrain, sprites, fog, the interface's marks)
 * before the next: drawn ahead of the scan-out, no row is ever seen half drawn */
void pc_view_draw(int vx, int vy) {
    uint32_t t0 = pc_clock_us ? pc_clock_us() : 0, terrain = 0, sprites = 0, fog = 0;
    pc_rect keep = pc_clip;
    int ox = PC_VIEW_X - vx, oy = PC_VIEW_Y - vy; /* screen = simulation pixel + (ox, oy) */
    int cx = vx >> 5, cy = vy >> 5, sx = PC_VIEW_X - (vx & (CELL - 1)), sy = PC_VIEW_Y - (vy & (CELL - 1));
    int nx = PC_VIEW_W / CELL + 1, ny = PC_VIEW_H / CELL + 1;
    nitems = 0;
    draw_buildings(ox, oy);
    draw_men(MEN_SUBS, ox, oy);
    draw_men(MEN_GROUND, ox, oy);
    draw_fires(ox, oy);
    draw_missiles(ox, oy);
    draw_men(MEN_AIR, ox, oy);
    for (int band = PC_VIEW_Y; band < PC_VIEW_Y + PC_VIEW_H; band += BAND) {
        uint32_t a = pc_clock_us ? pc_clock_us() : 0;
        pc_clip = (pc_rect){PC_VIEW_X, band, PC_VIEW_X + PC_VIEW_W, band + BAND};
        int j0 = (band - sy) / CELL, j1 = (band + BAND - 1 - sy) / CELL;
        for (int j = j0; j <= j1 && j < ny; j++)
            for (int i = 0; i < nx; i++) {
                int x = cx + i, y = cy + j, k = y * w2_map_size + x;
                if (!dos_tile || !inside(x, y) || (!reveal() && w2_fog_local[k] == HIDDEN && w2_fog_grey[k] == HIDDEN))
                    pc_fill(sx + i * CELL, sy + j * CELL, CELL, CELL, BLACK);
                else
                    draw_mega(cell_tile(k), sx + i * CELL, sy + j * CELL);
            }
        uint32_t b = pc_clock_us ? pc_clock_us() : 0;
        draw_items(band, band + BAND);
        uint32_t c = pc_clock_us ? pc_clock_us() : 0;
        if (!reveal())
            for (int j = j0; j <= j1 && j < ny; j++)
                for (int i = 0; i < nx; i++) {
                    int x = cx + i, y = cy + j;
                    if (!inside(x, y)) continue;
                    int k = y * w2_map_size + x;
                    fog_cell(sx + i * CELL, sy + j * CELL, w2_fog_local[k], w2_fog_grey[k]);
                }
        if (pc_view_overlay) pc_view_overlay();
        if (pc_clock_us) {
            uint32_t d = pc_clock_us();
            terrain += b - a, sprites += c - b, fog += d - c;
        }
    }
    if (pc_clock_us) pc_perf_us[2] = terrain, pc_perf_us[3] = sprites, pc_perf_us[4] = fog;
    (void)t0;
    pc_clip = keep;
}
