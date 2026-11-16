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

/* frank-war2 engine front end: the PSX status bar, info box and map messages
 *. */
#include "hud.h"
#include "anim.h"
#include "archive.h"
#include "counts.h"
#include "ids.h"
#include "minimap.h"
#include "players.h"
#include "render.h"
#include "tables.h"
#include "ui.h"
#include "world.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define W2_TYPES 110
#define STRINGS 4001
#define TARGET_TABLE 4040
#define TARGET_STRING 67
#define SAY_FRAMES 420
#define BAR_Y 8
#define DARK 2
#define WHITE 1
#define GREY W2_RGB(207, 207, 207)
#define UFB_MAKING 0x0010
#define NO_RIDER 0xFFFF
enum { K_NONE, K_GRUNT, K_ARCHER, K_CATAPULT, K_SHIP, K_TRANSPORT, K_HEADER, K_FARM, K_TRAINER, K_CHURCH,
       K_SCOUT_TOWER, K_HALL, K_MILL, K_SMITH, K_MAGE_TOWER, K_REFINERY, K_OIL, K_MINE, K_ATTACK_TOWER };
enum { HS_LEVEL = 413, HS_ARMOR, HS_DAMAGE, HS_RANGE, HS_SIGHT, HS_SPEED, HS_MAGIC, S_OIL_LEFT, HS_FOOD, HS_GROWN, HS_USED,
       HS_TRAINING, HS_UPGRADING, HS_BUILDING, HS_RESEARCHING, S_GOLD_LEFT, HS_PRODUCTION, HS_GOLD, HS_LUMBER, HS_OIL,
       HS_COMPLETE = 436 };

static const struct { int16_t icon, name; uint8_t kind; } types[W2_TYPES] = {
    [0] = {2, 1, K_GRUNT},
    [1] = {3, 2, K_GRUNT},
    [2] = {0, 3, K_GRUNT},
    [3] = {1, 4, K_GRUNT},
    [4] = {16, 5, K_CATAPULT},
    [5] = {17, 6, K_CATAPULT},
    [6] = {8, 7, K_GRUNT},
    [7] = {9, 8, K_GRUNT},
    [8] = {4, 9, K_ARCHER},
    [9] = {5, 10, K_ARCHER},
    [10] = {14, 11, K_GRUNT},
    [11] = {15, 12, K_GRUNT},
    [12] = {10, 13, K_GRUNT},
    [13] = {11, 14, K_GRUNT},
    [14] = {12, 243, K_GRUNT},
    [15] = {13, 16, K_GRUNT},
    [16] = {0, 3, K_GRUNT},
    [17] = {1, 4, K_GRUNT},
    [18] = {6, 19, K_ARCHER},
    [19] = {7, 20, K_ARCHER},
    [20] = {187, 21, K_ARCHER},
    [21] = {189, 22, K_GRUNT},
    [22] = {191, 23, K_GRUNT},
    [23] = {194, 24, K_GRUNT},
    [24] = {193, 25, K_GRUNT},
    [25] = {190, 26, K_GRUNT},
    [26] = {18, 244, K_SHIP},
    [27] = {19, 245, K_SHIP},
    [28] = {20, 246, K_TRANSPORT},
    [29] = {21, 247, K_TRANSPORT},
    [30] = {22, 31, K_SHIP},
    [31] = {23, 32, K_SHIP},
    [32] = {24, 33, K_SHIP},
    [33] = {25, 34, K_SHIP},
    [34] = {0, 4, K_HEADER},
    [35] = {192, 36, K_GRUNT},
    [36] = {0, 4, K_HEADER},
    [37] = {0, 4, K_HEADER},
    [38] = {26, 39, K_SHIP},
    [39] = {27, 40, K_SHIP},
    [40] = {28, 41, K_GRUNT},
    [41] = {29, 42, K_GRUNT},
    [42] = {30, 43, K_GRUNT},
    [43] = {31, 44, K_GRUNT},
    [44] = {195, 45, K_GRUNT},
    [45] = {111, 266, K_GRUNT},
    [46] = {188, 47, K_GRUNT},
    [47] = {186, 48, K_GRUNT},
    [48] = {-1, -1, K_NONE},
    [49] = {36, 50, K_GRUNT},
    [50] = {32, 51, K_GRUNT},
    [51] = {33, 52, K_GRUNT},
    [52] = {34, 53, K_GRUNT},
    [53] = {35, 54, K_ARCHER},
    [54] = {-1, -1, K_NONE},
    [55] = {114, 56, K_GRUNT},
    [56] = {37, 57, K_HEADER},
    [57] = {115, 58, K_HEADER},
    [58] = {38, 59, K_FARM},
    [59] = {39, 60, K_FARM},
    [60] = {42, 248, K_TRAINER},
    [61] = {43, 249, K_TRAINER},
    [62] = {62, 63, K_CHURCH},
    [63] = {63, 64, K_CHURCH},
    [64] = {60, 65, K_SCOUT_TOWER},
    [65] = {61, 66, K_SCOUT_TOWER},
    [66] = {56, 67, K_HEADER},
    [67] = {57, 68, K_HEADER},
    [68] = {58, 69, K_TRAINER},
    [69] = {59, 70, K_TRAINER},
    [70] = {72, 71, K_TRAINER},
    [71] = {73, 72, K_TRAINER},
    [72] = {48, 250, K_TRAINER},
    [73] = {49, 251, K_TRAINER},
    [74] = {40, 75, K_HALL},
    [75] = {41, 76, K_HALL},
    [76] = {44, 77, K_MILL},
    [77] = {45, 78, K_MILL},
    [78] = {52, 252, K_SMITH},
    [79] = {53, 253, K_SMITH},
    [80] = {64, 260, K_MAGE_TOWER},
    [81] = {65, 261, K_MAGE_TOWER},
    [82] = {46, 254, K_SMITH},
    [83] = {47, 255, K_SMITH},
    [84] = {50, 256, K_REFINERY},
    [85] = {51, 257, K_REFINERY},
    [86] = {54, 258, K_OIL},
    [87] = {55, 259, K_OIL},
    [88] = {66, 89, K_HALL},
    [89] = {67, 90, K_HALL},
    [90] = {70, 91, K_HALL},
    [91] = {71, 92, K_HALL},
    [92] = {74, 93, K_MINE},
    [93] = {79, 94, K_OIL},
    [94] = {-1, -1, K_NONE},
    [95] = {-1, -1, K_NONE},
    [96] = {75, 262, K_ATTACK_TOWER},
    [97] = {77, 263, K_ATTACK_TOWER},
    [98] = {76, 264, K_ATTACK_TOWER},
    [99] = {78, 265, K_ATTACK_TOWER},
    [100] = {81, 101, K_HEADER},
    [101] = {80, 102, K_HEADER},
    [102] = {82, 103, K_HEADER},
    [103] = {92, 104, K_HEADER},
    [104] = {93, 104, K_HEADER},
    [105] = {0, 4, K_NONE},
    [106] = {0, 4, K_NONE},
    [107] = {0, 4, K_NONE},
    [108] = {0, 4, K_NONE},
    [109] = {0, 4, K_NONE},
};

static uint8_t *strings, *target_strings;
static int32_t strings_size, target_size;
static int say_left, info_on;
static char say_text[128];

static const char *table_string(const uint8_t *t, int32_t size, int k) {
    if (!t || size < 2 || k < 0 || k >= (t[0] | t[1] << 8)) return "";
    int at = t[2 + 2 * k] | t[3 + 2 * k] << 8;
    return at < size ? (const char *)t + at : "";
}

static uint8_t *entry(unsigned id, int32_t *size) {
    int32_t n = w2_arc_size(id);
    uint8_t *p = n > 0 ? malloc((size_t)n) : NULL;
    if (p && w2_arc_read(id, 0, p, (size_t)n) != (size_t)n) free(p), p = NULL;
    *size = p ? n : 0;
    return p;
}

int w2_hud_load(void) {
    if (!strings) strings = entry(STRINGS, &strings_size);
    if (!target_strings) target_strings = entry(TARGET_TABLE, &target_size);
    return strings ? 0 : -1;
}

const char *w2_hud_string(int k) { return table_string(strings, strings_size, k); }

const char *w2_hud_type_name(int type) { return type >= 0 && type < W2_TYPES ? w2_hud_string(types[type].name) : ""; }

/* string k of another STRAMER table (cached: the last one read) */
static uint8_t *cached;
static int32_t cached_size;
static unsigned cached_id;

const char *w2_hud_table_string(unsigned id, int k) {
    if (cached_id != id) free(cached), cached = entry(id, &cached_size), cached_id = id;
    return table_string(cached, cached_size, k);
}

void w2_hud_reload(void) { /* another language's strings */
    free(strings), free(target_strings), free(cached);
    strings = target_strings = cached = NULL, cached_id = 0;
    w2_hud_load();
}

void w2_hud_reset(void) { say_left = 0, info_on = 0; }
void w2_hud_info_toggle(void) { info_on = !info_on; }
void w2_hud_info_off(void) { info_on = 0; }

void w2_hud_say(int k) {
    say_left = k < 0 ? 0 : SAY_FRAMES;
    if (k >= 0) snprintf(say_text, sizeof say_text, "%s", w2_hud_string(k));
}

void w2_hud_say_select_target(void) {
    snprintf(say_text, sizeof say_text, "%s", table_string(target_strings, target_size, TARGET_STRING));
    say_left = SAY_FRAMES;
}

/* ---- helpers ---- */

static int mine(const w2_unit *u) { return u->owner == w2_local_slot; }

static void number(int x, int y, long v, int pal) {
    char s[16];
    snprintf(s, sizeof s, "%ld", v);
    w2_text(x, y, s, pal);
}

static int right(int x, int y, const char *s, int pal) { /* right-aligned to x; returns x */
    w2_text(x - w2_text_width(&w2_ui_font, s, 1 << 30), y, s, pal);
    return x;
}

static void centred(int x, int y, const char *s, int pal) {
    w2_text(x - w2_text_width(&w2_ui_font, s, 1 << 30) / 2, y, s, pal);
}

static uint16_t hp_colour(int hp, int full) {
    static const uint16_t c[5] = {W2_RGB(160, 0, 0), W2_RGB(160, 55, 0), W2_RGB(160, 160, 0), W2_RGB(0, 160, 0),
                                  W2_RGB(0, 160, 0)};
    int k = full ? hp * 4 / full : 0;
    return c[k < 0 ? 0 : k > 4 ? 4 : k];
}

/* a portrait with its outline */
static void portrait(int icon, int x, int y) {
    if (icon < 0) return;
    w2_panel_icon(icon, x, y, 24, 19);
    w2_outline(x - 1, y - 1, x + 24, y + 19, GREY);
}

/* a stat line: label right-aligned to 90, the value from 90, a white "+n" bonus */
static void stat(int y, int label, const char *value, int bonus) {
    right(90, y, w2_hud_string(label), 0);
    int x = w2_text(90, y, value, 0);
    if (bonus > 0) {
        char s[8];
        snprintf(s, sizeof s, "+%d", bonus);
        w2_text(x, y, s, WHITE);
    }
}

static int kind_of(const w2_unit *u) { return u->type < W2_TYPES ? types[u->type].kind : K_NONE; }
static int is_man(int k) { return k >= K_GRUNT && k <= K_HEADER; }

/* the weapon and armour upgrades that apply */
static int weapon_bonus(const w2_unit *u, int k) {
    int o = u->owner;
    if (!w2_atk_upg[u->type]) return 0;
    if (k == K_ARCHER) return w2_lvl_arrows[o] * 1 + ((u->type == 18 && w2_lvl_marks[o]) ? 3 : 0);
    if (k == K_CATAPULT) return w2_lvl_catapult[o] * 15;
    if (k == K_SHIP) return w2_lvl_boat_attack[o] * 5;
    return w2_lvl_swords[o] * 2;
}

static int armour_bonus(const w2_unit *u, int k) {
    if (!w2_arm_upg[u->type]) return 0;
    return k == K_SHIP || k == K_TRANSPORT ? w2_lvl_boat_armor[u->owner] * 5 : w2_lvl_shields[u->owner] * 2;
}

static int knows(int o, uint32_t bit) { return (w2_spells_known[o] & bit) != 0; }


static int level(const w2_unit *u, int k) {
    int o = u->owner, l = 1;
    if (k == K_GRUNT) {
        if (w2_atk_upg[u->type]) l += w2_lvl_swords[o];
        if (w2_arm_upg[u->type]) l += w2_lvl_shields[o];
        if (u->type == 12) l += 1 + knows(o, 0x2) + knows(o, 0x8);
        if (u->type == 13) l += 1 + knows(o, 0x800) + knows(o, 0x40000);
        if (u->type == 10) l += knows(o, 0x10) + knows(o, 0x40) + knows(o, 0x80) + knows(o, 0x100) + knows(o, 0x200);
        if (u->type == 11)
            l += knows(o, 0x8000) + knows(o, 0x10000) + knows(o, 0x20000) + knows(o, 0x2000) + knows(o, 0x80000);
    } else if (k == K_ARCHER) {
        l += w2_lvl_ranger[o] + w2_lvl_marks[o] + w2_lvl_scouts[o] + w2_lvl_longbow[o] + w2_lvl_arrows[o];
        if (w2_arm_upg[u->type]) l += w2_lvl_shields[o];
    } else if (k == K_CATAPULT) {
        l += w2_lvl_catapult[o];
    } else if (k == K_TRANSPORT) {
        l += w2_lvl_boat_speed[o] + w2_lvl_boat_armor[o];
    } else if (k == K_SHIP) {
        l += w2_lvl_boat_speed[o];
        if (w2_atk_upg[u->type]) l += w2_lvl_boat_attack[o];
        if (w2_arm_upg[u->type]) l += w2_lvl_boat_armor[o];
    }
    return l;
}

/* the name, on one line or two */
static void name(const char *s) {
    if (w2_text_width(&w2_ui_font, s, 1 << 30) <= 106) {
        w2_text(52, 120, s, 0);
        return;
    }
    char a[64], b[64];
    int sp = 0;
    while (s[sp] && s[sp] != ' ') sp++;
    int n = sp;
    if (w2_text_width(&w2_ui_font, s, n) > 109) {
        while (n > 0 && w2_text_width(&w2_ui_font, s, n) + w2_text_width(&w2_ui_font, "-", 1) > 109) n--;
        snprintf(a, sizeof a, "%.*s-", n, s);
        sp = n - 1;
    } else {
        snprintf(a, sizeof a, "%.*s", n, s);
    }
    snprintf(b, sizeof b, "%s", s[sp] ? s + sp + 1 : "");
    while (b[0] && w2_text_width(&w2_ui_font, b, 1 << 30) > 109) b[strlen(b) - 1] = 0;
    w2_text(52, 112, a, 0);
    w2_text(52, 120, b, 0);
}

static void hp_bar(const w2_unit *u) {
    int hp = u->hp, full = w2_hp[u->type];
    if (hp > 9999 || full > 9999 || !full) return;
    w2_quad(16, 143, 98, 152, 0, 0);
    w2_quad(17, 144, 17 + 80 * hp / full, 151, hp_colour(hp, full), 0);
    w2_outline(15, 142, 98, 152, GREY);
    int x = w2_text(16 + (hp >= 1000 ? 10 : 16), 144, "", 0);
    char s[24];
    snprintf(s, sizeof s, "%d/%d", hp, full);
    w2_text(x, 144, s, 0);
}

static void progress(const w2_unit *u) {
    w2_text(18, 144, w2_hud_string(HS_COMPLETE), 0);
    w2_quad(18, 144, 103, 152, 0, 0);
    w2_quad(17, 145, 17 + u->mp / 3, 151, W2_RGB(0, 150, 0), 0);
    w2_outline(15, 143, 103, 152, GREY);
    w2_text(18, 144, w2_hud_string(HS_COMPLETE), 0);
}


static void man_stats(const w2_unit *u, int k) {
    char s[24];
    snprintf(s, sizeof s, "%d", w2_armor[u->type]);
    if (k != K_SHIP || w2_arm_upg[u->type]) stat(164, HS_ARMOR, s, armour_bonus(u, k));
    int basic = w2_damage[u->type], pierce = w2_pierce[u->type];
    int lo = (basic - 30) / 2;
    lo = (lo < 0 ? 0 : lo) + (pierce + 1) / 2;
    int hi = basic + pierce;
    if (lo == hi) snprintf(s, sizeof s, "%d", hi);
    else snprintf(s, sizeof s, "%d-%d", lo, hi);
    stat(172, HS_DAMAGE, s, weapon_bonus(u, k));
    snprintf(s, sizeof s, "%d", w2_range[u->type]);
    stat(180, HS_RANGE, s, (u->type == 18 || u->type == 19) ? w2_lvl_longbow[u->owner] : 0);
    snprintf(s, sizeof s, "%u", (unsigned)w2_sight[u->type]);
    stat(188, HS_SIGHT, s, 0);
    snprintf(s, sizeof s, "%d", u->type < W2_MOBILE ? w2_move_speed[u->type] : 0);
    stat(196, HS_SPEED, s, 0);
    if (k == K_GRUNT && w2_has_mana[u->type]) {
        right(90, 204, w2_hud_string(HS_MAGIC), 0);
        w2_quad(90, 204, 134, 212, 0, 0);
        w2_quad(91, 205, 91 + u->mp / 6, 211, W2_RGB(10, 100, 255), 0);
        w2_outline(89, 203, 134, 212, GREY);
        number(98, 204, u->mp, 0);
    }
}

/* what a building makes, and its portrait */
static void making(const w2_unit *u, int label, int x, int left) {
    if (left) w2_text(x, 172, w2_hud_string(label), 0);
    else right(x, 172, w2_hud_string(label), 0);
    int icon = u->role.work.job == 1 || u->role.work.job == 2 ? w2_up_icon[u->role.work.job_arg]
                                                              : types[u->role.work.job_arg % W2_TYPES].icon;
    portrait(icon, 108, 172);
}

static void building(const w2_unit *u, int k) {
    int o = u->owner, busy = (u->uflags & UFB_MAKING) != 0, job = u->role.work.job;
    char s[16];
    switch (k) {
    case K_FARM: {
        int used = w2_cnt_total_men[o] - w2_cnt_monsters[o], grown = w2_cnt_food[o];
        centred(84, 160, w2_hud_string(HS_FOOD), 0);
        snprintf(s, sizeof s, "%d", grown);
        stat(172, HS_GROWN, s, 0);
        if (used > grown) right(90, 172, w2_hud_string(HS_GROWN), WHITE), w2_text(90, 172, s, WHITE);
        snprintf(s, sizeof s, "%d", used);
        stat(180, HS_USED, s, 0);
        break;
    }
    case K_TRAINER:
        if (busy && job == 0) making(u, HS_TRAINING, 104, 0);
        break;
    case K_HALL:
        if (busy) {
            making(u, job == 0 ? HS_TRAINING : HS_UPGRADING, 104, 0);
        } else {
            centred(84, 160, w2_hud_string(HS_PRODUCTION), 0);
            stat(176, HS_GOLD, "100", w2_cnt_castles[o] ? 20 : w2_cnt_keeps[o] ? 10 : 0);
            stat(184, HS_LUMBER, "100", w2_cnt_mills[o] ? 25 : 0);
            stat(192, HS_OIL, "100", w2_cnt_refineries[o] ? 25 : 0);
        }
        break;
    case K_MILL:
        if (busy) {
            making(u, HS_UPGRADING, 16, 1);
        } else {
            centred(84, 160, w2_hud_string(HS_PRODUCTION), 0);
            stat(180, HS_LUMBER, "100", w2_cnt_mills[o] ? 25 : 0);
        }
        break;
    case K_SMITH:
        if (busy) making(u, HS_UPGRADING, 16, 1);
        break;
    case K_CHURCH:
        if (busy) making(u, HS_RESEARCHING, 16, 1);
        break;
    case K_MAGE_TOWER:
        if (busy) making(u, job == 0 ? HS_TRAINING : HS_RESEARCHING, job == 0 ? 104 : 16, job != 0);
        break;
    case K_SCOUT_TOWER:
        if (busy) making(u, HS_UPGRADING, 104, 0);
        break;
    case K_ATTACK_TOWER:
        snprintf(s, sizeof s, "%u", (unsigned)w2_sight[u->type]);
        stat(164, HS_SIGHT, s, 0);
        snprintf(s, sizeof s, "%d", w2_range[u->type]);
        stat(172, HS_RANGE, s, 0);
        snprintf(s, sizeof s, "%d", w2_damage[u->type] + w2_pierce[u->type]);
        stat(180, HS_DAMAGE, s, 0);
        snprintf(s, sizeof s, "%d", w2_armor[u->type]);
        stat(188, HS_ARMOR, s, 0);
        break;
    case K_REFINERY:
        centred(84, 160, w2_hud_string(HS_PRODUCTION), 0);
        right(84, 172, w2_hud_string(HS_OIL), 0);
        w2_text(84, 172, "100", 0);
        break;
    default: break;
    }
}


static void info_box(w2_unit *const *sel, int n) {
    w2_quad(8, 108, 168, 224, 0, 1);
    w2_outline(7, 107, 168, 224, GREY);
    if (n > 1) {
        int x = 24, y = 114;
        for (int i = 0; i < n; i++) {
            if (x > 138) x = 24, y += 28;
            portrait(sel[i]->type < W2_TYPES ? types[sel[i]->type].icon : -1, x, y);
            x += 32;
        }
        return;
    }
    const w2_unit *u = sel[0];
    int k = kind_of(u);
    if (u->type >= W2_TYPES || k == K_NONE) return;
    portrait(types[u->type].icon, 16, 116);
    name(w2_hud_string(types[u->type].name));
    if (is_man(k)) {
        int x = w2_text(61, 132, w2_hud_string(HS_LEVEL), 0);
        number(x + 8, 132, level(u, k), 0);
    }
    if (!mine(u)) return;
    int complete = (u->sflags & SFB_COMPLETED) != 0, busy = (u->uflags & UFB_MAKING) != 0;
    int building_kind = !is_man(k);
    if (busy || (building_kind && !complete)) progress(u);
    else hp_bar(u);
    if (k == K_MINE) {
        right(104, 172, w2_hud_string(S_GOLD_LEFT), 0);
        number(104, 172, (long)u->task.bldg.gold * 100, 0);
        return;
    }
    if (k == K_OIL && complete) {
        right(122, 172, w2_hud_string(S_OIL_LEFT), 0);
        number(122, 172, (long)u->task.bldg.gold * 100, 0);
        return;
    }
    if (k == K_TRANSPORT) {
        int x = 28, y = 168, any = 0;
        for (int i = 0; i < W2_PASSENGERS; i++) {
            if (u->role.cargo.riders[i] == NO_RIDER) continue;
            any = 1;
            if (x > 138) x = 28, y += 28;
            const w2_unit *r = &w2_units[u->role.cargo.riders[i]];
            portrait(r->type < W2_TYPES ? types[r->type].icon : -1, x, y);
            x += 44;
        }
        if (!any) man_stats(u, k);
        return;
    }
    if (is_man(k)) {
        if (k != K_HEADER) man_stats(u, k);
        return;
    }
    if (complete || busy) building(u, k);
}

void w2_hud_draw(w2_unit *const *sel, int n, int vx, int vy) {
    (void)vx, (void)vy;
    if (w2_minimap_shown) {
        w2_draw_frame(&w2_ui_bar, 0, 0, BAR_Y, 0, 0);
        w2_draw_frame(&w2_ui_bar, 1, 160, BAR_Y, 0, 0);
        int L = w2_local_slot;
        number(92, 24, w2_gold[L], DARK);
        number(164, 24, w2_lumber[L], DARK);
        number(234, 24, w2_oil[L], DARK);
    }
    if (info_on && n) info_box(sel, n);
    if (say_left) {
        say_left--;
        w2_text(24, 216, say_text, 0);
    }
}
