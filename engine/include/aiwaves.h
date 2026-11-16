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

/* frank-war2 engine: the AI's strategy step. */
#ifndef W2_AIWAVES_H
#define W2_AIWAVES_H

/* "at map start": the unit values, sector types and first power map */
void w2_ai_strategy_init(void);

void w2_ai_power_map(void);
/* the power map and the attack waves */
void w2_ai_strategy_run(void);

void w2_ai_last_stand(int slot);

#endif
