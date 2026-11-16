/*
 * frank-war2 — included before every engine source on the board: the
 * engine's allocations go to w2b_malloc (heap.c), small blocks in SRAM and
 * the rest in PSRAM.
 *
 * SPDX-License-Identifier: AGPL-3.0-or-later
 */
#include <stddef.h>
void *w2b_malloc(size_t n);
void *w2b_calloc(size_t n, size_t size);
void *w2b_realloc(void *p, size_t n);
void w2b_free(void *p);
