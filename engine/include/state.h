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

/* frank-war2 engine: the simulation state records.
 *
 * Field widths and signedness follow the game's: they decide how counters wrap.
 * The two overlays keep the game's byte layout, so units and missiles
 * inside them are references (slot + 1, 0 = none) instead of pointers.
 */
#ifndef W2_STATE_H
#define W2_STATE_H

#include <stdint.h>

#define W2_UNIT_SLOTS 600
#define W2_MISSILE_SLOTS 200
#define W2_PATH_STEPS 20
#define W2_PASSENGERS 6

typedef struct w2_point {
    int16_t x, y;
} w2_point;

typedef uint32_t w2_ref; /* slot + 1, 0 = none */

struct w2_unit;

/* 1.1: shared by units and missiles */
typedef struct w2_anim {
    w2_point pix;
    uint16_t script;
    uint8_t draw;
    uint8_t timer;
    uint8_t action;
    uint8_t frame;
    uint8_t face;
    uint8_t sound;
    uint8_t bob;
    uint8_t bob_timer;
    uint16_t spare;
} w2_anim;

/* 1.4 */
typedef struct w2_line {
    int16_t err;
    int16_t err_reset;
    int16_t ctrl;
    uint16_t steps;
} w2_line;

/* 1.5 */
typedef struct w2_target {
    int16_t steps;
    uint8_t retarget;
    uint8_t build_type;
    w2_point build_at;
    w2_point goal;
    struct w2_unit *goal_unit;
} w2_target;

/* 1.6: the role overlay */
typedef struct w2_man {
    w2_point saved_at;
    w2_ref saved_unit;
    uint8_t counter;
    uint8_t flags;
    uint16_t ai_arg;
    uint16_t cargo;
    uint16_t attack_timer;
} w2_man;

typedef struct w2_work {
    uint8_t job;
    uint8_t job_arg;
    uint16_t progress;
    uint16_t total;
    uint16_t ai_arg;
    int8_t auto_count[8];
    uint8_t auto_on[8];
    uint16_t auto_bits;
    uint8_t paused;
    uint8_t waiting;
    struct w2_unit *next_waiting;
} w2_work;

typedef struct w2_cargo {
    w2_point saved_at;
    uint16_t riders[W2_PASSENGERS];
} w2_cargo;

/* 1.7: the task overlay */
typedef struct w2_bldg {
    w2_ref fire;
    uint8_t fire_frame;
    uint8_t workers;
    uint16_t gold;
    int16_t built;
    uint8_t fog_frame;
    uint8_t fog_group;
    int16_t hp_err;
    int16_t hp_step;
    uint8_t auto_upgrade;
    uint8_t quiet;
    uint16_t upgrades_done;
    uint8_t last_upgrade;
    uint8_t next_upgrade_btn;
} w2_bldg;

/* 1.3 */
typedef struct w2_unit_ai {
    w2_point dest;
    uint16_t dest_region;
    uint8_t order;
    uint8_t flags;
    uint16_t wait;
    uint16_t side;
    struct w2_unit *ship;
} w2_unit_ai;

/* 1.2 */
typedef struct w2_unit {
    w2_anim anim;
    w2_point at;
    uint16_t uflags;
    uint16_t sflags;
    uint16_t ai_flags;
    uint16_t hp;
    uint8_t snd_count;
    uint8_t card;
    uint8_t mp;
    uint8_t type;
    uint8_t masked;
    uint8_t seen_by;
    uint8_t cls;
    uint8_t group;
    uint8_t owner;
    uint8_t creator;
    uint8_t order;
    uint8_t next_order;
    uint8_t path[W2_PATH_STEPS];
    uint16_t invis_time;
    uint16_t armor_time;
    uint16_t rage_time;
    int16_t haste_time;
    uint16_t spells;
    uint16_t reload;
    uint8_t flash_color;
    uint8_t flash_count;
    uint16_t patrol;
    struct w2_unit *attacker;
    w2_unit_ai ai;
    struct w2_unit *next;
    union {
        w2_man man;
        w2_work work;
        w2_cargo cargo;
    } role;
    union {
        w2_bldg bldg;
        w2_target target;
    } task;
} w2_unit;

/* 2 */
typedef struct w2_missile {
    w2_anim anim;
    w2_line line;
    w2_target target;
    w2_unit *owner;
    uint8_t type;
    uint8_t flags;
    uint8_t order;
    uint8_t damage;
    int16_t life;
    int16_t data;
} w2_missile;

#endif
