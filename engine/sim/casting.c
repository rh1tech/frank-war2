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

/* frank-war2 engine: spells from the order to the effect, and the rune table
 *. */
#include "casting.h"
#include "damage.h"
#include "facing.h"
#include "fog.h"
#include "hooks.h"
#include "ids.h"
#include "lifecycle.h"
#include "map.h"
#include "missiles.h"
#include "movestep.h"
#include "orders.h"
#include "orderstate.h"
#include "tables.h"
#include "world.h"

#include <stddef.h>
#include <string.h>

enum {
    SP_VISION = 38, SP_HEAL, SP_AREA_HEAL, SP_EXORCISM, SP_FLAME_SHIELD, SP_FIREBALL, SP_SLOW, SP_INVISIBLE,
    SP_POLYMORPH, SP_BLIZZARD, SP_EYE, SP_BLOODLUST, SP_RAISE_DEAD, SP_DEATH_COIL, SP_WHIRLWIND, SP_HASTE,
    SP_ARMOUR, SP_RUNES, SP_ROT
};
enum { FX_EXORCISM = 8, FX_HEAL = 9, FX_RUNE = 11, FX_SPARKLE = 22, FX_BOOM_FIRE = 23 };
#define TFB_UNDEAD 0x00008000u
#define TFB_LIVING 0x08000000u
#define CH_MAGIC 0x08u
#define CORPSE 105
#define SKELETON 55
#define CRITTER 57
#define EYE 45
#define NEUTRAL 15
#define RUNE_SLOTS 50
#define RUNE_LIFE 2048
#define RUNE_HIT 50
#define COIL_MAX 50

static const uint8_t cost_of[W2_LAST_SPELL - W2_FIRST_SPELL + 1] = {
    70, 6, 5, 4, 80, 100, 50, 200, 200, 25, 70, 50, 50, 100, 100, 50, 100, 200, 25,
};

static struct {
    uint8_t x[RUNE_SLOTS], y[RUNE_SLOTS];
    uint16_t timer[RUNE_SLOTS];
} runes;

static uint32_t tf(const w2_unit *u) { return w2_type_flags[u->type]; }
static int gone(const w2_unit *u) { return (u->sflags & (SFB_NEAR_DEAD | SFB_HIDDEN)) != 0; }
static int on_map(int x, int y) { return (unsigned)x < w2_map_size && (unsigned)y < w2_map_size; }
static w2_unit *ground_at(int x, int y) { return w2_ground_units[y * w2_map_size + x]; }

int w2_spell_cost(int order) {
    return order >= W2_FIRST_SPELL && order <= W2_LAST_SPELL ? cost_of[order - W2_FIRST_SPELL] : 0;
}

/* ---- giving and dispatching ---- */

void w2_act_spell(w2_unit *u) {
    if (w2_cheats & CH_MAGIC) u->mp = 0xFF;
    w2_set_next(u, w2_action_type);
    if (w2_orders[w2_action_type].flags & OF_AREA) u->task.target.goal_unit = NULL;
}

/* 1 when the order ends with pending guard */
static int give_up(w2_unit *u) {
    w2_set_next(u, ORD_GUARD);
    return 1;
}
static int lost_target(w2_unit *u) {
    const w2_unit *t = u->task.target.goal_unit;
    return t && !gone(t) ? 0 : give_up(u);
}
static int out_of_range(w2_unit *u) { return w2_in_range(u) ? 0 : give_up(u); }

static void face(w2_unit *u, int toward_unit) {
    u->anim.face = (uint8_t)(toward_unit ? w2_face_target(u) : w2_face_toward(u->at, u->task.target.goal));
    u->anim.draw |= DRAWB_REDRAW;
}

int w2_spell_area_handler(w2_unit *u) {
    if (out_of_range(u)) return 1;
    face(u, 0);
    return 0;
}

/* the unit and living dispatches: `refused` tells which targets cannot take the spell */
static int unit_dispatch(w2_unit *u, uint32_t refused, int unless) {
    if (lost_target(u) || out_of_range(u)) return 1;
    int has = (tf(u->task.target.goal_unit) & refused) != 0;
    if (has != unless) return give_up(u);
    face(u, 1);
    return 0;
}

int w2_spell_unit_handler(w2_unit *u) { return unit_dispatch(u, TFB_BUILDING, 0); }
int w2_spell_living_handler(w2_unit *u) { return unit_dispatch(u, TFB_LIVING, 1); }

/* ---- common steps ---- */

static int pay(w2_unit *u) {
    int c = w2_spell_cost(u->order);
    if (u->mp < c) return !give_up(u);
    u->mp = (uint8_t)(u->mp - c);
    return 1;
}

static void finish(w2_unit *u) {
    w2_set_next(u, ORD_GUARD);
    u->invis_time = 0;
}

/* "prepare": the target unit, or NULL if gone or unpaid */
static w2_unit *prepare(w2_unit *u) {
    if (lost_target(u) || !pay(u)) return NULL;
    return u->task.target.goal_unit;
}

static void sparkle_on(w2_unit *t, int order) {
    w2_effect_on(t, FX_SPARKLE);
    w2_spell_sound(t, order);
}

/* ---- area spells ---- */

static void vision_point(w2_unit *u, int x, int y) {
    if ((unsigned)x > w2_map_size || (unsigned)y > w2_map_size) return;
    w2_reveal(x, y, 19, u->owner);
    if (u->owner == w2_local_slot) w2_view_center(x, y);
    w2_effect_at(x * 32 + 8, y * 32 + 8, FX_SPARKLE);
    w2_spell_sound_at(x * 32 + 8, y * 32 + 8, SP_VISION);
}

static void sp_vision(w2_unit *u) {
    static const int8_t points[7][2] = {{0, 0}, {0, -8}, {0, 8}, {6, 4}, {6, -4}, {-6, 4}, {-6, -4}};
    if (!pay(u)) return;
    finish(u);
    for (int i = 0; i < 7; i++) vision_point(u, u->task.target.goal.x + points[i][0], u->task.target.goal.y + points[i][1]);
}

static void exorcise(w2_unit *u, w2_unit *t) {
    if (!t || !(tf(t) & TFB_UNDEAD)) return;
    unsigned dmg = u->mp / cost_of[SP_EXORCISM - W2_FIRST_SPELL];
    if (dmg > t->hp) dmg = t->hp;
    w2_effect_on(t, FX_EXORCISM);
    w2_spell_sound(t, SP_EXORCISM);
    w2_damage_unit(u, t, (uint8_t)dmg);
    u->mp = (uint8_t)(u->mp - dmg * cost_of[SP_EXORCISM - W2_FIRST_SPELL]);
}

static void visit(w2_unit *u, int x, int y) {
    if (on_map(x, y)) exorcise(u, ground_at(x, y));
}

static void sp_exorcism(w2_unit *u) {
    int x = u->task.target.goal.x, y = u->task.target.goal.y;
    finish(u);
    for (int d = 0; d <= 3 && u->mp >= cost_of[SP_EXORCISM - W2_FIRST_SPELL]; d++) {
        for (int c = x - d; c <= x + d; c++) {
            if ((unsigned)c >= w2_map_size) continue;
            visit(u, c, y + d);
            visit(u, c, y - d);
        }
        for (int r = y - d + 1; r < y + d; r++) {
            if ((unsigned)r >= w2_map_size) continue;
            visit(u, x + d, r);
            visit(u, x - d, r);
        }
    }
}

static void sp_fireball(w2_unit *u) {
    if (!pay(u)) return;
    finish(u);
    w2_cast_fireball(u);
}

static void sp_storm(w2_unit *u, void (*fire)(w2_unit *, int)) {
    if (!pay(u)) return;
    w2_spell_sound(u, u->order);
    for (int i = 0; i < 5; i++) fire(u, 10);
    u->invis_time = 0;
}
static void sp_blizzard(w2_unit *u) { sp_storm(u, w2_cast_blizzard); }
static void sp_rot(w2_unit *u) { sp_storm(u, w2_cast_rot); }

static void sp_raise_dead(w2_unit *u) {
    int cost = cost_of[SP_RAISE_DEAD - W2_FIRST_SPELL];
    finish(u);
    for (int i = 0; i < W2_UNIT_SLOTS && u->mp >= cost; i++) {
        w2_unit *c = &w2_units[i];
        if (c->type != CORPSE || !(c->sflags & SFB_DYING) || (c->sflags & (SFB_DEAD | SFB_FREE | SFB_HIDDEN))) continue;
        int dx = u->task.target.goal.x - c->at.x, dy = u->task.target.goal.y - c->at.y;
        if (dx * dx + dy * dy > 36) continue;
        w2_unit *s = w2_create_unit(c->at.x * 32, c->at.y * 32, SKELETON, u->owner);
        if (s) {
            w2_effect_on(s, FX_SPARKLE);
            w2_spell_sound(s, SP_RAISE_DEAD);
            c->sflags |= SFB_HIDDEN;
        }
        u->mp = (uint8_t)(u->mp - cost);
    }
}

/* Death Coil */
typedef struct {
    int16_t x, y, hp;
    uint8_t air;
} victim;

static int can_drain(const w2_unit *t, const w2_unit *from) {
    return t && t->owner != from->owner && !gone(t) && (tf(t) & TFB_LIVING);
}

static int gather_victims(const w2_unit *u, victim *v) {
    int n = 0;
    for (int y = u->task.target.goal.y - 2; y <= u->task.target.goal.y + 2; y++)
        for (int x = u->task.target.goal.x - 2; x <= u->task.target.goal.x + 2; x++) {
            if (!on_map(x, y)) continue;
            for (int air = 0; air < 2; air++) {
                const w2_unit *t = (air ? w2_air_units : w2_ground_units)[y * w2_map_size + x];
                if (can_drain(t, u)) v[n++] = (victim){(int16_t)x, (int16_t)y, (int16_t)t->hp, (uint8_t)air};
            }
        }
    for (int i = 0; i + 1 < n; i++)
        for (int j = i + 1; j < n; j++)
            if (v[i].hp > v[j].hp) {
                victim t = v[i];
                v[i] = v[j], v[j] = t;
            }
    return n;
}

static void sp_death_coil(w2_unit *u) {
    victim v[2 * 25];
    if (!pay(u)) return;
    finish(u);
    int n = gather_victims(u, v), total = 0, k = 0;
    while (k < n && total + v[k].hp <= COIL_MAX) total += v[k++].hp;
    if (k < n && total < COIL_MAX) {
        v[k].hp = (int16_t)(COIL_MAX - total);
        total = COIL_MAX;
        k++;
    }
    for (int i = 0; i < k; i++) {
        w2_unit *t = (v[i].air ? w2_air_units : w2_ground_units)[v[i].y * w2_map_size + v[i].x];
        u->task.target.goal_unit = t;
        w2_missile *m = w2_fire(u);
        w2_spell_sound(t, SP_DEATH_COIL);
        if (m) m->damage = (uint8_t)v[i].hp;
    }
    unsigned hp = u->hp + total;
    u->hp = (uint16_t)(hp > w2_hp[u->type] ? w2_hp[u->type] : hp);
}

static void sp_whirlwind(w2_unit *u) {
    if (!pay(u)) return;
    finish(u);
    w2_cast_whirlwind(u);
    w2_spell_sound(u, SP_WHIRLWIND);
}

/* ---- unit spells ---- */

static void sp_heal(w2_unit *u) {
    if (lost_target(u)) return;
    finish(u);
    w2_unit *t = u->task.target.goal_unit;
    int per = cost_of[SP_HEAL - W2_FIRST_SPELL];
    unsigned lost = (uint16_t)(w2_hp[t->type] - t->hp), can = u->mp / per;
    if (!lost) return;
    if (can > 40) can = 40;
    unsigned healed = lost < can ? lost : can;
    if (!healed) return;
    t->hp = (uint16_t)(t->hp + healed);
    u->mp = (uint8_t)(u->mp - healed * per);
    w2_effect_on(t, FX_HEAL);
    w2_spell_sound(t, SP_HEAL);
}

static void sp_flame_shield(w2_unit *u) {
    if (lost_target(u)) return;
    finish(u);
    w2_unit *t = u->task.target.goal_unit;
    if (t->reload || (tf(t) & TFB_FLYER) || !pay(u)) return;
    t->reload = 500;
    w2_cast_fireshield(u);
    w2_spell_sound(t, SP_FLAME_SHIELD);
}

static void sp_slow(w2_unit *u) {
    w2_unit *t = prepare(u);
    if (!t) return;
    finish(u);
    t->haste_time = (int16_t)(t->haste_time < 0 ? -1000 : t->haste_time - 1000);
    sparkle_on(t, SP_SLOW);
}

static void sp_haste(w2_unit *u) {
    w2_unit *t = prepare(u);
    if (!t) return;
    finish(u);
    t->haste_time = (int16_t)(t->haste_time > 0 ? 1000 : t->haste_time + 1000);
    sparkle_on(t, SP_HASTE);
}

static void sp_invisible(w2_unit *u) {
    w2_unit *t = prepare(u);
    if (!t) return;
    finish(u);
    t->invis_time = 2000;
    sparkle_on(t, SP_INVISIBLE);
}

static void sp_bloodlust(w2_unit *u) {
    w2_unit *t = prepare(u);
    if (!t) return;
    finish(u);
    t->rage_time = 1000;
    sparkle_on(t, SP_BLOODLUST);
}

static void sp_armour(w2_unit *u) {
    w2_unit *t = prepare(u);
    if (!t) return;
    finish(u);
    t->armor_time = 500;
    if (t->hp >= 2) t->hp >>= 1;
    sparkle_on(t, SP_ARMOUR);
}

static void sp_polymorph(w2_unit *u) {
    w2_unit *t = prepare(u);
    if (!t) return;
    finish(u);
    int px = t->at.x * 32, py = t->at.y * 32;
    w2_kill(t);
    t->sflags |= SFB_HIDDEN;
    t->anim.draw |= DRAWB_REDRAW;
    w2_create_unit(px, py, CRITTER, NEUTRAL);
    w2_effect_at(px + 16, py + 16, FX_SPARKLE);
    w2_spell_sound(t, SP_POLYMORPH);
}

static void sp_eye(w2_unit *u) {
    if (!pay(u)) return;
    finish(u);
    w2_unit *eye = w2_create_near(u->at.x, u->at.y, EYE, u->owner, w2_size[EYE]);
    if (eye) w2_spell_sound(eye, SP_EYE);
}

/* ---- runes ---- */

void w2_runes_clear(void) { memset(&runes, 0, sizeof runes); }

static int rune_on(int x, int y) {
    for (int i = 0; i < RUNE_SLOTS; i++)
        if (runes.timer[i] && runes.x[i] == x && runes.y[i] == y) return 1;
    return 0;
}

static int lay_rune(int x, int y) {
    if (!on_map(x, y) || ground_at(x, y) || rune_on(x, y)) return 0;
    for (int i = 0; i < RUNE_SLOTS; i++)
        if (!runes.timer[i]) {
            runes.x[i] = (uint8_t)x, runes.y[i] = (uint8_t)y;
            runes.timer[i] = RUNE_LIFE;
            w2_effect_at(x * 32 + 16, y * 32 + 16, FX_RUNE);
            return 1;
        }
    return 0;
}

static void sp_runes(w2_unit *u) {
    static const int8_t around[5][2] = {{0, 0}, {0, -1}, {1, 0}, {0, 1}, {-1, 0}};
    if (!pay(u)) return;
    finish(u);
    int x = u->task.target.goal.x, y = u->task.target.goal.y, laid = 0;
    for (int i = 0; i < 5; i++) laid += lay_rune(x + around[i][0], y + around[i][1]);
    u->mp = (uint8_t)(u->mp + cost_of[SP_RUNES - W2_FIRST_SPELL] / 5 * (5 - laid));
    w2_spell_sound_at(x * 32 + 16, y * 32 + 16, SP_RUNES);
}

void w2_runes_pass(void) {
    for (int i = 0; i < RUNE_SLOTS; i++) {
        if (!runes.timer[i]) continue;
        runes.timer[i]--;
        int x = runes.x[i], y = runes.y[i];
        if ((runes.timer[i] & 0xFF) == 1) w2_effect_at(x * 32 + 16, y * 32 + 16, FX_RUNE);
        w2_unit *t = ground_at(x, y);
        if (!t) continue;
        runes.timer[i] = 0;
        w2_sound_explode(x, y);
        w2_effect_at(x * 32 + 16, y * 32 + 16, FX_BOOM_FIRE);
        if (t->armor_time) continue;
        if (t->hp <= RUNE_HIT) w2_kill(t);
        else t->hp -= RUNE_HIT;
    }
}

/* ---- the effect table ---- */

void w2_spell_hit(w2_unit *u) {
    static void (*const effect[])(w2_unit *) = {
        sp_vision,  sp_heal,      NULL,            sp_exorcism, sp_flame_shield, sp_fireball, sp_slow,
        sp_invisible, sp_polymorph, sp_blizzard, sp_eye,      sp_bloodlust,    sp_raise_dead,
        sp_death_coil, sp_whirlwind, sp_haste,   sp_armour,   sp_runes,        sp_rot,
    };
    if (u->order < W2_FIRST_SPELL || u->order > W2_LAST_SPELL) return;
    void (*fx)(w2_unit *) = effect[u->order - W2_FIRST_SPELL];
    if (fx) fx(u);
}
