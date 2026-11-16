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

/* frank-war2 engine: what the AI's casters cast ("nearest
 * enemy"). */
#include "aispells.h"
#include "actions.h"
#include "aistate.h"
#include "casting.h"
#include "footprint.h"
#include "hooks.h"
#include "aitactics.h"
#include "ids.h"
#include "map.h"
#include "orderstate.h"
#include "players.h"
#include "rng.h"
#include "tables.h"
#include "targeting.h"
#include "world.h"

#include <stddef.h>

#define SCAN_RADIUS 15
#define RANDOM_TRIES 10
#define LOW_MANA 50
#define FULL_MANA 0xFF
#define CORPSE 105
#define TFB_MOBILE 0x0000001Fu
#define TFB_UNDEAD 0x00008000u
#define TFB_CASTER 0x00020000u
#define TFB_LIVING 0x08000000u

enum { SP_VISION = 38, SP_HEAL, SP_EXORCISM = 41, SP_FLAME_SHIELD, SP_FIREBALL, SP_SLOW, SP_INVISIBLE, SP_POLYMORPH,
       SP_BLIZZARD, SP_EYE, SP_BLOODLUST, SP_RAISE_DEAD, SP_DEATH_COIL, SP_WHIRLWIND, SP_HASTE, SP_ARMOUR, SP_RUNES,
       SP_ROT };
/* spell bits */
enum { B_VISION = 0x1, B_HEAL = 0x2, B_EXORCISM = 0x8, B_FLAME_SHIELD = 0x10, B_FIREBALL = 0x20, B_SLOW = 0x40,
       B_INVISIBLE = 0x80, B_POLYMORPH = 0x100, B_BLIZZARD = 0x200, B_EYE = 0x400, B_BLOODLUST = 0x800,
       B_RAISE_DEAD = 0x2000, B_DEATH_COIL = 0x4000, B_WHIRLWIND = 0x8000, B_HASTE = 0x10000, B_ARMOUR = 0x20000,
       B_RUNES = 0x40000, B_ROT = 0x80000 };
/* the AI's marks in the spells word */
enum { M_DRAIN = 0x01, M_POLYMORPH = 0x02, M_VISION = 0x04, M_EXORCISM = 0x08, M_HEAL = 0x10, M_RAISE = 0x20,
       M_WHIRLWIND = 0x40 };

typedef int (*test_fn)(const w2_unit *caster, const w2_unit *t);

static uint32_t tf(const w2_unit *u) { return w2_type_flags[u->type]; }
static int hidden(const w2_unit *u) { return (u->sflags & SFB_HIDDEN) != 0; }
static int gone(const w2_unit *u) { return (u->sflags & (SFB_NEAR_DEAD | SFB_HIDDEN)) != 0; }
static int hostile(const w2_unit *a, const w2_unit *b) { return w2_enemy[a->owner][b->owner] != 0; }
static int visible_caster(const w2_unit *c) { return !c->invis_time; }
static int living(const w2_unit *u) { return (tf(u) & TFB_LIVING) != 0; }
static int building(const w2_unit *u) { return (tf(u) & TFB_BUILDING) != 0; }
static int worker_or_hall(const w2_unit *u) { return (tf(u) & (TFB_WORKER | TFB_TOWN_HALL)) != 0; }
static int on_map(int x, int y) { return (unsigned)x < w2_map_size && (unsigned)y < w2_map_size; }

w2_unit *w2_ai_nearest_enemy(const w2_unit *u) {
    w2_unit *best = NULL;
    unsigned dist = 0xFFFF;
    for (int p = 0; p < 8; p++) {
        if (!w2_enemy[u->owner][p]) continue;
        for (w2_unit *t = w2_unit_list[p]; t; t = t->next) {
            if (!w2_can_hit(u, t) || gone(t)) continue;
            unsigned d = w2_unit_dist(u->at, t);
            if (d < dist) dist = d, best = t;
        }
    }
    return best;
}

static w2_unit *scan(const w2_unit *c, test_fn ok) {
    for (int y = c->at.y - SCAN_RADIUS; y <= c->at.y + SCAN_RADIUS; y++)
        for (int x = c->at.x - SCAN_RADIUS; x <= c->at.x + SCAN_RADIUS; x++) {
            if (!on_map(x, y)) continue;
            w2_unit *t = w2_ground_units[y * w2_map_size + x];
            if (t && t != c && !hidden(t) && ok(c, t)) return t;
        }
    return NULL;
}

static w2_unit *random_pick(const w2_unit *c, test_fn ok) {
    w2_unit *t = NULL;
    for (int i = 0; i < RANDOM_TRIES; i++) {
        t = &w2_units[w2_rng(0x90) % W2_UNIT_SLOTS];
        if (hidden(t) || !ok(c, t)) return NULL;
    }
    return t;
}

static w2_unit *nearest_pick(const w2_unit *c, test_fn ok) {
    w2_unit *t = w2_ai_nearest_enemy(c);
    return t && ok(c, t) ? t : NULL;
}

/* some unit near `centre` (other than it, not hidden) that `side` does not count as an enemy */
static int friend_near(const w2_unit *side, const w2_unit *centre, int r) {
    for (int y = centre->at.y - r; y <= centre->at.y + r; y++)
        for (int x = centre->at.x - r; x <= centre->at.x + r; x++) {
            if (!on_map(x, y)) continue;
            const w2_unit *t = w2_ground_units[y * w2_map_size + x];
            if (t && t != centre && !hidden(t) && !hostile(side, t)) return 1;
        }
    return 0;
}

static int t_bloodlust(const w2_unit *c, const w2_unit *t) {
    return visible_caster(c) && !hostile(c, t) && living(t) && !t->rage_time && t->order == ORD_DEFEND;
}
static int t_runes(const w2_unit *c, const w2_unit *t) { return hostile(c, t) && (tf(t) & TFB_WORKER); }
static int t_vision(const w2_unit *c, const w2_unit *t) {
    return visible_caster(c) && hostile(c, t) && !(t->spells & M_VISION);
}
static int t_heal(const w2_unit *c, const w2_unit *t) {
    return visible_caster(c) && !hostile(c, t) && living(t) && t->hp < w2_hp[t->type] && !(t->spells & M_HEAL);
}
static int t_exorcism(const w2_unit *c, const w2_unit *t) {
    return hostile(c, t) && (tf(t) & TFB_UNDEAD) && !(t->spells & M_EXORCISM);
}
static int t_raise(const w2_unit *c, const w2_unit *t) {
    (void)c;
    return t->type == CORPSE && (t->sflags & SFB_DYING) && !(t->sflags & (SFB_DEAD | SFB_FREE | SFB_HIDDEN)) &&
           !(t->spells & M_RAISE);
}
static int t_polymorph(const w2_unit *c, const w2_unit *t) {
    return hostile(c, t) && (tf(t) & TFB_CAN_ATTACK) && living(t) && !(t->spells & M_POLYMORPH);
}
static int t_polymorph_hidden(const w2_unit *c, const w2_unit *t) { return t_polymorph(c, t) && (tf(t) & TFB_CASTER); }
static int t_armour(const w2_unit *c, const w2_unit *t) {
    return visible_caster(c) && !hostile(c, t) && !t->armor_time && t->order == ORD_DEFEND && t->hp <= w2_hp[t->type] / 2;
}
static int t_flame_shield(const w2_unit *c, const w2_unit *t) {
    if (c->invis_time || t->reload || friend_near(c, t, 2) || building(t)) return 0;
    if (hostile(c, t)) return friend_near(t, t, 1);
    return t->order == ORD_DEFEND && w2_range[t->type] == 1;
}
static int t_fireball(const w2_unit *c, const w2_unit *t) {
    return hostile(c, t) && (!friend_near(c, t, 3) || c->hp < w2_hp[c->type] / 2);
}
static int t_haste(const w2_unit *c, const w2_unit *t) {
    return visible_caster(c) && !hostile(c, t) && !t->haste_time && t->order == ORD_DEFEND;
}
static int t_coil_one(const w2_unit *c, const w2_unit *t) {
    return visible_caster(c) && hostile(c, t) && !(t->spells & M_DRAIN) && living(t);
}
static int t_coil_many(const w2_unit *c, const w2_unit *t) {
    return hostile(c, t) && !(t->spells & M_DRAIN) && living(t) && friend_near(t, t, 1);
}
static int t_whirlwind(const w2_unit *c, const w2_unit *t) {
    return hostile(c, t) && !friend_near(c, t, 4) && !(t->spells & M_WHIRLWIND);
}
static int t_whirlwind_hidden(const w2_unit *c, const w2_unit *t) { return t_whirlwind(c, t) && worker_or_hall(t); }
static int t_storm(const w2_unit *c, const w2_unit *t) { return hostile(c, t) && building(t) && !friend_near(c, t, 3); }
static int t_storm_hidden(const w2_unit *c, const w2_unit *t) {
    return hostile(c, t) && worker_or_hall(t) && !friend_near(c, t, 3);
}
static int t_slow(const w2_unit *c, const w2_unit *t) {
    return visible_caster(c) && hostile(c, t) && !building(t) && t->haste_time >= 0 && t->order != ORD_GUARD;
}
static int t_invisible(const w2_unit *c, const w2_unit *t) {
    return visible_caster(c) && !hostile(c, t) && !building(t) && c->ai.order == AIO_ATTACK &&
           ((tf(t) & TFB_CASTER) || w2_range[t->type] != 1);
}

/* ---- casting ---- */

enum { ON_UNIT, AT_CELL };
typedef w2_unit *(*search_fn)(const w2_unit *, test_fn);

static void order_cast(w2_unit *c, w2_unit *t, int spell, int how) {
    w2_action_type = (uint16_t)spell;
    if (how == ON_UNIT) w2_give_target(c, 0, 0, t, w2_act_spell);
    else w2_give_target(c, t->at.x, t->at.y, NULL, w2_act_spell);
    w2_action_type = 0;
}

/* the common first steps: known, mana, a target; then the order. The target, or NULL */
static w2_unit *try_cast(w2_unit *c, uint32_t bit, int spell, search_fn find, test_fn ok, int how) {
    if (!(w2_spells_known[c->owner] & bit) || c->mp < w2_spell_cost(spell)) return NULL;
    w2_unit *t = find(c, ok);
    if (t) order_cast(c, t, spell, how);
    return t;
}

static int marked(w2_unit *t, uint16_t mark) {
    if (!t) return 0;
    t->spells |= mark;
    return 1;
}

static int storm(w2_unit *c, uint32_t bit, int spell, test_fn ok) {
    if (c->mp < 3 * w2_spell_cost(spell)) return 0;
    return try_cast(c, bit, spell, nearest_pick, ok, ON_UNIT) != NULL;
}

static int attack_back(w2_unit *c) {
    if (c->mp >= LOW_MANA || !c->attacker) return 0;
    w2_give_target(c, 0, 0, c->attacker, w2_act_defend);
    return 1;
}

static int go_home(w2_unit *c) {
    if (c->mp >= LOW_MANA) return 0;
    for (int i = 0; i < W2_UNIT_SLOTS; i++) {
        const w2_unit *t = &w2_units[i];
        if (t->owner != c->owner || (t->type != 80 && t->type != 81)) continue;
        w2_point at = t->at;
        if (w2_ai_set_order(c, AIO_DEFEND, at)) w2_give_target(c, at.x, at.y, NULL, w2_act_move);
        return 1;
    }
    return 0;
}


static int paladin_spell(w2_unit *c) {
    if (c->invis_time && try_cast(c, B_EXORCISM, SP_EXORCISM, random_pick, t_exorcism, AT_CELL)) return 1;
    if (marked(try_cast(c, B_HEAL, SP_HEAL, scan, t_heal, ON_UNIT), M_HEAL)) return 1;
    if (marked(try_cast(c, B_EXORCISM, SP_EXORCISM, scan, t_exorcism, ON_UNIT), M_EXORCISM)) return 1;
    return c->mp == FULL_MANA && marked(try_cast(c, B_VISION, SP_VISION, random_pick, t_vision, AT_CELL), M_VISION);
}

static int ogre_mage(w2_unit *c) {
    if (c->invis_time && try_cast(c, B_RUNES, SP_RUNES, random_pick, t_runes, AT_CELL)) return 1;
    w2_unit *t = try_cast(c, B_BLOODLUST, SP_BLOODLUST, scan, t_bloodlust, ON_UNIT);
    if (t) {
        t->rage_time = 1;
        return 1;
    }
    if (try_cast(c, B_RUNES, SP_RUNES, random_pick, t_runes, AT_CELL)) return 1;
    if (!(w2_spells_known[c->owner] & B_EYE) || c->mp != FULL_MANA) return 0;
    w2_set_next(c, SP_EYE);
    return 1;
}

static int mage(w2_unit *c) {
    if (c->invis_time) {
        if (storm(c, B_BLIZZARD, SP_BLIZZARD, t_storm_hidden)) return 1;
        if (try_cast(c, B_POLYMORPH, SP_POLYMORPH, random_pick, t_polymorph_hidden, AT_CELL)) return 1;
    }
    if (marked(try_cast(c, B_POLYMORPH, SP_POLYMORPH, scan, t_polymorph, ON_UNIT), M_POLYMORPH)) return 1;
    if (try_cast(c, B_FIREBALL, SP_FIREBALL, scan, t_fireball, ON_UNIT)) return 1;
    w2_unit *t = try_cast(c, B_INVISIBLE, SP_INVISIBLE, scan, t_invisible, ON_UNIT);
    if (t) {
        t->armor_time = 1; /* sic */
        return 1;
    }
    if (storm(c, B_BLIZZARD, SP_BLIZZARD, t_storm)) return 1;
    if ((t = try_cast(c, B_FLAME_SHIELD, SP_FLAME_SHIELD, scan, t_flame_shield, ON_UNIT))) {
        t->reload = 1;
        return 1;
    }
    if ((t = try_cast(c, B_SLOW, SP_SLOW, scan, t_slow, ON_UNIT))) {
        t->haste_time = -1;
        return 1;
    }
    return attack_back(c) || go_home(c);
}

static int death_knight(w2_unit *c) {
    if (c->invis_time) {
        if (storm(c, B_ROT, SP_ROT, t_storm_hidden)) return 1;
        if (try_cast(c, B_WHIRLWIND, SP_WHIRLWIND, random_pick, t_whirlwind_hidden, AT_CELL)) return 1;
    }
    if (marked(try_cast(c, B_RAISE_DEAD, SP_RAISE_DEAD, scan, t_raise, AT_CELL), M_RAISE)) return 1;
    w2_unit *t = try_cast(c, B_ARMOUR, SP_ARMOUR, scan, t_armour, ON_UNIT);
    if (t) {
        t->armor_time = 1;
        return 1;
    }
    if (storm(c, B_ROT, SP_ROT, t_storm)) return 1;
    if (marked(try_cast(c, B_DEATH_COIL, SP_DEATH_COIL, scan, t_coil_many, ON_UNIT), M_DRAIN)) return 1;
    if (marked(try_cast(c, B_DEATH_COIL, SP_DEATH_COIL, scan, t_coil_one, ON_UNIT), M_DRAIN)) return 1;
    if (marked(try_cast(c, B_WHIRLWIND, SP_WHIRLWIND, nearest_pick, t_whirlwind, ON_UNIT), M_WHIRLWIND)) return 1;
    if ((t = try_cast(c, B_HASTE, SP_HASTE, scan, t_haste, ON_UNIT))) {
        t->haste_time = 1;
        return 1;
    }
    return attack_back(c) || go_home(c);
}

int w2_ai_cast(w2_unit *c) {
    switch (c->type) {
    case 12: case 44: return paladin_spell(c);
    case 13: case 23: return ogre_mage(c);
    case 10: case 24: return mage(c);
    case 11: case 21: return death_knight(c);
    default: return 0;
    }
}
