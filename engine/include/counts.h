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

/* frank-war2 engine: the per-player counters. */
#ifndef W2_COUNTS_H
#define W2_COUNTS_H

#include <stdint.h>
#include "state.h"

#define W2_CNT_SLOTS 16

/* the own counter of each type */
extern uint16_t w2_cnt_footmen[W2_CNT_SLOTS];
extern uint16_t w2_cnt_workers[W2_CNT_SLOTS];
extern uint16_t w2_cnt_catapults[W2_CNT_SLOTS];
extern uint16_t w2_cnt_knights[W2_CNT_SLOTS];
extern uint16_t w2_cnt_archers[W2_CNT_SLOTS];
extern uint16_t w2_cnt_casters[W2_CNT_SLOTS];
extern uint16_t w2_cnt_demolition[W2_CNT_SLOTS];
extern uint16_t w2_cnt_rangers[W2_CNT_SLOTS];
extern uint16_t w2_cnt_tankers[W2_CNT_SLOTS];
extern uint16_t w2_cnt_transports[W2_CNT_SLOTS];
extern uint16_t w2_cnt_destroyers[W2_CNT_SLOTS];
extern uint16_t w2_cnt_battleships[W2_CNT_SLOTS];
extern uint16_t w2_cnt_submarines[W2_CNT_SLOTS];
extern uint16_t w2_cnt_flyers[W2_CNT_SLOTS];
extern uint16_t w2_cnt_dragons[W2_CNT_SLOTS];
extern uint16_t w2_cnt_monsters[W2_CNT_SLOTS];
extern uint16_t w2_cnt_farms[W2_CNT_SLOTS];
extern uint16_t w2_cnt_barracks[W2_CNT_SLOTS];
extern uint16_t w2_cnt_churches[W2_CNT_SLOTS];
extern uint16_t w2_cnt_towers[W2_CNT_SLOTS];
extern uint16_t w2_cnt_stables[W2_CNT_SLOTS];
extern uint16_t w2_cnt_inventors[W2_CNT_SLOTS];
extern uint16_t w2_cnt_aviaries[W2_CNT_SLOTS];
extern uint16_t w2_cnt_shipyards[W2_CNT_SLOTS];
extern uint16_t w2_cnt_halls[W2_CNT_SLOTS];
extern uint16_t w2_cnt_mills[W2_CNT_SLOTS];
extern uint16_t w2_cnt_foundries[W2_CNT_SLOTS];
extern uint16_t w2_cnt_smithies[W2_CNT_SLOTS];
extern uint16_t w2_cnt_refineries[W2_CNT_SLOTS];
extern uint16_t w2_cnt_platforms[W2_CNT_SLOTS];
extern uint16_t w2_cnt_keeps[W2_CNT_SLOTS];
extern uint16_t w2_cnt_castles[W2_CNT_SLOTS];
extern uint16_t w2_cnt_portals[W2_CNT_SLOTS];
extern uint16_t w2_cnt_runestones[W2_CNT_SLOTS];
/* the AI's per-type counters */
extern uint16_t w2_ai_footmen[W2_CNT_SLOTS];
extern uint16_t w2_ai_catapults[W2_CNT_SLOTS];
extern uint16_t w2_ai_knights[W2_CNT_SLOTS];
extern uint16_t w2_ai_archers[W2_CNT_SLOTS];
extern uint16_t w2_ai_mages[W2_CNT_SLOTS];
extern uint16_t w2_ai_demolition[W2_CNT_SLOTS];
extern uint16_t w2_ai_transports[W2_CNT_SLOTS];
extern uint16_t w2_ai_destroyers[W2_CNT_SLOTS];
extern uint16_t w2_ai_battleships[W2_CNT_SLOTS];
extern uint16_t w2_ai_submarines[W2_CNT_SLOTS];
extern uint16_t w2_ai_flyers[W2_CNT_SLOTS];
extern uint16_t w2_ai_dragons[W2_CNT_SLOTS];
/* totals, food, statistics, the AI's land/sea/air counters */
extern uint16_t w2_cnt_total_men[W2_CNT_SLOTS];
extern uint16_t w2_cnt_total_bldgs[W2_CNT_SLOTS];
extern uint16_t w2_cnt_complete_bldgs[W2_CNT_SLOTS];
extern uint16_t w2_cnt_factories[W2_CNT_SLOTS];
extern uint16_t w2_cnt_food[W2_CNT_SLOTS];
extern uint16_t w2_cnt_bldgs_in_progress[W2_CNT_SLOTS];
extern uint16_t w2_cnt_men_in_progress[W2_CNT_SLOTS];
extern uint16_t w2_cnt_dead_men[W2_CNT_SLOTS];
extern uint16_t w2_cnt_dead_bldgs[W2_CNT_SLOTS];
extern uint16_t w2_cnt_ai_land[W2_CNT_SLOTS];
extern uint16_t w2_cnt_ai_sea[W2_CNT_SLOTS];
extern uint16_t w2_cnt_ai_air[W2_CNT_SLOTS];
extern uint16_t w2_rescue_total, w2_rescue_npcs;

void w2_counts_reset(void);
/* add a unit to / remove it from the counters */
void w2_count_add(const w2_unit *u);
void w2_count_remove(const w2_unit *u);
/* the AI part alone, +1 or -1 */
void w2_count_ai(const w2_unit *u, int d);
/* the rescue part alone, +1 or -1 */
void w2_count_rescue(const w2_unit *u, int d);

#endif
