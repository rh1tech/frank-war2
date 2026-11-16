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

/* frank-war2 engine: who can see a unit: the visibility mask and the masked
 * byte. */
#ifndef W2_SIGHT_H
#define W2_SIGHT_H

#include "state.h"

/* every slot */
void w2_visibility_pass(void);
/* for one record (units and the display's dead-building copies) */
void w2_mask_unit(w2_unit *u);
/* every slot (the show-map cheat clears every byte) */
void w2_masked_pass(void);

#endif
