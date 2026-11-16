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

/* frank-war2 engine: what the display update between two ticks changes in the
 * state: the buildings' seen marker, the missiles' "drawn" flag and the fires' position
 *. */
#include "shown.h"
#include "ids.h"
#include "map.h"
#include "prilist.h"
#include "tables.h"
#include "world.h"

#define MISSILE_FREE 0x01
#define MISSILE_HIDDEN 0x02
#define MISSILE_DRAWN 0x04
#define FIRST_SHOWN_MISSILE 2 /* slots 0 and 1, the building fires, are never touched */
#define BUFFER (W2_MAP_CAP * W2_MAP_CAP)


static void seen_markers(void) {
    for (int i = 0; i < w2_pri_count; i++) {
        w2_unit *u = w2_pri[i];
        if (!(w2_type_flags[u->type] & TFB_BUILDING) || (u->sflags & (SFB_DEAD | SFB_FREE | SFB_HIDDEN))) continue;
        if (u->masked) continue;
        u->task.bldg.fog_frame = u->anim.frame;
        u->task.bldg.fog_group = u->group;
    }
}

/* the all-players byte at an unclipped offset (the table) */
static uint8_t all_players_at(int offset) {
    if (offset >= 0 && offset < BUFFER) return w2_fog_all[offset];
    if (offset < 0) return w2_fog_grey[BUFFER + offset];
    return ((const uint8_t *)w2_squares)[offset - BUFFER];
}

static int in_sight(const w2_missile *m, uint8_t bit) {
    int mx = m->anim.pix.x >> 5, my = m->anim.pix.y >> 5; /* rounded toward minus infinity */
    for (int j = -1; j <= 1; j++)
        for (int i = -1; i <= 1; i++)
            if (!(all_players_at((my + j) * w2_map_size + mx + i) & bit)) return 1;
    return 0;
}


static void drawn_flags(void) {
    uint8_t bit = (uint8_t)(1u << w2_local_slot);
    for (int s = FIRST_SHOWN_MISSILE; s < W2_MISSILE_SLOTS; s++) {
        w2_missile *m = &w2_missiles[s];
        if (m->flags & (MISSILE_FREE | MISSILE_HIDDEN)) continue;
        if (in_sight(m, bit)) m->flags |= MISSILE_DRAWN;
        else m->flags &= (uint8_t)~MISSILE_DRAWN;
    }
}


static void fire_positions(void) {
    static const int8_t lift[5] = {0, 0, -24, -20, -26};
    uint8_t bit = (uint8_t)(1u << w2_local_slot);
    for (int i = w2_pri_count - 1; i >= 0; i--) {
        const w2_unit *u = w2_pri[i];
        if ((u->sflags & (SFB_DEAD | SFB_FREE | SFB_HIDDEN)) || (u->masked & bit) || !(u->seen_by & bit)) continue;
        if (!(w2_type_flags[u->type] & TFB_BUILDING) || !u->task.bldg.fire) continue;
        w2_missile *f = &w2_missiles[u->task.bldg.fire - 1];
        w2_point sz = w2_size[u->type];
        f->anim.pix.x = (int16_t)(u->anim.pix.x + 16 * sz.x);
        f->anim.pix.y = (int16_t)(u->anim.pix.y + 16 * sz.y + (sz.y >= 0 && sz.y < 5 ? lift[sz.y] : 0));
    }
}

void w2_shown_pass(void) {
    seen_markers();
    drawn_flags();
    fire_positions();
}
