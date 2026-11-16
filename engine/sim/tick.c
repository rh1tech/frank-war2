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

/* frank-war2 engine: the order of one tick, the mask counter and the minimap
 * timer. */
#include "tick.h"
#include "aiplan.h"
#include "fog.h"
#include "hooks.h"
#include "ids.h"
#include "sight.h"
#include "tables.h"
#include "unitpass.h"
#include "victory.h"
#include "world.h"

#include <stddef.h>

#define MASK_PERIOD 100
#define MINIMAP_PERIOD 32
#define CRITTER 57

int w2_mask_counter;
uint16_t w2_minimap_timer;

void w2_tick(void) {
    w2_auto_build_poll();
    w2_visibility_pass();
    w2_ai_strategy_pass();
    if (!w2_mask_counter--) w2_mask_counter = MASK_PERIOD;
    if (!w2_mask_counter) w2_fog_reset();
    w2_run_units(w2_mask_counter == 0);
    w2_masked_pass();
    w2_display_masks();
    w2_minimap_update();
    w2_victory_step();
}

void w2_minimap_reset(void) { w2_minimap_timer = MINIMAP_PERIOD; }
void w2_minimap_force(void) { w2_minimap_timer = 1; }

int w2_minimap_due(int scrolled) {
    if (--w2_minimap_timer && !scrolled) return 0;
    if (!w2_minimap_timer) w2_minimap_timer = MINIMAP_PERIOD;
    return 1;
}

/* whether the minimap draws u */
static int drawn(const w2_unit *u) {
    if (u->sflags & (SFB_NEAR_DEAD | SFB_HIDDEN)) return 0;
    if (w2_type_flags[u->type] & TFB_BUILDING) {
        if (!(w2_cheats & CHEATB_SHOW_MAP) && u->task.bldg.fog_frame == 0xFF) return 0;
    } else if (u->masked & (1u << w2_local_slot)) {
        return 0;
    }
    return (u->seen_by & (1u << w2_local_slot)) != 0;
}

void w2_minimap_drawn(void) {
    if (w2_minimap_timer != MINIMAP_PERIOD) return;
    for (int p = W2_PLAYER_SLOTS - 1; p >= 0; p--)
        for (w2_unit *u = w2_unit_list[p]; u; u = u->next)
            if (drawn(u) && u->type != TYPE_OIL_PATCH && u->type != CRITTER) u->sflags &= (uint16_t)~SFB_UNDER_ATTACK;
}
