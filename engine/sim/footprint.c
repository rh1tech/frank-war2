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

/* frank-war2 engine: units on the map grid. */
#include "footprint.h"
#include "ids.h"
#include "map.h"
#include "tables.h"
#include "world.h"

#include <stddef.h>

static int in_map(int x, int y) { return x >= 0 && y >= 0 && x < w2_map_size && y < w2_map_size; }
static int at_index(int x, int y) { return y * w2_map_size + x; }

unsigned w2_cell_has(int x, int y, unsigned mask) { return w2_squares[at_index(x, y)] & mask; }

unsigned w2_blocks(int cls) {
    switch (cls) {
    case MOV_LAND: return SQB_BLOCKS_LAND;
    case MOV_AIR: return SQB_BLOCKS_AIR;
    case MOV_WATER: return SQB_BLOCKS_WATER;
    default: return SQB_BLOCKS_DOCKING;
    }
}

int w2_on_region(const w2_unit *u, uint16_t r) {
    w2_point sz = w2_size[u->type];
    for (int dy = 0; dy < sz.y; dy++)
        for (int dx = 0; dx < sz.x; dx++)
            if (w2_regions[at_index(u->at.x + dx, u->at.y + dy)] == r) return 1;
    return 0;
}

/* one axis of the unit distance: the footprint coordinate measured to */
static int nearest_edge(int p, int origin, int size) {
    int half = size / 2, centre = origin + half;
    if (p <= origin) return origin;
    if (p >= centre + half) return centre + half - (size % 2 == 0);
    return centre;
}

unsigned w2_unit_dist(w2_point p, const w2_unit *u) {
    int x = u->at.x, y = u->at.y;
    if (w2_type_flags[u->type] & TFB_BUILDING) {
        x = nearest_edge(p.x, x, w2_size[u->type].x);
        y = nearest_edge(p.y, y, w2_size[u->type].y);
    }
    int dx = x > p.x ? x - p.x : p.x - x, dy = y > p.y ? y - p.y : p.y - y;
    return (unsigned)(dx > dy ? dx : dy);
}

/* ---- map entries ---- */

static void footprint_apply(const w2_unit *u, w2_unit *entry, int set_entry, unsigned set, unsigned clear) {
    w2_point sz = w2_size[u->type];
    for (int dy = 0; dy < sz.y; dy++)
        for (int dx = 0; dx < sz.x; dx++) {
            int i = at_index(u->at.x + dx, u->at.y + dy);
            w2_squares[i] = (uint16_t)((w2_squares[i] | set) & ~clear);
            if (set_entry) w2_ground_units[i] = entry;
        }
}

void w2_put_building(w2_unit *u) {
    if (u->type == TYPE_OIL_PATCH) return;
    if (u->type == TYPE_CIRCLE)
        footprint_apply(u, NULL, 0, SQB_UNBUILDABLE, 0);
    else
        footprint_apply(u, u, 1, SQB_BUILDING, 0);
}

void w2_take_building(w2_unit *u) {
    if (u->type == TYPE_OIL_PATCH) return;
    footprint_apply(u, NULL, 1, 0, SQB_BUILDING);
}

void w2_put_man(w2_unit *u) {
    int i = at_index(u->at.x, u->at.y), air = u->uflags & UFB_AIR_MAP;
    w2_squares[i] |= air ? SQB_AIR_UNIT : SQB_MAN;
    (air ? w2_air_units : w2_ground_units)[i] = u;
}

void w2_take_man(w2_unit *u) {
    int i = at_index(u->at.x, u->at.y), air = u->uflags & UFB_AIR_MAP;
    w2_unit **map = air ? w2_air_units : w2_ground_units;
    w2_squares[i] &= (uint16_t)~(air ? SQB_AIR_UNIT : SQB_MAN);
    if (map[i] == u) map[i] = NULL;
}

/* ---- placement checks ---- */

#define MASK_SHORE_BLDG (SQB_BUILDING | SQB_MAN | SQB_UNBUILDABLE | SQB_LAND)
#define MASK_PLATFORM (SQB_BUILDING | SQB_MAN | SQB_SHORE | SQB_LAND | SQB_UNBUILDABLE)
#define MASK_OIL_PATCH (SQB_SHORE | SQB_LAND | SQB_UNBUILDABLE | SQB_UNPASSABLE)
#define MASK_BUILDING (SQB_BLOCKS_LAND | SQB_UNBUILDABLE)

int w2_can_stand(int cls, int x, int y, int type) {
    w2_point sz = w2_size[type];
    if (x < 0 || y < 0 || x + sz.x > w2_map_size || y + sz.y > w2_map_size) return 0;
    uint32_t tf = w2_type_flags[type];
    unsigned mask = tf & TFB_SHORE_BUILDING ? MASK_SHORE_BLDG
                    : tf & TFB_OIL_PLATFORM ? MASK_PLATFORM
                    : type == TYPE_OIL_PATCH ? MASK_OIL_PATCH
                    : type <= TYPE_LAST_MOBILE ? w2_blocks(cls)
                                               : MASK_BUILDING;
    unsigned seen = 0;
    for (int dy = 0; dy < sz.y; dy++)
        for (int dx = 0; dx < sz.x; dx++) {
            unsigned sq = w2_squares[at_index(x + dx, y + dy)];
            if (sq & mask) return 0;
            seen |= sq;
        }
    return mask == MASK_SHORE_BLDG ? (seen & SQB_SHORE) != 0 : 1;
}

w2_unit *w2_oil_patch_at(int x, int y) {
    for (w2_unit *u = w2_unit_list[W2_NEUTRAL_SLOT]; u; u = u->next)
        if (u->type == TYPE_OIL_PATCH && u->at.x == x && u->at.y == y) return u;
    return NULL;
}

/* "near": a live unit with one of `flags` within distance d of the footprint */
static int near_any(int type, int x, int y, int d, uint32_t flags) {
    w2_point sz = w2_size[type];
    for (int s = 0; s < W2_UNIT_SLOTS; s++) {
        const w2_unit *u = &w2_units[s];
        if (!(w2_type_flags[u->type] & flags) || (u->sflags & SFB_NEAR_DEAD)) continue;
        w2_point usz = w2_size[u->type];
        int apart_x = x <= u->at.x ? x + sz.x + d <= u->at.x : u->at.x + usz.x + d <= x;
        int apart_y = y <= u->at.y ? y + sz.y + d <= u->at.y : u->at.y + usz.y + d <= y;
        if (!apart_x && !apart_y) return 1;
    }
    return 0;
}

enum { PLACE_OK, PLACE_OUTSIDE, PLACE_BLOCKED, PLACE_NEAR_GOLD, PLACE_NEAR_OIL, PLACE_NO_SHORE, PLACE_NO_PATCH,
       PLACE_UNSEEN };

static int fill(uint8_t cells[W2_BLDG_MAX][W2_BLDG_MAX], int code) {
    for (int j = 0; cells && j < W2_BLDG_MAX; j++)
        for (int i = 0; i < W2_BLDG_MAX; i++) cells[j][i] = (uint8_t)code;
    return code;
}

int w2_build_check(const w2_unit *builder, int x, int y, int type, uint8_t cells[W2_BLDG_MAX][W2_BLDG_MAX]) {
    w2_point sz = w2_size[type];
    if (x < 0 || y < 0 || x + sz.x > w2_map_size || y + sz.y > w2_map_size) return fill(cells, PLACE_OUTSIDE);

    uint32_t tf = w2_type_flags[type];
    unsigned mask = MASK_BUILDING;
    int code = PLACE_OK;
    if (tf & TFB_TOWN_HALL) {
        if (near_any(type, x, y, 3, TFB_GOLD_MINE)) code = PLACE_NEAR_GOLD;
    } else if (tf & TFB_SHORE_BUILDING) {
        mask = MASK_SHORE_BLDG;
        int foundry = TYPE_FOUNDRY_HUMAN | (builder->type & 1); /* the builder's race */
        if (type != foundry && near_any(type, x, y, 4, TFB_OIL_PATCH | TFB_OIL_PLATFORM)) code = PLACE_NEAR_OIL;
    } else if (tf & TFB_OIL_PLATFORM) {
        mask = MASK_PLATFORM;
        if (!w2_oil_patch_at(x, y)) code = PLACE_NO_PATCH;
    }

    int grey_test = builder->owner == w2_local_slot && !w2_in_commands && !(w2_cheats & CHEATB_SHOW_MAP);
    int hide_units = w2_owner_type[builder->owner] == OWNER_HUMAN;
    unsigned seen = 0;
    for (int dy = 0; dy < sz.y; dy++)
        for (int dx = 0; dx < sz.x; dx++) {
            int i = at_index(x + dx, y + dy), cell = PLACE_OK;
            unsigned sq = w2_squares[i];
            seen |= sq;
            if (grey_test && w2_fog_grey[i] == FOG_UNSEEN) code = cell = PLACE_UNSEEN;
            if (hide_units && (w2_fog_all[i] & (1u << w2_active_slot))) sq &= ~(unsigned)SQB_OCCUPIED;
            if (sq & mask) {
                cell = PLACE_BLOCKED;
                if (code < cell) code = cell;
            }
            if (cells) cells[dy][dx] = (uint8_t)cell;
        }

    if (mask == MASK_SHORE_BLDG && !(seen & SQB_SHORE)) return fill(cells, PLACE_NO_SHORE);
    if (code == PLACE_NEAR_GOLD || code == PLACE_NEAR_OIL || code == PLACE_NO_PATCH) return fill(cells, code);
    return code;
}

/* ---- searches ---- */

static const int8_t step_x[4] = {1, 0, -1, 0}, step_y[4] = {0, 1, 0, -1}; /* E, S, W, N */
enum { EAST, SOUTH, WEST, NORTH };

/* walk n - 1 cells in direction d, testing each one in the map */
static int scan_side(w2_point *at, int d, int n, w2_cell_test ok, void *ctx) {
    while (--n > 0) {
        at->x += step_x[d], at->y += step_y[d];
        if (in_map(at->x, at->y) && ok(ctx, *at)) return 1;
    }
    return 0;
}

int w2_find_spot(w2_point *at, w2_point size, w2_point aim, int range, w2_cell_test ok, void *ctx) {
    int dir, turn;
    if (aim.x <= at->x) at->x -= 1, dir = SOUTH, turn = -1;
    else if (aim.x >= at->x + size.x) at->x += size.x, dir = SOUTH, turn = 1;
    else at->x -= 1, dir = EAST, turn = 1;
    if (aim.y <= at->y) at->y -= 1;
    else if (aim.y >= at->y + size.y) {
        at->y += size.y;
        if (dir == SOUTH) dir = NORTH;
        turn = -turn;
    } else at->y -= 1;
    int w = size.x, h = size.y;
    if (dir == SOUTH || dir == NORTH) w = size.y, h = size.x;

    while (w < range) {
        w += 2, h += 2;
        int sides[4] = {w, h, w, h + 1};
        for (int k = 0; k < 4; k++) {
            if (scan_side(at, dir, sides[k], ok, ctx)) return 1;
            dir = (dir + turn) & 3;
        }
        at->x -= step_x[dir], at->y -= step_y[dir];
    }
    return 0;
}

typedef struct {
    int cls;
    unsigned bits;
    int same_region;
    uint16_t region;
} with_bits;

static int has_bits(void *ctx, w2_point p) {
    const with_bits *c = ctx;
    int i = at_index(p.x, p.y);
    if (c->same_region && w2_regions[i] != c->region) return 0;
    return (w2_squares[i] & c->bits) && !(w2_squares[i] & w2_blocks(c->cls));
}

int w2_find_cell_with(w2_point *at, w2_point aim, int cls, unsigned bits, int range, int same_region) {
    with_bits c = {cls, bits, same_region, same_region ? w2_regions[at_index(aim.x, aim.y)] : 0};
    w2_point one = {1, 1};
    *at = aim;
    return w2_find_spot(at, one, aim, range, has_bits, &c);
}

int w2_find_ring(w2_point *at, int range, w2_ring_test ok, void *ctx) {
    for (int k = 3; k < range; k += 2) {
        at->x--, at->y--;
        int touched = 0;
        for (int d = 0; d < 4; d++) {
            for (int i = 0; i < k; i++, at->x += step_x[d], at->y += step_y[d])
                if (in_map(at->x, at->y) && ok(ctx, *at, &touched)) return 1;
            at->x -= step_x[d], at->y -= step_y[d];
        }
        if (!touched) break;
    }
    return 0;
}
