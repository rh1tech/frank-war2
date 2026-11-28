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

/* frank-war2 PC interface: the sound effects and voices from the PC CD's SFXDAT.SUD. The game's
 * sound table (engine/common/voices.c) names each sample as the PlayStation's banks do; each name
 * is the SFXDAT entry of the same sound (the entry's own file name, e.g. "10hwhat3" is
 * HUMAN\HWHAT3.WAV). */
#include "pc.h"
#include "voices.h"

#include <stdlib.h>
#include <string.h>

typedef struct named {
    char name[9];
    uint16_t entry;
} named;

static const named table[] = {
    {"10alwha1", 296},
    {"10alwha2", 297},
    {"10alwha3", 298},
    {"10alyes1", 299},
    {"10alyes2", 300},
    {"10alyes3", 301},
    {"10dewha1", 341},
    {"10deyes1", 344},
    {"10deyes3", 346},
    {"10dkwha1", 120},
    {"10dkwha2", 121},
    {"10dnwha1", 305},
    {"10dnwha2", 306},
    {"10dnwha3", 307},
    {"10dnyes1", 308},
    {"10dnyes2", 309},
    {"10dnyes3", 310},
    {"10dryes1", 281},
    {"10dryes2", 282},
    {"10dthtow", 93},
    {"10dwhat2", 130},
    {"10dwyes3", 133},
    {"10eready", 139},
    {"10ewhat1", 140},
    {"10ewhat2", 141},
    {"10ewhat3", 142},
    {"10eyess1", 144},
    {"10eyess2", 145},
    {"10eyess4", 147},
    {"10gbread", 169},
    {"10goread", 158},
    {"10gowha1", 159},
    {"10gowha2", 160},
    {"10gowha3", 161},
    {"10goyes1", 163},
    {"10goyes3", 165},
    {"10goyes4", 166},
    {"10grwha3", 361},
    {"10gryes1", 362},
    {"10gryes2", 363},
    {"10gryes3", 364},
    {"10hcapt", 94},
    {"10hdead", 49},
    {"10heal", 104},
    {"10hready", 43},
    {"10hshrea", 225},
    {"10hshwh2", 229},
    {"10hshwh3", 231},
    {"10hshye1", 233},
    {"10hshye2", 235},
    {"10hwhat2", 7},
    {"10hwhat3", 9},
    {"10hyess1", 32},
    {"10hyess2", 34},
    {"10hyess3", 36},
    {"10invent", 90},
    {"10invisi", 107},
    {"10kayes2", 372},
    {"10khwha1", 314},
    {"10khwha2", 315},
    {"10khwha3", 316},
    {"10khyes1", 317},
    {"10khyes2", 318},
    {"10khyes3", 319},
    {"10knread", 174},
    {"10knwha1", 175},
    {"10knwha2", 176},
    {"10knwha3", 177},
    {"10kuwha1", 323},
    {"10kuwha2", 324},
    {"10kuwha3", 325},
    {"10kuyes1", 326},
    {"10kuyes2", 327},
    {"10kuyes3", 328},
    {"10menu", 3},
    {"10ocapt", 95},
    {"10odwha3", 352},
    {"10odyes2", 354},
    {"10ogread", 200},
    {"10ogreca", 73},
    {"10ogwha1", 201},
    {"10ogwha2", 202},
    {"10ogwha3", 203},
    {"10ogyes1", 205},
    {"10ogyes2", 206},
    {"10ogyes3", 207},
    {"10ohelp1", 46},
    {"10ohelp2", 48},
    {"10omread", 211},
    {"10omwha1", 212},
    {"10omwha2", 213},
    {"10omwha3", 214},
    {"10omyes1", 216},
    {"10omyes2", 217},
    {"10omyes3", 218},
    {"10oread", 44},
    {"10oshrea", 226},
    {"10oshwh1", 228},
    {"10oshwh2", 230},
    {"10oshwh3", 232},
    {"10oshye1", 234},
    {"10oshye2", 236},
    {"10oshye3", 238},
    {"10owha1", 6},
    {"10owha2", 8},
    {"10owha6", 16},
    {"10owrkdo", 41},
    {"10oyes1", 33},
    {"10oyes2", 35},
    {"10oyes3", 37},
    {"10peonat", 81},
    {"10pnread", 115},
    {"10psread", 263},
    {"10pswha1", 271},
    {"10pswrkd", 42},
    {"10sword1", 60},
    {"10sword2", 61},
    {"10sword3", 62},
    {"10tewha1", 377},
    {"10tewha2", 378},
    {"10tewha3", 379},
    {"10teyes1", 380},
    {"10teyes2", 381},
    {"10teyes3", 382},
    {"10touchd", 112},
    {"10tree1", 56},
    {"10tree2", 57},
    {"10tree3", 58},
    {"10tree4", 59},
    {"10trwha2", 248},
    {"10trwha3", 249},
    {"10tuwha1", 332},
    {"10tuwha2", 333},
    {"10tuwha3", 334},
    {"10tuyes1", 335},
    {"10tuyes2", 336},
    {"10tuyes3", 337},
    {"10unhlya", 113},
    {"10wzread", 256},
    {"10wzwha1", 257},
    {"10wzwha2", 258},
    {"10wzwha3", 259},
    {"10wzyes1", 260},
    {"10wzyes3", 262},
    {"11foundr", 89},
    {"11icesto", 106},
    {"11lumbmi", 84},
    {"11mine", 76},
    {"11oilref", 83},
    {"11smith", 69},
    {"11whrlwi", 114},
    {"80aviary", 87},
    {"80axe", 77},
    {"80blodlu", 98},
    {"80bowfi", 66},
    {"80bowhit", 67},
    {"80build1", 52},
    {"80build2", 53},
    {"80build3", 54},
    {"80catfi", 55},
    {"80catmov", 292},
    {"80dethco", 100},
    {"80dewha2", 342},
    {"80dewha3", 343},
    {"80deyes2", 345},
    {"80dkread", 119},
    {"80dkyes2", 123},
    {"80dkyes3", 124},
    {"80dock", 85},
    {"80dragon", 88},
    {"80dwhat1", 129},
    {"80dwread", 128},
    {"80dwyes1", 131},
    {"80dwyes2", 132},
    {"80error", 2},
    {"80exorci", 101},
    {"80explos", 31},
    {"80fireba", 65},
    {"80firehi", 64},
    {"80foghor", 78},
    {"80gbyes1", 170},
    {"80gnread", 153},
    {"80gnyess", 154},
    {"80grwha1", 359},
    {"80grwha2", 360},
    {"80grwhat", 283},
    {"80haste", 103},
    {"80hchant", 70},
    {"80hfarm", 74},
    {"80hhelp1", 45},
    {"80hhelp2", 47},
    {"80hshwh1", 227},
    {"80hshye3", 237},
    {"80hwhat1", 5},
    {"80hwrkdo", 40},
    {"80iokilr", 108},
    {"80kawha1", 368},
    {"80kawha2", 369},
    {"80kawha3", 370},
    {"80kayes1", 371},
    {"80kayes3", 373},
    {"80knyes1", 179},
    {"80knyes2", 180},
    {"80knyes3", 181},
    {"80morph", 109},
    {"80ochant", 71},
    {"80odwha1", 350},
    {"80odwha2", 351},
    {"80odyes1", 353},
    {"80odyes3", 355},
    {"80pig", 290},
    {"80pigpis", 291},
    {"80pswha2", 272},
    {"80pswha3", 273},
    {"80psyes1", 275},
    {"80psyes2", 276},
    {"80psyes3", 277},
    {"80punch", 63},
    {"80seal", 288},
    {"80sealpi", 289},
    {"80sheep", 286},
    {"80sheepi", 287},
    {"80shipbe", 80},
    {"80shipsi", 51},
    {"80slow", 110},
    {"80spell", 68},
    {"80stable", 72},
    {"80thunk", 3},
    {"80trread", 246},
    {"80trwha1", 247},
    {"80tryes1", 250},
    {"80tryes2", 251},
    {"80tryes3", 252},
    {"80wzrdto", 92},
    {"80wzyes2", 261},
    {"81alchem", 91},
    {"81build", 4},
    {"81decay", 99},
    {"81fire", 86},
    {"81flamsh", 102},
    {"81oilpla", 82},
};

static int entry_of(const char *name) {
    int lo = 0, hi = (int)(sizeof table / sizeof *table) - 1;
    while (lo <= hi) {
        int mid = (lo + hi) / 2, c = strcmp(table[mid].name, name);
        if (!c) return table[mid].entry;
        if (c < 0) lo = mid + 1;
        else hi = mid - 1;
    }
    return -1;
}

static uint32_t le32(const uint8_t *p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }

/* a RIFF WAVE's samples where they lie in the file (PCM, mono): count, rate, bits; 0 or -1 */
int pc_wav_data(const uint8_t *d, uint32_t n, const uint8_t **data, int *len, int *rate, int *bits) {
    if (n < 12 || memcmp(d, "RIFF", 4) || memcmp(d + 8, "WAVE", 4)) return -1;
    *bits = 0, *rate = 0;
    for (uint32_t at = 12; at + 8 <= n;) {
        uint32_t size = le32(d + at + 4), body = at + 8;
        if (size > n - body) size = n - body;
        if (!memcmp(d + at, "fmt ", 4) && size >= 16) {
            *rate = (int)le32(d + body + 4), *bits = d[body + 14];
        } else if (!memcmp(d + at, "data", 4) && (*bits == 8 || *bits == 16)) {
            *data = d + body, *len = (int)(size / (uint32_t)(*bits / 8));
            return *rate ? 0 : -1;
        }
        at = body + size + (size & 1);
    }
    return -1;
}

/* a RIFF WAVE (PCM, mono, 8-bit unsigned or 16-bit) into 16-bit samples; 0 or -1 */
int pc_wav_decode(const uint8_t *d, uint32_t n, int16_t **pcm, int *len, int *rate) {
    if (n < 12 || memcmp(d, "RIFF", 4) || memcmp(d + 8, "WAVE", 4)) return -1;
    int bits = 0, channels = 1;
    *rate = 0;
    for (uint32_t at = 12; at + 8 <= n;) {
        uint32_t size = le32(d + at + 4), body = at + 8;
        if (size > n - body) size = n - body;
        if (!memcmp(d + at, "fmt ", 4) && size >= 16) {
            channels = d[body + 2] | d[body + 3] << 8;
            *rate = (int)le32(d + body + 4), bits = d[body + 14];
        } else if (!memcmp(d + at, "data", 4) && bits) {
            int step = bits / 8 * (channels ? channels : 1), count = (int)(size / (uint32_t)step);
            int16_t *out = malloc(sizeof *out * (size_t)(count ? count : 1));
            if (!out) return -1;
            for (int i = 0; i < count; i++) {
                const uint8_t *s = d + body + (size_t)i * (size_t)step;
                out[i] = bits == 8 ? (int16_t)((s[0] - 128) << 8) : (int16_t)(s[0] | s[1] << 8);
            }
            *pcm = out, *len = count;
            return *rate ? 0 : -1;
        }
        at = body + size + (size & 1);
    }
    return -1;
}

/* a sample kept as the file has it: 8-bit samples straight from the WAV's data (half the memory
 * of 16-bit ones); the few 16-bit files are made 8-bit in place */
static int load(const char *name, const uint8_t **u8, void **own, int *len, unsigned *pitch) {
    int k = entry_of(name), rate, bits;
    uint32_t n;
    uint8_t *d = k >= 0 ? pc_dat_load(PC_SFX, (unsigned)k, &n) : NULL;
    const uint8_t *data;
    if (!d || pc_wav_data(d, n, &data, len, &rate, &bits)) {
        free(d);
        return -1;
    }
    if (bits == 16) {
        uint8_t *o = (uint8_t *)data;
        for (int i = 0; i < *len; i++) o[i] = (uint8_t)((int8_t)data[2 * i + 1] + 128);
    }
    *u8 = data, *own = d, *pitch = (unsigned)((rate * 4096 + 22050) / 44100);
    return 0;
}

int pc_sounds_load(int race) { return w2_sound_load_named(race, load); }
