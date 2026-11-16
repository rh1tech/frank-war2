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

/* frank-war2 engine: drop-offs and the computer's ground reservations
 *. */
#include "dropoff.h"
#include "facing.h"
#include "footprint.h"
#include "ids.h"
#include "map.h"
#include "sites.h"
#include "tables.h"
#include "world.h"

#include <stddef.h>

#define TF_ACCEPTS_GOLD 0x00001000u
#define TF_ACCEPTS_LUMBER 0x00040000u
#define TF_ACCEPTS_OIL 0x01000000u
#define MAN_LUMBER 0x40

static int has(const w2_unit *u, uint32_t f) { return (w2_type_flags[u->type] & f) != 0; }
static uint16_t region_at(w2_point p) { return w2_regions[p.y * w2_map_size + p.x]; }

w2_unit *w2_nearer(const w2_unit *from, w2_unit *a, w2_unit *b) {
    if (!a) return b;
    if (!b) return a;
    return w2_unit_dist(from->at, a) >= w2_unit_dist(from->at, b) ? b : a;
}

int w2_same_island(const w2_unit *a, const w2_unit *b) { return region_at(a->at) == region_at(b->at); }

int w2_accepts_cargo(const w2_unit *b, const w2_unit *worker) {
    if (!(b->sflags & SFB_COMPLETED) || b->owner != worker->owner || !w2_same_island(worker, b)) return 0;
    if (has(b, TF_ACCEPTS_GOLD)) return 1;
    return (worker->role.man.flags & MAN_LUMBER) && has(b, TF_ACCEPTS_LUMBER);
}

w2_unit *w2_dropoff(const w2_unit *u) {
    w2_unit *best = NULL;
    int ship = has(u, TFB_SHIP);
    uint16_t sea = region_at(u->at);
    for (w2_unit *b = w2_unit_list[u->owner]; b; b = b->next) {
        int ok = ship ? (b->sflags & SFB_COMPLETED) && has(b, TF_ACCEPTS_OIL) && w2_on_region(b, sea)
                      : w2_accepts_cargo(b, u);
        if (ok) best = w2_nearer(u, best, b);
    }
    return best;
}

void w2_reserve_site(w2_point at, int type) {
    int s = w2_size[type].x;
    if ((type & ~1) == 58) { /* farms */
        w2_ground_mark(at.x, at.y, s);
        return;
    }
    w2_ground_mark(at.x > 0 ? at.x - 1 : 0, at.y > 0 ? at.y - 1 : 0, s + 2);
}

void w2_release_site(w2_point at, int type) {
    int s = w2_size[type].x;
    for (int dy = 0; dy < s; dy++)
        for (int dx = 0; dx < s; dx++) w2_squares[(at.y + dy) * w2_map_size + at.x + dx] &= (uint16_t)~SQB_AI_RESERVED;
}

void w2_reserve_mine_path(const w2_unit *worker, const w2_unit *mine) {
    const w2_unit *from = w2_dropoff(worker);
    if (!from) return;
    w2_line line = {0, 0, 0, 0};
    w2_line_start(&line, from->at, mine->at);
    int x = from->at.x, y = from->at.y;
    while (x != mine->at.x && y != mine->at.y) {
        int16_t sx, sy;
        w2_line_step(&line, &sx, &sy);
        x += sx, y += sy;
        w2_squares[y * w2_map_size + x] |= SQB_AI_RESERVED;
    }
}
