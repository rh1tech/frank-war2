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

/* frank-war2 engine: reading a PUD map (the section layouts). */
#include "pud.h"
#include "tables.h"

#include <string.h>

/* owner types */
enum { OWN_NONE = 3, OWN_NEUTRAL = 2 };
#define SLOT_NEUTRAL 15
#define ORC 1
/* unit types the loader treats specially */
enum { CIRCLE = 100, START_HUMAN = 94, START_ORC = 95, WORKER_HUMAN = 2, WORKER_ORC = 3 };

static uint16_t u16le(const uint8_t *p) { return (uint16_t)(p[0] | p[1] << 8); }
static uint32_t u32le(const uint8_t *p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }

/* ---- section walking ---- */

typedef struct pass pass;
typedef int (*handler)(pass *, const uint8_t *data, uint32_t len);
typedef struct {
    char tag[5];
    int required;
    handler run;
} entry;

struct pass {
    const w2_pud_dest *d;
    int units_from_map, upgrades_from_map;
};

/* the section at `at`, or 0 when the file ends there or the section runs past it */
static int section(const uint8_t *pud, size_t len, size_t at, const uint8_t **tag, const uint8_t **data,
                   uint32_t *n) {
    if (at + 8 > len) return 0;
    *tag = pud + at, *n = u32le(pud + at + 4), *data = pud + at + 8;
    return *n <= len - at - 8;
}

static int walk(pass *ps, const entry *list, int count, const uint8_t *pud, size_t len) {
    int want = 0;
    size_t at = 0;
    const uint8_t *tag, *data;
    uint32_t n;
    /* the first entry is searched for from the start */
    for (;;) {
        if (!section(pud, len, at, &tag, &data, &n)) return count == 1 && !list[0].required ? 0 : -1;
        at += 8 + (size_t)n;
        if (!memcmp(tag, list[0].tag, 4)) break;
    }
    if (list[0].run(ps, data, n)) return -1;
    want = 1;
    while (want < count) {
        if (!section(pud, len, at, &tag, &data, &n))
            return want == count - 1 && !list[want].required ? 0 : -1;
        at += 8 + (size_t)n;
        int i, skippable = 1;
        for (i = want; i < count; i++) {
            if (!memcmp(tag, list[i].tag, 4)) break;
            if (list[i].required) skippable = 0;
        }
        if (i == count) continue; /* not wanted from here on: skip */
        if (i > want && !skippable) return -1;
        if (list[i].run(ps, data, n)) return -1;
        want = i + 1;
    }
    return 0;
}

/* ---- pass 1 ---- */

static int copy_bytes(void *dst, const uint8_t *data, uint32_t n, uint32_t want) {
    if (n != want) return -1;
    if (dst) memcpy(dst, data, n);
    return 0;
}

static int on_type(pass *ps, const uint8_t *data, uint32_t n) {
    (void)ps;
    static const char magic[] = "WAR2 MAP";
    return n >= sizeof magic && !memcmp(data, magic, sizeof magic) ? 0 : -1;
}
static int on_ver(pass *ps, const uint8_t *data, uint32_t n) { return (void)ps, (void)data, n == 2 ? 0 : -1; }
static int on_desc(pass *ps, const uint8_t *data, uint32_t n) { return copy_bytes(ps->d->desc, data, n, 32); }
static int on_side(pass *ps, const uint8_t *data, uint32_t n) { return copy_bytes(ps->d->side, data, n, W2_SLOTS); }
static int on_aipl(pass *ps, const uint8_t *data, uint32_t n) { return copy_bytes(ps->d->ai, data, n, W2_SLOTS); }

static int on_ownr(pass *ps, const uint8_t *data, uint32_t n) {
    if (copy_bytes(ps->d->owner, data, n, W2_SLOTS)) return -1;
    if (ps->d->owner) ps->d->owner[SLOT_NEUTRAL] = OWN_NEUTRAL;
    return 0;
}

static int on_era(pass *ps, const uint8_t *data, uint32_t n) {
    if (n != 2) return -1;
    if (ps->d->era) *ps->d->era = u16le(data) % 4;
    return 0;
}

static int on_dim(pass *ps, const uint8_t *data, uint32_t n) {
    if (n != 4) return -1;
    if (ps->d->width) *ps->d->width = u16le(data);
    if (ps->d->height) *ps->d->height = u16le(data + 2);
    return 0;
}

static int resources(int32_t *dst, const uint8_t *data, uint32_t n) {
    if (n != 2 * W2_SLOTS) return -1;
    for (int i = 0; dst && i < W2_SLOTS; i++) dst[i] = u16le(data + 2 * i);
    return 0;
}
static int on_sgld(pass *ps, const uint8_t *data, uint32_t n) { return resources(ps->d->gold, data, n); }
static int on_slbr(pass *ps, const uint8_t *data, uint32_t n) { return resources(ps->d->lumber, data, n); }
static int on_soil(pass *ps, const uint8_t *data, uint32_t n) { return resources(ps->d->oil, data, n); }

static int on_alow(pass *ps, const uint8_t *data, uint32_t n) {
    if (n == 0) return 0;
    if (n != 6 * W2_SLOTS * 4) return -1;
    for (int i = 0; ps->d->allowed && i < 6 * W2_SLOTS; i++) ps->d->allowed[i] = u32le(data + 4 * i);
    return 0;
}

/* UDTA / UGRD: a u16 flag, 0 = the map's own table follows */
static int on_udta(pass *ps, const uint8_t *data, uint32_t n) {
    if (n == 1) return -1;
    if (n == 0 || u16le(data)) return 0;
    if (w2_units_load(data + 2, n - 2, 1)) return -1;
    ps->units_from_map = 1;
    return 0;
}
static int on_ugrd(pass *ps, const uint8_t *data, uint32_t n) {
    if (n == 1) return -1;
    if (n == 0 || u16le(data)) return 0;
    if (w2_upgrades_load(data + 2, n - 2)) return -1;
    ps->upgrades_from_map = 1;
    return 0;
}

static const entry pass1_list[] = {
    {"TYPE", 1, on_type}, {"VER ", 1, on_ver},  {"DESC", 1, on_desc}, {"OWNR", 1, on_ownr},
    {"ERA ", 1, on_era},  {"ERAX", 0, on_era},  {"DIM ", 1, on_dim},  {"UDTA", 0, on_udta},
    {"UGRD", 0, on_ugrd}, {"ALOW", 0, on_alow}, {"SIDE", 1, on_side}, {"SGLD", 1, on_sgld},
    {"SLBR", 1, on_slbr}, {"SOIL", 1, on_soil}, {"AIPL", 0, on_aipl},
};

int w2_pud_pass1(const uint8_t *pud, size_t len, const w2_pud_dest *d, int *units_from_map,
                 int *upgrades_from_map) {
    pass ps = {d, 0, 0};
    int r = walk(&ps, pass1_list, sizeof pass1_list / sizeof *pass1_list, pud, len);
    if (units_from_map) *units_from_map = ps.units_from_map;
    if (upgrades_from_map) *upgrades_from_map = ps.upgrades_from_map;
    return r;
}

/* ---- pass 2 ---- */

static int copy_array(uint16_t *dst, const uint8_t *data, uint32_t n) {
    if (n > 2u * W2_MAP_MAX * W2_MAP_MAX) return -1;
    for (uint32_t i = 0; dst && i < n / 2; i++) dst[i] = u16le(data + 2 * i);
    if (dst && (n & 1)) ((uint8_t *)dst)[n - 1] = data[n - 1];
    return 0;
}
static int on_mtxm(pass *ps, const uint8_t *data, uint32_t n) { return copy_array(ps->d->cells, data, n); }
static int on_sqm(pass *ps, const uint8_t *data, uint32_t n) { return copy_array(ps->d->squares, data, n); }
static int on_regm(pass *ps, const uint8_t *data, uint32_t n) { return copy_array(ps->d->regions, data, n); }

/* OILM: its data is ignored; preplaced walls become computer walls */
#define SQ_PLAYER_WALL 0x0004
#define SQ_COMPUTER_WALL 0x0008
static int on_oilm(pass *ps, const uint8_t *data, uint32_t n) {
    (void)data, (void)n;
    const w2_pud_dest *d = ps->d;
    if (!d->squares || !d->width || !d->height) return 0;
    for (int i = 0, cells = *d->width * *d->height; i < cells; i++)
        if (d->squares[i] & SQ_PLAYER_WALL) d->squares[i] = (d->squares[i] & ~SQ_PLAYER_WALL) | SQ_COMPUTER_WALL;
    return 0;
}

int w2_pud_race_type(int type, int side) {
    int paired = type <= 19 || (type >= 26 && type <= 33) || (type >= 36 && type <= 43) ||
                 (type >= 58 && type <= 91) || (type >= 96 && type <= 99);
    if (paired) return (type & ~1) + (side == ORC);
    if (type == START_HUMAN || type == START_ORC) return side == ORC ? WORKER_ORC : WORKER_HUMAN;
    return type;
}

/* whether a record makes a unit */
static int keep_record(const w2_pud_dest *d, int x, int y, int type, int owner) {
    int otype = d->owner ? d->owner[owner] : 0;
    if (otype == OWN_NONE) return 0;
    if (type == CIRCLE && d->circle_victory) {
        if (d->circle_region && d->regions && d->width) *d->circle_region = d->regions[y * *d->width + x];
        return 1;
    }
    if (otype == OWN_NEUTRAL) return 1;
    if (type == START_HUMAN || type == START_ORC) {
        if (owner == d->local_slot && d->start_at) d->start_at(d->ctx, x, y);
        return d->one_peasant;
    }
    return !d->one_peasant;
}

static int on_unit(pass *ps, const uint8_t *data, uint32_t n) {
    const w2_pud_dest *d = ps->d;
    for (; n >= 8; data += 8, n -= 8) {
        int x = u16le(data), y = u16le(data + 2), type = data[4], owner = data[5];
        if (owner >= W2_SLOTS || !keep_record(d, x, y, type, owner)) continue;
        int side = d->side ? d->side[owner] : 0;
        if (d->unit) d->unit(d->ctx, x, y, w2_pud_race_type(type, side), owner, u16le(data + 6));
    }
    return 0;
}

static const entry pass2_list[] = {
    {"MTXM", 1, on_mtxm}, {"SQM ", 1, on_sqm}, {"OILM", 1, on_oilm}, {"REGM", 1, on_regm}, {"UNIT", 1, on_unit},
};

int w2_pud_pass2(const uint8_t *pud, size_t len, const w2_pud_dest *d) {
    pass ps = {d, 0, 0};
    return walk(&ps, pass2_list, sizeof pass2_list / sizeof *pass2_list, pud, len);
}
