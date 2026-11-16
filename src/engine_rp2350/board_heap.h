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
 * included before every engine source on the board: the
 * engine's allocations go to w2b_malloc (heap.c), small blocks in SRAM and
 * the rest in PSRAM.
 */
#include <stddef.h>
void *w2b_malloc(size_t n);
void *w2b_calloc(size_t n, size_t size);
void *w2b_realloc(void *p, size_t n);
void w2b_free(void *p);
