/*
 * FRANK War2 — Warcraft II, reimplemented: RP2350 boards, macOS, Windows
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
 * the engine's heap on the board: small blocks in SRAM, the
 * rest (art, sound banks, map arrays) in PSRAM.
 */
#include <stdlib.h>
#include <string.h>

#include "board.h"
#include "frank/platform.h"

#define SRAM_MAX 1024

/* frank-sdk's malloc is two dlmalloc spaces, SRAM and PSRAM: free() and
 * realloc() find a block's own */
void *w2b_malloc(size_t n) {
    void *p = n <= SRAM_MAX ? frank_sram_malloc(n) : NULL;
    return p ? p : frank_psram_malloc(n);
}

void *w2b_calloc(size_t n, size_t size) {
    void *p = w2b_malloc(n * size);
    if (p) memset(p, 0, n * size);
    return p;
}

void w2b_free(void *p) { free(p); }

void *w2b_realloc(void *p, size_t n) { return realloc(p, n); }
