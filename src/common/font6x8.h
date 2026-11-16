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

/*
 * 6x8 bitmap font, ASCII 32..126 (from frank-msx / frank-test).
 * Each row is left-justified in the top 6 bits.
 */
#ifndef FONT6X8_H
#define FONT6X8_H

#include <stdint.h>

#define FONT6X8_GLYPHS 95
extern const uint8_t font6x8[FONT6X8_GLYPHS][8];

#endif
