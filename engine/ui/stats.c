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

/* frank-war2 engine front end: the PSX mission-end statistics screen: outcome, password, rank,
 * score and the counted bars of every player. */
#include "stats.h"
#include "archive.h"
#include "counts.h"
#include "cheats.h"
#include "hud.h"
#include "ids.h"
#include "menus.h"
#include "players.h"
#include "render.h"
#include "voices.h"
#include "world.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define WINLOSE_IMAGE 1576
#define WINLOSE_ORG 1577
#define SMALL_FONT 1578
#define LARGE_FONT 1579
#define RANKS 4059
#define CLANS 4040
#define BAR 52
#define COLUMNS 7
#define PAL 1
#define SND_NUMBERS 3
#define SND_RANK 4
#define SND_PITCH 0x800

static w2_grh small_file, large_file;
static w2_group small, large;
static uint16_t picture[W2_SCREEN_H][W2_SCREEN_W];
static int victory, mission, cheated;
static uint32_t score;
static int list[8], nlist, set_of[8];
static int value[8][COLUMNS], shown[8][COLUMNS], top[2][COLUMNS], inc[2][COLUMNS];
static int offset, count, column, page, set, next, ending;
static char names[8][64], password[16];

static const uint32_t rank_at[19] = {2000,   5000,   8000,   18000,  28000,  40000,  55000,  70000,  85000, 105000,
                                     125000, 145000, 165000, 185000, 205000, 230000, 255000, 280000, 300000};
static const uint8_t colours[8][3] = {{179, 0, 0},    {0, 63, 195},   {43, 179, 151},  {203, 75, 179},
                                      {243, 135, 23}, {43, 43, 64},   {160, 160, 160}, {150, 150, 12}};
static const uint8_t clans[8][3] = {{48, 49, 86}, {44, 45, 84}, {50, 51, 87}, {54, 55, 89},
                                    {56, 57, 90}, {52, 53, 88}, {46, 47, 85}, {58, 59, 91}};
static const int col_x[COLUMNS] = {26, 98, 170, 242, 26, 134, 242};
static const int16_t headers[COLUMNS] = {751, 755, 753, 754, 752, 756, 757};

static void group_of(w2_grh *f, unsigned id, w2_group *g) {
    free(f->data), f->data = NULL;
    if (!w2_grh_load(f, id)) w2_grh_group(f, 0, g);
}

static void text(const w2_group *g, int x, int y, const char *s) { w2_text_in(g, x, y, s, PAL); }
static void centre(const w2_group *g, int x, int y, const char *s) { text(g, x - w2_text_width(g, s, 1 << 30) / 2, y, s); }

static void load_picture(void) {
    static const uint8_t first[2][2] = {{9, 5}, {13, 1}}; /* [orc][defeat] */
    int me = w2_side[w2_local_slot] & 1, o[4];
    memset(picture, 0, sizeof picture);
    if (w2_org(WINLOSE_ORG, first[me][!victory], o)) return;
    for (int y = 0; y < W2_SCREEN_H && o[1] + y < W2_VRAM_H; y++)
        for (int x = 0; x < W2_SCREEN_W && o[0] + x < W2_VRAM_W; x++) picture[y][x] = w2_vram[o[1] + y][o[0] + x] & 0x7FFF;
}

void w2_stats_start(int won, int m, uint32_t campaign_score, int cheat) {
    victory = won, mission = m, score = campaign_score, cheated = cheat;
    w2_vram_load(WINLOSE_IMAGE);
    group_of(&small_file, SMALL_FONT, &small);
    group_of(&large_file, LARGE_FONT, &large);
    load_picture();
    int me = w2_local_slot, portal = m >= 28;
    nlist = 0, list[nlist++] = me;
    for (int i = 0; i < 8; i++)
        if (i != me && (w2_owner_type[i] == OWNER_HUMAN || w2_owner_type[i] == OWNER_COMPUTER)) list[nlist++] = i;
    memset(top, 0, sizeof top);
    for (int k = 0; k < nlist; k++) {
        int i = list[k], race = w2_side[i] & 1;
        set_of[k] = k > 3;
        value[k][0] = w2_cnt_total_men[i] + w2_cnt_dead_men[i];
        value[k][1] = w2_gathered_oil[i], value[k][2] = w2_gathered_gold[i], value[k][3] = w2_gathered_lumber[i];
        value[k][4] = w2_cnt_total_bldgs[i] + w2_cnt_dead_bldgs[i];
        value[k][5] = w2_kills_men[i], value[k][6] = w2_kills_buildings[i];
        for (int c = 0; c < COLUMNS; c++) {
            shown[k][c] = 0;
            if (value[k][c] > top[set_of[k]][c]) top[set_of[k]][c] = value[k][c];
        }
        int rel = i == me ? 31 : !w2_enemy[me][i] ? 33 : 32;
        snprintf(names[k], sizeof names[k], "%s - %s", w2_hud_table_string(CLANS, clans[i][portal && race ? 2 : race] - 1),
                 w2_hud_table_string(CLANS, rel));
    }
    for (int s = 0; s < 2; s++)
        for (int c = 0; c < COLUMNS; c++) inc[s][c] = top[s][c] / BAR > 0 ? top[s][c] / BAR : 1;
    snprintf(password, sizeof password, "%s", m >= 0 ? w2_dialog_password(victory ? m + 2 : m) : "");
    offset = 252, count = 128, column = 0, page = 0, set = 0, next = 0, ending = 0;
}

static void bar(int k, int c, int x, int y) {
    int a = shown[k][c], m = top[set_of[k]][c], s = a ? (a + 1) * BAR / (m + 1) : 0;
    if (s > BAR) s = BAR;
    w2_quad(x - 2, y - 2, x + BAR + 3, y + 10, W2_RGB(128, 128, 128), 0);
    w2_quad(x - 1, y - 1, x + BAR + 2, y + 9, 0, 0);
    const uint8_t *col = colours[list[k]];
    if (s) w2_quad(x, y, x + s + 1, y + 8, W2_RGB(col[0], col[1], col[2]), 0);
}

static const char *rank_name(void) {
    if (cheated) return w2_hud_table_string(RANKS, 38);
    int r = 0;
    while (r < 19 && score >= rank_at[r]) r++;
    if (r == 19) r = 18;
    return w2_hud_table_string(RANKS, 2 * r + (w2_side[w2_local_slot] & 1));
}

static void step(void) { /* one counting step of the current column */
    next = 0;
    for (int k = 0; k < nlist; k++) {
        int c = column;
        shown[k][c] += inc[set][c];
        if (shown[k][c] >= top[set][c]) next = 1;
        if (shown[k][c] > value[k][c]) shown[k][c] = value[k][c];
    }
}

int w2_stats_frame(const w2_ui_input *in) {
    if (ending) {
        w2_fill(0, 0, W2_SCREEN_W, W2_SCREEN_H, 0);
        return --ending > 0;
    }
    memcpy(w2_screen, picture, sizeof picture);
    char s[24];
    if (!page) {
        text(&large, 16, 25, w2_hud_table_string(RANKS, victory ? 40 : 39));
        text(&small, 32, 16, w2_hud_string(748));
        if (mission >= 0 && password[0]) centre(&large, 240, 25, password), centre(&small, 240, 16, w2_hud_string(486));
    } else {
        snprintf(s, sizeof s, "%u", (unsigned)score);
        centre(&large, 240, 27, s);
        text(&small, 216, 16, w2_hud_string(750));
        centre(&small, 88, 29, rank_name());
        centre(&small, 88, 16, w2_hud_string(749));
    }
    for (int c = page ? 4 : 0; c < (page ? 7 : 4); c++) centre(&small, col_x[c] + 24, 41, w2_hud_string(headers[c]));
    for (int k = 0; k < nlist; k++) {
        int y = 52 + 21 * k - offset;
        for (int c = page ? 4 : 0; c < (page ? 7 : 4); c++) {
            bar(k, c, col_x[c], y);
            if (c <= column) snprintf(s, sizeof s, "%d", shown[k][c]), text(&small, col_x[c], y, s);
        }
        text(&small, 56, y + 10, names[k]);
        if (next) {
            column++;
            if (column == 4 || (nlist > 4 && page && column == 7)) {
                if (!page) page = 1;
                else if (!set) set = 1, page = 0, column = 0;
            }
            count = 64, next = 0;
            if (column < 7) w2_sound_play_entry(SND_RANK, SND_PITCH);
        }
    }
    if (offset) {
        offset -= 4;
        if (!offset) w2_sound_play_entry(SND_RANK, SND_PITCH);
    }
    if (!offset && !count && column < 7) {
        step();
        if (!next) w2_sound_play_entry(SND_NUMBERS, SND_PITCH);
        count = 4;
    }
    if (!offset && count) count--;
    if (column == 7 && in->scroll_x) {
        if (in->scroll_x < 0 && page) page = 0, w2_sound_play_entry(SND_NUMBERS, SND_PITCH);
        else if (in->scroll_x > 0 && !page) page = 1, w2_sound_play_entry(SND_NUMBERS, SND_PITCH);
        else if (in->scroll_x < 0 && set) page = 1, set = 0, w2_sound_play_entry(SND_NUMBERS, SND_PITCH);
    }
    if (in->key == W2_KEY_ENTER || in->left_down) ending = 30;
    return 1;
}
