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

/* frank-war2 engine: the per-player AI record and the AI file. The scripts write the
 * record by byte offset. */
#ifndef W2_AISTATE_H
#define W2_AISTATE_H

#include <stdint.h>
#include "world.h"

typedef struct w2_ai_player {
    uint32_t timer;     /* 0 */
    uint32_t pos;       /* 4: script position, a byte offset into the AI file */
    uint8_t flags;      /* 8 */
    uint8_t attack_land, attack_sea, attack_air; /* 9..11 */
    uint8_t strategy_on;                         /* 12 */
    uint8_t land_size, land_count;               /* 13, 14 */
    uint8_t sea_size, sea_count;                 /* 15, 16 */
    uint8_t air_size, air_count;                 /* 17, 18 */
    uint8_t want_workers, want_footmen, want_archers, want_catapults, want_knights; /* 19..23 */
    uint8_t want_tankers, want_destroyers, want_transports, want_battleships, want_subs; /* 24..28 */
    uint8_t want_casters, want_flyers, want_sappers, want_dragons; /* 29..32 */
    uint8_t aggressiveness; /* 33 */
    uint8_t build_limit;    /* 34 */
    uint8_t spare;          /* 35 */
    uint32_t build_list;    /* 36: a byte offset into the AI file */
    uint32_t build_wait;    /* 40: likewise */
    int8_t north, east, south, west; /* 44..47 */
    uint8_t next_side;               /* 48 */
} w2_ai_player;

extern w2_ai_player w2_ai[W2_PLAYER_SLOTS];
extern uint8_t w2_ai_script[W2_PLAYER_SLOTS]; /* the PUD's AIPL */
extern const uint8_t *w2_ai_file;             /* MAINDAT 1114 */

/* per slot and build-list entry, the built flag */
#define W2_BUILD_LIST 64
extern uint8_t w2_ai_built[W2_PLAYER_SLOTS][W2_BUILD_LIST];
/* the requested flag of a request value (0x80 + k), as a table of
 * 27 per slot indexed by the full value */
uint8_t *w2_ai_request(int slot, int value);

/* the power map, 8 × 8-cell sectors row by row */
#define W2_SECTOR 8
#define W2_SECTORS_MAX 16
enum { SECTOR_LAND, SECTOR_WATER, SECTOR_SHORE };
typedef struct w2_sector {
    int8_t owner; /* -1: none */
    uint8_t type; /* SECTOR_* */
    uint16_t spare;
    struct {
        int16_t land, sea;
    } power[W2_PLAYER_SLOTS];
} w2_sector;
extern w2_sector w2_sectors[W2_SECTORS_MAX * W2_SECTORS_MAX];
extern uint8_t w2_sector_rows, w2_sector_cols;

/* AI orders (U record `ai` second value) */
enum { AIO_NONE, AIO_DEFEND, AIO_ATTACK, AIO_TRANSPORT, AIO_PATROL, AIO_GUARD, AIO_SHIP };
#define AIB_PASSIVE 0x02

/* the slot's build list */
const uint8_t *w2_ai_build_list(int slot);
/* the slot's build wait value for a building type */
unsigned w2_ai_build_wait(int slot, int type);

#endif
