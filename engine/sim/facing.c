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

/* frank-war2 engine: facings and the line stepper. */
#include "facing.h"
#include "ids.h"
#include "tables.h"

/* N, NE, E, SE, S, SW, W, NW */
const int8_t w2_face_dx[8] = {0, 1, 1, 1, 0, -1, -1, -1};
const int8_t w2_face_dy[8] = {-1, -1, 0, 1, 1, 1, 0, -1};

int w2_face_of_step(int sx, int sy) {
    for (int f = 0; f < 8; f++)
        if (w2_face_dx[f] == sx && w2_face_dy[f] == sy) return f;
    return 0; /* (0, 0) */
}

int w2_face_toward(w2_point s, w2_point d) {
    int dx = d.x - s.x, dy = d.y - s.y;
    int sx = dx >= 0 ? 1 : -1, sy = dy >= 0 ? 1 : -1;
    int ax = dx < 0 ? -dx : dx, ay = dy < 0 ? -dy : dy;
    if (ax >= ay) {
        int h = ax >> 1 ? ax >> 1 : 1;
        if (h > ay) sy = 0;
    } else {
        int h = ay >> 1 ? ay >> 1 : 1;
        if (h > ax) sx = 0;
    }
    return w2_face_of_step(sx, sy);
}

int w2_face_target(const w2_unit *u) {
    w2_point d = u->task.target.goal;
    const w2_unit *t = u->task.target.goal_unit;
    if (t) {
        d = t->at;
        if (w2_type_flags[t->type] & TFB_BUILDING) d.x++, d.y++;
    }
    return w2_face_toward(u->at, d);
}

int w2_face_broadside(int t, int f) {
    enum { N, NE, E, SE, S, SW, W, NW };
    /* rows: target N; target S; NE or SW; E or W; SE or NW */
    static const uint8_t rows[5][8] = {
        {W, E, E, E, E, W, W, W},       {E, E, E, E, E, W, W, W},       {NW, NW, SE, SE, SE, SE, NW, NW},
        {N, N, S, S, S, S, N, N},       {NE, NE, NE, NE, SW, SW, SW, SW},
    };
    static const uint8_t row_of[8] = {0, 2, 3, 4, 1, 2, 3, 4};
    return rows[row_of[t & 7]][f & 7];
}

/* the stepper state in the record: err = runner, err_reset = major distance,
 * ctrl = minor distance, steps = direction bits */
enum { LINE_X_POS = 1, LINE_Y_POS = 2, LINE_X_MAJOR = 4 };

void w2_line_start(w2_line *l, w2_point s, w2_point d) {
    int dx = d.x - s.x, dy = d.y - s.y;
    int ax = dx < 0 ? -dx : dx, ay = dy < 0 ? -dy : dy;
    uint16_t bits = (uint16_t)(l->steps & ~(LINE_X_POS | LINE_Y_POS | LINE_X_MAJOR));
    if (dx >= 0) bits |= LINE_X_POS;
    if (dy >= 0) bits |= LINE_Y_POS;
    if (ax >= ay) bits |= LINE_X_MAJOR;
    l->steps = bits;
    l->err_reset = (int16_t)(ax >= ay ? ax : ay);
    l->ctrl = (int16_t)(ax >= ay ? ay : ax);
    l->err = (int16_t)(l->err_reset >> 1 ? l->err_reset >> 1 : 1);
}

int w2_line_step(w2_line *l, int16_t *sx, int16_t *sy) {
    int major = 1, minor = 0;
    l->err = (int16_t)(l->err - l->ctrl);
    if (l->err <= 0) {
        minor = 1;
        l->err = (int16_t)(l->err + l->err_reset);
    }
    int x = l->steps & LINE_X_MAJOR ? major : minor, y = l->steps & LINE_X_MAJOR ? minor : major;
    *sx = (int16_t)(l->steps & LINE_X_POS ? x : -x);
    *sy = (int16_t)(l->steps & LINE_Y_POS ? y : -y);
    return w2_face_of_step(*sx, *sy);
}
