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

/* frank-war2 engine: the computer's worker and tanker strategy. */
#ifndef W2_AIWORKERS_H
#define W2_AIWORKERS_H

#include "state.h"

void w2_ai_workers_reset(void);
/* a dying computer worker: its tasks are cleared */
void w2_ai_worker_lost(w2_unit *u);
/* 1 if an order was given */
int w2_worker_strategy(w2_unit *u);
/* the "can build" table: slot p may build type (either race's number) */
int w2_can_build(int p, int type);

#endif
