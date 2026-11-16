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

/* frank-war2 engine front end: a game's state as a file: the engine's own data sections (the
 * simulation and its tables), the host's play state and the interface's part, the sections
 * compressed by zero runs, pointers into them moved by the sections' slide on reading
 *. */
#include "savegame.h"
#include "host.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAGIC 0x56533257u /* "W2SV" */
#define VERSION 1u
#define TITLE 32 /* the card file's title, before the game */

#if defined(W2_SAVE_SECTIONS) && defined(__APPLE__)
extern char sect_data_start[] __asm("section$start$__DATA$__w2data");
extern char sect_data_end[] __asm("section$end$__DATA$__w2data");
extern char sect_bss_start[] __asm("section$start$__DATA$__w2bss");
extern char sect_bss_end[] __asm("section$end$__DATA$__w2bss");
#define DATA0 sect_data_start
#define DATA1 sect_data_end
#define BSS0 sect_bss_start
#define BSS1 sect_bss_end
#elif defined(W2_SAVE_SECTIONS)
extern char __w2sim_data_start__[], __w2sim_data_end__[], __w2sim_bss_start__[], __w2sim_bss_end__[];
#define DATA0 __w2sim_data_start__
#define DATA1 __w2sim_data_end__
#define BSS0 __w2sim_bss_start__
#define BSS1 __w2sim_bss_end__
#endif

/* written to f, or only counted when f is NULL */
static size_t counted;

typedef struct header {
    uint32_t magic, version, data_len, bss_len, host_len, ui_len;
    uint64_t data_at, bss_at;
} header;

int w2_save_supported(void) {
#ifdef DATA0
    return 1;
#else
    return 0;
#endif
}

#ifdef DATA0
static int out(FILE *f, const void *p, size_t n) {
    counted += n;
    return !f || fwrite(p, 1, n, f) == n ? 0 : -1;
}

/* zero runs: u16 zeros, u16 literal count, the literals */
static int put_section(FILE *f, const uint8_t *p, size_t n) {
    size_t i = 0;
    while (i < n) {
        size_t z = 0, l = 0;
        while (i + z < n && !p[i + z] && z < 0xFFFF) z++;
        while (i + z + l < n && l < 0xFFFF && (p[i + z + l] || (i + z + l + 1 < n && p[i + z + l + 1]))) l++;
        uint16_t hz = (uint16_t)z, hl = (uint16_t)l;
        if (out(f, &hz, 2) || out(f, &hl, 2) || (l && out(f, p + i + z, l))) return -1;
        i += z + l;
    }
    return 0;
}

static int get_section(FILE *f, uint8_t *p, size_t n) {
    size_t i = 0;
    while (i < n) {
        uint16_t hz, hl;
        if (fread(&hz, 2, 1, f) != 1 || fread(&hl, 2, 1, f) != 1 || i + hz + hl > n) return -1;
        memset(p + i, 0, hz), i += hz;
        if (hl && fread(p + i, 1, hl, f) != hl) return -1;
        i += hl;
    }
    return 0;
}

/* words that pointed into the saved sections now point into these (one pass: a moved word is not
 * looked at again) */
typedef struct range {
    uintptr_t old0, len, new0;
} range;

static void slide(uint8_t *p, size_t n, const range *r) {
    if (r[0].old0 == r[0].new0 && r[1].old0 == r[1].new0) return;
    for (size_t i = 0; i + sizeof(uintptr_t) <= n; i += sizeof(uintptr_t)) {
        uintptr_t w;
        memcpy(&w, p + i, sizeof w);
        for (int k = 0; k < 2; k++)
            if (w >= r[k].old0 && w < r[k].old0 + r[k].len) {
                w = w - r[k].old0 + r[k].new0;
                memcpy(p + i, &w, sizeof w);
                break;
            }
    }
}
#endif

static int write_game(FILE *f, const char *title, const void *ui, size_t ui_len) {
#ifdef DATA0
    char name[TITLE] = {0};
    snprintf(name, sizeof name, "%s", title ? title : "");
    size_t host_len = w2_host_state(NULL, 0);
    void *host = malloc(host_len);
    header h = {MAGIC, VERSION, (uint32_t)(DATA1 - DATA0), (uint32_t)(BSS1 - BSS0), (uint32_t)host_len, (uint32_t)ui_len,
                (uint64_t)(uintptr_t)DATA0, (uint64_t)(uintptr_t)BSS0};
    counted = 0;
    int ok = host && w2_host_state(host, host_len) == host_len && !out(f, name, TITLE) && !out(f, &h, sizeof h) &&
             !out(f, host, host_len) && (!ui_len || !out(f, ui, ui_len)) &&
             !put_section(f, (const uint8_t *)DATA0, h.data_len) && !put_section(f, (const uint8_t *)BSS0, h.bss_len);
    free(host);
    return ok ? 0 : -1;
#else
    (void)f, (void)title, (void)ui, (void)ui_len;
    return -1;
#endif
}

int w2_save_write(const char *path, const char *title, const void *ui, size_t ui_len) {
    FILE *f = fopen(path, "wb");
    if (!f) return -1;
    int ok = !write_game(f, title, ui, ui_len);
    return fclose(f) == 0 && ok ? 0 : -1;
}

size_t w2_save_size(const void *ui, size_t ui_len) { return write_game(NULL, "", ui, ui_len) ? 0 : counted; }

int w2_save_title(const char *path, char out_title[33]) {
    FILE *f = fopen(path, "rb");
    if (!f) return -1;
    int ok = fread(out_title, 1, TITLE, f) == TITLE;
    out_title[TITLE] = 0;
    fclose(f);
    return ok ? 0 : -1;
}

/* the header of a game this build can read */
static int read_header(FILE *f, header *h, size_t ui_len) {
#ifdef DATA0
    char name[TITLE];
    return fread(name, 1, TITLE, f) == TITLE && fread(h, sizeof *h, 1, f) == 1 && h->magic == MAGIC &&
                   h->version == VERSION && h->data_len == (uint32_t)(DATA1 - DATA0) &&
                   h->bss_len == (uint32_t)(BSS1 - BSS0) && h->ui_len == ui_len && h->host_len == w2_host_state(NULL, 0)
               ? 0
               : -1;
#else
    (void)f, (void)h, (void)ui_len;
    return -1;
#endif
}

int w2_save_check(const char *path, size_t ui_len) {
    FILE *f = fopen(path, "rb");
    if (!f) return -1;
    header h;
    int r = read_header(f, &h, ui_len);
    fclose(f);
    return r;
}

int w2_save_read(const char *path, void *ui, size_t ui_len) {
#ifdef DATA0
    FILE *f = fopen(path, "rb");
    if (!f) return -1;
    header h;
    uint8_t *host = NULL, *data = NULL, *bss = NULL, *mine = NULL;
    int ok = !read_header(f, &h, ui_len);
    if (ok) {
        host = malloc(h.host_len), data = malloc(h.data_len ? h.data_len : 1), bss = malloc(h.bss_len ? h.bss_len : 1);
        mine = ui_len ? malloc(ui_len) : NULL;
        ok = host && data && bss && (!ui_len || mine) && fread(host, 1, h.host_len, f) == h.host_len &&
             (!ui_len || fread(mine, 1, ui_len, f) == ui_len) && !get_section(f, data, h.data_len) &&
             !get_section(f, bss, h.bss_len);
    }
    fclose(f);
    if (ok) {
        range r[2] = {{(uintptr_t)h.data_at, h.data_len, (uintptr_t)DATA0}, {(uintptr_t)h.bss_at, h.bss_len, (uintptr_t)BSS0}};
        slide(data, h.data_len, r), slide(bss, h.bss_len, r);
        memcpy(DATA0, data, h.data_len), memcpy(BSS0, bss, h.bss_len);
        ok = !w2_host_restore(host, h.host_len);
        if (ok && ui_len) memcpy(ui, mine, ui_len);
    }
    free(host), free(data), free(bss), free(mine);
    return ok ? 0 : -1;
#else
    (void)path, (void)ui, (void)ui_len;
    return -1;
#endif
}
