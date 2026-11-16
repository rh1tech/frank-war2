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

/* frank-war2 engine: the path search and taking a
 * path's next step. */
#include "search.h"
#include "corners.h"
#include "facing.h"
#include "footprint.h"
#include "hooks.h"
#include "ids.h"
#include "map.h"
#include "orders.h"
#include "tables.h"
#include "world.h"

#include <stddef.h>

#define FACE_NONE 0xFF
#define BIT_START 0x2000
#define BIT_LINE 0x8000
#define FOLLOW_LIMIT 50
#define CHEAP 7
#define TYPE_NON_AGGRESSIVE (0x00000100u | 0x00000200u | 0x04000000u | 0x02000000u)
#define ACTION_MOVE 3
#define SF_PAUSED 0x1000
#define SF_RETARGETED 0x4000
#define UF_TRAP 0xF000

/* the search in progress */
static struct {
    w2_unit *unit;
    w2_point start, goal, dist;
    unsigned mask;
    int shift;
    const uint8_t *pass_row, *enemy_row;
    /* the line walk's results */
    w2_point unblock;
    int unblock_face, unblock_cost;
} S;

static int k_of(w2_point p) { return p.y * w2_map_size + p.x; }
static int in_map(w2_point p) { return p.x >= 0 && p.y >= 0 && p.x < w2_map_size && p.y < w2_map_size; }
static w2_point step_of(w2_point p, int face) {
    p.x = (int16_t)(p.x + (w2_face_dx[face & 7] << S.shift));
    p.y = (int16_t)(p.y + (w2_face_dy[face & 7] << S.shift));
    return p;
}
static int same(w2_point a, w2_point b) { return a.x == b.x && a.y == b.y; }

/* pass-through */
static int passes(const w2_unit *m) {
    if (S.pass_row[m->owner]) return 1;
    if ((m->sflags & SF_PAUSED) || (m->uflags & UF_TRAP)) return 0;
    if (S.enemy_row[m->owner]) return 0;
    if (m->anim.action == ACTION_MOVE) return 1;
    return (m->sflags & SF_RETARGETED) != 0;
}

/* the cell's square bits as the search sees them */
static unsigned seen(w2_point p) {
    int k = k_of(p);
    unsigned sq = w2_squares[k];
    if ((sq & SQB_MAN) && passes(w2_ground_units[k])) sq &= ~(unsigned)SQB_MAN;
    return sq;
}

static void erase_from(w2_point c) {
    for (;;) {
        uint8_t *t = &w2_trav[k_of(c)];
        int f = *t;
        if (f == FACE_NONE) return;
        *t = FACE_NONE;
        c = step_of(c, f);
    }
}

/* 1 = clear, 0 = blocked */
static int line_walk(int cleanup) {
    w2_line line = {0, 0, 0, 0};
    int16_t sx = 0, sy = 0;
    S.unblock_cost = 0;
    S.unblock = S.start;
    w2_line_start(&line, S.start, S.goal);
    for (;;) {
        int f = w2_line_step(&line, &sx, &sy);
        w2_trav[k_of(S.unblock)] = cleanup ? FACE_NONE : (uint8_t)f;
        S.unblock.x = (int16_t)(S.unblock.x + (sx << S.shift));
        S.unblock.y = (int16_t)(S.unblock.y + (sy << S.shift));
        S.unblock_face = f;
        if (seen(S.unblock) & S.mask) break;
        if (++S.unblock_cost >= W2_PATH_STEPS) return 1;
        if (same(S.unblock, S.goal)) return 1;
    }
    w2_point x = S.unblock;
    S.unblock.x = (int16_t)(S.unblock.x - (sx << S.shift));
    S.unblock.y = (int16_t)(S.unblock.y - (sy << S.shift));
    uint16_t *b = &w2_squares[k_of(S.unblock)];
    *b = cleanup ? (uint16_t)(*b & ~(BIT_START | BIT_LINE)) : (uint16_t)(*b | BIT_START);
    while (!same(x, S.goal)) {
        uint16_t *q = &w2_squares[k_of(x)];
        *q = cleanup ? (uint16_t)(*q & ~(BIT_START | BIT_LINE)) : (uint16_t)(*q | BIT_LINE);
        w2_line_step(&line, &sx, &sy);
        x.x = (int16_t)(x.x + (sx << S.shift));
        x.y = (int16_t)(x.y + (sy << S.shift));
    }
    return 0;
}


static void target_box(int set) {
    int x1, y1, x2, y2;
    const w2_unit *t = S.unit->task.target.goal_unit;
    if (t) {
        x1 = t->at.x - 1, x2 = t->at.x + w2_size[t->type].x;
        y1 = t->at.y - 1, y2 = t->at.y + w2_size[t->type].y;
    } else {
        x1 = S.goal.x - 1, x2 = S.goal.x + 1;
        y1 = S.goal.y - 1, y2 = S.goal.y + 1;
    }
    if (S.shift) x1 &= ~1, y1 &= ~1, x2 = (x2 + 1) & ~1, y2 = (y2 + 1) & ~1;
    int s = 1 << S.shift;
    for (int y = y1; y <= y2; y += s)
        for (int x = x1; x <= x2; x += s) {
            w2_point p = {(int16_t)x, (int16_t)y};
            if (!in_map(p)) continue;
            uint16_t *q = &w2_squares[k_of(p)];
            *q = set ? (uint16_t)(*q | BIT_LINE) : (uint16_t)(*q & ~(BIT_START | BIT_LINE));
        }
}

/* follow the obstacle on side d; 1 and *meet on success */
static int follow(int d, w2_point *meet) {
    w2_point c = S.unblock;
    int f = S.unblock_face;
    for (int n = 0; n < FOLLOW_LIMIT; n++) {
        f = (f + d) & 7;
        int f0 = f;
        for (;;) {
            w2_point nx = step_of(c, f);
            if (!in_map(nx)) return 0;
            unsigned sq = seen(nx);
            if (sq & S.mask) {
                f = (f + d) & 7;
                if (f == f0) return 0;
                continue;
            }
            if (sq & BIT_START) return 0;
            if (w2_trav[k_of(c)] != FACE_NONE) erase_from(c);
            w2_trav[k_of(c)] = (uint8_t)f;
            if (sq & BIT_LINE) {
                *meet = nx;
                return 1;
            }
            w2_point t = step_of(c, f + d);
            if (in_map(t) && (w2_squares[k_of(t)] & BIT_LINE)) {
                *meet = c;
                return 1;
            }
            c = nx;
            f = (f - 3 * d) & 7;
            break;
        }
    }
    return 0;
}

/* table: '.' none, 'R' reject, 'S' swap, 'a'+g merge into g, 'A'+g zig-zag via g */
#define M(g) ('a' + (g))
#define Z(g) ('A' + (g))
static const char straighten_table[8][8] = {
    /*        N     NE    E     SE    S     SW    W     NW */
    /* N  */ {'.', 'S', M(1), M(2), 'R', M(6), M(7), 'S'},
    /* NE */ {'.', '.', '.', Z(2), M(2), 'R', M(0), Z(0)},
    /* E  */ {M(1), 'S', '.', 'S', M(3), M(4), 'R', M(0)},
    /* SE */ {M(2), Z(2), '.', '.', '.', Z(4), M(4), 'R'},
    /* S  */ {'R', M(2), M(3), 'S', '.', 'S', M(5), M(6)},
    /* SW */ {M(6), 'R', M(4), Z(4), '.', '.', '.', Z(6)},
    /* W  */ {M(7), M(0), 'R', M(4), M(5), 'S', '.', 'S'},
    /* NW */ {'.', Z(0), M(0), 'R', M(6), Z(6), '.', '.'},
};

static int corner_free(w2_point t) { return !(w2_squares[k_of(t)] & S.mask) && w2_trav[k_of(t)] == FACE_NONE; }

/* the path's cost, or -1 if rejected */
static int straighten(w2_point e) {
    int cost, changed;
    do {
        changed = 0;
        cost = 0;
        w2_point c = S.start;
        while (!same(c, e)) {
            cost++;
            int a = w2_trav[k_of(c)];
            w2_point n = step_of(c, a), next = n;
            if (same(n, e)) break;
            int b = w2_trav[k_of(n)];
            char op = straighten_table[a & 7][b & 7];
            if (op == 'R') return -1;
            if (op >= 'a' && op < 'a' + 8) {
                w2_trav[k_of(c)] = (uint8_t)(op - 'a');
                w2_trav[k_of(n)] = FACE_NONE;
                next = step_of(n, b);
                changed = 1;
            } else if (op >= 'A' && op < 'A' + 8) {
                int g = op - 'A';
                w2_point t = step_of(c, g);
                if (corner_free(t)) {
                    w2_trav[k_of(c)] = (uint8_t)g;
                    w2_trav[k_of(t)] = (uint8_t)g;
                    w2_trav[k_of(n)] = FACE_NONE;
                    next = t;
                    changed = 1;
                }
            } else if (op == 'S') {
                w2_point t = step_of(c, b);
                if (corner_free(t)) {
                    w2_trav[k_of(c)] = (uint8_t)b;
                    w2_trav[k_of(t)] = (uint8_t)a;
                    w2_trav[k_of(n)] = FACE_NONE;
                    next = t;
                    changed = 1;
                }
            }
            c = next;
        }
    } while (changed);
    return cost;
}


static int turn_cost(w2_point e) {
    if (same(e, S.start)) return 0;
    w2_point p = w2_target_point(S.unit);
    int dx = p.x > e.x ? p.x - e.x : e.x - p.x, dy = p.y > e.y ? p.y - e.y : e.y - p.y;
    int d_max = dx > dy ? dx : dy, d_min = dx > dy ? dy : dx;
    int t_max = S.dist.x > S.dist.y ? S.dist.x : S.dist.y, t_min = S.dist.x > S.dist.y ? S.dist.y : S.dist.x;
    if (d_max < t_max) return d_max;
    if (d_max > t_max) return 0;
    return d_min < t_min ? d_min : 0;
}


static void extract(int k) {
    if (k > W2_PATH_STEPS) k = W2_PATH_STEPS;
    w2_point c = S.start;
    int i = 0;
    for (; i < k; i++) {
        uint8_t *t = &w2_trav[k_of(c)];
        int f = *t;
        *t = FACE_NONE;
        S.unit->path[i] = (uint8_t)f;
        c = step_of(c, f);
    }
    for (; i < W2_PATH_STEPS; i++) S.unit->path[i] = FACE_NONE;
    erase_from(c);
}


static void run(void) {
    if (line_walk(0)) {
        extract(S.unblock_cost);
        return;
    }
    w2_point e;
    int left_ok = 0, left_total = 0;
    if (follow(-1, &e)) {
        int cc = turn_cost(e), cost = cc ? straighten(e) : 0;
        if (cc && cost > 0) {
            extract(cost);
            left_ok = 1;
            left_total = cost + cc;
            if (left_total <= CHEAP) return;
        }
    }
    if (!left_ok) erase_from(S.start);

    line_walk(0);
    if (follow(+1, &e)) {
        int cc = turn_cost(e), cost = cc ? straighten(e) : 0;
        if (cc && cost > 0) {
            if (!left_ok || left_total > cc + cost) {
                extract(cost);
                return;
            }
        }
    }
    erase_from(S.start);
    if (left_ok) return;
    line_walk(0);
    extract(S.unblock_cost);
}

/* ---- the unit's side ---- */

static void deltas_for(const w2_unit *u) { S.shift = (u->uflags & UFB_EVEN) ? 1 : 0; }

int w2_path_next(const w2_unit *u, w2_point *next) {
    int i = u->task.target.retarget;
    if (i >= W2_PATH_STEPS || u->path[i] == FACE_NONE) return 0;
    deltas_for(u);
    *next = step_of(u->at, u->path[i]);
    return 1;
}

int w2_path_take(w2_unit *u, w2_point *next) {
    w2_path_next(u, next);
    if (w2_cell_has(next->x, next->y, w2_blocks(u->cls))) return 0;
    u->anim.face = u->path[u->task.target.retarget++];
    return 1;
}

void w2_path_reset(w2_unit *u) { u->task.target.retarget = W2_PATH_STEPS; }

int w2_path_compute(w2_unit *u) {
    w2_point next;
    int i = u->task.target.retarget;
    if (i < W2_PATH_STEPS && u->path[i] != FACE_NONE) return 1;

    S.unit = u;
    S.start = u->at;
    S.goal = w2_target_point(u);
    S.mask = w2_blocks(u->cls);
    u->task.target.retarget = 0;
    int neutral_row = u->attacker || (w2_type_flags[u->type] & TYPE_NON_AGGRESSIVE) ||
                      !w2_order_can_retarget(u->order);
    S.pass_row = w2_enemy[neutral_row ? W2_NEUTRAL_SLOT : u->owner];
    S.enemy_row = w2_enemy[u->owner];
    deltas_for(u);
    if (S.shift) S.goal.x &= ~1, S.goal.y &= ~1;
    S.dist.x = (int16_t)(S.goal.x > S.start.x ? S.goal.x - S.start.x : S.start.x - S.goal.x);
    S.dist.y = (int16_t)(S.goal.y > S.start.y ? S.goal.y - S.start.y : S.start.y - S.goal.y);
    if (!w2_valid_attacker(u) && w2_owner_type[u->owner] != OWNER_HUMAN && !u->invis_time)
        S.mask &= ~(unsigned)SQB_PLAYER_WALL;

    target_box(1);
    run();
    line_walk(1);
    target_box(0);
    return w2_path_next(u, &next);
}
