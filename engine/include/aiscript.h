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

/* frank-war2 engine: the AI script engine. */
#ifndef W2_AISCRIPT_H
#define W2_AISCRIPT_H

/* MAINDAT 1114; 0 on success */
int w2_ai_load(void);
/* "at map start", step 2: set up slots 0..7 and run each script once */
void w2_ai_scripts_start(void);
/* "every tick": the computer slots' scripts */
void w2_ai_scripts_run(void);

#endif
