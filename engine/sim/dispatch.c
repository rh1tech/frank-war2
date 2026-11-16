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

/* frank-war2 engine: the order table's two routine columns: the action run
 * when a target is given and the handler run at a script end
 *. */
#include "dispatch.h"
#include "actions.h"
#include "casting.h"
#include "fight.h"
#include "handlers.h"
#include "harvest.h"
#include "movestep.h"
#include "orders.h"
#include "training.h"

#include <stddef.h>

static int finished(w2_unit *u) {
    (void)u;
    return 1;
}

/* orders that never run (attack, demolish, area heal, leave transport, wait convert, none) */
static int never(w2_unit *u) { return finished(u); }

typedef int (*w2_handler)(w2_unit *u);

static const struct {
    w2_action act;
    w2_handler run;
} column[W2_ORDERS] = {
    /*  0 */ {NULL, w2_dead_handler},
    /*  1 */ {NULL, w2_die_handler},
    /*  2 */ {w2_act_guard, w2_attack_handler},
    /*  3 */ {w2_act_move, w2_arrival_handler},
    /*  4 */ {w2_act_patrol_move, w2_arrival_handler},
    /*  5 */ {w2_act_patrol, w2_patrol_handler},
    /*  6 */ {w2_act_follow, w2_follow_handler},
    /*  7 */ {NULL, w2_follow_guard_handler},
    /*  8 */ {w2_act_attack, never},
    /*  9 */ {w2_act_attack_target, w2_attack_handler},
    /* 10 */ {w2_act_attack_area, w2_arrival_handler},
    /* 11 */ {w2_act_attack_wall, w2_attack_handler},
    /* 12 */ {w2_act_defend, w2_attack_handler},
    /* 13 */ {w2_act_stand_ground, w2_attack_handler},
    /* 14 */ {w2_act_stand_attack, w2_tower_handler},
    /* 15 */ {w2_act_stand_ground, w2_attack_handler},
    /* 16 */ {w2_act_defend_stopped, w2_attack_handler},
    /* 17 */ {w2_act_attack_ground, w2_attack_handler},
    /* 18 */ {NULL, w2_ground_move_handler},
    /* 19 */ {w2_act_demolish, never},
    /* 20 */ {NULL, w2_demolish_handler},
    /* 21 */ {NULL, w2_demolish_handler},
    /* 22 */ {NULL, w2_builder_handler},
    /* 23 */ {w2_act_harvest, w2_harvest_handler},
    /* 24 */ {w2_act_return, w2_return_handler},
    /* 25 */ {NULL, w2_enter_handler},
    /* 26 */ {NULL, w2_leave_handler},
    /* 27 */ {w2_act_repair, w2_repair_handler},
    /* 28 */ {NULL, w2_create_building_handler},
    /* 29 */ {w2_act_unload_all, w2_unload_all_handler},
    /* 30 */ {NULL, w2_dock_handler},
    /* 31 */ {NULL, w2_undock_handler},
    /* 32 */ {NULL, w2_idle_handler},
    /* 33 */ {NULL, w2_building_wait_handler},
    /* 34 */ {NULL, w2_enter_transport_handler},
    /* 35 */ {NULL, never},
    /* 36 */ {NULL, w2_idle_handler},
    /* 37 */ {NULL, w2_training_handler},
    /* 38 vision */ {w2_act_spell, w2_spell_area_handler},
    /* 39 heal */ {w2_act_spell, w2_spell_living_handler},
    /* 40 area heal */ {w2_act_spell, never},
    /* 41 exorcism */ {w2_act_spell, w2_spell_area_handler},
    /* 42 flame shield */ {w2_act_spell, w2_spell_unit_handler},
    /* 43 fireball */ {w2_act_spell, w2_spell_area_handler},
    /* 44 slow */ {w2_act_spell, w2_spell_unit_handler},
    /* 45 invisibility */ {w2_act_spell, w2_spell_unit_handler},
    /* 46 polymorph */ {w2_act_spell, w2_spell_living_handler},
    /* 47 blizzard */ {w2_act_spell, w2_spell_area_handler},
    /* 48 eye */ {w2_act_spell, w2_idle_handler},
    /* 49 bloodlust */ {w2_act_spell, w2_spell_living_handler},
    /* 50 raise dead */ {w2_act_spell, w2_spell_area_handler},
    /* 51 death coil */ {w2_act_spell, w2_spell_area_handler},
    /* 52 whirlwind */ {w2_act_spell, w2_spell_area_handler},
    /* 53 haste */ {w2_act_spell, w2_spell_unit_handler},
    /* 54 unholy armour */ {w2_act_spell, w2_spell_unit_handler},
    /* 55 runes */ {w2_act_spell, w2_spell_area_handler},
    /* 56 death and decay */ {w2_act_spell, w2_spell_area_handler},
    /* 57 */ {NULL, finished},
    /* 58 */ {NULL, never},
    /* 59 */ {NULL, w2_circle_handler},
    /* 60 */ {NULL, never},
};

w2_action w2_order_action(int order) { return column[order].act; }

int w2_order_handler(w2_unit *u) { return column[u->order].run(u); }
