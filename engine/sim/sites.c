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

/* frank-war2 engine: the computer players' building sites and ground
 * reservations. */
#include "sites.h"
#include "footprint.h"
#include "hooks.h"
#include "counts.h"
#include "ids.h"
#include "map.h"
#include "tables.h"
#include "world.h"

#include <stddef.h>

uint8_t w2_big_hall;

static int in_map(int x, int y) { return x >= 0 && y >= 0 && x < w2_map_size && y < w2_map_size; }
static uint16_t region_of(w2_point p) { return w2_regions[p.y * w2_map_size + p.x]; }
static unsigned cell_dist(w2_point a, w2_point b) {
    int dx = a.x > b.x ? a.x - b.x : b.x - a.x, dy = a.y > b.y ? a.y - b.y : b.y - a.y;
    return (unsigned)(dx > dy ? dx : dy);
}
static int is_hall(const w2_unit *u) { return (w2_type_flags[u->type] & TFB_TOWN_HALL) != 0; }

/* how a type is sited */
enum { SITE_NONE, SITE_FARM, SITE_BUILDING, SITE_SHORE, SITE_SHIPYARD, SITE_HALL };
static int site_kind(int type) {
    switch (type & ~1) {
    case 58: return SITE_FARM;
    case 60: case 62: case 64: case 66: case 68: case 70: case 76: case 80: case 82: case 96: case 98:
        return SITE_BUILDING;
    case 78: case 84: return SITE_SHORE;
    case 72: return SITE_SHIPYARD;
    case 74: case 88: case 90: return SITE_HALL;
    default: return SITE_NONE;
    }
}

w2_unit *w2_find_home(const w2_unit *worker) {
    w2_unit *best = NULL;
    unsigned best_d = 0xFFFF;
    int any_region = (w2_type_flags[worker->type] & (TFB_FLYER | TFB_SHIP)) != 0;
    for (w2_unit *h = w2_unit_list[worker->owner]; h; h = h->next) {
        if (!is_hall(h)) continue;
        if (!any_region && region_of(h->at) != region_of(worker->at)) continue;
        unsigned d = cell_dist(h->at, worker->at);
        if (d < best_d) best_d = d, best = h;
    }
    return best;
}

/* ---- the ring search ---- */

typedef struct {
    const w2_unit *worker;
    int type, size, step;
    unsigned mask;
    uint16_t region, patch_region;
} search;

static int area_free(const search *s, int x, int y) {
    int n = s->size;
    if (w2_big_hall) {
        if (x) x--;
        if (y) y--;
        n += 2;
    }
    if (x + n >= w2_map_size || y + n >= w2_map_size) return 0;
    for (int dy = 0; dy < n; dy++)
        for (int dx = 0; dx < n; dx++)
            if (w2_squares[(y + dy) * w2_map_size + x + dx] & s->mask) return 0;
    return 1;
}

static int touches_patch(const search *s, int x, int y) {
    int n = s->size;
    if (x + n >= w2_map_size || y + n >= w2_map_size) return 0;
    for (int dy = 0; dy < n; dy++)
        for (int dx = 0; dx < n; dx++)
            if (w2_regions[(y + dy) * w2_map_size + x + dx] == s->patch_region) return 1;
    return 0;
}

enum { RING_NONE, RING_OFF_ISLAND, RING_FOUND };
static const int8_t side_x[4] = {1, 0, -1, 0}, side_y[4] = {0, 1, 0, -1};

static int ring(const search *s, int x, int y, int len, w2_point *at) {
    int touched = 0;
    for (int d = 0; d < 4; d++) {
        for (int i = 0; i < len; i += s->step, x += side_x[d] * s->step, y += side_y[d] * s->step) {
            if (!in_map(x, y) || w2_regions[y * w2_map_size + x] != s->region) continue;
            touched = 1;
            if (!area_free(s, x, y)) continue;
            if (w2_build_check(s->worker, x, y, s->type, NULL)) continue;
            if ((s->type & ~1) == 72 && !touches_patch(s, x, y)) continue;
            at->x = (int16_t)x, at->y = (int16_t)y;
            return RING_FOUND;
        }
        x -= side_x[d] * s->step, y -= side_y[d] * s->step;
    }
    return touched ? RING_NONE : RING_OFF_ISLAND;
}

static int search_from(const search *s, w2_point base, w2_point *at) {
    int x = base.x, y = base.y, w = w2_map_size;
    int lmax = w - x;
    if (x > lmax) lmax = x;
    if (w - y > lmax) lmax = w - y;
    if (y > lmax) lmax = y;
    lmax = (uint8_t)(lmax - 1);
    for (int len = 3 * s->step; len < lmax; len += 2 * s->step) {
        x -= s->step, y -= s->step;
        int r = ring(s, x, y, len, at);
        if (r == RING_FOUND) return 1;
        if (r == RING_OFF_ISLAND) return 0;
    }
    return 0;
}

static search setup(const w2_unit *worker, int type, int step) {
    search s = {worker, type, w2_size[type].x, step, 0, region_of(worker->at), 0};
    s.mask = (w2_type_flags[type] & TFB_SHORE_BUILDING)
                 ? (SQB_BUILDING | SQB_MAN | SQB_UNBUILDABLE | SQB_LAND | SQB_AI_RESERVED)
                 : (SQB_BLOCKS_LAND | SQB_UNBUILDABLE | SQB_AI_RESERVED);
    return s;
}

static w2_point home_or_self(const w2_unit *worker) {
    w2_unit *h = w2_find_home(worker);
    return h ? h->at : worker->at;
}

int w2_find_site(const w2_unit *worker, w2_point *at, int type) {
    search s;
    switch (site_kind(type)) {
    case SITE_FARM: s = setup(worker, type, 2); return search_from(&s, home_or_self(worker), at);
    case SITE_BUILDING: s = setup(worker, type, 6); return search_from(&s, home_or_self(worker), at);
    case SITE_SHORE:
        if (!w2_cnt_shipyards[worker->owner]) return 0;
        s = setup(worker, type, 1);
        return search_from(&s, home_or_self(worker), at);
    case SITE_SHIPYARD: {
        w2_point base = home_or_self(worker);
        w2_unit *patch = NULL;
        for (w2_unit *u = w2_unit_list[W2_NEUTRAL_SLOT]; u; u = u->next) {
            if (!(u->sflags & SFB_COMPLETED) || !(w2_type_flags[u->type] & TFB_OIL_PATCH)) continue;
            if (!patch || w2_unit_dist(worker->at, patch) >= w2_unit_dist(worker->at, u)) patch = u;
        }
        if (!patch) return 0;
        s = setup(worker, type, 1);
        s.patch_region = region_of(patch->at);
        return search_from(&s, base, at);
    }
    case SITE_HALL: {
        w2_unit *mine = NULL;
        unsigned best = 0xFFFF;
        for (w2_unit *u = w2_unit_list[W2_NEUTRAL_SLOT]; u; u = u->next) {
            if (u->type != TYPE_GOLD_MINE || !u->task.bldg.gold || region_of(u->at) != region_of(worker->at)) continue;
            unsigned d = cell_dist(u->at, worker->at);
            if (d < best) best = d, mine = u;
        }
        s = setup(worker, type, 1);
        return search_from(&s, mine ? mine->at : worker->at, at);
    }
    default: return 0;
    }
}

/* a visible town hall on the ground unit map in the 13 × 13 box from (x − 5, y − 5) */
static int hall_near(w2_point p) {
    for (int y = p.y - 5; y < p.y + 8; y++)
        for (int x = p.x - 5; x < p.x + 8; x++) {
            if (!in_map(x, y)) continue;
            const w2_unit *u = w2_ground_units[y * w2_map_size + x];
            if (u && !(u->sflags & SFB_HIDDEN) && is_hall(u)) return 1;
        }
    return 0;
}

int w2_find_new_hall_site(const w2_unit *worker, w2_point *at, int type) {
    w2_unit *best = NULL;
    unsigned best_d = 0xFFFF;
    for (w2_unit *m = w2_unit_list[W2_NEUTRAL_SLOT]; m; m = m->next) {
        if (m->type != TYPE_GOLD_MINE || m->task.bldg.gold < 50 || hall_near(m->at)) continue;
        search s = setup(worker, type, 1);
        if (!search_from(&s, m->at, at)) continue;
        unsigned d = w2_unit_dist(*at, m);
        if (d > 10) continue;
        if (d < best_d) best_d = d, best = m;
    }
    if (!best) return 0;
    search s = setup(worker, type, 1);
    return search_from(&s, best->at, at);
}

/* ---- reservations ---- */

void w2_ground_mark(int x, int y, int size) {
    int w = size, h = size, stride = w2_map_size - size;
    if (x + w >= w2_map_size) w = w2_map_size - x - 1;
    if (y + h >= w2_map_size) h = w2_map_size - y - 1;
    uint16_t *sq = w2_squares + y * w2_map_size + x;
    for (int r = 0; r < h; r++, sq += w + stride)
        for (int c = 0; c < w; c++) sq[c] |= SQB_AI_RESERVED;
}

void w2_reserve_around(const w2_unit *b) {
    switch (b->type & ~1) {
    case 60: case 62: case 66: case 68: case 70: case 74: case 76: case 80: case 82: case 88: case 90: {
        int x = b->at.x - 1, y = b->at.y - 1;
        w2_ground_mark(x < 0 ? 0 : x, y < 0 ? 0 : y, w2_size[b->type].x + 2);
        break;
    }
    case 72: case 78: case 84: {
        int x = b->at.x - 6, y = b->at.y - 6, w = 13, h = 13;
        if (x < 0) w += x, x = 0;
        if (y < 0) h += y, y = 0;
        if (x + w >= w2_map_size) w = w2_map_size - x - 1;
        if (y + h >= w2_map_size) h = w2_map_size - y - 1;
        for (int r = 0; r < h; r++)
            for (int c = 0; c < w; c++) {
                uint16_t *sq = &w2_squares[(y + r) * w2_map_size + x + c];
                if (*sq & SQB_SHORE) *sq |= SQB_AI_RESERVED;
            }
        break;
    }
    default: break;
    }
}
