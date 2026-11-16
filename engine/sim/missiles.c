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

/* frank-war2 engine: missiles (RNG sites). */
#include "missiles.h"
#include "anim.h"
#include "damage.h"
#include "facing.h"
#include "hooks.h"
#include "ids.h"
#include "map.h"
#include "rng.h"
#include "tables.h"
#include "world.h"

#include <stddef.h>
#include <string.h>

/* missile flags and behaviours */
enum { MF_FREE = 0x01, MF_HIDDEN = 0x02 };
enum { A_INIT, A_MOVE_LOOP, A_MOVE_LINEAR, A_WIND, A_RAIN, A_STAY, A_FINISH, A_FIREBALL, A_FIRESHIELD, A_FIRESPIN,
       A_BLIZZARD, A_ROT, A_TYPHOON, A_MARKER, A_NONE };
/* missile animations: init, move, finish */
enum { MS_INIT, MS_MOVE, MS_FINISH };
/* missile types used by name */
enum { T_FIREBALL = 2, T_FIRESHIELD = 3, T_FLAMESPIN = 4, T_BLIZZARD = 5, T_ROT = 6, T_SHELL = 7, T_WHIRLWIND = 12,
       T_STONE = 13, T_BOLT = 14, T_TORPEDO_A = 17, T_TORPEDO_B = 18, T_CATAPULT_HIT = 21, T_BOOM = 23,
       T_CANNON_BALL = 24, T_CANNON_FIRE = 25, T_CANNON_BOOM = 26 };

/* per type, the order after init, speed, splash, area damage ignores armor, minimum range */
typedef struct {
    uint8_t order, speed, splash, no_armor, min_range;
} kind;
static const kind kinds[W2_MISSILE_TYPES] = {
    [0] = {A_MOVE_LOOP, 16, 0, 0, 0},   [1] = {A_FIREBALL, 12, 0, 1, 0},   [2] = {A_FIREBALL, 12, 0, 1, 0},
    [3] = {A_FIRESHIELD, 12, 0, 0, 0},  [4] = {A_FIRESPIN, 12, 0, 1, 0},   [5] = {A_BLIZZARD, 12, 0, 1, 0},
    [6] = {A_ROT, 12, 0, 1, 0},         [7] = {A_MOVE_LOOP, 12, 1, 0, 2},  [8] = {A_MOVE_LOOP, 12, 0, 0, 0},
    [9] = {A_MOVE_LOOP, 12, 0, 0, 0},   [10] = {A_MOVE_LOOP, 12, 0, 0, 0}, [11] = {A_STAY, 0, 0, 0, 0},
    [12] = {A_TYPHOON, 12, 0, 1, 0},    [13] = {A_MOVE_LINEAR, 8, 1, 0, 3}, [14] = {A_MOVE_LOOP, 8, 1, 0, 3},
    [15] = {A_MOVE_LOOP, 12, 0, 0, 0},  [16] = {A_MOVE_LOOP, 12, 0, 0, 0}, [17] = {A_MOVE_LOOP, 16, 0, 0, 0},
    [18] = {A_MOVE_LOOP, 16, 0, 0, 0},  [19] = {A_STAY, 0, 0, 0, 0},       [20] = {A_STAY, 0, 0, 0, 0},
    [21] = {A_STAY, 0, 0, 0, 0},        [22] = {A_STAY, 0, 0, 0, 0},       [23] = {A_STAY, 0, 0, 0, 0},
    [24] = {A_MOVE_LINEAR, 16, 1, 0, 2}, [25] = {A_STAY, 0, 0, 0, 0},      [26] = {A_STAY, 0, 0, 0, 0},
    [27] = {A_MOVE_LOOP, 12, 0, 0, 0},  [28] = {A_MARKER, 0, 0, 0, 0},     [29] = {A_NONE, 0, 0, 0, 0},
};

int w2_missile_splash(int type) { return kinds[type].splash; }
int w2_missile_no_armor(int type) { return kinds[type].no_armor; }
int w2_missile_min_range(int type) { return kinds[type].min_range; }

static int anim_of(int action) {
    if (action == A_INIT || action == A_NONE) return MS_INIT;
    return action == A_FINISH ? MS_FINISH : MS_MOVE;
}

static void set_action(w2_missile *m, int action) {
    m->order = (uint8_t)action;
    w2_anim_set_missile(m, anim_of(action));
}

static w2_point centre_of(const w2_unit *u) {
    w2_point c = {(int16_t)(u->anim.pix.x + w2_size[u->type].x * 16), (int16_t)(u->anim.pix.y + w2_size[u->type].y * 16)};
    return c;
}

w2_missile *w2_missile_slot(void) {
    for (int s = 0; s < W2_MISSILE_SLOTS; s++)
        if (w2_missiles[s].flags & MF_FREE) {
            memset(&w2_missiles[s], 0, sizeof w2_missiles[s]);
            return &w2_missiles[s];
        }
    return NULL;
}

static int abs16(int v) { return v < 0 ? -v : v; }

/* the line to the target point and the step counter */
static void aim(w2_missile *m, int min_pixels) {
    w2_line_start(&m->line, m->anim.pix, m->target.goal);
    int dx = abs16(m->anim.pix.x - m->target.goal.x), dy = abs16(m->anim.pix.y - m->target.goal.y);
    int n = dx > dy ? dx : dy;
    if (n < min_pixels) n = min_pixels;
    m->target.steps = (int16_t)n;
    m->target.build_at.x = 0;                    /* travelled */
    m->target.build_at.y = (int16_t)((n + 4) / 5); /* segment */
}

static void make_effect(w2_missile *m, int x, int y, int type) {
    m->type = (uint8_t)type;
    m->flags = MF_HIDDEN;
    m->anim.pix.x = (int16_t)x, m->anim.pix.y = (int16_t)y;
    m->anim.draw |= DRAWB_REDRAW;
    set_action(m, A_INIT);
}

w2_missile *w2_effect_at(int x, int y, int type) {
    w2_missile *m = w2_missile_slot();
    if (m) make_effect(m, x, y, type);
    return m;
}

void w2_effect_explosion(const w2_unit *u) {
    w2_point c = centre_of(u);
    w2_effect_at(c.x, c.y - 8, T_BOOM);
}

void w2_effect_on(const w2_unit *u, int type) {
    w2_effect_at(u->anim.pix.x + w2_box[u->type].x / 2, u->anim.pix.y + w2_box[u->type].y / 2 - 4, type);
}


static w2_missile *fire(w2_unit *u, w2_unit *target, int tower) {
    w2_missile *m = w2_missile_slot();
    if (!m) return NULL;
    int type = w2_missile_kind[u->type];
    m->owner = u;
    m->type = (uint8_t)type;
    m->flags = MF_HIDDEN;
    m->anim.pix = centre_of(u);
    m->anim.face = (uint8_t)(tower ? w2_face_toward(u->at, target->at) : w2_face_target(u));
    m->anim.frame = 0;
    m->anim.draw |= DRAWB_REDRAW;
    m->target.goal_unit = target;
    if (target)
        m->target.goal = centre_of(target);
    else
        m->target.goal.x = (int16_t)(u->task.target.goal.x * 32 + 16),
        m->target.goal.y = (int16_t)(u->task.target.goal.y * 32 + 16);
    m->damage = kinds[type].splash ? (uint8_t)w2_sum_damage(u) : w2_damage_roll(u, target);
    if (!tower) {
        m->target.goal.x = (int16_t)(m->target.goal.x + (int)(w2_rng(0x60) & 7) - 3);
        m->target.goal.y = (int16_t)(m->target.goal.y + (int)(w2_rng(0x60) & 7) - 3);
    }
    int min = kinds[type].min_range * 32;
    if (!tower && min > 64 && w2_owner_type[u->owner] == OWNER_COMPUTER) {
        w2_point c = u->task.target.goal;
        if (w2_squares[c.y * w2_map_size + c.x] & (SQB_PLAYER_WALL | SQB_COMPUTER_WALL)) min = 64;
    }
    aim(m, min);
    set_action(m, A_INIT);
    if (!tower && (type == T_CANNON_BALL || type == T_SHELL)) w2_effect_at(m->anim.pix.x, m->anim.pix.y, T_CANNON_FIRE);
    return m;
}

w2_missile *w2_fire(w2_unit *u) {
    if (u->task.target.goal_unit == u) {
        u->task.target.goal_unit = NULL;
        return NULL;
    }
    return fire(u, u->task.target.goal_unit, 0);
}

void w2_fire_tower(w2_unit *u, w2_unit *target) { fire(u, target, 1); }

w2_missile *w2_building_fire(int type) {
    w2_missile *m = w2_missile_slot();
    if (m) make_effect(m, 0, 0, type);
    return m;
}

/* ---- area damage ---- */

#define HITS_MAX 99
static const w2_unit *hit[HITS_MAX];
static int nhit;

static int already(const w2_unit *u) {
    for (int i = 0; i < nhit; i++)
        if (hit[i] == u) return 1;
    if (nhit == HITS_MAX) return 1;
    hit[nhit++] = u;
    return 0;
}

static void area_unit(const w2_missile *m, w2_unit *u, w2_point p) {
    if (!u || u == m->owner || already(u)) return;
    w2_point c = centre_of(u);
    int ex = (p.x - c.x) * (p.x - c.x), ey = (p.y - c.y) * (p.y - c.y), e = ex > ey ? ex : ey;
    if (e > 1791) return;
    int d = e > 511 ? m->damage / 4 : m->damage;
    if (!kinds[m->type].no_armor) {
        d -= w2_armor_of(u);
        if (d <= 0) return;
    }
    int h = (d + 1) / 2;
    d = h + (int)(w2_rng(0x63) % (unsigned)(h + 1));
    w2_damage_unit(m->owner, u, (uint8_t)d);
}

void w2_area_damage(const w2_missile *m, int with_flyers) {
    w2_point p = m->anim.pix;
    int cx = p.x / 32, cy = p.y / 32;
    nhit = 0;
    w2_damage_wall(cx, cy, m->damage);
    w2_damage_wall(cx + 1, cy, m->damage / 4);
    w2_damage_wall(cx - 1, cy, m->damage / 4);
    w2_damage_wall(cx, cy + 1, m->damage / 4);
    w2_damage_wall(cx, cy - 1, m->damage / 4);
    int in = cx >= 0 && cy >= 0 && cx < w2_map_size && cy < w2_map_size;
    if (in) area_unit(m, w2_ground_units[cy * w2_map_size + cx], p);
    for (int y = cy - 3; y <= cy + 3; y++)
        for (int x = cx - 3; x <= cx + 3; x++) {
            if (x < 0 || y < 0 || x >= w2_map_size || y >= w2_map_size) continue;
            area_unit(m, w2_ground_units[y * w2_map_size + x], p);
            if (with_flyers) area_unit(m, w2_air_units[y * w2_map_size + x], p);
        }
}

/* ---- dispatch ---- */

static void finish(w2_missile *m) { set_action(m, A_FINISH); }

static void step(w2_missile *m, int speed) {
    int16_t sx, sy;
    w2_line_step(&m->line, &sx, &sy);
    m->anim.pix.x = (int16_t)(m->anim.pix.x + sx * speed);
    m->anim.pix.y = (int16_t)(m->anim.pix.y + sy * speed);
    m->target.steps = (int16_t)(m->target.steps - speed);
    m->anim.draw |= DRAWB_REDRAW;
}

static void on_init(w2_missile *m) {
    m->flags &= (uint8_t)~MF_HIDDEN;
    set_action(m, kinds[m->type].order);
    if (m->type == T_CATAPULT_HIT || m->type == T_CANNON_BOOM) w2_missile_sound(m);
}

static void on_move_loop(w2_missile *m) {
    step(m, kinds[m->type].speed);
    if (m->target.steps < 0) finish(m);
    w2_rng(0x61);
}

static void on_move_linear(w2_missile *m) {
    on_move_loop(m);
    m->target.build_at.x = (int16_t)(m->target.build_at.x + kinds[m->type].speed);
    static const uint8_t frames[5] = {0, 5, 10, 5, 0};
    for (int i = 0; i < 5; i++)
        if ((i + 1) * m->target.build_at.y > m->target.build_at.x) {
            m->anim.frame = frames[i];
            m->anim.draw |= DRAWB_REDRAW;
            w2_rng(0x62);
            return;
        }
}

static void on_fireball(w2_missile *m) {
    w2_rng(0x67);
    step(m, m->target.steps < 50 ? 6 : 12);
    if (m->target.steps >= 50) return;
    if (m->life > (m->damage == 40 ? 40 : 25)) {
        finish(m);
        return;
    }
    if (++m->life % 8) return;
    w2_missile *boom = w2_missile_slot();
    if (!boom) return;
    w2_sound_explode(m->anim.pix.x / 32, m->anim.pix.y / 32);
    w2_area_damage(m, 1);
    make_effect(boom, m->anim.pix.x, m->anim.pix.y, T_BOOM);
}

static void on_finish(w2_missile *m) {
    w2_missile_sound(m);
    if (kinds[m->type].splash) {
        int flyers = m->type == T_CANNON_BALL && m->target.goal_unit && w2_move_class[m->target.goal_unit->type] == 1;
        w2_area_damage(m, flyers);
    } else if (m->target.goal_unit) {
        w2_damage_unit(m->owner, m->target.goal_unit, m->damage);
    } else {
        w2_damage_wall(m->anim.pix.x / 32, m->anim.pix.y / 32, m->damage);
    }
    switch (m->type) {
    case T_STONE: case T_BOLT: w2_effect_at(m->anim.pix.x, m->anim.pix.y, T_CATAPULT_HIT); break;
    case T_CANNON_BALL: case T_SHELL: w2_effect_at(m->anim.pix.x, m->anim.pix.y, T_CANNON_BOOM); break;
    case T_TORPEDO_A: case T_TORPEDO_B: w2_effect_at(m->anim.pix.x, m->anim.pix.y, T_BOOM); break;
    default: break;
    }
    m->flags = MF_FREE;
}

/* ---- spell missiles ---- */

static const int8_t spin_x[51] = {1,  4,  7,  10,  13,  16,  19,  22,  25,  28,  30,  31,  32,  32,  32,  31, 30,
                                  28, 25, 22, 19,  16,  13,  10,  7,   4,   1,   -2,  -5,  -8,  -11, -14, -17, -20,
                                  -23, -25, -27, -28, -28, -28, -27, -26, -24, -22, -19, -16, -13, -10, -7,  -4,  -1};
static const int8_t spin_y[51] = {-34, -34, -34, -33, -32, -31, -30, -28, -26, -23, -20, -17, -14, -11, -8,  -5, -2,
                                  1,   4,   6,   8,   9,   10,  11,  12,  12,  12,  12,  11,  11,  10,  8,   7,  5,
                                  2,   -1,  -4,  -7,  -10, -13, -16, -19, -22, -25, -27, -29, -31, -32, -33, -34, -34};

static void spin_place(w2_missile *m) {
    w2_point c = centre_of(m->owner);
    m->anim.pix.x = (int16_t)(c.x + spin_x[m->data]), m->anim.pix.y = (int16_t)(c.y + spin_y[m->data]);
    m->anim.draw |= DRAWB_REDRAW;
}

static void flame_spin(w2_unit *on, int index, int frame) {
    w2_missile *m = w2_missile_slot();
    if (!m) return;
    m->owner = on;
    m->type = T_FLAMESPIN;
    m->flags = MF_HIDDEN;
    m->damage = 4;
    m->life = (int16_t)(512 + 3 * frame);
    m->data = (int16_t)index;
    m->anim.frame = (uint8_t)frame;
    spin_place(m);
    set_action(m, A_INIT);
}

static void on_fireshield(w2_missile *m) {
    w2_rng(0x69);
    if (m->life == 0) {
        step(m, 12);
        if (m->target.steps <= 0) m->life = 1;
        return;
    }
    static const uint8_t frames[5] = {0, 4, 2, 3, 5};
    for (int i = 0; i < 5; i++) flame_spin(m->target.goal_unit, 10 * i, frames[i]);
    w2_sound_explode(m->anim.pix.x / 32, m->anim.pix.y / 32);
    finish(m);
}

static void on_flamespin(w2_missile *m) {
    if ((m->owner->sflags & SFB_NEAR_DEAD) || --m->life == 0) {
        finish(m);
        return;
    }
    m->data = (int16_t)((m->data + 1) % 51);
    spin_place(m);
    if ((m->life & 15) == 1) w2_area_damage(m, 1);
}

static void shard(w2_missile *m, w2_unit *caster, int left, w2_point target) {
    m->owner = caster;
    m->type = T_BLIZZARD;
    m->flags = MF_HIDDEN;
    m->damage = 10;
    m->life = (int16_t)left;
    m->target.goal = target;
    m->anim.pix.x = (int16_t)(target.x - 110 + (1 - (int)(w2_rng(0x64) % 3)) * -11);
    m->anim.pix.y = (int16_t)(target.y - 170 + (1 - (int)(w2_rng(0x64) % 3)) * -11);
    aim(m, 0);
    set_action(m, A_INIT);
}

static void on_blizzard(w2_missile *m) {
    step(m, 12);
    if (m->target.steps < 0) {
        finish(m);
        w2_area_damage(m, 1);
        if (m->life <= 0) return;
        m->life--;
        w2_missile *next = w2_missile_slot();
        if (!next) return;
        shard(next, m->owner, m->life, m->target.goal);
    }
    w2_rng(0x68);
}

static void on_rot(w2_missile *m) {
    if (m->life == 0) {
        finish(m);
        return;
    }
    m->life--;
    w2_area_damage(m, 1);
}

static void on_typhoon(w2_missile *m) {
    if (m->life & 1) w2_area_damage(m, 1);
    if (--m->life == 0) {
        finish(m);
        return;
    }
    int16_t sx, sy; /* a plain step: the counter keeps its creation value */
    w2_line_step(&m->line, &sx, &sy);
    m->anim.pix.x = (int16_t)(m->anim.pix.x + sx), m->anim.pix.y = (int16_t)(m->anim.pix.y + sy);
    m->anim.draw |= DRAWB_REDRAW;
    if (m->anim.pix.x == m->target.goal.x && m->anim.pix.y == m->target.goal.y) {
        m->target.goal.x = (int16_t)(m->anim.pix.x + (int)(w2_rng(0x6b) & 127) - 64);
        m->target.goal.y = (int16_t)(m->anim.pix.y + (int)(w2_rng(0x6b) & 127) - 64);
        w2_line_start(&m->line, m->anim.pix, m->target.goal);
    }
}

/* the caster's target point (drift) */
static w2_point spell_point(const w2_unit *u) {
    if (u->task.target.goal_unit) return centre_of(u->task.target.goal_unit);
    w2_point p = {(int16_t)(u->task.target.goal.x * 32 + 16), (int16_t)(u->task.target.goal.y * 32 + 16)};
    return p;
}

void w2_cast_blizzard(w2_unit *u, int shards) {
    w2_missile *m = w2_missile_slot();
    if (!m) return;
    w2_point t = {(int16_t)(u->task.target.goal.x * 32 + 16), (int16_t)(u->task.target.goal.y * 32 + 16)};
    t.x = (int16_t)(t.x + ((int)(w2_rng(0x65) % 5) - 2) * 32);
    t.y = (int16_t)(t.y + ((int)(w2_rng(0x65) % 5) - 2) * 32);
    shard(m, u, shards, t);
}

void w2_cast_rot(w2_unit *u, int waves) {
    w2_missile *m = w2_missile_slot();
    if (!m) return;
    m->owner = u;
    m->type = T_ROT;
    m->flags = MF_HIDDEN;
    m->damage = 10;
    m->life = (int16_t)waves;
    m->target.goal = spell_point(u);
    m->anim.pix.x = (int16_t)(m->target.goal.x + ((int)(w2_rng(0x66) % 5) - 2) * 32);
    m->anim.pix.y = (int16_t)(m->target.goal.y + ((int)(w2_rng(0x66) % 5) - 2) * 32);
    set_action(m, A_INIT);
}

static w2_missile *spell_line(w2_unit *u, int type, int damage) {
    w2_missile *m = w2_missile_slot();
    if (!m) return NULL;
    m->owner = u;
    m->type = (uint8_t)type;
    m->flags = MF_HIDDEN;
    m->damage = (uint8_t)damage;
    m->anim.pix = centre_of(u);
    m->anim.face = (uint8_t)w2_face_target(u);
    m->target.goal_unit = u->task.target.goal_unit;
    m->target.goal = spell_point(u);
    aim(m, 0);
    set_action(m, A_INIT);
    return m;
}

void w2_cast_fireball(w2_unit *u) { spell_line(u, T_FIREBALL, 40); }
void w2_cast_fireshield(w2_unit *u) { spell_line(u, T_FIRESHIELD, 0); }

void w2_cast_whirlwind(w2_unit *u) {
    w2_missile *m = w2_missile_slot();
    if (!m) return;
    m->owner = u;
    m->type = T_WHIRLWIND;
    m->flags = MF_HIDDEN;
    m->damage = 4;
    m->life = 800;
    m->target.goal = spell_point(u);
    m->anim.pix.x = (int16_t)(m->target.goal.x + (int)(w2_rng(0x6a) & 127) - 64);
    m->anim.pix.y = (int16_t)(m->target.goal.y + (int)(w2_rng(0x6a) & 127) - 64);
    aim(m, 0);
    set_action(m, A_INIT);
}

void w2_missile_dispatch(w2_missile *m) {
    switch (m->order) {
    case A_INIT: on_init(m); break;
    case A_MOVE_LOOP: case A_WIND: case A_RAIN: on_move_loop(m); break;
    case A_MOVE_LINEAR: on_move_linear(m); break;
    case A_STAY: m->flags = MF_FREE; break;
    case A_FINISH: on_finish(m); break;
    case A_FIREBALL: on_fireball(m); break;
    case A_FIRESHIELD: on_fireshield(m); break;
    case A_FIRESPIN: on_flamespin(m); break;
    case A_BLIZZARD: on_blizzard(m); break;
    case A_ROT: on_rot(m); break;
    case A_TYPHOON: on_typhoon(m); break;
    case A_MARKER: /* the selection marker hides at its script's end */
        if (!(m->flags & MF_HIDDEN)) {
            m->flags = MF_HIDDEN;
            w2_missile_redraw(m);
        }
        break;
    default: break;
    }
}
