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
 * the engine's heap on the board: small blocks in SRAM, the
 * rest (art, sound banks, map arrays) in PSRAM.
 */
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "board.h"
#include "psram_allocator.h"

#define SRAM_MAX 1024

static int in_psram(const void *p) {
    uintptr_t a = (uintptr_t)p;
    return a >= 0x11000000u && a < 0x11800000u;
}

void *w2b_malloc(size_t n) {
    void *p = n <= SRAM_MAX ? malloc(n) : NULL;
    return p ? p : psram_malloc(n);
}

void *w2b_calloc(size_t n, size_t size) {
    void *p = w2b_malloc(n * size);
    if (p) memset(p, 0, n * size);
    return p;
}

void w2b_free(void *p) {
    if (!p) return;
    if (in_psram(p)) psram_free(p);
    else free(p);
}

void *w2b_realloc(void *p, size_t n) {
    if (!p) return w2b_malloc(n);
    if (in_psram(p)) return psram_realloc(p, n);
    void *q = w2b_malloc(n);
    if (q) {
        memcpy(q, p, n); /* an SRAM block is at most SRAM_MAX bytes */
        free(p);
    }
    return q;
}
