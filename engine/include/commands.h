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

/* frank-war2 engine: the players' command packets. */
#ifndef W2_COMMANDS_H
#define W2_COMMANDS_H

#include <stdint.h>

/* dispatch one command of `from` (the active slot is set by the caller);
 * data is the packet's data bytes */
void w2_command(int from, int type, const uint8_t *data, int len);

#endif
