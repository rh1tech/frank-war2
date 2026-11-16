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

/* frank-war2 engine: the unit and upgrade tables. */
#include "tables.h"

uint16_t w2_build_group[W2_UNIT_TYPES];
uint16_t w2_groups_any[W2_SPRITE_GROUPS];
uint16_t w2_groups_forest[W2_SPRITE_GROUPS];
uint16_t w2_groups_winter[W2_SPRITE_GROUPS];
uint16_t w2_groups_waste[W2_SPRITE_GROUPS];
uint32_t w2_sight[W2_UNIT_TYPES];
uint16_t w2_hp[W2_UNIT_TYPES];
uint8_t w2_has_mana[W2_UNIT_TYPES];
uint8_t w2_build_time[W2_UNIT_TYPES];
uint8_t w2_gold10[W2_UNIT_TYPES];
uint8_t w2_lumber10[W2_UNIT_TYPES];
uint8_t w2_oil10[W2_UNIT_TYPES];
w2_point w2_size[W2_UNIT_TYPES];
w2_point w2_box[W2_UNIT_TYPES];
uint8_t w2_range[W2_UNIT_TYPES];
uint8_t w2_ai_react[W2_UNIT_TYPES];
uint8_t w2_react[W2_UNIT_TYPES];
uint8_t w2_armor[W2_UNIT_TYPES];
uint8_t w2_multisel[W2_UNIT_TYPES];
uint8_t w2_kill_pri[W2_UNIT_TYPES];
uint8_t w2_damage[W2_UNIT_TYPES];
uint8_t w2_pierce[W2_UNIT_TYPES];
uint8_t w2_atk_upg[W2_UNIT_TYPES];
uint8_t w2_arm_upg[W2_UNIT_TYPES];
uint8_t w2_missile_kind[W2_UNIT_TYPES];
uint8_t w2_move_class[W2_UNIT_TYPES];
uint8_t w2_decay[W2_UNIT_TYPES];
uint8_t w2_repair_pri[W2_UNIT_TYPES];
uint8_t w2_rclick[W2_MOBILE_TYPES];
uint16_t w2_score[W2_UNIT_TYPES];
uint8_t w2_targets[W2_UNIT_TYPES];
uint32_t w2_type_flags[W2_UNIT_TYPES];
uint16_t w2_groups_swamp[W2_SPRITE_GROUPS];
uint16_t w2_group_file[W2_SPRITE_GROUPS];

uint8_t w2_up_time[W2_UPGRADES];
uint16_t w2_up_gold[W2_UPGRADES];
uint16_t w2_up_lumber[W2_UPGRADES];
uint16_t w2_up_oil[W2_UPGRADES];
uint16_t w2_up_icon[W2_UPGRADES];
uint16_t w2_up_line[W2_UPGRADES];
uint32_t w2_up_bit[W2_UPGRADES];

/* how a field is stored: values of 1, 2 or 4 bytes (a point is two 2-byte values) */
enum { U8 = 1, U16 = 2, U32 = 4, PT = 8 };
enum { ALWAYS = 0, NOT_FROM_MAP = 1, ENTRY_ONLY = 2 };

typedef struct {
    void *dst;
    unsigned kind, count, from_map;
} field;

#define T W2_UNIT_TYPES
#define G W2_SPRITE_GROUPS
static const field unit_fields[] = {
    {w2_build_group, U16, T, ALWAYS},       {w2_groups_any, U16, G, NOT_FROM_MAP},
    {w2_groups_forest, U16, G, NOT_FROM_MAP}, {w2_groups_winter, U16, G, NOT_FROM_MAP},
    {w2_groups_waste, U16, G, NOT_FROM_MAP}, {w2_sight, U32, T, ALWAYS},
    {w2_hp, U16, T, ALWAYS},                {w2_has_mana, U8, T, ALWAYS},
    {w2_build_time, U8, T, ALWAYS},         {w2_gold10, U8, T, ALWAYS},
    {w2_lumber10, U8, T, ALWAYS},           {w2_oil10, U8, T, ALWAYS},
    {w2_size, PT, T, ALWAYS},               {w2_box, PT, T, ALWAYS},
    {w2_range, U8, T, ALWAYS},              {w2_ai_react, U8, T, ALWAYS},
    {w2_react, U8, T, ALWAYS},              {w2_armor, U8, T, ALWAYS},
    {w2_multisel, U8, T, ALWAYS},           {w2_kill_pri, U8, T, ALWAYS},
    {w2_damage, U8, T, ALWAYS},             {w2_pierce, U8, T, ALWAYS},
    {w2_atk_upg, U8, T, ALWAYS},            {w2_arm_upg, U8, T, ALWAYS},
    {w2_missile_kind, U8, T, ALWAYS},       {w2_move_class, U8, T, ALWAYS},
    {w2_decay, U8, T, ALWAYS},              {w2_repair_pri, U8, T, ALWAYS},
    {w2_rclick, U8, W2_MOBILE_TYPES, ALWAYS}, {w2_score, U16, T, ALWAYS},
    {w2_targets, U8, T, ALWAYS},            {w2_type_flags, U32, T, ALWAYS},
    {w2_groups_swamp, U16, G, NOT_FROM_MAP}, {w2_group_file, U16, G, ENTRY_ONLY},
};
static const field upgrade_fields[] = {
    {w2_up_time, U8, W2_UPGRADES, ALWAYS},  {w2_up_gold, U16, W2_UPGRADES, ALWAYS},
    {w2_up_lumber, U16, W2_UPGRADES, ALWAYS}, {w2_up_oil, U16, W2_UPGRADES, ALWAYS},
    {w2_up_icon, U16, W2_UPGRADES, ALWAYS}, {w2_up_line, U16, W2_UPGRADES, ALWAYS},
    {w2_up_bit, U32, W2_UPGRADES, ALWAYS},
};

static uint32_t get(const uint8_t *p, unsigned bytes) {
    uint32_t v = 0;
    while (bytes--) v = v << 8 | p[bytes];
    return v;
}

static size_t field_bytes(const field *f) { return (size_t)f->count * (f->kind == PT ? 4 : f->kind); }

/* decode the fields in order; a field not taken is skipped over and may lie
 * past the end of the data, a field taken must be there */
static int load(const field *f, size_t nf, const uint8_t *p, size_t len, int from_map) {
    size_t at = 0;
    for (; nf--; f++) {
        if (from_map && f->from_map == ENTRY_ONLY) break;
        int take = !(from_map && f->from_map == NOT_FROM_MAP);
        if (take && at + field_bytes(f) > len) return -1;
        if (take) {
            for (unsigned k = 0; k < f->count; k++) {
                switch (f->kind) {
                case U8: ((uint8_t *)f->dst)[k] = p[k]; break;
                case U16: ((uint16_t *)f->dst)[k] = (uint16_t)get(p + 2 * k, 2); break;
                case U32: ((uint32_t *)f->dst)[k] = get(p + 4 * k, 4); break;
                case PT:
                    ((w2_point *)f->dst)[k].x = (int16_t)get(p + 4 * k, 2);
                    ((w2_point *)f->dst)[k].y = (int16_t)get(p + 4 * k + 2, 2);
                    break;
                }
            }
        }
        p += field_bytes(f), at += field_bytes(f);
    }
    return 0;
}

int w2_units_load(const uint8_t *data, size_t len, int from_map) {
    if (load(unit_fields, sizeof unit_fields / sizeof *unit_fields, data, len, from_map)) return -1;
    for (int t = 0; t < W2_UNIT_TYPES; t++) w2_build_group[t] += W2_UNIT_TYPES;
    return 0;
}

int w2_upgrades_load(const uint8_t *data, size_t len) {
    return load(upgrade_fields, sizeof upgrade_fields / sizeof *upgrade_fields, data, len, 0);
}
