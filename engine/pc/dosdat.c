/*
 * FRANK War2 — Warcraft II for the FRANK boards (RP2350)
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

/* frank-war2 PC interface: the PC CD's archives. Each file is a table of
 * entry offsets; an entry is a u32 (unpacked size, method in the top three
 * bits) and its bytes, stored or LZSS-packed (a 4096-byte ring, zero-filled,
 * flag bits LSB first, 1 = a literal). */
#include "pc.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define RING 4096
#define SIZE_BITS 0x1FFFFFFFu
#define METHOD_SHIFT 29

typedef struct dat {
    FILE *f;
    uint32_t count, file_size;
    uint32_t *at; /* count + 1 offsets, the last the file's end */
} dat;

static dat dats[PC_FILES];
static const char *const names[PC_FILES] = {"MAINDAT.WAR", "REZDAT.WAR", "STRDAT.WAR", "SFXDAT.SUD", "SNDDAT.WAR"};

void (*pc_idle)(void);

#define PIECE 16384 /* long reads in pieces, the platform's idle work between */

size_t pc_dat_read(int file, uint32_t offset, void *dst, size_t len) {
    FILE *f = dats[file].f;
    if (!f || fseek(f, (long)offset, SEEK_SET)) return 0;
    size_t got = 0;
    while (got < len) {
        size_t n = len - got < PIECE ? len - got : PIECE;
        size_t r = fread((uint8_t *)dst + got, 1, n, f);
        got += r;
        if (r < n) break;
        if (pc_idle && got < len) {
            pc_idle();
            if (fseek(f, (long)(offset + got), SEEK_SET)) break; /* the idle work may have read elsewhere */
        }
    }
    return got;
}

static uint32_t le32(const uint8_t *p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }

static int open_one(int k, const char *dir) {
    char path[512];
    snprintf(path, sizeof path, "%s/%s", dir, names[k]);
    dat *d = &dats[k];
    d->f = fopen(path, "rb");
    if (!d->f) return -1;
    setvbuf(d->f, NULL, _IONBF, 0); /* read by offset: no read-ahead to seek back over */
    uint8_t head[8];
    if (fseek(d->f, 0, SEEK_END) || (d->file_size = (uint32_t)ftell(d->f)) < 8 || pc_dat_read(k, 0, head, 8) != 8)
        goto bad;
    d->count = head[4] | head[5] << 8;
    d->at = malloc(4 * ((size_t)d->count + 1));
    if (!d->at || pc_dat_read(k, 8, d->at, 4 * (size_t)d->count) != 4 * (size_t)d->count) goto bad;
    for (uint32_t i = 0; i < d->count; i++) d->at[i] = le32((const uint8_t *)&d->at[i]);
    d->at[d->count] = d->file_size;
    return 0;
bad:
    fclose(d->f), free(d->at);
    memset(d, 0, sizeof *d);
    return -1;
}

int pc_dat_open(void) {
    const char *dir = getenv("W2_DOS") ? getenv("W2_DOS") : "build/dos";
    pc_dat_close();
    for (int k = 0; k < PC_FILES; k++) open_one(k, dir);
    return dats[PC_MAIN].f ? 0 : -1;
}

void pc_dat_close(void) {
    for (int k = 0; k < PC_FILES; k++) {
        if (dats[k].f) fclose(dats[k].f);
        free(dats[k].at);
        memset(&dats[k], 0, sizeof dats[k]);
    }
}

/* the entry's extent, or 0 when it is absent (a placeholder byte) */
static uint32_t extent(const dat *d, unsigned k) {
    if (!d->f || k >= d->count) return 0;
    uint32_t a = d->at[k], b = k + 1 < d->count ? d->at[k + 1] : d->file_size;
    for (unsigned j = k + 1; j < d->count && b < a; j++) b = d->at[j]; /* offsets increase; be safe */
    return b > a && b - a >= 4 ? b - a : 0;
}

static void unpack(const uint8_t *in, uint32_t n, uint8_t *out, uint32_t size) {
    uint8_t ring[RING];
    memset(ring, 0, sizeof ring);
    uint32_t o = 0, i = 0, w = 0, idle_at = 65536;
    while (o < size && i < n) {
        unsigned flags = in[i++];
        for (int b = 0; b < 8 && o < size; b++, flags >>= 1) {
            if (flags & 1) {
                if (i >= n) return;
                out[o++] = ring[w] = in[i++], w = (w + 1) & (RING - 1);
            } else {
                if (i + 2 > n) return;
                unsigned v = in[i] | in[i + 1] << 8, pos = v & (RING - 1), len = (v >> 12) + 3;
                i += 2;
                for (unsigned j = 0; j < len && o < size; j++)
                    out[o++] = ring[w] = ring[(pos + j) & (RING - 1)], w = (w + 1) & (RING - 1);
            }
        }
        if (pc_idle && o >= idle_at) pc_idle(), idle_at = o + 65536; /* every 64 KB */
    }
}

uint8_t *pc_dat_load(int file, unsigned k, uint32_t *size) {
    const dat *d = &dats[file];
    uint32_t ext = extent(d, k);
    uint8_t head[4];
    if (!ext || pc_dat_read(file, d->at[k], head, 4) != 4) return NULL;
    uint32_t h = le32(head), n = h & SIZE_BITS, method = h >> METHOD_SHIFT;
    uint8_t *out = malloc(n ? n : 1);
    if (!out) return NULL;
    if (method == 0) {
        if (n > ext - 4 || pc_dat_read(file, d->at[k] + 4, out, n) != n) goto bad;
    } else {
        uint8_t *in = malloc(ext - 4);
        if (!in || pc_dat_read(file, d->at[k] + 4, in, ext - 4) != ext - 4) {
            free(in);
            goto bad;
        }
        unpack(in, ext - 4, out, n);
        free(in);
    }
    if (size) *size = n;
    return out;
bad:
    free(out);
    return NULL;
}

int pc_dat_span(int file, unsigned k, uint32_t *offset, uint32_t *size) {
    const dat *d = &dats[file];
    uint32_t ext = extent(d, k);
    uint8_t head[4];
    if (!ext || pc_dat_read(file, d->at[k], head, 4) != 4 || le32(head) >> METHOD_SHIFT) return -1;
    *offset = d->at[k] + 4, *size = le32(head) & SIZE_BITS;
    return *size <= ext - 4 ? 0 : -1;
}
