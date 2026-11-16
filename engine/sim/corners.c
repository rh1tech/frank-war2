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

/* frank-war2 engine: target points and building corners. */
#include "corners.h"
#include "ids.h"
#include "map.h"
#include "tables.h"

static uint16_t region(int x, int y) { return w2_regions[y * w2_map_size + x]; }

/* rule 3, one axis: x0, x0 + w - 1 or the middle, by the unit's coordinate u */
static int16_t nearest(int u, int x0, int w) {
    if (u <= x0) return (int16_t)x0;
    if (u >= x0 + w - 1) return (int16_t)(x0 + w - 1);
    return (int16_t)(x0 + w / 2);
}

static void nearest_corner(const w2_unit *u, w2_point *p, int type) {
    p->x = nearest(u->at.x, p->x, w2_size[type].x);
    p->y = nearest(u->at.y, p->y, w2_size[type].y);
}

/* rule 2: a corner in the unit's region, starting with the given cell */
static int shore_corner(const w2_unit *u, w2_point *p, int type) {
    uint16_t own = region(u->at.x, u->at.y);
    if (own == region(p->x, p->y)) return 1;
    int w = w2_size[type].x, h = w2_size[type].y;
    const int dx[4] = {w - 1, w - 1, 0, 0}, dy[4] = {h - 1, 0, h - 1, 0};
    for (int k = 0; k < 4; k++) {
        int x = p->x + dx[k], y = p->y + dy[k];
        if (x < 0 || y < 0 || x >= w2_map_size || y >= w2_map_size) continue;
        if (region(x, y) == own) {
            p->x = (int16_t)x, p->y = (int16_t)y;
            return 1;
        }
    }
    return 0;
}

static void corner_of(const w2_unit *u, const w2_unit *b, w2_point *p) {
    int walker = !(w2_type_flags[u->type] & (TFB_SHIP | TFB_FLYER));
    if (walker && (w2_type_flags[b->type] & TFB_SHORE_BUILDING))
        shore_corner(u, p, b->type);
    else
        nearest_corner(u, p, b->type);
}

w2_point w2_target_point(const w2_unit *u) {
    w2_point p = u->task.target.goal;
    const w2_unit *b = u->task.target.goal_unit;
    if (!b || !(w2_type_flags[b->type] & TFB_BUILDING)) return p;
    p = b->at;
    corner_of(u, b, &p);
    return p;
}

void w2_corner_target(w2_unit *u) {
    const w2_unit *b = u->task.target.goal_unit;
    if (!b || !(w2_type_flags[b->type] & TFB_BUILDING)) return;
    corner_of(u, b, &u->task.target.goal);
}

int w2_entry_corner(const w2_unit *u, w2_point *at, int type) {
    if (w2_type_flags[type] & TFB_SHORE_BUILDING) return shore_corner(u, at, type);
    if (w2_type_flags[type] & TFB_OIL_PLATFORM) {
        at->x++, at->y++;
        return 1;
    }
    nearest_corner(u, at, type);
    return 1;
}
