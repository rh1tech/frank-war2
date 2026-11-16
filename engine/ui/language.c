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

/* frank-war2 engine front end: the PSX language select: a carousel of animated flags
 *. */
#include "language.h"
#include "render.h"
#include "voices.h"

#include <math.h>
#include <stdlib.h>

#define LANG_IMAGE 1591
#define LANG_ORG 1592
#define SMALL_FONT 1599
#define BIG_FONT 1600
#define FLAGS 5
#define STEP 72
#define TIMEOUT 1200
#define FLAG_W 96
#define FLAG_H 60

static const int first_org[FLAGS] = {12, 22, 32, 52, 2}; /* France, Germany, Italy, Spain, America */
static const int code_of[FLAGS] = {2, 1, 4, 3, 0};
static const char *const names[FLAGS] = {"Fran\x87" "ais", "Deutsch", "Italiano", "Espa\xa4" "ol", "English"};
static w2_grh small_file, big_file;
static w2_group small, big;
static uint16_t back[W2_SCREEN_H][W2_SCREEN_W];
static int sel, angle, target, dir, anim, anim_delay, left, ending, chosen;
static int16_t sine[360];

static void group_of(w2_grh *f, unsigned id, w2_group *g) {
    free(f->data), f->data = NULL;
    if (!w2_grh_load(f, id)) w2_grh_group(f, 0, g);
}

void w2_lang_start(void) {
    for (int a = 0; a < 360; a++) sine[a] = (int16_t)lround(32767.0 * sin(a * 3.14159265358979 / 180.0));
    w2_vram_load(LANG_IMAGE);
    group_of(&small_file, SMALL_FONT, &small);
    group_of(&big_file, BIG_FONT, &big);
    int o[4];
    for (int y = 0; y < W2_SCREEN_H; y++)
        for (int x = 0; x < W2_SCREEN_W; x++) back[y][x] = 0;
    if (!w2_org(LANG_ORG, 1, o))
        for (int y = 0; y < W2_SCREEN_H; y++)
            for (int x = 0; x < W2_SCREEN_W; x++) back[y][x] = w2_bright(w2_vram[o[1] + y][o[0] + x] & 0x7FFF, 96);
    w2_sound_load_front();
    sel = 4, angle = target = 56, dir = 0, anim = anim_delay = 0, left = TIMEOUT, ending = 0;
}

/* a flag picture (8-bit, its CLUT) stretched over w x h at (x, y), brightness b (above 128 brightens) */
static void flag(int k, int x, int y, int w, int h, int b) {
    int o[4];
    if (w <= 0 || h <= 0 || w2_org(LANG_ORG, k, o)) return;
    for (int j = 0; j < h; j++) {
        int sy = y + j, v = j * FLAG_H / h;
        if (sy < 0 || sy >= W2_SCREEN_H) continue;
        for (int i = 0; i < w; i++) {
            int sx = x + i, u = i * FLAG_W / w;
            if (sx < 0 || sx >= W2_SCREEN_W) continue;
            unsigned t = (w2_vram[o[1] + v][o[0] + u / 2] >> (8 * (u & 1))) & 0xFF;
            uint16_t c = w2_vram[o[3]][o[2] + (int)t];
            if (!c) continue;
            int r = (c & 31) * b / 128, g = ((c >> 5) & 31) * b / 128, l = ((c >> 10) & 31) * b / 128;
            w2_screen[sy][sx] = (uint16_t)((r > 31 ? 31 : r) | (g > 31 ? 31 : g) << 5 | (l > 31 ? 31 : l) << 10);
        }
    }
}

static int cosine(int a) { return sine[(a + 90) % 360]; }

int w2_lang_frame(const w2_ui_input *in) {
    if (ending) {
        w2_fill(0, 0, W2_SCREEN_W, W2_SCREEN_H, 0);
        return --ending > 0;
    }
    if (!--left || in->key == W2_KEY_ENTER || in->key == W2_KEY_MENU || in->left_down) {
        chosen = code_of[sel], ending = 30;
        w2_sound_play_entry(2, 0x800);
    }
    if (in->scroll_x > 0 && !dir) {
        left = TIMEOUT, sel = (sel + 1) % FLAGS, dir = -2, target = (target - STEP + 360) % 360;
        w2_sound_play_entry(0, 0x800);
    } else if (in->scroll_x < 0 && !dir) {
        left = TIMEOUT, sel = (sel + FLAGS - 1) % FLAGS, dir = 2, target = (target + STEP) % 360;
        w2_sound_play_entry(0, 0x800);
    }
    for (int y = 0; y < W2_SCREEN_H; y++)
        for (int x = 0; x < W2_SCREEN_W; x++) w2_screen[y][x] = back[y][x];
    struct { int x, y, w, h, b; } f[FLAGS];
    for (int i = 0; i < FLAGS; i++) {
        int a = STEP * i;
        int x = (200 * sine[a]) >> 15, z;
        x += -(1200 * cosine(a)) >> 15;
        z = (200 * cosine(a)) >> 15;
        z += (1200 * sine[a]) >> 15;
        int X = (x * sine[angle]) >> 15, Z;
        X += -(z * cosine(angle)) >> 15;
        Z = (x * cosine(angle)) >> 15;
        Z += (z * sine[angle]) >> 15;
        Z += 2900;
        f[i].x = X * 256 / Z + 200, f[i].y = 700 * 256 / Z + 80;
        f[i].w = FLAG_W * 16 * 256 / Z, f[i].h = FLAG_H * 16 * 256 / Z, f[i].b = 240 - (Z - 1499) / 12;
    }
    for (int done = 0; done < FLAGS; done++) { /* lowest on top: draw in increasing y */
        int best = -1;
        for (int i = 0; i < FLAGS; i++)
            if (f[i].w >= 0 && (best < 0 || f[i].y < f[best].y)) best = i;
        flag(first_org[best] + anim, f[best].x - f[best].w / 2, f[best].y - f[best].h / 2, f[best].w / 2, f[best].h / 2,
             f[best].b);
        f[best].w = -1;
    }
    w2_text_in(&big, 160 - w2_text_width(&big, "Language", 1 << 30) / 2, 40, "Language", 1);
    w2_text_in(&small, 160 - w2_text_width(&small, names[sel], 1 << 30) / 2, 200, names[sel], 1);
    angle = (angle + dir + 360) % 360;
    if (anim_delay++ > 4) anim_delay = 0, anim++;
    if (angle == target) dir = 0;
    if (anim >= 10) anim = 0;
    return 1;
}

int w2_lang_chosen(void) { return chosen; }
