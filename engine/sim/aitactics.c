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

/* frank-war2 engine: the AI's tactics: AI orders, the perimeter, the defend
 * spot, and the routines of each AI order. */
#include "aitactics.h"
#include "actions.h"
#include "aispells.h"
#include "aistate.h"
#include "dropoff.h"
#include "facing.h"
#include "footprint.h"
#include "handlers.h"
#include "ids.h"
#include "map.h"
#include "orders.h"
#include "orderstate.h"
#include "rng.h"
#include "sites.h"
#include "tables.h"
#include "world.h"

#include <stddef.h>
#include <string.h>

#define TFB_MOBILE 0x0000001Fu
#define TFB_CASTER 0x00020000u
#define AIB_WANTS_SHIP 0x01
#define AIO_ESCORT 7
#define NO_RIDER 0xFFFFu
#define NET_PLAYERS 8
#define NEUTRAL 15
#define MARGIN 5
#define BUILDING_SIZE 3
#define UFB_UNLOAD 0x0040
enum { NORTH, EAST, SOUTH, WEST, SIDES };

static uint32_t tf(const w2_unit *u) { return w2_type_flags[u->type]; }
static int mobile(const w2_unit *u) { return (tf(u) & TFB_MOBILE) != 0; }
static int gone(const w2_unit *u) { return (u->sflags & (SFB_NEAR_DEAD | SFB_HIDDEN)) != 0; }
static uint16_t region(w2_point c) { return w2_regions[c.y * w2_map_size + c.x]; }
static int clamp(int v) { return v < 0 ? 0 : v >= w2_map_size ? w2_map_size - 1 : v; }
static w2_point at_of(int x, int y) { return (w2_point){(int16_t)x, (int16_t)y}; }

/* D adjusted to a reachable cell; 1 if it is in u's region */
static int reachable(const w2_unit *u, w2_point *d) {
    if (tf(u) & TFB_FLYER) return 1;
    w2_point found = *d;
    if (tf(u) & TFB_SHIP) {
        if (w2_cell_has(d->x, d->y, SQB_SHORE | SQB_LAND) && w2_find_cell_with(&found, *d, MOV_WATER, SQB_WATER, 16, 0))
            *d = found;
    } else if (w2_cell_has(d->x, d->y, w2_blocks(MOV_LAND)) &&
               w2_find_cell_with(&found, *d, MOV_LAND, SQB_LAND, 16, 0)) {
        *d = found;
    }
    return region(*d) == region(u->at);
}

int w2_ai_set_order(w2_unit *u, int order, w2_point at) {
    if (!mobile(u) || gone(u)) return 0;
    w2_point d = at;
    if (!reachable(u, &d)) {
        if (!(tf(u) & TFB_SHIP)) {
            u->ai.flags |= AIB_WANTS_SHIP;
            u->ai.dest = d;
            u->ai.dest_region = region(d);
            u->ai.order = (uint8_t)order;
        }
        return 0;
    }
    u->ai.dest = d;
    u->ai.order = (uint8_t)order;
    return 1;
}

int w2_ai_set_order_here(w2_unit *u, int order) {
    if (!mobile(u) || gone(u)) return 0;
    u->ai.dest = u->at;
    u->ai.order = (uint8_t)order;
    return 1;
}

/* ---- the perimeter, in signed bytes ---- */

static void perimeter(int p) {
    w2_ai_player *a = &w2_ai[p];
    a->west = (int8_t)w2_map_size, a->east = -1, a->north = (int8_t)w2_map_size, a->south = -1;
    if (!w2_unit_list[p] || !w2_find_home(w2_unit_list[p])) return;
    for (const w2_unit *b = w2_unit_list[p]; b; b = b->next) {
        if (gone(b) || !(tf(b) & TFB_BUILDING) || (tf(b) & (TFB_OIL_PLATFORM | TFB_SHORE_BUILDING))) continue;
        if (b->at.x < a->west) a->west = (int8_t)b->at.x;
        else if (b->at.x > a->east) a->east = (int8_t)b->at.x;
        if (b->at.y < a->north) a->north = (int8_t)b->at.y;
        else if (b->at.y > a->south) a->south = (int8_t)b->at.y;
    }
    a->west = (int8_t)(a->west - MARGIN);
    if (a->west < 0) a->west = 0;
    a->east = (int8_t)(a->east + MARGIN + BUILDING_SIZE);
    if (a->east >= w2_map_size) a->east = (int8_t)(w2_map_size - 1);
    a->north = (int8_t)(a->north - MARGIN);
    if (a->north < 0) a->north = 0;
    a->south = (int8_t)(a->south + MARGIN + BUILDING_SIZE);
    if (a->south >= w2_map_size) a->south = (int8_t)(w2_map_size - 1);
}

static int inside(w2_point c, int p) {
    const w2_ai_player *a = &w2_ai[p];
    return c.x >= a->west && c.x <= a->east && c.y >= a->north && c.y <= a->south;
}

static w2_point defend_spot(const w2_unit *u) {
    const w2_unit *home = w2_find_home(u), *enemy;
    if (!home || !(enemy = w2_ai_nearest_enemy(u))) return u->at;
    w2_line line;
    int16_t sx, sy;
    w2_point c = home->at;
    w2_line_start(&line, home->at, enemy->at);
    while (inside(c, u->owner)) {
        w2_line_step(&line, &sx, &sy);
        c.x = (int16_t)(c.x + sx), c.y = (int16_t)(c.y + sy);
    }
    if ((unsigned)c.x >= w2_map_size || (unsigned)c.y >= w2_map_size) c = w2_random_near(u->at);
    if (w2_cell_has(c.x, c.y, w2_blocks(MOV_LAND))) {
        w2_point found = c;
        c = w2_find_cell_with(&found, c, MOV_LAND, SQB_LAND, 24, 1) ? found : u->at;
    }
    return region(c) == region(u->at) ? c : u->at;
}

void w2_ai_unit_init(w2_unit *u) {
    memset(&u->ai, 0, sizeof u->ai);
    if (w2_owner_type[u->owner] != OWNER_COMPUTER || !mobile(u) || (tf(u) & (TFB_WORKER | TFB_TANKER))) return;
    if (tf(u) & TFB_TRANSPORT) w2_ai_set_order_here(u, AIO_TRANSPORT);
    else if (tf(u) & TFB_SHIP) w2_ai_set_order_here(u, AIO_SHIP);
    else if (tf(u) & TFB_FLYER) w2_ai_set_order_here(u, AIO_PATROL);
    else w2_ai_set_order(u, AIO_DEFEND, defend_spot(u));
}

void w2_ai_boarded(w2_unit *u) {
    u->ai.flags &= (uint8_t)~AIB_WANTS_SHIP;
    u->ai.ship = NULL;
}

void w2_ai_set_attack(w2_unit *u) { w2_ai_set_order_here(u, AIO_ATTACK); }


void w2_ai_sub_alert(w2_unit *u) {
    w2_unit *best = NULL;
    unsigned dist = 0xFFFF;
    for (w2_unit *t = w2_unit_list[u->owner]; t; t = t->next) {
        if (!(tf(t) & (TFB_FLYER | TFB_SUB)) || t->attacker || t == u) continue;
        unsigned d = w2_unit_dist(u->at, t);
        if (d < dist) dist = d, best = t;
    }
    if (best) w2_give_target(best, 0, 0, u, w2_act_patrol_move);
}

static int in_defence_range(const w2_unit *u) { return w2_unit_dist(u->ai.dest, u) < 4 + w2_ai_react[u->type] / 2; }
static int guarding(const w2_unit *u) { return u->order == ORD_GUARD; }

/* a sector power; slot 255 (no owner) reads past the record */
static int power_in(int sector, int slot, int sea) {
    if (slot == 255) {
        sector += 15, slot = 0;
        if (sector >= W2_SECTORS_MAX * W2_SECTORS_MAX) return 0;
    }
    return sea ? w2_sectors[sector].power[slot].sea : w2_sectors[sector].power[slot].land;
}

static void defend(w2_unit *u) {
    if (tf(u) & (TFB_WORKER | TFB_TANKER)) return;
    int e = (u->at.y / W2_SECTOR) * w2_sector_cols + u->at.x / W2_SECTOR;
    uint8_t owner = (uint8_t)w2_sectors[e].owner;
    if (owner == u->owner) {
        if (!guarding(u)) return;
    } else {
        int sea = (tf(u) & TFB_SHIP) != 0;
        if (power_in(e, u->owner, sea) * 10 >= power_in(e, owner, sea) * 4 && !guarding(u)) return;
    }
    if (in_defence_range(u)) return;
    w2_point d = u->ai.dest;
    if (w2_ai_set_order(u, AIO_DEFEND, d)) w2_give_target(u, d.x, d.y, NULL, w2_act_move); /* the old destination */
    u->attacker = NULL;
}

static void attack(w2_unit *u) {
    if (!in_defence_range(u) && !(w2_orders[u->order].flags & OF_ATTACK)) {
        w2_point d = u->ai.dest;
        if (w2_ai_set_order(u, AIO_ATTACK, d)) w2_give_target(u, d.x, d.y, NULL, w2_act_patrol_move);
        u->attacker = NULL;
        return;
    }
    if (!guarding(u)) return;
    w2_unit *t = w2_ai_nearest_enemy(u);
    if (t) w2_give_target(u, 0, 0, t, w2_act_defend);
    else w2_ai_set_order_here(u, AIO_PATROL);
}

static void patrol(w2_unit *u) {
    if (!guarding(u)) return;
    int x = clamp(u->at.x + (int)(w2_rng(0x81) % (unsigned)(w2_map_size / 2)) - w2_map_size / 4);
    int y = clamp(u->at.y + (int)(w2_rng(0x81) % (unsigned)(w2_map_size / 2)) - w2_map_size / 4);
    w2_give_target(u, x, y, NULL, w2_act_patrol_move);
}

static void patrol_between(w2_unit *u, w2_point a, w2_point b) {
    w2_give_target(u, a.x, a.y, NULL, w2_act_patrol);
    u->role.man.saved_at = b;
    u->ai.dest = a;
}

static void guard(w2_unit *u) {
    if (!guarding(u)) return;
    w2_ai_player *a = &w2_ai[u->owner];
    int valid[SIDES] = {a->north < w2_map_size - 1, a->east > 0, a->south > 0, a->west < w2_map_size - 1};
    int start = a->next_side, side = start;
    a->next_side = (uint8_t)((a->next_side + 1) & 3);
    while (!valid[side]) {
        side = (side + 1) & 3;
        if (side == start) {
            w2_ai_set_order_here(u, AIO_PATROL);
            return;
        }
    }
    int x0 = side == EAST ? a->east : a->west, x1 = side == WEST ? a->west : a->east;
    int y0 = side == SOUTH ? a->south : a->north, y1 = side == NORTH ? a->north : a->south;
    patrol_between(u, at_of(clamp(x0), clamp(y0)), at_of(clamp(x1), clamp(y1)));
}


static w2_point oil_target(const w2_unit *u, w2_point from) {
    const w2_unit *best = NULL;
    unsigned dist = 0xFFFF;
    for (const w2_unit *t = w2_unit_list[u->owner]; t; t = t->next) {
        if (!(tf(t) & TFB_OIL_PLATFORM) || gone(t) || !(t->sflags & SFB_COMPLETED)) continue;
        unsigned d = w2_unit_dist(from, t);
        if (d < dist) dist = d, best = t;
    }
    if (best) return best->at;
    for (const w2_unit *t = w2_unit_list[NEUTRAL]; t; t = t->next) {
        if (!(tf(t) & TFB_OIL_PATCH) || !(t->sflags & SFB_COMPLETED)) continue;
        unsigned d = w2_unit_dist(from, t);
        if (d < dist) dist = d, best = t;
    }
    if (best) return best->at;
    int x = clamp(from.x - (int)(w2_rng(0x82) % 5) - 2);
    int y = clamp(from.y - (int)(w2_rng(0x82) % 5) - 2);
    return at_of(x, y);
}

static void ship(w2_unit *u) {
    if (!guarding(u)) return;
    w2_point first = u->at;
    for (const w2_unit *t = w2_unit_list[u->owner]; t; t = t->next) {
        if (gone(t) || !(tf(t) & TFB_TANKER)) continue;
        const w2_unit *drop = w2_dropoff(t);
        if (drop) first = drop->at;
        break;
    }
    patrol_between(u, first, oil_target(u, first));
}

static int shore_along(w2_point *p, int dir, uint16_t rgn) {
    w2_point c = *p;
    for (;;) {
        c.x = (int16_t)(c.x + w2_face_dx[dir]), c.y = (int16_t)(c.y + w2_face_dy[dir]);
        if ((unsigned)c.x >= w2_map_size || (unsigned)c.y >= w2_map_size) return 0;
        if (region(c) == rgn && w2_cell_has(c.x, c.y, SQB_SHORE)) {
            *p = c;
            return 1;
        }
    }
}

static void landing_point(w2_point *p) {
    int first = (int)(w2_rng(0x83) & 7), dir = first;
    uint16_t rgn = region(*p);
    while (!shore_along(p, dir, rgn)) {
        dir = (dir + 1) & 7;
        if (dir == first) return;
    }
}

static w2_unit *escort_for(const w2_unit *t) {
    w2_unit *best = NULL;
    unsigned dist = 0xFFFF;
    for (w2_unit *e = w2_unit_list[t->owner]; e; e = e->next) {
        if (!(tf(e) & TFB_CAN_ATTACK) || !(tf(e) & (TFB_SHIP | TFB_FLYER)) || (e->ai.flags & AIB_PASSIVE) ||
            e->ai.order == AIO_ESCORT)
            continue;
        unsigned d = w2_unit_dist(t->at, e);
        if (d < dist) dist = d, best = e;
    }
    return best;
}

/* the nearest of the units waiting for this transport */
static w2_unit *waiting_passenger(w2_unit *t) {
    w2_unit *list[W2_PASSENGERS] = {NULL}, *best = NULL;
    int n = 0;
    for (w2_unit *p = w2_unit_list[t->owner]; p && n < W2_PASSENGERS; p = p->next) {
        if (gone(p) || p->ai.ship != t) continue; /* (the "is a man" test looks at t) */
        list[n++] = p;
        t->ai.wait++;
    }
    unsigned dist = 0xFFFF;
    for (int i = 0; i < n; i++) {
        unsigned d = w2_unit_dist(t->at, list[i]);
        if (d < dist) dist = d, best = list[i];
    }
    return best;
}

static int good_ship(const w2_unit *p, const w2_unit *t) {
    return t && !gone(t) && (tf(t) & TFB_TRANSPORT) && t->owner == p->owner && region(t->role.cargo.saved_at) == region(p->at);
}

static void pick_up(w2_unit *t) {
    int picked = 0, any = 0;
    unsigned rgn = 0xFFFF;
    for (w2_unit *p = w2_unit_list[t->owner]; p; p = p->next) {
        if (!mobile(p) || gone(p) || !(p->ai.flags & AIB_WANTS_SHIP) || good_ship(p, p->ai.ship)) continue;
        any = 1;
        t->ai.wait = 0;
        p->ai.ship = t;
        if (rgn == 0xFFFF) rgn = p->ai.dest_region;
        else if (p->ai.dest_region != rgn) continue;
        w2_give_target(p, 0, 0, t, w2_act_move);
        if (++picked == W2_PASSENGERS) break;
    }
    if (!any) {
        w2_unit *home = w2_find_home(t);
        if (home) w2_give_target(t, 0, 0, home, w2_act_move);
    }
}

static void transport(w2_unit *t) {
    if (t->order != ORD_WAIT && t->order != ORD_GUARD) return;
    w2_point to = {0, 0};
    int loaded = 0;
    for (int i = 0; i < W2_PASSENGERS; i++) {
        if (t->role.cargo.riders[i] == NO_RIDER) continue;
        to = w2_units[t->role.cargo.riders[i]].ai.dest;
        loaded++;
    }
    w2_unit *p = waiting_passenger(t);
    if (p) {
        w2_give_target(p, 0, 0, t, w2_act_move);
        return;
    }
    if (!loaded) {
        pick_up(t);
        return;
    }
    if (w2_ai[t->owner].strategy_on) landing_point(&to);
    for (int j = 0; j < w2_ai[j].sea_size; j++) { /* sic: slot j's group size */
        w2_unit *e = escort_for(t);
        if (!e) break;
        w2_ai_set_order(e, AIO_ESCORT, to);
        w2_give_target(e, 0, 0, t, w2_act_patrol_move);
    }
    w2_give_target(t, to.x, to.y, NULL, w2_act_move);
    t->uflags |= UFB_UNLOAD;
}

void w2_ai_tactics_step(void) {
    for (int p = 0; p < NET_PLAYERS; p++)
        if (w2_owner_type[p] == OWNER_COMPUTER) perimeter(p);
    for (int i = 0; i < W2_UNIT_SLOTS; i++) {
        w2_unit *u = &w2_units[i];
        if (w2_owner_type[u->owner] != OWNER_COMPUTER || gone(u) || u->ai.order == AIO_NONE) continue;
        if ((tf(u) & TFB_CASTER) && w2_ai_cast(u)) continue;
        switch (u->ai.order) {
        case AIO_DEFEND: defend(u); break;
        case AIO_ATTACK: attack(u); break;
        case AIO_TRANSPORT: transport(u); break;
        case AIO_PATROL: patrol(u); break;
        case AIO_GUARD: guard(u); break;
        case AIO_SHIP: ship(u); break;
        default: break;
        }
    }
}
