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

/* frank-war2 engine: a new game, everything before tick 0, in order
 * (the starting values). The map
 * file and the interface's own set-up are hooks. */
#include "newgame.h"
#include "aiplan.h"
#include "aiwaves.h"
#include "anim.h"
#include "casting.h"
#include "cheats.h"
#include "counts.h"
#include "hooks.h"
#include "ids.h"
#include "map.h"
#include "mapload.h"
#include "missiles.h"
#include "players.h"
#include "prilist.h"
#include "setup.h"
#include "slots.h"
#include "terrain.h"
#include "tick.h"
#include "victory.h"
#include "world.h"

#include <string.h>

#define START_STOCK 1000
#define PERSISTENT_CHEATS (0x00002000u | 0x04000000u | 0x20000000u)
#define CH_SHOW_MAP 0x01u
#define HIDDEN 16 /* a mask value: fully hidden */
#define FACE_NONE 0xFF
#define MISSILE_FREE 0x01
#define FIRE_LIGHT 19
#define FIRE_HEAVY 20
#define MARKER 28
#define MARKER_ORDER 13
#define W2_MISSIONS 52
#define ALL_ALLOWED 0xFFFFFFFFu
#define STARTING_SPELLS (0x20u | 0x4000u) /* fireball, death coil */


static const uint32_t limits[W2_MISSIONS][3] = { /* units, spells, upgrades */
    {0x04030003, 0x00000000, 0x00000000}, {0x04030003, 0x00000000, 0x00000000},
    {0x04070013, 0x00000000, 0x00000001}, {0x04070013, 0x00000000, 0x00000001},
    {0x440700D3, 0x00000000, 0x00000003}, {0x440700D3, 0x00000000, 0x00000003},
    {0x466701D3, 0x00000000, 0x00000143}, {0x466701D3, 0x00000000, 0x00000143},
    {0x6EE709D7, 0x00000000, 0x00001157}, {0x6EE709D7, 0x00000000, 0x00001157},
    {0x6EEF09DF, 0x00000000, 0x000F317F}, {0x00000000, 0x00000000, 0x00000000},
    {0x6EEF0BDF, 0x00000000, 0x000F33FF}, {0x6EEF09DF, 0x00000000, 0x000F317F},
    {0x7FEF2BDF, 0x00100003, 0x000F33FF}, {0x6EEF0BDF, 0x00000000, 0x000F33FF},
    {0x00000000, 0x00100003, 0x00000000}, {0x7FEF2BDF, 0x00100C00, 0x000F33FF},
    {0x7FEF2BDF, 0x0010000B, 0x000F33FF}, {0x7FEF6BDF, 0x00140C00, 0x000F33FF},
    {0x7FFF6BFF, 0x0010005B, 0x000F33FF}, {0x7FFF6BFF, 0x00152C00, 0x000F33FF},
    {0x7FFF6FFF, 0x001000DB, 0x000F33FF}, {0x7FFF6FFF, 0x0015AC00, 0x000F33FF},
    {0x7FFFFFFF, 0x001003DB, 0x000F33FF}, {0x7FFFFFFF, 0x001FAC00, 0x000F33FF},
    {0x7FFFFFFF, 0x001003DB, 0x000F33FF}, {0x7FFFFFFF, 0x001FAC00, 0x000F33FF},
    {0x00000100, 0x001FFFFE, 0x000F3FFF}, {0x7FFF7FFF, 0x001FFFFF, 0x000F3FFF},
    {0x3FFF7FFF, 0x001FFFFF, 0x000F3FFF}, {0x7FFF7FFF, 0x001FFFFF, 0x000F3FFF},
    {0x7FFFFFFF, 0x001FFFFF, 0x000F3FFF}, {0x7FFF7FFF, 0x001FFFFF, 0x000F3FFF},
    {0x7FFFFFFF, 0x001FFFFF, 0x000F3FFF}, {0x7FFF7FFF, 0x001FFFFF, 0x000F3FFF},
    {0x7FFF7FFF, 0x001FFFFF, 0x000F3FFF}, {0x7FFF3FFF, 0x001FFFFF, 0x000F3FFF},
    {0x7FFFFFFF, 0x001FFFFF, 0x000F3FFF}, {0x7FFFFFFF, 0x001FFFFF, 0x000F3FFF},
    {0x444500C2, 0x001FFEFE, 0x000E3FFF}, {0x7FFFFFFF, 0x001FFFFF, 0x000F3FFF},
    {0x7FFFFFFF, 0x001FFFFF, 0x000F3FFF}, {0x7FFFFFFF, 0x001FFFFF, 0x000F3FFF},
    {0x7FFFFFFF, 0x001FFFFF, 0x000F3FFF}, {0x7FFFF91F, 0x001C7FFF, 0x000F3C3F},
    {0x7FFFFFFF, 0x001FFFFF, 0x000F3FFF}, {0x7FFFFFFF, 0x001FFFFF, 0x000F3FFF},
    {0x7FFFFBFF, 0x001FFFFF, 0x000F3FFF}, {0x7FFFFFFF, 0x001FFFFF, 0x000F3FFF},
    {0x7FFFFFFF, 0x001FFFFF, 0x000F3FFF}, {0x7FFFFFFF, 0x001FFFFF, 0x000F3FFF},
};

uint8_t w2_map_loading;

int w2_in_setup(void) { return w2_map_loading; }


static void reset_players(void) {
    uint8_t *const levels[] = {w2_lvl_arrows,     w2_lvl_swords,    w2_lvl_shields,  w2_lvl_boat_attack,
                               w2_lvl_boat_armor, w2_lvl_boat_speed, w2_lvl_catapult, w2_lvl_ranger,
                               w2_lvl_longbow,    w2_lvl_scouts,    w2_lvl_marks};
    for (int p = 0; p < W2_PLAYER_SLOTS; p++) {
        w2_gold[p] = w2_lumber[p] = w2_oil[p] = START_STOCK;
        for (size_t i = 0; i < sizeof levels / sizeof *levels; i++) levels[i][p] = 0;
        w2_rescued[p] = w2_captured[p] = 0;
        w2_player_score[p] = 0;
    }
    w2_runes_clear();
    w2_victory_choose(w2_mission_index());
}

/* before PUD pass 1 */
static void campaign_limits(int mission) {
    for (int p = 0; p < W2_PLAYER_SLOTS; p++) {
        int c = mission >= 0 && mission < W2_MISSIONS;
        w2_allowed_units[p] = c ? limits[mission][0] : ALL_ALLOWED;
        w2_spells_allowed[p] = c ? limits[mission][1] : ALL_ALLOWED;
        w2_tech_allowed[p] = c ? limits[mission][2] : ALL_ALLOWED;
        w2_spells_known[p] = STARTING_SPELLS;
        w2_spells_researching[p] = w2_tech_researching[p] = 0;
    }
}

/* the map arrays, the unit and missile records */
static void clear_buffers(int revealed) {
    const size_t cells = (size_t)W2_MAP_CAP * W2_MAP_CAP;
    memset(w2_cells, 0, cells * sizeof *w2_cells);
    memset(w2_squares, 0, cells * sizeof *w2_squares);
    memset(w2_regions, 0, cells * sizeof *w2_regions);
    memset(w2_ground_units, 0, cells * sizeof *w2_ground_units);
    memset(w2_air_units, 0, cells * sizeof *w2_air_units);
    memset(w2_fog_grey, HIDDEN, cells);
    memset(w2_fog_local, revealed ? 0 : HIDDEN, cells);
    memset(w2_fog_all, revealed ? 0 : 0xFF, cells);
    memset(w2_trav, FACE_NONE, cells);
    memset(w2_units, 0, W2_UNIT_SLOTS * sizeof *w2_units);
    memset(w2_missiles, 0, W2_MISSILE_SLOTS * sizeof *w2_missiles);
}


static void clear_counts(void) {
    w2_counts_reset();
    for (int p = 0; p < W2_PLAYER_SLOTS; p++) {
        w2_gathered_gold[p] = w2_gathered_lumber[p] = w2_gathered_oil[p] = 0;
        w2_kills_men[p] = w2_kills_buildings[p] = 0;
    }
}


static void reset_slots(void) {
    w2_slots_init();
    for (int i = 0; i < W2_MISSILE_SLOTS; i++) w2_missiles[i].flags = MISSILE_FREE;
    w2_building_fire(FIRE_LIGHT);
    w2_building_fire(FIRE_HEAVY);
    w2_missile *marker = w2_effect_at(0, 0, MARKER);
    if (marker) marker->order = MARKER_ORDER;
    w2_pri_clear();
}

int w2_new_game(void) {
    int demo = w2_demo_mode();
    w2_map_loading = 1;
    reset_players();
    w2_game_reset_shown();
    campaign_limits(w2_mission_index());
    if (w2_load_map_header()) return -1;
    w2_cheats &= PERSISTENT_CHEATS;
    if (demo) w2_cheats |= CH_SHOW_MAP;
    w2_setup_players();
    w2_era = (uint8_t)w2_map_era();
    if (w2_terrain_load(w2_era)) return -1;
    clear_buffers(demo);
    w2_display_start();
    clear_counts();
    w2_ai_start();
    if (w2_anim_load()) return -1;
    reset_slots();
    w2_units_shown_reset();
    w2_ai_mark_existing(); /* no unit exists yet */
    if (w2_load_map_body()) return -1;
    w2_settle_rescue_owners();
    w2_victory_setup();
    w2_minimap_reset();
    w2_ai_strategy_init();
    w2_interface_start();  /* the view, song, sounds, panels, auto-build, fonts (steps 12-16) */
    w2_map_loading = 0;
    return 0;
}
