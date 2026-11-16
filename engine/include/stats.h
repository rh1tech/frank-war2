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

/* frank-war2 engine front end: the PSX mission-end statistics screen. */
#ifndef W2_STATS_H
#define W2_STATS_H

#include <stdint.h>
#include "ui.h"

/* victory or not; mission: the campaign mission index, or -1 in a custom game; the campaign score
 * after this game; cheated: the local player sent a cheat word */
void w2_stats_start(int victory, int mission, uint32_t campaign_score, int cheated);
int w2_stats_frame(const w2_ui_input *in); /* 0 when it is over */

#endif
