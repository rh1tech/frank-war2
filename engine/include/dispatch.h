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

/* frank-war2 engine: each order's action routine and handler. */
#ifndef W2_DISPATCH_H
#define W2_DISPATCH_H

#include "state.h"

typedef void (*w2_action)(w2_unit *u);
/* the order's action routine, or NULL ("—") */
w2_action w2_order_action(int order);
/* run the current order's handler; 1 for "done" */
int w2_order_handler(w2_unit *u);

#endif
