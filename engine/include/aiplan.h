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

/* frank-war2 engine: the AI's build-list marks, its unit alerts and the
 * strategy pass schedule. */
#ifndef W2_AIPLAN_H
#define W2_AIPLAN_H

#include "state.h"

/* "at map start", steps 1–3 */
void w2_ai_start(void);
/* the built-flag recompute from existing buildings (step 4) */
void w2_ai_mark_existing(void);
/* the strategy pass, every tick */
void w2_ai_strategy_pass(void);
/* and the kill side */
void w2_ai_unit_created(w2_unit *u);
void w2_ai_unit_killed(w2_unit *u);
/* "requesting" for a slot without workers */
void w2_ai_request_next(int slot);

#endif
