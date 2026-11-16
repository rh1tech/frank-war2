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

/* frank-war2 engine: unit slots and the per-owner lists. */
#include "slots.h"
#include "hooks.h"
#include "ids.h"
#include "world.h"

#include <stddef.h>
#include <string.h>

static unsigned owned[W2_PLAYER_SLOTS]; /* units per owner, the free list included */
static int limit = W2_UNIT_SLOTS;

static void recompute_limit(void) {
    int active = 0;
    for (int p = 0; p < 8; p++) active += owned[p] != 0;
    limit = active >= 2 ? W2_UNIT_SLOTS / active : W2_UNIT_SLOTS;
}

int w2_unit_limit(void) { return limit; }

static void link_head(w2_unit *u) {
    u->next = w2_unit_list[u->owner];
    w2_unit_list[u->owner] = u;
    owned[u->owner]++;
    recompute_limit();
}

static void unlink_unit(w2_unit *u) {
    for (w2_unit **at = &w2_unit_list[u->owner]; *at; at = &(*at)->next)
        if (*at == u) {
            *at = u->next;
            break;
        }
    owned[u->owner]--;
    recompute_limit();
}

void w2_slots_init(void) {
    memset(owned, 0, sizeof owned);
    memset(w2_unit_list, 0, sizeof w2_unit_list);
    for (int s = 0; s < W2_UNIT_SLOTS; s++) {
        w2_units[s].owner = W2_FREE_OWNER;
        w2_units[s].sflags = SFB_FREE;
        link_head(&w2_units[s]);
    }
}

w2_unit *w2_slot_alloc(int owner) {
    if (owner != W2_NEUTRAL_SLOT && (int)owned[owner] >= limit) return NULL;
    w2_unit *u = w2_unit_list[W2_FREE_OWNER];
    if (!u) return NULL;
    unlink_unit(u);
    u->owner = (uint8_t)owner;
    link_head(u);
    w2_unit *keep = u->next;
    memset(u, 0, sizeof *u);
    u->next = keep;
    u->owner = (uint8_t)owner;
    return u;
}

void w2_slot_free(w2_unit *u) {
    w2_unit_unlisted(u);
    unlink_unit(u);
    u->owner = W2_FREE_OWNER;
    u->sflags = SFB_FREE;
    link_head(u);
}

void w2_change_owner(w2_unit *u, int owner) {
    w2_unit_unlisted(u);
    unlink_unit(u);
    u->owner = (uint8_t)owner;
    link_head(u);
}
