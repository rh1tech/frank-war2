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

/* frank-war2 engine: the disc's archive files.
 *
 * The disc's MAINDAT numbers its upper entries differently from the id list
 * and packs some entries in chunked containers: those are unpacked
 * whole, on first read, into a one-entry cache. */
#include "archive.h"

#include <stdlib.h>
#include <string.h>

#define MAX_ARCHIVES 8
#define HEADER_BYTES 12
#define ENTRY_BYTES 8
#define DISC_MAINDAT 633 /* entries in the disc's MAINDAT */
#define MAX_CHUNKS 64

enum { KIND_UNKNOWN, KIND_PLAIN, KIND_PACKED };

typedef struct {
    void *file;
    w2_read_fn read;
    uint32_t first_id, count;
    uint8_t *table; /* count entries of {u32 offset, s32 size}, little-endian */
    uint8_t *kind;  /* per entry: KIND_* */
    uint32_t *unpacked; /* per entry: the unpacked size of a packed one */
} archive;

static archive arcs[MAX_ARCHIVES];
static int narcs;
static unsigned cache_id;
static uint8_t *cache;
static uint32_t cache_size;

static uint32_t le32(const uint8_t *p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }

int w2_arc_open(void *file, w2_read_fn read) {
    uint8_t head[HEADER_BYTES];
    if (narcs == MAX_ARCHIVES || read(file, 0, head, sizeof head) != sizeof head || memcmp(head, "BIGF", 4))
        return -1;
    archive *a = &arcs[narcs];
    a->file = file, a->read = read;
    a->first_id = le32(head + 4), a->count = le32(head + 8);
    size_t n = (size_t)a->count * ENTRY_BYTES;
    a->table = malloc(n ? n : 1), a->kind = calloc(a->count + 1, 1), a->unpacked = calloc(a->count + 1, 4);
    if (!a->table || !a->kind || !a->unpacked || read(file, HEADER_BYTES, a->table, n) != n) {
        free(a->table), free(a->kind), free(a->unpacked);
        return -1;
    }
    narcs++;
    return 0;
}

void w2_arc_close_all(void) {
    while (narcs) {
        archive *a = &arcs[--narcs];
        free(a->table), free(a->kind), free(a->unpacked);
    }
    free(cache), cache = NULL, cache_size = 0, cache_id = 0;
}

/* an id of the list as the disc's MAINDAT stores it; 0 when it has no such entry */
static unsigned disc_id(unsigned id) {
    if (id >= 1442 && id <= 1513) return 0;
    if (id >= 1514 && id <= 1600) return id - 28;
    if (id >= 1601 && id <= 1604) return 0;
    if (id >= 1605 && id <= 1664) return id - 32;
    if (id >= 1665) return 0;
    return id;
}

/* the entry's index in its archive, or -1 */
static int find(unsigned id, archive **owner) {
    for (int i = 0; i < narcs; i++) {
        archive *a = &arcs[i];
        unsigned at = id;
        if (a->first_id == 1000 && a->count == DISC_MAINDAT && id >= 1000 && id < 1000 + 666) at = disc_id(id);
        if (at >= a->first_id && at - a->first_id < a->count) {
            uint32_t k = at - a->first_id;
            if ((int32_t)le32(a->table + (size_t)k * ENTRY_BYTES + 4) < 0) return -1;
            *owner = a;
            return (int)k;
        }
        if (at != id) return -1; /* a list id the disc lacks */
    }
    return -1;
}

static uint32_t stored_size(const archive *a, int k) { return le32(a->table + (size_t)k * ENTRY_BYTES + 4); }
static uint32_t stored_at(const archive *a, int k) { return le32(a->table + (size_t)k * ENTRY_BYTES); }

/* whether the entry is a chunked container (its chunk headers fit it exactly) */
static int classify(archive *a, int k) {
    if (a->kind[k] != KIND_UNKNOWN) return a->kind[k];
    a->kind[k] = KIND_PLAIN;
    uint32_t size = stored_size(a, k), at = 4, total = 0;
    uint8_t w[4];
    if (size < 8 || a->read(a->file, stored_at(a, k), w, 4) != 4) return KIND_PLAIN;
    uint32_t chunks = le32(w);
    if (chunks < 1 || chunks > MAX_CHUNKS) return KIND_PLAIN;
    for (uint32_t c = 0; c < chunks; c++) {
        if (at + 4 > size || a->read(a->file, stored_at(a, k) + at, w, 4) != 4) return KIND_PLAIN;
        uint32_t u = w[0] | w[1] << 8, p = w[2] | w[3] << 8;
        if (!u) u = 65536;
        if (p > u || at + 4 + p > size) return KIND_PLAIN;
        at = (at + 4 + p + 3) & ~3u, total += u;
    }
    if (at != size) return KIND_PLAIN;
    a->unpacked[k] = total;
    return a->kind[k] = KIND_PACKED;
}

/* ByteKiller-unpack p bytes of src into u bytes of out */
static int unpack(const uint8_t *src, uint32_t p, uint8_t *out, uint32_t u) {
    uint32_t n = p / 4;
    if (n < 3) return -1;
#define WORD(i) le32(src + 4 * (size_t)(i))
    uint32_t bits = WORD(n - 3);
    int32_t next = (int32_t)n - 4;
    int bad = 0;
#define BIT() (t = bits & 1, bits >>= 1, bits ? t : (next < 0 ? (bad = 1, 0) : (x = WORD(next--), bits = (x >> 1) | 0x80000000u, x & 1)))
    uint32_t t, x, o = u;
    while (o > 0 && !bad) {
        uint32_t lit = 0, copy = 0, nb = 0;
        if (!BIT()) {
            if (BIT()) copy = 2, nb = 8;
            else {
                uint32_t v = 0;
                for (int i = 0; i < 3; i++) v = v << 1 | BIT();
                lit = v + 1;
            }
        } else {
            uint32_t c = BIT();
            c = c << 1 | BIT();
            if (c == 0) copy = 3, nb = 9;
            else if (c == 1) copy = 4, nb = 10;
            else {
                uint32_t v = 0;
                for (int i = 0; i < 8; i++) v = v << 1 | BIT();
                if (c == 3) lit = v + 9;
                else copy = v + 1, nb = 12;
            }
        }
        for (; lit && o > 0; lit--) {
            uint32_t v = 0;
            for (int i = 0; i < 8; i++) v = v << 1 | BIT();
            out[--o] = (uint8_t)v;
        }
        if (copy) {
            uint32_t d = 0;
            for (uint32_t i = 0; i < nb; i++) d = d << 1 | BIT();
            for (; copy && o > 0; copy--, o--) {
                if (o - 1 + d >= u) return -1;
                out[o - 1] = out[o - 1 + d];
            }
        }
    }
#undef BIT
#undef WORD
    return bad ? -1 : 0;
}

/* the packed entry unpacked into the cache; 0 on success */
static int load_packed(archive *a, int k, unsigned id) {
    if (cache && cache_id == id) return 0;
    free(cache), cache = NULL, cache_id = 0;
    uint32_t size = stored_size(a, k), total = a->unpacked[k];
    uint8_t *src = malloc(size), *out = malloc(total ? total : 1);
    if (!src || !out || a->read(a->file, stored_at(a, k), src, size) != size) goto fail;
    uint32_t at = 4, got = 0;
    for (uint32_t c = 0, chunks = le32(src); c < chunks; c++) {
        uint32_t u = src[at] | src[at + 1] << 8, p = src[at + 2] | src[at + 3] << 8;
        if (!u) u = 65536;
        if (p == u) memcpy(out + got, src + at + 4, u);
        else if (unpack(src + at + 4, p, out + got, u)) goto fail;
        got += u, at = (at + 4 + p + 3) & ~3u;
    }
    free(src);
    cache = out, cache_size = total, cache_id = id;
    return 0;
fail:
    free(src), free(out);
    return -1;
}

int32_t w2_arc_size(unsigned id) {
    archive *a;
    int k = find(id, &a);
    if (k < 0) return -1;
    return classify(a, k) == KIND_PACKED ? (int32_t)a->unpacked[k] : (int32_t)stored_size(a, k);
}

size_t w2_arc_read(unsigned id, uint32_t offset, void *dst, size_t len) {
    archive *a;
    int k = find(id, &a);
    if (k < 0) return 0;
    if (classify(a, k) == KIND_PACKED) {
        if (load_packed(a, k, id)) return 0;
        if (offset >= cache_size) return 0;
        if (len > cache_size - offset) len = cache_size - offset;
        memcpy(dst, cache + offset, len);
        return len;
    }
    uint32_t size = stored_size(a, k);
    if (offset >= size) return 0;
    if (len > size - offset) len = size - offset;
    return a->read(a->file, stored_at(a, k) + offset, dst, len);
}
