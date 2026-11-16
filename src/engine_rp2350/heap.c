/*
 * frank-war2 — the engine's heap on the board: small blocks in SRAM, the
 * rest (art, sound banks, map arrays) in PSRAM.
 *
 * SPDX-License-Identifier: AGPL-3.0-or-later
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
