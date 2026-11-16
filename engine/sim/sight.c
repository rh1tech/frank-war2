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

/* frank-war2 engine: the visibility mask, recomputed at the start of each
 * tick, and the masked byte, recomputed after the unit updates
 * ("show map"). */
#include "sight.h"
#include "ids.h"
#include "map.h"
#include "tables.h"
#include "world.h"

#include <stddef.h>

#define TFB_SEES_SUBS 0x00000080u
#define SUB_SIGHT 6
#define NET_PLAYERS 8

static int gone(const w2_unit *u) { return (u->sflags & (SFB_NEAR_DEAD | SFB_HIDDEN)) != 0; }

static int spots(const w2_unit *watcher, const w2_unit *sub) {
    int dx = watcher->at.x - sub->at.x, dy = watcher->at.y - sub->at.y;
    return !gone(watcher) && (w2_type_flags[watcher->type] & TFB_SEES_SUBS) && dx >= -SUB_SIGHT && dx <= SUB_SIGHT &&
           dy >= -SUB_SIGHT && dy <= SUB_SIGHT;
}

static uint8_t sub_seen_by(const w2_unit *sub) {
    uint8_t seen = 0;
    for (int p = 0; p < NET_PLAYERS; p++) {
        int sees = p == sub->owner;
        for (const w2_unit *w = w2_unit_list[p]; w && !sees; w = w->next) sees = spots(w, sub);
        if (sees) seen |= (uint8_t)(1u << p);
    }
    return seen;
}

void w2_visibility_pass(void) {
    for (int i = 0; i < W2_UNIT_SLOTS; i++) {
        w2_unit *u = &w2_units[i];
        if (gone(u)) u->seen_by = 0xFF;
        else if (u->invis_time) u->seen_by = (uint8_t)(u->owner < 8 ? 1u << u->owner : 0);
        else if (!(w2_type_flags[u->type] & TFB_SUB)) u->seen_by = 0xFF;
        else u->seen_by = sub_seen_by(u);
    }
}

void w2_mask_unit(w2_unit *u) {
    uint8_t me = (uint8_t)(1u << w2_local_slot);
    u->masked = me;
    if (u->sflags & (SFB_DEAD | SFB_FREE | SFB_HIDDEN)) return;
    int x0 = u->anim.pix.x >> 5, y0 = u->anim.pix.y >> 5;
    for (int y = y0; y < y0 + w2_size[u->type].y; y++)
        for (int x = x0; x < x0 + w2_size[u->type].x; x++)
            if (!(w2_fog_all[y * w2_map_size + x] & me)) {
                u->masked = 0;
                return;
            }
}

void w2_masked_pass(void) {
    for (int i = 0; i < W2_UNIT_SLOTS; i++) {
        if (w2_cheats & CHEATB_SHOW_MAP) w2_units[i].masked = 0;
        else w2_mask_unit(&w2_units[i]);
    }
}
