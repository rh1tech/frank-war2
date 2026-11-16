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

/* frank-war2 engine: the animation sequencer. */
#ifndef W2_ANIM_H
#define W2_ANIM_H

#include <stdint.h>
#include "state.h"

#define W2_MOBILE 58

/* the pass-wide states the sleeps read */
extern int8_t w2_anim_haste; /* -1 slowed, +1 hasted, 0 normal */
extern uint8_t w2_anim_loaded;
/* the unit the unit pass is processing: opcodes SOUND, ATTACK and NEUTRAL act on it */
extern w2_unit *w2_cur_unit;

/* the speed tables, per mobile type */
extern uint8_t w2_move_speed[W2_MOBILE], w2_attack_speed[W2_MOBILE], w2_attack_delay[W2_MOBILE];

/* read the script entry (MAINDAT 1115) and, the first time, the speed tables; 0 on success */
int w2_anim_load(void);
/* set animation */
void w2_anim_set_unit(w2_unit *u, int action);
void w2_anim_set_missile(w2_missile *m, int action);
/* one sequencer step; 1 if it reached END */
int w2_anim_step(w2_anim *a);

#endif
