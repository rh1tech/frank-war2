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

/* frank-war2 engine: the handlers of death, the circle of power, transports,
 * construction and repair. */
#ifndef W2_HANDLERS_H
#define W2_HANDLERS_H

#include "state.h"

int w2_dead_handler(w2_unit *u);           /* order 0: the slot is freed */
int w2_die_handler(w2_unit *u);            /* order 1 */
void w2_make_dead(w2_unit *u);
int w2_circle_handler(w2_unit *u);         /* order 59 */
int w2_building_wait_handler(w2_unit *u);  /* order 33 */
int w2_idle_handler(w2_unit *u);           /* orders that only wait */
int w2_near_transport(const w2_unit *u, const w2_unit *t);
int w2_enter_transport_handler(w2_unit *u); /* order 34 */
int w2_unload_all_handler(w2_unit *u);     /* order 29 */
int w2_builder_handler(w2_unit *u);        /* order 22 */
int w2_create_building_handler(w2_unit *u); /* order 28 */
int w2_repair_handler(w2_unit *u);         /* order 27 */

/* "random near spot" (two draws) */
w2_point w2_random_near(w2_point c);

#endif
