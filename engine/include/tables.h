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

/* frank-war2 engine: the unit and upgrade tables. One array per field, indexed by unit type (or sprite group,
 * or upgrade).
 * the field list follows the data */
#ifndef W2_TABLES_H
#define W2_TABLES_H

#include <stddef.h>
#include <stdint.h>
#include "state.h"

#define W2_UNIT_TYPES 110
#define W2_SPRITE_GROUPS 127
#define W2_MOBILE_TYPES 58
#define W2_UPGRADES 52

#define W2_UNIT_TABLE_ID 1279    /* the extended table every map load uses */
#define W2_UPGRADE_TABLE_ID 1001

/* unit table */
extern uint16_t w2_build_group[W2_UNIT_TYPES]; /* sprite group while being built (110..126) */
extern uint16_t w2_groups_any[W2_SPRITE_GROUPS];
extern uint16_t w2_groups_forest[W2_SPRITE_GROUPS];
extern uint16_t w2_groups_winter[W2_SPRITE_GROUPS];
extern uint16_t w2_groups_waste[W2_SPRITE_GROUPS];
extern uint32_t w2_sight[W2_UNIT_TYPES]; /* 0..9 */
extern uint16_t w2_hp[W2_UNIT_TYPES];
extern uint8_t w2_has_mana[W2_UNIT_TYPES];
extern uint8_t w2_build_time[W2_UNIT_TYPES];
extern uint8_t w2_gold10[W2_UNIT_TYPES];
extern uint8_t w2_lumber10[W2_UNIT_TYPES];
extern uint8_t w2_oil10[W2_UNIT_TYPES];
extern w2_point w2_size[W2_UNIT_TYPES];
extern w2_point w2_box[W2_UNIT_TYPES];
extern uint8_t w2_range[W2_UNIT_TYPES];
extern uint8_t w2_ai_react[W2_UNIT_TYPES];
extern uint8_t w2_react[W2_UNIT_TYPES];
extern uint8_t w2_armor[W2_UNIT_TYPES];
extern uint8_t w2_multisel[W2_UNIT_TYPES];
extern uint8_t w2_kill_pri[W2_UNIT_TYPES];
extern uint8_t w2_damage[W2_UNIT_TYPES];
extern uint8_t w2_pierce[W2_UNIT_TYPES];
extern uint8_t w2_atk_upg[W2_UNIT_TYPES];
extern uint8_t w2_arm_upg[W2_UNIT_TYPES];
extern uint8_t w2_missile_kind[W2_UNIT_TYPES];
extern uint8_t w2_move_class[W2_UNIT_TYPES];
extern uint8_t w2_decay[W2_UNIT_TYPES];
extern uint8_t w2_repair_pri[W2_UNIT_TYPES];
extern uint8_t w2_rclick[W2_MOBILE_TYPES];
extern uint16_t w2_score[W2_UNIT_TYPES];
extern uint8_t w2_targets[W2_UNIT_TYPES];
extern uint32_t w2_type_flags[W2_UNIT_TYPES];
extern uint16_t w2_groups_swamp[W2_SPRITE_GROUPS];
extern uint16_t w2_group_file[W2_SPRITE_GROUPS];

/* upgrade table */
extern uint8_t w2_up_time[W2_UPGRADES];
extern uint16_t w2_up_gold[W2_UPGRADES];
extern uint16_t w2_up_lumber[W2_UPGRADES];
extern uint16_t w2_up_oil[W2_UPGRADES];
extern uint16_t w2_up_icon[W2_UPGRADES];
extern uint16_t w2_up_line[W2_UPGRADES];
extern uint32_t w2_up_bit[W2_UPGRADES];

/* Set the unit table from a whole table entry (from_map 0) or from a PUD's UDTA
 * data after its flag (from_map 1: the group-id arrays keep their values), then
 * adjust the construction groups. -1 if the data is too short. */
int w2_units_load(const uint8_t *data, size_t len, int from_map);
/* Set the upgrade table (the entry, or a UGRD section's data after its flag). */
int w2_upgrades_load(const uint8_t *data, size_t len);

#endif
