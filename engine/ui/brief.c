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

/* frank-war2 engine front end: the PSX mission start: the travel map with its dots and act
 * titles, and the briefing desk with the scrolling text and the spoken briefing
 *. */
#include "brief.h"
#include "archive.h"
#include "film.h"
#include "hud.h"
#include "menus.h"
#include "render.h"
#include "voices.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAP_TIDES_1 1655
#define MAP_TIDES_2 1658
#define MAP_PORTAL 1661
#define MAP_X 320 /* the map picture in VRAM (ORG entry 1) */
#define MAP_W 640
#define MAP_H 480
#define DOT_CELL 20
#define DESK_IMAGE 1582
#define DESK_FONT 1584
#define OBJECTIVES 4054
#define BRIEFINGS 4065
#define PORTAL_BRIEFINGS 4107
#define SPEECH_PITCH 2046
#define FINALE 4101
#define CREDITS 4058
#define LINE 11
#define DESK_BRIGHT 96
enum { RING_RED, RING_GREEN, DOT_RED, DOT_GREEN, DOT_YELLOW };
enum { FILM_BEFORE, TRAVEL, FILM_AFTER, DESK, DESK_END, DONE };

#define MAX_ENTRIES 160

typedef struct path_seg {
    int16_t p[MAX_ENTRIES][2]; /* entries {x, y}; x < 0 marks the next point: -1 red ring, -2 green ring, -3 red dot */
    int n;
} path_seg;

/* a segment 's notation: points "x,y", a mark letter before a point */
static void parse(const char *s, path_seg *out) {
    out->n = 0;
    while (*s && out->n < MAX_ENTRIES - 1) {
        while (*s == ' ') s++;
        if (!*s) break;
        int mark = *s == 'R' ? -1 : *s == 'G' ? -2 : *s == 'D' ? -3 : 0;
        if (mark) out->p[out->n][0] = out->p[out->n][1] = (int16_t)mark, out->n++, s++;
        int x = (int)strtol(s, (char **)&s, 10), y = *s == ',' ? (int)strtol(s + 1, (char **)&s, 10) : 0;
        out->p[out->n][0] = (int16_t)x, out->p[out->n][1] = (int16_t)y, out->n++;
    }
}

/* as it writes them: per campaign and race, each segment's points */
static const char *const th[] = {
    "D235,162",
    "235,162 244,154 252,146 259,137 266,127 276,119 287,115 299,112",
    "299,112 296,124 293,135 290,145 289,155 291,165",
    "291,165 289,176 288,186 284,194 279,200 273,209 264,213 255,217 244,220 234,225 226,232 219,239",
    "219,239 229,241 239,240 249,238 260,236 270,234 280,229 288,222 296,215 303,207 308,198 D310,187 322,177 334,169 347,165 361,162 373,159 383,154 393,150",
    "393,150 406,159 415,167 424,176 431,186",
    "431,186 436,198 436,212 434,225 430,238 421,248 409,252 396,247",
    "396,247 392,232 389,218 388,203 389,189 394,175 398,163 405,153 411,142 416,132 422,123 427,115 430,104 430,94",
    "430,94 424,86 416,80 406,77 398,71 392,65",
    "392,65 397,58 404,52 409,46 412,35",
    "412,35 401,37 390,42 381,48 374,56 369,65 365,75 363,85 359,94",
    "359,94 357,106 353,118 350,129 349,140 349,153 351,172 352,186 351,202 347,214 313,225 334,236 324,243 313,249 298,252 285,251 271,247",
    "271,247 278,259 285,270 295,279 306,286 317,292 330,297 343,303 357,310 366,322 375,333 384,343 391,354 396,366 401,378 407,391 413,403",
    "413,403 419,414 428,423 442,430 457,433 472,434 487,432",
};
static const char *const to[] = {
    "D219,240",
    "219,240 209,235 202,229 195,222 191,214 187,206 187,197 192,188 199,180 211,171",
    "211,171 221,174 231,173 241,171 248,166 257,162 266,157 276,155 286,154",
    "286,154 277,146 269,146 260,146 252,152 244,158 236,162",
    "236,162 238,152 246,144 253,136 264,130 276,130 287,131 298,134 310,137 321,138 333,139 345,139 357,140 369,141 382,143 393,150",
    "311,189 318,198 326,205 336,209 349,212 359,213 371,214 380,217 390,221 399,227 408,234",
    "408,234 412,224 414,215 416,205 417,196 417,187 416,178 415,168 414,158 411,149 408,140 404,131 400,122 395,113 390,106",
    "390,106 391,94 392,84 391,74 391,62",
    "391,62 399,69 406,74 409,80 414,86 421,92",
    "421,92 426,82 428,72 428,62 426,53 422,46 416,40 406,35",
    "R406,35 406,35",
    "G406,35 406,35 397,36 387,39 378,44 371,51 364,61 360,72 355,84 353,96 351,108 348,120 347,133 344,145 341,158 339,171 336,185 332,198 327,214 324,226 319,239 312,253 306,265 299,277 292,288 285,300 280,314 274,328 268,342 260,355 253,366 244,377 232,383 218,388 206,391 193,394 181,396 168,398 153,398",
    "153,398 152,387 150,376 150,365 150,352 150,341 150,329 151,317 152,307 156,295 160,283 163,271 163,259 163,245 160,235 160,224 161,213 165,201 170,191 177,181 184,172 193,162 204,158 215,153 225,148 233,141 239,132 239,122 232,115",
    "232,115 228,104 225,93 225,83 228,73 233,64 241,58 248,51 257,49 269,45",
};
static const char *const ph[] = {
    "D278,466",
    "278,466 276,457 275,444 283,438 290,429 294,418 293,405 294,394 301,386 311,382 323,379 333,379 344,382 353,390 361,400 371,409 382,417 393,422 406,426 419,429 427,437 434,445 441,455",
    "441,455 454,448 464,441 474,436 485,436 496,437",
    "388,212",
    "388,212 382,223 380,233 381,246 383,256 385,268",
    "385,268 374,275 364,277 353,278 344,273 333,268 323,265 311,268 301,276 288,281 275,285 263,293 250,301 237,310 221,310 207,315 198,324 190,335 179,341 167,348 157,353 146,359 134,363 122,367 110,374 99,377 86,383 79,392 73,405",
    "73,405 84,411 95,413 110,415 125,431 138,411 153,407 165,404 176,395 185,386 193,378 206,374 221,370 234,368 245,361 255,355 269,350 283,344 297,341 313,341 329,344 345,345 361,343 373,346 386,348 399,347 414,344 427,340 439,336 454,331 467,327 479,321 491,313 503,306 515,298 529,292 543,288 557,285 572,283 586,281 597,279 607,273 616,263",
    "616,263 614,276 607,287 597,298 587,305 576,315 565,323 555,330 542,336 530,343 519,349 505,355 492,361 478,366 466,374 457,381 450,392 441,402 435,411",
    "435,411 446,416 456,422 468,428 479,432 492,435 505,437 518,437 530,438 542,438 557,437 568,433 579,429 591,425 602,418",
    "602,418 598,429 587,437 575,443 564,447 551,450 537,451 537,451 521,452 507,452 491,450 476,447 461,442 446,436 434,429 426,422 413,412 404,400 398,388 392,377 387,365 384,354 382,337 384,325 384,312 385,300 384,289 382,278 375,267 370,255 365,242 356,234 344,231 330,228 319,229 307,231 295,234 284,236",
    "284,236 282,224 284,211 288,200 297,191 303,178 303,166 300,154 293,142 287,130 282,117 279,102 280,88 277,74 270,61 262,51 252,42",
    "252,42 237,47 228,55 221,67 216,80 209,94 202,106 193,117 184,128 176,141 170,154 163,167 153,176 142,186 138,200 143,213 155,220 168,223 180,221 194,216 206,212 217,204 230,199 245,197 258,200 269,208 279,216 291,220 305,222 317,222 331,222 344,224 356,224 367,222 378,218 388,212",
};
static const char *const po[] = {
    "D340,48",
    "340,48 327,49 316,54 308,63 301,74 290,80 276,85 262,81 251,73 238,67 225,67 214,75 205,85 196,96 186,104 174,105 162,105 150,103 139,98 128,92 118,87 106,81",
    "106,81 104,93 101,104 98,115 94,126 86,136 76,144 66,150 58,159 51,170 48,180 47,192 44,205 40,217 31,227 28,239 31,250 41,259 53,264",
    "53,264 66,259 78,252 86,242 96,233 106,225 117,218 128,214 137,211 151,210 163,211 174,212 184,215 195,219 207,225 219,232 232,239 246,241 259,240 271,234 282,226 293,222 304,222 315,222 326,224 338,227 350,227 362,226 374,222 383,215 387,206",
    "488,461",
    "419,411 409,409 397,410 386,413 377,418 367,421 355,422 342,425 329,433 314,435 300,437 290,446 278,454 268,461",
    "268,461 260,451 249,445 245,431",
    "245,431 240,427 246,416 250,404 250,391 246,378 244,365 245,353 244,342 245,331 250,322 259,315",
    "259,315 265,321 267,331 265,342 263,354 258,363 249,370 238,376 228,381 217,385 204,384 193,381 181,380 169,381 158,385",
    "158,385 155,378 155,365 161,353 168,345 174,334 176,321 175,309 177,296 181,285 188,276 198,267 211,264 225,262 235,255 241,245 246,235 257,227 269,223 280,217 289,209 295,187 299,180 303,175 310,165 317,154 319,141 318,129 323,117 328,107 335,98 342,91",
    "342,91 333,88 323,93 314,102 306,113 298,125 292,138 285,148 273,154 261,155 249,156 240,149 234,141 232,128",
    "232,128 243,136 250,145 261,147 274,149 287,156 297,162 307,171 320,174 327,183 338,190 350,194 364,196 377,199 387,207 395,217 400,232 400,247 405,261 416,270 426,280 431,296 432,310 430,324 432,338 440,349 448,362 456,372 464,380 472,390 480,401 484,412 488,424 489,436 495,447 488,461",
};

static const uint16_t dispatch[52] = {
    1172, 1177, 1172, 1177, 1172, 1177, 1172, 1177, 1180, 1173, 1180, 1173, 1180, 1173, 1178, 1176, 1178, 1176,
    1178, 1176, 1178, 1176, 1179, 1175, 1179, 1175, 1179, 1175, 1172, 1177, 1172, 1177, 1172, 1177, 1172, 1177,
    1180, 1173, 1180, 1173, 1180, 1173, 1178, 1176, 1178, 1176, 1178, 1176, 1178, 1176, 1179, 1175};
/* the speech streams' first id and count, by mission index */
static const uint16_t speech[52][2] = {
    {2009, 2}, {2069, 1}, {2013, 2}, {2073, 1}, {2017, 2}, {2077, 2}, {2021, 2}, {2081, 1}, {2025, 2}, {2085, 1},
    {2029, 1}, {2089, 1}, {2033, 2}, {2093, 2}, {2037, 2}, {2097, 1}, {2041, 1}, {2101, 1}, {2045, 1}, {2105, 1},
    {2049, 2}, {2109, 2}, {2053, 1}, {2113, 2}, {2057, 2}, {2117, 2}, {2061, 1}, {2121, 1}, {2167, 2}, {2215, 3},
    {2171, 2}, {2219, 2}, {2175, 2}, {2223, 2}, {2179, 3}, {2227, 2}, {2183, 2}, {2231, 2}, {2187, 3}, {2235, 2},
    {2191, 3}, {2239, 3}, {2195, 2}, {2243, 1}, {2199, 2}, {2247, 2}, {2203, 3}, {2251, 3}, {2207, 2}, {2255, 2},
    {2211, 2}, {2259, 3}};

static int mission, stage, human, portal_c, seg_no, finale_film;
static path_seg segs[14];
static int nsegs;

/* ---- the travel map ---- */

static w2_grh dots_file;
static w2_group dots;
static int b, progress, scale, cx, cy, step_x, step_y, rest, act_left;
static uint16_t act_clut[16], *act_pix[2];
static int act_w, act_h;

static unsigned picture_of(int k) {
    if (!portal_c) return MAP_TIDES_1;
    if (human) return k < 3 ? MAP_TIDES_2 : MAP_PORTAL;
    return k < 4 ? MAP_PORTAL : MAP_TIDES_2;
}

static void draw_dots(const path_seg *s, int from, int to) {
    for (int d = from; d <= to && d < s->n; d++) {
        if (d > 0 && s->p[d - 1][0] < 0) continue;
        int f;
        if (s->p[d][0] < 0) {
            f = s->p[d][0] == -1 ? RING_RED : s->p[d][0] == -2 ? RING_GREEN : DOT_RED;
            if (++d >= s->n) break;
        } else {
            f = d == 0 ? DOT_GREEN : d == s->n - 1 ? DOT_RED : DOT_YELLOW;
        }
        w2_draw_frame_into(&w2_vram[0][MAP_X], MAP_W, MAP_H, W2_VRAM_W, &dots, f, s->p[d][0] - DOT_CELL / 2,
                           s->p[d][1] - DOT_CELL / 2, 0, 0);
    }
}

/* an act title half: the RAW 4-bit picture (16-colour CLUT) */
static uint16_t *load_act(unsigned id, uint16_t *clut) {
    uint8_t h[8];
    if (w2_arc_read(id, 0, h, 8) != 8) return NULL;
    act_w = 4 * (h[0] | h[1] << 8), act_h = h[2] | h[3] << 8;
    int n = h[4] | h[5] << 8;
    uint8_t c[32];
    if (n != 16 || w2_arc_read(id, 8, c, 32) != 32) return NULL;
    for (int i = 0; i < 16; i++) clut[i] = (uint16_t)(c[2 * i] | c[2 * i + 1] << 8);
    size_t bytes = (size_t)act_w * (size_t)act_h / 2;
    uint8_t *raw = malloc(bytes);
    uint16_t *pix = malloc(sizeof *pix * (size_t)act_w * (size_t)act_h);
    if (!raw || !pix || w2_arc_read(id, 40, raw, bytes) != bytes) {
        free(raw), free(pix);
        return NULL;
    }
    for (size_t i = 0; i < bytes; i++) pix[2 * i] = raw[i] & 15, pix[2 * i + 1] = raw[i] >> 4;
    free(raw);
    return pix;
}

static int act_number(int k) {
    static const int8_t tides[14] = {0, -1, -1, -1, 1, -1, -1, 2, -1, -1, -1, 3, -1, -1};
    if (portal_c) return k % 3 == 0 && k < 12 ? k / 3 : -1;
    return k < 14 ? tides[k] : -1;
}

static void add_pixel(uint16_t *d, uint16_t c, int tint) {
    int r = (d[0] & 31) + (c & 31) * tint / 128, g = ((d[0] >> 5) & 31) + ((c >> 5) & 31) * tint / 128;
    *d = (uint16_t)((r > 31 ? 31 : r) | (g > 31 ? 31 : g) << 5 | (*d & 0x7C00));
}

static void draw_act(void) {
    int n = b > 128 ? b - 128 : b > 32 ? 0 : 128 - 4 * b, tint = 128 - n;
    for (int k = 0; k < 2; k++) {
        if (!act_pix[k]) continue;
        for (int y = 0; y < act_h && 80 + y < W2_SCREEN_H; y++)
            for (int x = 0; x < act_w && 160 * k + x < W2_SCREEN_W; x++) {
                int t = act_pix[k][y * act_w + x];
                uint16_t c = k ? (t ? 0x7FFF : 0) : act_clut[t];
                if (c & 0x7FFF) add_pixel(&w2_screen[80 + y][160 * k + x], c, tint);
            }
    }
}

static void draw_map(void) {
    int mw = 320 * scale >> 16, mh = 240 * scale >> 16;
    int mx = (cx >> 16) - mw / 2, my = (cy >> 16) - mh / 2;
    if (mx < 0) mx = 0;
    if (my < 0) my = 0;
    if (mx + mw > MAP_W) mx = MAP_W - mw;
    if (my + mh > MAP_H) my = MAP_H - mh;
    int br = b < 128 ? b : 128;
    for (int y = 0; y < W2_SCREEN_H; y++) {
        const uint16_t *row = &w2_vram[my + y * mh / 241][MAP_X + mx];
        for (int x = 0; x < W2_SCREEN_W; x++) w2_screen[y][x] = w2_bright(row[x * mw / 321] & 0x7FFF, br);
    }
}

static void travel_start(void) {
    unsigned pic = picture_of(seg_no);
    w2_vram_load(pic);
    free(dots_file.data), dots_file.data = NULL;
    if (!w2_grh_load(&dots_file, pic + 2)) w2_grh_group(&dots_file, 0, &dots);
    for (int k = seg_no - 1; k >= 0 && picture_of(k) == pic; k--) draw_dots(&segs[k], 0, segs[k].n - 1);
    b = 0, progress = 0, scale = 0x20000, cx = 320 << 16, cy = 240 << 16, rest = 120;
    int a = act_number(seg_no);
    act_left = a >= 0 ? 120 : 0;
    free(act_pix[0]), free(act_pix[1]), act_pix[0] = act_pix[1] = NULL;
    if (a >= 0) {
        unsigned id = (portal_c ? (human ? 1637 : 1645) : (human ? 1621 : 1629)) + 2u * (unsigned)a;
        uint16_t spare[16];
        act_pix[0] = load_act(id, act_clut), act_pix[1] = load_act(id + 1, spare);
    }
}

static int travel_frame(const w2_ui_input *in) {
    const path_seg *s = &segs[seg_no];
    draw_map();
    if (act_left) draw_act(), act_left--;
    if (progress < s->n) {
        if (b == 256) {
            if (!act_left) {
                draw_dots(s, progress, progress);
                if (s->p[progress][0] < 0) progress++;
                progress++;
                if (progress >= s->n) {
                    step_x = (int)((((int64_t)s->p[s->n - 1][0] << 16) - cx) >> 6);
                    step_y = (int)((((int64_t)s->p[s->n - 1][1] << 16) - cy) >> 6);
                }
            }
        } else {
            b += b < 128 ? 2 : 4;
        }
    } else if (scale > 0x10000) {
        scale -= 1024, cx += step_x, cy += step_y;
    } else if (rest) {
        rest--;
    } else {
        b -= 4;
    }
    return !(in->key == W2_KEY_ENTER || in->left_down) && b >= 0;
}

/* ---- the briefing desk ---- */

static w2_grh font_file;
static w2_group font;
static uint16_t *desk_pic;
static int16_t *voice;
static int voice_n, frames_total, left, prescroll, offset; /* offset: 16.16 */
static int speed;
static char title[160], password[40], goals[512], text[2048];

/* the lines of s wrapped from x0 at the right margin x1; each drawn (when draw) at y + LINE · line */
static int wrap(const char *s, int x0, int x1, int y, int clip0, int clip1, int pal, int draw) {
    int lines = 0;
    while (*s) {
        while (*s == ' ') s++;
        if (!*s) break;
        int take = 0, last_space = -1;
        while (s[take] && s[take] != '\n') {
            if (s[take] == ' ') last_space = take;
            if (x0 + w2_text_width(&font, s, take + 1) > x1 && last_space > 0) break;
            take++;
        }
        if (s[take] && s[take] != '\n' && last_space > 0 && x0 + w2_text_width(&font, s, take + 1) > x1) take = last_space;
        char line[256];
        int n = take < (int)sizeof line - 1 ? take : (int)sizeof line - 1;
        memcpy(line, s, (size_t)n), line[n] = 0;
        int ly = y + LINE * lines;
        if (draw && ly >= clip0 && ly + 8 <= clip1) w2_text_in(&font, x0, ly, line, pal);
        lines++;
        s += take;
        if (*s == '\n' || *s == ' ') s++;
    }
    return lines;
}

static void centre(const char *s, int x, int y, int pal) { w2_text_in(&font, x - w2_text_width(&font, s, 1 << 30) / 2, y, s, pal); }

static void table_string(unsigned id, int k, char *out, size_t size) {
    const char *s = w2_hud_table_string(id, k);
    snprintf(out, size, "%s", s ? s : "");
}

/* what the desk shows */
static struct {
    unsigned picture, first, streams; /* the RAW picture; the speech streams */
    int head;                         /* the mission's title, password and objectives */
    int help_x, x0, x1, top, bottom, end, frames;
} pg;

static int16_t *speech_load(int *n, int *frames) {
    *n = 0, *frames = 0;
    size_t total = 0;
    for (unsigned i = 0; i < pg.streams; i++) {
        int32_t size = w2_arc_size(pg.first + i);
        if (size > 0) total += (size_t)size / 2048 * 126 * 28, *frames += 60 + (size - 32 * (size / 2048)) / 210;
    }
    int16_t *pcm = total ? malloc(sizeof *pcm * total) : NULL;
    if (!pcm) return NULL;
    static const int f[5][2] = {{0, 0}, {60, 0}, {115, -52}, {98, -55}, {122, -60}};
    int old = 0, older = 0;
    uint8_t sector[2048];
    for (unsigned i = 0; i < pg.streams; i++) {
        unsigned id = pg.first + i;
        int32_t size = w2_arc_size(id);
        for (int32_t at = 0; at + 2048 <= size; at += 2048) {
            if (w2_arc_read(id, (uint32_t)at, sector, 2048) != 2048) break;
            for (int k = 0; k < 126; k++) {
                const uint8_t *p = sector + 32 + 16 * k;
                int shift = p[0] & 15, filter = p[0] >> 4;
                if (filter > 4) filter = 4;
                for (int j = 0; j < 28; j++) {
                    int nib = (p[2 + j / 2] >> (4 * (j & 1))) & 15;
                    int v = ((int16_t)(nib << 12) >> shift) + ((old * f[filter][0] + older * f[filter][1] + 32) >> 6);
                    v = v > 32767 ? 32767 : v < -32768 ? -32768 : v;
                    older = old, old = v;
                    pcm[(*n)++] = (int16_t)v;
                }
            }
        }
    }
    return pcm;
}

static void desk_start(void);

static void desk_mission(void) {
    pg.picture = dispatch[mission], pg.first = speech[mission][0], pg.streams = speech[mission][1];
    pg.head = 1, pg.help_x = 94, pg.x0 = 24, pg.x1 = 180, pg.top = 64, pg.bottom = 208, pg.end = 30, pg.frames = 0;
    table_string(OBJECTIVES, 67 + mission, title, sizeof title);
    table_string(OBJECTIVES, mission, goals, sizeof goals);
    table_string(mission >= 28 ? PORTAL_BRIEFINGS + (unsigned)(mission - 28) : BRIEFINGS + (unsigned)mission, 0, text,
                 sizeof text);
    snprintf(password, sizeof password, "%s: %s", w2_hud_string(486), w2_dialog_password(mission));
    desk_start();
}

static void desk_start(void) {
    w2_vram_load(DESK_IMAGE);
    free(font_file.data), font_file.data = NULL;
    if (!w2_grh_load(&font_file, DESK_FONT)) w2_grh_group(&font_file, 0, &font);
    free(desk_pic), desk_pic = calloc(1, W2_SCREEN_W * W2_SCREEN_H * 2);
    uint8_t *raw = malloc(W2_SCREEN_W * W2_SCREEN_H * 2);
    if (desk_pic && raw && w2_arc_read(pg.picture, 8, raw, W2_SCREEN_W * W2_SCREEN_H * 2) == W2_SCREEN_W * W2_SCREEN_H * 2)
        for (int i = 0; i < W2_SCREEN_W * W2_SCREEN_H; i++) desk_pic[i] = (uint16_t)(raw[2 * i] | raw[2 * i + 1] << 8);
    free(raw);
    free(voice), voice = speech_load(&voice_n, &frames_total);
    if (pg.frames) frames_total = pg.frames;
    int h = (wrap(text, 32, pg.x1, 0, 0, 0, 0, 0) - 1) * LINE + 12 * 8;
    speed = frames_total ? (int)(((int64_t)h << 16) / frames_total) : 0;
    left = frames_total + 600, prescroll = 128, offset = 0;
    w2_sound_play_pcm(voice, voice_n, SPEECH_PITCH);
}

static void title_lines(const char *s) { /* centred lines of at most 256 pixels, 8 apart */
    int y = 32;
    while (*s) {
        while (*s == ' ' || *s == '\n') s++;
        if (!*s) break;
        int take = 0, last_space = -1;
        while (s[take] && s[take] != '\n' && w2_text_width(&font, s, take) < 256) {
            if (s[take] == ' ') last_space = take;
            take++;
        }
        if (s[take] && s[take] != '\n' && last_space > 0) take = last_space;
        char line[160];
        snprintf(line, sizeof line, "%.*s", take, s);
        centre(line, 160, y, 1);
        y += 8, s += take;
    }
}

static int desk_frame(const w2_ui_input *in) {
    for (int y = 0; y < W2_SCREEN_H; y++)
        for (int x = 0; x < W2_SCREEN_W; x++)
            w2_screen[y][x] = w2_bright(desk_pic ? desk_pic[y * W2_SCREEN_W + x] & 0x7FFF : 0, DESK_BRIGHT);
    centre(w2_hud_string(684), pg.help_x, 212, 1);
    if (pg.head) {
        title_lines(title);
        centre(password, 160, 48, 0);
        wrap(goals, 186, 312, 86, 0, W2_SCREEN_H, 0, 1);
    }
    wrap(text, pg.x0, pg.x1, 228 - (offset >> 16) - 16, pg.top, pg.bottom, 0, 1);
    if (prescroll > 0) offset += 0x4000, prescroll--;
    else offset += speed;
    left--;
    return !(in->key == W2_KEY_ENTER || in->left_down) && left > 0;
}

/* ---- the sequence ---- */

int w2_brief_desk(void) { return stage != TRAVEL; }
int w2_brief_music(void) { return stage == TRAVEL; }

/* the films around the travel map */
static unsigned film_before(void) { return seg_no ? 0 : portal_c ? 6038 : 6029; }

static unsigned film_after(void) {
    static const uint16_t tides[2][3] = {{6027, 6021, 6026}, {6020, 6028, 6022}};
    int a = act_number(seg_no);
    if (a <= 0) return 0;
    return portal_c ? (human ? 6031u : 6034u) + (unsigned)a : tides[!human][a - 1];
}

void w2_brief_start(int m) {
    finale_film = 0;
    mission = m, human = !(m & 1), portal_c = m >= 28;
    seg_no = (portal_c ? m - 28 : m) >> 1;
    const char *const *src = portal_c ? (human ? ph : po) : (human ? th : to);
    nsegs = portal_c ? 12 : 14;
    for (int k = 0; k < nsegs; k++) parse(src[k], &segs[k]);
    if (seg_no >= nsegs) seg_no = nsegs - 1;
    unsigned f = film_before();
    if (f && !w2_film_start(f)) stage = FILM_BEFORE;
    else stage = TRAVEL, travel_start();
}


void w2_brief_finale(int race, int portal) {
    static const uint16_t voices_of[2][2][2] = {{{2002, 1}, {2003, 1}}, {{2157, 2}, {2162, 3}}};
    pg.picture = 1653u + (unsigned)race, pg.first = voices_of[portal][race][0], pg.streams = voices_of[portal][race][1];
    pg.head = 0, pg.help_x = 160, pg.x0 = 24, pg.x1 = 180, pg.top = 64, pg.bottom = 208, pg.end = 60, pg.frames = 0;
    table_string(FINALE, (int)(race + 2 * portal), text, sizeof text);
    finale_film = 1;
    if (!w2_film_start(portal ? 6030u + (unsigned)race : race ? 6025u : 6023u)) stage = FILM_AFTER;
    else stage = DESK, desk_start();
}


void w2_brief_credits(void) {
    finale_film = 0;
    pg.picture = 1183, pg.first = 0, pg.streams = 0;
    pg.head = 0, pg.help_x = 160, pg.x0 = 32, pg.x1 = 320, pg.top = 56, pg.bottom = 196, pg.end = 30, pg.frames = 5820;
    table_string(CREDITS, 0, text, sizeof text);
    stage = DESK;
    desk_start();
}

int w2_brief_frame(const w2_ui_input *in) {
    switch (stage) {
    case FILM_BEFORE:
        if (!w2_film_frame(in)) stage = TRAVEL, travel_start();
        return 1;
    case TRAVEL:
        if (!travel_frame(in)) {
            unsigned f = film_after();
            if (f && !w2_film_start(f)) stage = FILM_AFTER;
            else stage = DESK, desk_mission();
        }
        return 1;
    case FILM_AFTER:
        if (!w2_film_frame(in)) {
            stage = DESK;
            if (finale_film) desk_start();
            else desk_mission();
        }
        return 1;
    case DESK:
        if (!desk_frame(in)) {
            w2_sound_play_pcm(NULL, 0, 0);
            stage = DESK_END, left = pg.end;
        }
        return 1;
    case DESK_END:
        w2_fill(0, 0, W2_SCREEN_W, W2_SCREEN_H, 0);
        if (--left <= 0) stage = DONE;
        return 1;
    }
    return 0;
}
