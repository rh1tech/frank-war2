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

/* frank-war2 engine: reading a PUD map. */
#ifndef W2_PUD_H
#define W2_PUD_H

#include <stddef.h>
#include <stdint.h>

#define W2_SLOTS 16
#define W2_MAP_MAX 128

/* Where a load puts what it reads. A section that is absent leaves its
 * destination as it was. */
typedef struct w2_pud_dest {
    /* pass 1 */
    char *desc;                    /* 32 bytes */
    uint8_t *owner, *side, *ai;    /* W2_SLOTS each */
    uint16_t *era, *width, *height;
    int32_t *gold, *lumber, *oil;  /* W2_SLOTS each */
    uint32_t *allowed;             /* ALOW: 6 × W2_SLOTS, */
    /* pass 2: arrays of W2_MAP_MAX² entries */
    uint16_t *cells, *squares, *regions;

    /* pass 2,: the setup the unit records depend on */
    int circle_victory;            /* the mission's victory is "reach the circle" */
    uint16_t *circle_region;       /* set from a circle of power's cell then */
    int one_peasant;               /* custom game, "one peasant" option */
    int local_slot;
    void (*start_at)(void *ctx, int x, int y);  /* the local slot's start location */
    /* a record that makes a unit, its type converted to the owner's race */
    void (*unit)(void *ctx, int x, int y, int type, int owner, unsigned data);
    void *ctx;
} w2_pud_dest;

/* Pass 1. Afterwards *units_from_map / *upgrades_from_map tell
 * whether the map set the unit / upgrade table (else the caller loads the
 * defaults). 0 on success, -1 if the map is rejected. */
int w2_pud_pass1(const uint8_t *pud, size_t len, const w2_pud_dest *d, int *units_from_map,
                 int *upgrades_from_map);
/* Pass 2: the map arrays and the unit records. */
int w2_pud_pass2(const uint8_t *pud, size_t len, const w2_pud_dest *d);

/* a record's type for an owner of race `side` */
int w2_pud_race_type(int type, int side);

#endif
