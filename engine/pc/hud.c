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

/* frank-war2 PC interface: the game screen's frame: the panels (MAINDAT
 * 287..298, 354/355 by race), the minimap, the selected units' box, the
 * command buttons (icons 356..358, 471 by era), the resources, the messages,
 * the selection marks over the map and the cursors (301..322). */
#include "pcgame.h"
#include "anim.h"
#include "counts.h"
#include "ids.h"
#include "map.h"
#include "players.h"
#include "prilist.h"
#include "tables.h"
#include "training.h"
#include "world.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define W2_TYPES 110
#define UFB_MAKING 0x0010
#define NO_RIDER 0xFFFF
#define CELL 32
/* palette entries of the terrain palettes used by the interface */
#define BLACK 0
#define C_GREEN 250
#define C_RED 249
#define C_YELLOW 251
#define C_WHITE 255
#define C_GREY 247
#define C_DARK 248
#define C_BLUE 252
#define C_BAR 101 /* the progress slot's own colour */
#define SAY_FRAMES 420
#define SAYS 4
#define RES_ICONS 187
#define SPELL_ICONS 323 /* bloodlust, haste, slow, invisibility, unholy armor; 16 x 16 */
#define CURSORS 301
#define CURSOR_COUNT 22
enum { CUR_HAND = 0, CUR_NO = 2, CUR_EAGLE_Y = 4, CUR_CROSS_Y, CUR_EAGLE_R, CUR_CROSS_R, CUR_EAGLE_G, CUR_CROSS_G,
       CUR_GLASS, CUR_SMALL_CROSS, CUR_WAIT, CUR_ARROW, CUR_SCROLL };

enum { K_NONE, K_GRUNT, K_ARCHER, K_CATAPULT, K_SHIP, K_TRANSPORT, K_HEADER, K_FARM, K_TRAINER, K_CHURCH,
       K_SCOUT_TOWER, K_HALL, K_MILL, K_SMITH, K_MAGE_TOWER, K_REFINERY, K_OIL, K_MINE, K_ATTACK_TOWER };
/* the PlayStation string numbers of the labels */
enum { HS_LEVEL = 413, HS_ARMOR, HS_DAMAGE, HS_RANGE, HS_SIGHT, HS_SPEED, HS_MAGIC, S_OIL_LEFT, HS_FOOD, HS_GROWN, HS_USED,
       HS_TRAINING, HS_UPGRADING, HS_BUILDING, HS_RESEARCHING, S_GOLD_LEFT, HS_PRODUCTION, HS_GOLD, HS_LUMBER, HS_OIL,
       HS_COMPLETE = 436 };

/* per type: icon, name (string), kind */
static const struct { int16_t icon, name; uint8_t kind; } types[W2_TYPES] = {
    [0] = {2, 1, K_GRUNT}, [1] = {3, 2, K_GRUNT}, [2] = {0, 3, K_GRUNT}, [3] = {1, 4, K_GRUNT},
    [4] = {16, 5, K_CATAPULT}, [5] = {17, 6, K_CATAPULT}, [6] = {8, 7, K_GRUNT}, [7] = {9, 8, K_GRUNT},
    [8] = {4, 9, K_ARCHER}, [9] = {5, 10, K_ARCHER}, [10] = {14, 11, K_GRUNT}, [11] = {15, 12, K_GRUNT},
    [12] = {10, 13, K_GRUNT}, [13] = {11, 14, K_GRUNT}, [14] = {12, 243, K_GRUNT}, [15] = {13, 16, K_GRUNT},
    [16] = {0, 3, K_GRUNT}, [17] = {1, 4, K_GRUNT}, [18] = {6, 19, K_ARCHER}, [19] = {7, 20, K_ARCHER},
    [20] = {187, 21, K_ARCHER}, [21] = {189, 22, K_GRUNT}, [22] = {191, 23, K_GRUNT}, [23] = {194, 24, K_GRUNT},
    [24] = {193, 25, K_GRUNT}, [25] = {190, 26, K_GRUNT}, [26] = {18, 244, K_SHIP}, [27] = {19, 245, K_SHIP},
    [28] = {20, 246, K_TRANSPORT}, [29] = {21, 247, K_TRANSPORT}, [30] = {22, 31, K_SHIP}, [31] = {23, 32, K_SHIP},
    [32] = {24, 33, K_SHIP}, [33] = {25, 34, K_SHIP}, [34] = {0, 4, K_HEADER}, [35] = {192, 36, K_GRUNT},
    [36] = {0, 4, K_HEADER}, [37] = {0, 4, K_HEADER}, [38] = {26, 39, K_SHIP}, [39] = {27, 40, K_SHIP},
    [40] = {28, 41, K_GRUNT}, [41] = {29, 42, K_GRUNT}, [42] = {30, 43, K_GRUNT}, [43] = {31, 44, K_GRUNT},
    [44] = {195, 45, K_GRUNT}, [45] = {111, 266, K_GRUNT}, [46] = {188, 47, K_GRUNT}, [47] = {186, 48, K_GRUNT},
    [48] = {-1, -1, K_NONE}, [49] = {36, 50, K_GRUNT}, [50] = {32, 51, K_GRUNT}, [51] = {33, 52, K_GRUNT},
    [52] = {34, 53, K_GRUNT}, [53] = {35, 54, K_ARCHER}, [54] = {-1, -1, K_NONE}, [55] = {114, 56, K_GRUNT},
    [56] = {37, 57, K_HEADER}, [57] = {115, 58, K_HEADER}, [58] = {38, 59, K_FARM}, [59] = {39, 60, K_FARM},
    [60] = {42, 248, K_TRAINER}, [61] = {43, 249, K_TRAINER}, [62] = {62, 63, K_CHURCH}, [63] = {63, 64, K_CHURCH},
    [64] = {60, 65, K_SCOUT_TOWER}, [65] = {61, 66, K_SCOUT_TOWER}, [66] = {56, 67, K_HEADER},
    [67] = {57, 68, K_HEADER}, [68] = {58, 69, K_TRAINER}, [69] = {59, 70, K_TRAINER}, [70] = {72, 71, K_TRAINER},
    [71] = {73, 72, K_TRAINER}, [72] = {48, 250, K_TRAINER}, [73] = {49, 251, K_TRAINER}, [74] = {40, 75, K_HALL},
    [75] = {41, 76, K_HALL}, [76] = {44, 77, K_MILL}, [77] = {45, 78, K_MILL}, [78] = {52, 252, K_SMITH},
    [79] = {53, 253, K_SMITH}, [80] = {64, 260, K_MAGE_TOWER}, [81] = {65, 261, K_MAGE_TOWER},
    [82] = {46, 254, K_SMITH}, [83] = {47, 255, K_SMITH}, [84] = {50, 256, K_REFINERY}, [85] = {51, 257, K_REFINERY},
    [86] = {54, 258, K_OIL}, [87] = {55, 259, K_OIL}, [88] = {66, 89, K_HALL}, [89] = {67, 90, K_HALL},
    [90] = {70, 91, K_HALL}, [91] = {71, 92, K_HALL}, [92] = {74, 93, K_MINE}, [93] = {79, 94, K_OIL},
    [94] = {-1, -1, K_NONE}, [95] = {-1, -1, K_NONE}, [96] = {75, 262, K_ATTACK_TOWER},
    [97] = {77, 263, K_ATTACK_TOWER}, [98] = {76, 264, K_ATTACK_TOWER}, [99] = {78, 265, K_ATTACK_TOWER},
    [100] = {81, 101, K_HEADER}, [101] = {80, 102, K_HEADER}, [102] = {82, 103, K_HEADER},
    [103] = {92, 104, K_HEADER}, [104] = {93, 104, K_HEADER}, [105] = {0, 4, K_NONE}, [106] = {0, 4, K_NONE},
    [107] = {0, 4, K_NONE}, [108] = {0, 4, K_NONE}, [109] = {0, 4, K_NONE},
};

int pc_unit_icon(int type) { return type >= 0 && type < W2_TYPES ? types[type].icon : -1; }

/* ---- strings ---- */

static uint8_t *strings;
static uint32_t strings_size;

int pc_strings_load(void) {
    if (!strings) strings = pc_dat_load(PC_STR, 1, &strings_size);
    return strings ? 0 : -1;
}

const char *pc_str(int k) {
    if (!strings || strings_size < 2 || k < 0 || k >= (strings[0] | strings[1] << 8)) return "";
    unsigned at = strings[2 + 2 * k] | strings[3 + 2 * k] << 8;
    return at < strings_size ? (const char *)strings + at : "";
}

const char *pc_str_psx(int k) { return pc_str(k >= 394 ? k - 3 : k); }

const char *pc_unit_name(int type) { return type >= 0 && type < W2_TYPES ? pc_str(types[type].name) : ""; }

/* the basic buttons' help texts (the PC strings hold only their hotkeys), PlayStation 394..412 */
static const char *const basic_help[19] = {"MOVE", "STOP", "ATTACK", "REPAIR", "HARVEST LUMBER/MINE GOLD", "HAUL OIL",
                                           "BUILD BASIC STRUCTURE", "BUILD ADVANCED STRUCTURE", "", "RETURN WITH GOODS",
                                           "ATTACK GROUND", "STAND GROUND", "PATROL", "UNLOAD TRANSPORT", "DEMOLISH",
                                           "CANCEL", "CANCEL", "CANCEL", "CANCEL"};

void pc_button_text(int psx_string, char *out, int size) {
    if (psx_string >= 394 && psx_string <= 412) {
        snprintf(out, (size_t)size, "%s", basic_help[psx_string - 394]);
        return;
    }
    const char *s = pc_str_psx(psx_string);
    int n = 0;
    if (*s) s++; /* the hotkey */
    for (; *s && n < size - 1; s++)
        if ((unsigned char)*s >= 32) out[n++] = *s;
    out[n] = 0;
}

/* ---- the art ---- */

static uint8_t *panel[12], *info_data, *icon_data, *cursor_data[CURSOR_COUNT], *res_data, *button_data, *spell_data;
static pc_grp info_grp, icon_grp, res_grp, button_grp, spell_grp;
static int loaded_race = -1, loaded_era = -1;

static uint8_t *load(unsigned k) { return pc_dat_load(PC_MAIN, k, NULL); }

static uint8_t cursor_pal[768]; /* the cursors' own colours: the forest palette */

int pc_cursors_load(void) {
    for (int i = 0; i < CURSOR_COUNT; i++)
        if (!cursor_data[i]) cursor_data[i] = load(CURSORS + (unsigned)i);
    uint8_t *p = load(2);
    if (p) memcpy(cursor_pal, p, sizeof cursor_pal), free(p);
    return cursor_data[0] ? 0 : -1;
}

int pc_menu_cursor = -1; /* outside the game: this shape */
static void over_view(void);

int pc_hud_load(int race, int era) {
    pc_view_overlay = over_view;
    static const uint16_t icons[4] = {356, 357, 358, 471};
    if (race != loaded_race) {
        for (int i = 0; i < 6; i++) free(panel[i]), panel[i] = load(287u + 2 * (unsigned)i + (unsigned)race);
        free(info_data);
        uint32_t n;
        info_data = pc_dat_load(PC_MAIN, 354u + (unsigned)race, &n);
        if (!info_data || pc_grp_init(&info_grp, info_data, n)) return -1;
        free(button_data);
        button_data = pc_dat_load(PC_REZ, (unsigned)race, &n);
        if (button_data) pc_grp_init(&button_grp, button_data, n), button_grp.raw = 1;
        loaded_race = race;
    }
    if (era != loaded_era) {
        uint32_t n;
        free(icon_data);
        icon_data = pc_dat_load(PC_MAIN, icons[era & 3], &n);
        if (!icon_data || pc_grp_init(&icon_grp, icon_data, n)) return -1;
        loaded_era = era;
    }
    if (!res_data) {
        uint32_t n;
        res_data = pc_dat_load(PC_MAIN, RES_ICONS, &n);
        if (res_data) pc_grp_init(&res_grp, res_data, n);
    }
    if (!spell_data) {
        uint32_t n;
        spell_data = pc_dat_load(PC_MAIN, SPELL_ICONS, &n);
        if (spell_data) pc_grp_init(&spell_grp, spell_data, n);
    }
    if (pc_cursors_load() || pc_strings_load()) return -1;
    return panel[0] && panel[1] && panel[2] && panel[3] && panel[4] && panel[5] ? 0 : -1;
}

/* ---- messages ---- */

static struct {
    char text[96];
    int left;
} says[SAYS];

void pc_say(const char *text) {
    if (!text || !*text) return;
    memmove(&says[0], &says[1], sizeof says[0] * (SAYS - 1));
    snprintf(says[SAYS - 1].text, sizeof says[SAYS - 1].text, "%s", text);
    says[SAYS - 1].left = SAY_FRAMES;
}

void pc_hud_messages_clear(void) { memset(says, 0, sizeof says); }

static void draw_messages(void) {
    int y = PC_VIEW_Y + 4;
    for (int i = 0; i < SAYS; i++) {
        if (!says[i].left) continue;
        pc_text(PC_FONT_GAME, PC_VIEW_X + 8, y, says[i].text, PC_INK_WHITE);
        y += pc_fonts[PC_FONT_GAME].height + 1;
    }
}

/* ---- text helpers ---- */

static void number(int x, int y, long v, int ink) {
    char s[16];
    snprintf(s, sizeof s, "%ld", v);
    pc_text(PC_FONT_GAME, x, y, s, ink);
}

static void right(int x, int y, const char *s, int ink) { pc_text(PC_FONT_GAME, x - pc_text_width(PC_FONT_GAME, s), y, s, ink); }
static void centred(int x, int y, const char *s, int font, int ink) { pc_text(font, x - pc_text_width(font, s) / 2, y, s, ink); }

/* ---- icons ---- */

void pc_icon(int icon, int x, int y, int pressed) {
    if (icon < 0) return;
    pc_box(x - 2, y - 2, PC_ICON_W + 4, PC_ICON_H + 4, BLACK);
    pc_fill(x - 1, y - 1, PC_ICON_W + 2, 1, pressed ? C_DARK : C_GREY);
    pc_fill(x - 1, y - 1, 1, PC_ICON_H + 2, pressed ? C_DARK : C_GREY);
    pc_fill(x - 1, y + PC_ICON_H, PC_ICON_W + 2, 1, pressed ? C_GREY : C_DARK);
    pc_fill(x + PC_ICON_W, y - 1, 1, PC_ICON_H + 2, pressed ? C_GREY : C_DARK);
    pc_blit(&icon_grp, icon, x + (pressed != 0), y + (pressed != 0), 0, pc_player_remap(w2_local_slot));
}

/* ---- the selected units' box ---- */

#define IX 0
#define IY PC_INFO_Y

static int kind_of(const w2_unit *u) { return u->type < W2_TYPES ? types[u->type].kind : K_NONE; }
static int is_man(int k) { return k >= K_GRUNT && k <= K_HEADER; }
static int knows(int o, uint32_t bit) { return (w2_spells_known[o] & bit) != 0; }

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

/* a stat line: the label right-aligned to x = 88, the value, a "+n" bonus in white */
static void stat(int y, int label, const char *value, int bonus) {
    right(IX + 88, IY + y, pc_str_psx(label), PC_INK_YELLOW);
    int x = pc_text(PC_FONT_GAME, IX + 92, IY + y, value, PC_INK_YELLOW);
    if (bonus > 0) {
        char s[8];
        snprintf(s, sizeof s, "+%d", bonus);
        pc_text(PC_FONT_GAME, x + 2, IY + y, s, PC_INK_WHITE);
    }
}

static uint8_t hp_colour(int hp, int full) {
    int k = full ? hp * 4 / full : 0;
    return k >= 3 ? C_GREEN : k == 2 ? C_YELLOW : C_RED;
}

/* the name beside the icon, one line or two */
static void name_lines(const char *s) {
    int w = pc_text_width(PC_FONT_GAME, s);
    if (w <= 104) {
        pc_text(PC_FONT_GAME, IX + 64, IY + 18, s, PC_INK_YELLOW);
        return;
    }
    char a[64], b[64];
    int sp = 0;
    while (s[sp] && s[sp] != ' ') sp++;
    snprintf(a, sizeof a, "%.*s", sp, s);
    snprintf(b, sizeof b, "%s", s[sp] ? s + sp + 1 : "");
    pc_text(PC_FONT_GAME, IX + 64, IY + 10, a, PC_INK_YELLOW);
    pc_text(PC_FONT_GAME, IX + 64, IY + 25, b, PC_INK_YELLOW);
}

static void hp_bar(const w2_unit *u) {
    int hp = u->hp, full = w2_hp[u->type];
    if (!full) return;
    int w = hp >= full ? 44 : 44 * hp / full;
    pc_fill(IX + 10, IY + 50, 44, 5, BLACK);
    pc_fill(IX + 10, IY + 50, w, 5, hp_colour(hp, full));
    char s[24];
    snprintf(s, sizeof s, "%d/%d", hp, full);
    centred(IX + 32, IY + 57, s, PC_FONT_SMALL, PC_INK_WHITE);
}

static void progress(const w2_unit *u) {
    int w = (164 - 12) * u->mp / 255;
    pc_fill(IX + 12, IY + 153, w, 14, C_GREEN);
    centred(IX + 88, IY + 154, pc_str_psx(HS_COMPLETE), PC_FONT_GAME, PC_INK_WHITE);
}

static void man_stats(const w2_unit *u, int k) {
    char s[24];
    snprintf(s, sizeof s, "%d", w2_armor[u->type]);
    if (k != K_SHIP || w2_arm_upg[u->type]) stat(76, HS_ARMOR, s, armour_bonus(u, k));
    int basic = w2_damage[u->type], pierce = w2_pierce[u->type];
    int lo = (basic - 30) / 2;
    lo = (lo < 0 ? 0 : lo) + (pierce + 1) / 2;
    int hi = basic + pierce;
    if (lo == hi) snprintf(s, sizeof s, "%d", hi);
    else snprintf(s, sizeof s, "%d-%d", lo, hi);
    stat(90, HS_DAMAGE, s, weapon_bonus(u, k));
    snprintf(s, sizeof s, "%d", w2_range[u->type]);
    stat(104, HS_RANGE, s, (u->type == 18 || u->type == 19) ? w2_lvl_longbow[u->owner] : 0);
    snprintf(s, sizeof s, "%u", (unsigned)w2_sight[u->type]);
    stat(118, HS_SIGHT, s, 0);
    snprintf(s, sizeof s, "%d", u->type < W2_MOBILE ? w2_move_speed[u->type] : 0);
    stat(132, HS_SPEED, s, 0);
    if (k == K_GRUNT && w2_has_mana[u->type]) {
        right(IX + 88, IY + 148, pc_str_psx(HS_MAGIC), PC_INK_YELLOW);
        pc_fill(IX + 92, IY + 149, 64, 10, BLACK);
        pc_fill(IX + 93, IY + 150, 62 * u->mp / 255, 8, C_BLUE);
        number(IX + 112, IY + 147, u->mp, PC_INK_WHITE);
    }
}

/* what a building makes: label and the made thing's icon */
static void making(const w2_unit *u, int label) {
    centred(IX + 88, IY + 76, pc_str_psx(label), PC_FONT_GAME, PC_INK_YELLOW);
    int job = u->role.work.job;
    int icon = job == 1 || job == 2 ? w2_up_icon[u->role.work.job_arg] : types[u->role.work.job_arg % W2_TYPES].icon;
    pc_icon(icon, IX + 65, IY + 96, 0);
}

static void building(const w2_unit *u, int k) {
    int o = u->owner, busy = (u->uflags & UFB_MAKING) != 0, job = u->role.work.job;
    char s[16];
    switch (k) {
    case K_FARM: {
        int used = w2_cnt_total_men[o] - w2_cnt_monsters[o], grown = w2_cnt_food[o];
        centred(IX + 88, IY + 76, pc_str_psx(HS_FOOD), PC_FONT_GAME, PC_INK_YELLOW);
        snprintf(s, sizeof s, "%d", grown);
        stat(96, HS_GROWN, s, 0);
        snprintf(s, sizeof s, "%d", used);
        stat(110, HS_USED, s, 0);
        break;
    }
    case K_TRAINER:
        if (busy && job == 0) making(u, HS_TRAINING);
        break;
    case K_HALL:
        if (busy) {
            making(u, job == 0 ? HS_TRAINING : HS_UPGRADING);
        } else {
            centred(IX + 88, IY + 76, pc_str_psx(HS_PRODUCTION), PC_FONT_GAME, PC_INK_YELLOW);
            stat(94, HS_GOLD, "100", w2_cnt_castles[o] ? 20 : w2_cnt_keeps[o] ? 10 : 0);
            stat(108, HS_LUMBER, "100", w2_cnt_mills[o] ? 25 : 0);
            stat(122, HS_OIL, "100", w2_cnt_refineries[o] ? 25 : 0);
        }
        break;
    case K_MILL:
        if (busy) making(u, HS_UPGRADING);
        else {
            centred(IX + 88, IY + 76, pc_str_psx(HS_PRODUCTION), PC_FONT_GAME, PC_INK_YELLOW);
            stat(96, HS_LUMBER, "100", w2_cnt_mills[o] ? 25 : 0);
        }
        break;
    case K_SMITH:
    case K_SCOUT_TOWER:
        if (busy) making(u, HS_UPGRADING);
        break;
    case K_CHURCH:
        if (busy) making(u, HS_RESEARCHING);
        break;
    case K_MAGE_TOWER:
        if (busy) making(u, job == 0 ? HS_TRAINING : HS_RESEARCHING);
        break;
    case K_ATTACK_TOWER:
        snprintf(s, sizeof s, "%d", w2_armor[u->type]);
        stat(76, HS_ARMOR, s, 0);
        snprintf(s, sizeof s, "%d", w2_damage[u->type] + w2_pierce[u->type]);
        stat(90, HS_DAMAGE, s, 0);
        snprintf(s, sizeof s, "%d", w2_range[u->type]);
        stat(104, HS_RANGE, s, 0);
        snprintf(s, sizeof s, "%u", (unsigned)w2_sight[u->type]);
        stat(118, HS_SIGHT, s, 0);
        break;
    case K_REFINERY:
        centred(IX + 88, IY + 76, pc_str_psx(HS_PRODUCTION), PC_FONT_GAME, PC_INK_YELLOW);
        stat(96, HS_OIL, "100", w2_cnt_refineries[o] ? 25 : 0);
        break;
    default: break;
    }
}

/* the spells on a unit, as a row of small icons under its level */
static void spell_icons(const w2_unit *u) {
    const int on[5] = {u->rage_time != 0, u->haste_time > 0, u->haste_time < 0, u->invis_time != 0, u->armor_time != 0};
    if (!spell_data) return;
    for (int i = 0, x = IX + 64; i < 5; i++)
        if (on[i]) pc_blit(&spell_grp, i, x, IY + 54, 0, NULL), x += 18;
}

static void info_box(void) {
    int n = pc_g.nsel;
    if (!n) {
        pc_blit(&info_grp, 0, IX, IY, 0, NULL);
        return;
    }
    const w2_unit *u = pc_g.sel[0];
    int k = kind_of(u), complete = (u->sflags & SFB_COMPLETED) != 0, busy = (u->uflags & UFB_MAKING) != 0;
    int bar = n == 1 && pc_mine(u) && (busy || (!is_man(k) && !complete));
    pc_blit(&info_grp, bar ? 3 : 1, IX, IY, 0, NULL);
    if (n > 1) {
        for (int i = 0; i < n; i++) {
            const w2_unit *v = pc_g.sel[i];
            int x = IX + 9 + 56 * (i % 3), y = IY + 6 + 47 * (i / 3);
            pc_icon(pc_unit_icon(v->type), x, y, 0);
            int full = w2_hp[v->type], w = full ? (v->hp >= full ? 46 : 46 * v->hp / full) : 0;
            pc_fill(x, y + PC_ICON_H + 2, 46, 3, BLACK);
            pc_fill(x, y + PC_ICON_H + 2, w, 3, hp_colour(v->hp, full));
        }
        return;
    }
    if (u->type >= W2_TYPES || k == K_NONE) return;
    pc_icon(types[u->type].icon, IX + 9, IY + 9, 0);
    name_lines(pc_str(types[u->type].name));
    if (is_man(k)) {
        char s[24];
        snprintf(s, sizeof s, "%s %d", pc_str_psx(HS_LEVEL), level(u, k));
        pc_text(PC_FONT_GAME, IX + 64, IY + 40, s, PC_INK_YELLOW);
        spell_icons(u);
    }
    if (!pc_mine(u) && k != K_MINE) return;
    if (bar) progress(u);
    else if (pc_mine(u)) hp_bar(u);
    if (k == K_MINE) {
        right(IX + 120, IY + 96, pc_str_psx(S_GOLD_LEFT), PC_INK_YELLOW);
        number(IX + 124, IY + 96, (long)u->task.bldg.gold * 100, PC_INK_YELLOW);
        return;
    }
    if (k == K_OIL && complete) {
        right(IX + 120, IY + 96, pc_str_psx(S_OIL_LEFT), PC_INK_YELLOW);
        number(IX + 124, IY + 96, (long)u->task.bldg.gold * 100, PC_INK_YELLOW);
        return;
    }
    if (k == K_TRANSPORT) {
        int any = 0, j = 0;
        for (int i = 0; i < W2_PASSENGERS; i++) {
            if (u->role.cargo.riders[i] == NO_RIDER) continue;
            const w2_unit *r = &w2_units[u->role.cargo.riders[i]];
            pc_icon(pc_unit_icon(r->type), IX + 9 + 56 * (j % 3), IY + 70 + 47 * (j / 3), 0);
            any = 1, j++;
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

/* ---- the buttons and the status line ---- */

static void cost(int x, int frame, int v) {
    if (!v) return;
    pc_blit(&res_grp, frame, x, 464, 0, NULL);
    number(x + 18, 466, v, PC_INK_WHITE);
}

static void buttons(void) {
    for (int k = 0; k < W2_CARD_LOCATIONS; k++) {
        const w2_button *b = pc_g.shown[k];
        if (!b) continue;
        int icon = b->icon;
        if (b->act == A_MAKE && (b->a1 == KIND_TRAIN || b->a1 == KIND_UPGRADE) && b->a2 < W2_TYPES && b->icon == 0)
            icon = types[b->a2].icon;
        pc_icon(icon, PC_BUTTON_X(k), PC_BUTTON_Y(k), pc_g.pressed == k && pc_g.hover == k);
    }
    if (pc_g.hover < 0 || !pc_g.shown[pc_g.hover]) return;
    const w2_button *b = pc_g.shown[pc_g.hover];
    char s[96];
    pc_button_text(b->string, s, sizeof s);
    pc_text(PC_FONT_GAME, PC_VIEW_X + 4, 466, s, PC_INK_WHITE);
    int g = 0, l = 0, o = 0;
    if (b->act == A_MAKE && (b->a1 == KIND_TRAIN || b->a1 == KIND_UPGRADE) && b->a2 < W2_TYPES)
        g = w2_gold10[b->a2] * 10, l = w2_lumber10[b->a2] * 10, o = w2_oil10[b->a2] * 10;
    else if (b->act == A_MAKE && b->a2 < W2_UPGRADES)
        g = w2_up_gold[b->a2], l = w2_up_lumber[b->a2], o = w2_up_oil[b->a2];
    else if (b->act == A_PLACE && b->a1 < W2_TYPES)
        g = w2_gold10[b->a1] * 10, l = w2_lumber10[b->a1] * 10, o = w2_oil10[b->a1] * 10;
    cost(440, 0, g), cost(510, 1, l), cost(570, 2, o);
}

/* ---- the top bar: the local player's stock ---- */

static void resources(void) {
    int L = w2_local_slot;
    pc_blit(&res_grp, 0, 230, 0, 0, NULL);
    number(250, 1, w2_gold[L], PC_INK_WHITE);
    pc_blit(&res_grp, 1, 330, 0, 0, NULL);
    number(350, 1, w2_lumber[L], PC_INK_WHITE);
    pc_blit(&res_grp, 2, 430, 0, 0, NULL);
    number(450, 1, w2_oil[L], PC_INK_WHITE);
}

/* ---- the minimap ---- */

int pc_minimap_cell(int x, int y, int *cx, int *cy) {
    if (x < PC_MINI_X || y < PC_MINI_Y || x >= PC_MINI_X + PC_MINI || y >= PC_MINI_Y + PC_MINI || !w2_map_size)
        return -1;
    *cx = (x - PC_MINI_X) * w2_map_size / PC_MINI, *cy = (y - PC_MINI_Y) * w2_map_size / PC_MINI;
    return 0;
}

static uint8_t unit_colour(const w2_unit *u) {
    if (u->owner == w2_local_slot) return C_GREEN;
    if (u->owner >= 8) return C_YELLOW;
    return pc_player_remap(u->creator)[208];
}

/* the minimap's terrain, kept as a picture: a few rows brought up to date each frame, so drawing
 * it is a copy plus the units' dots */
#define MINI_ROWS_PER_FRAME 16
static uint8_t mini_terrain[PC_MINI][PC_MINI];
static int mini_row;

static void minimap_rows(int n) {
    int size = w2_map_size;
    if (!size) return;
    int reveal = pc_view_all || (w2_cheats & CHEATB_SHOW_MAP);
    for (int k = 0; k < n; k++, mini_row = (mini_row + 1) % PC_MINI) {
        uint8_t *row = mini_terrain[mini_row];
        int cy = mini_row * size / PC_MINI;
        for (int x = 0; x < PC_MINI; x++) {
            int c = cy * size + x * size / PC_MINI;
            row[x] = reveal || w2_fog_grey[c] != 16 ? pc_view_cell_colour(c) : BLACK;
        }
    }
}

void pc_minimap_reset(void) { minimap_rows(PC_MINI); }

static void minimap(void) {
    int n = w2_map_size;
    if (!n) return;
    uint8_t bit = (uint8_t)(1u << w2_local_slot);
    int reveal = pc_view_all || (w2_cheats & CHEATB_SHOW_MAP);
    for (int y = 0; y < PC_MINI; y++) memcpy(&pc_dst[PC_MINI_Y + y][PC_MINI_X], mini_terrain[y], PC_MINI);
    int s = PC_MINI / n ? PC_MINI / n : 1;
    for (int i = 0; i < w2_pri_count; i++) {
        const w2_unit *u = w2_pri[i];
        if (!pc_seen(u) && !(reveal && !(u->sflags & (SFB_DEAD | SFB_FREE | SFB_HIDDEN)))) continue;
        if (!(w2_type_flags[u->type] & TFB_BUILDING) && !reveal && !(u->seen_by & bit)) continue;
        w2_point sz = w2_size[u->type];
        int x = PC_MINI_X + u->at.x * PC_MINI / n, y = PC_MINI_Y + u->at.y * PC_MINI / n;
        pc_fill(x, y, sz.x * s, sz.y * s, unit_colour(u));
    }
    int x = PC_MINI_X + pc_g.vx / CELL * PC_MINI / n, y = PC_MINI_Y + pc_g.vy / CELL * PC_MINI / n;
    int w = PC_VIEW_W / CELL * PC_MINI / n, h = PC_VIEW_H / CELL * PC_MINI / n;
    pc_box(x, y, w, h, C_WHITE);
}

/* ---- over the map: selection boxes, the drag box, the placement box ---- */

static void marks(void) {
    int ox = PC_VIEW_X - pc_g.vx, oy = PC_VIEW_Y - pc_g.vy;
    for (int i = 0; i < w2_pri_count; i++) {
        const w2_unit *u = w2_pri[i];
        if (!pc_seen(u) || (u->sflags & SFB_NEAR_DEAD)) continue;
        if (!u->flash_count && !(u->sflags & SFB_SELECTED)) continue;
        w2_point sz = w2_size[u->type], sb = w2_box[u->type];
        int x0 = ox + u->anim.pix.x + 16 * sz.x - 1 - sb.x / 2, y0 = oy + u->anim.pix.y + 16 * sz.y - 1 - sb.y / 2;
        uint8_t c;
        if (u->flash_count) {
            static const uint8_t fc[4] = {0, C_GREEN, C_YELLOW, C_RED};
            if (!(u->flash_count & 8)) continue;
            c = fc[u->flash_color & 3];
        } else {
            c = pc_mine(u) ? C_GREEN : w2_enemy[w2_local_slot][u->owner] ? C_RED : C_YELLOW;
        }
        pc_box(x0, y0, sb.x + 1, sb.y + 1, c);
    }
    if (pc_g.drag) {
        int x0 = ox + pc_g.drag_x, y0 = oy + pc_g.drag_y, x1 = pc_g.mx, y1 = pc_g.my;
        if (x0 > x1) { int t = x0; x0 = x1; x1 = t; }
        if (y0 > y1) { int t = y0; y0 = y1; y1 = t; }
        if (x1 - x0 > 4 || y1 - y0 > 4) pc_box(x0, y0, x1 - x0 + 1, y1 - y0 + 1, C_GREEN);
    }
    if (pc_g.mode == PC_MODE_PLACE) {
        int t = pc_g.mode_type, sx = ox + pc_g.place_x * CELL, sy = oy + pc_g.place_y * CELL;
        w2_point sz = w2_size[t];
        const pc_grp *g = pc_view_sprite(t);
        if (g) pc_blit(g, 0, sx + 16 * sz.x - g->w / 2, sy + 16 * sz.y - g->h / 2, 0, pc_player_remap(w2_local_slot));
        if (!pc_g.place_code) pc_box(sx, sy, CELL * sz.x, CELL * sz.y, C_GREEN);
        for (int j = 0; j < sz.y && j < W2_BLDG_MAX; j++)
            for (int i = 0; i < sz.x && i < W2_BLDG_MAX; i++) {
                if (!pc_g.place_cells[j][i]) continue;
                uint8_t c = C_RED;
                int x = sx + CELL * i, y = sy + CELL * j;
                for (int r = 0; r < CELL; r++)
                    for (int q = (r & 1); q < CELL; q += 2) {
                        int px = x + q, py = y + r;
                        if (px >= pc_clip.x0 && px < pc_clip.x1 && py >= pc_clip.y0 && py < pc_clip.y1) pc_dst[py][px] = c;
                    }
            }
    }
}

/* over each band of the view: the marks and the messages */
static void panel_band(void);

static void over_view(void) {
    marks();
    draw_messages();
    panel_band();
}

/* ---- the cursor ---- */

int pc_cursor_shape(void) {
    if (pc_menu_cursor >= 0) return pc_menu_cursor;
    if (pc_g.scroll_dx || pc_g.scroll_dy) {
        static const int8_t dir[3][3] = {{7, 0, 1}, {6, -1, 2}, {5, 4, 3}};
        return CUR_SCROLL + dir[pc_g.scroll_dy + 1][pc_g.scroll_dx + 1];
    }
    if (pc_g.drag) return CUR_SMALL_CROSS;
    int x = pc_g.mx, y = pc_g.my;
    int in_view = x >= PC_VIEW_X && y >= PC_VIEW_Y && x < PC_VIEW_X + PC_VIEW_W && y < PC_VIEW_Y + PC_VIEW_H;
    if (pc_g.mode == PC_MODE_TARGET && in_view) {
        int mx = pc_g.vx + x - PC_VIEW_X, my = pc_g.vy + y - PC_VIEW_Y;
        for (int i = w2_pri_count - 1; i >= 0; i--) {
            const w2_unit *u = w2_pri[i];
            if (!pc_seen(u)) continue;
            w2_point sz = w2_size[u->type], sb = w2_box[u->type];
            int x0 = u->anim.pix.x + 16 * sz.x - 1 - sb.x / 2, y0 = u->anim.pix.y + 16 * sz.y - 1 - sb.y / 2;
            if (mx < x0 || mx > x0 + sb.x || my < y0 || my > y0 + sb.y) continue;
            return pc_mine(u) ? CUR_CROSS_G : w2_enemy[w2_local_slot][u->owner] ? CUR_CROSS_R : CUR_CROSS_Y;
        }
        return CUR_CROSS_Y;
    }
    if (pc_g.mode == PC_MODE_TARGET) return CUR_CROSS_Y;
    if (pc_g.mode == PC_MODE_PLACE && in_view) return -1;
    if (in_view && pc_g.mode == PC_MODE_NONE) {
        int mx = pc_g.vx + x - PC_VIEW_X, my = pc_g.vy + y - PC_VIEW_Y;
        for (int i = w2_pri_count - 1; i >= 0; i--) {
            const w2_unit *u = w2_pri[i];
            if (!pc_seen(u)) continue;
            w2_point sz = w2_size[u->type], sb = w2_box[u->type];
            int x0 = u->anim.pix.x + 16 * sz.x - 1 - sb.x / 2, y0 = u->anim.pix.y + 16 * sz.y - 1 - sb.y / 2;
            if (mx >= x0 && mx <= x0 + sb.x && my >= y0 && my <= y0 + sb.y) return CUR_GLASS;
        }
    }
    return CUR_HAND + pc_g.race;
}

/* a cursor's pixels in its own palette (pc_cursor_rgb), 0 transparent */
const uint8_t *pc_cursor_bits(int shape, int *w, int *h, int *hx, int *hy) {
    if (shape < 0 || shape >= CURSOR_COUNT || !cursor_data[shape]) return NULL;
    const uint8_t *c = cursor_data[shape];
    *hx = c[0] | c[1] << 8, *hy = c[2] | c[3] << 8, *w = c[4] | c[5] << 8, *h = c[6] | c[7] << 8;
    return c + 8;
}

/* the cursors' own colours (the forest palette, 8-bit RGB): shown whatever the screen's palette */
const uint8_t *pc_cursor_rgb(void) {
    static uint8_t rgb[768];
    static int made;
    if (!made) {
        for (int i = 0; i < 768; i++) rgb[i] = (uint8_t)((cursor_pal[i] & 63) << 2 | (cursor_pal[i] & 63) >> 4);
        made = 1;
    }
    return rgb;
}

/* the cursor `shape` (0..21, -1 none) with its hot spot at (x, y), into a 640 x 480 RGB picture */
void pc_cursor_draw(uint8_t *rgb, int shape, int x, int y) {
    int hx, hy, w, h;
    const uint8_t *b = pc_cursor_bits(shape, &w, &h, &hx, &hy), *pal = pc_cursor_rgb();
    if (!b) return;
    for (int r = 0; r < h; r++) {
        int py = y - hy + r;
        if (py < 0 || py >= PC_H) continue;
        for (int q = 0; q < w; q++) {
            int px = x - hx + q;
            uint8_t v = b[r * w + q];
            if (v && px >= 0 && px < PC_W) memcpy(rgb + 3 * (py * PC_W + px), pal + 3 * v, 3);
        }
    }
}

/* ---- the frame: each part drawn again only when what it shows changed ---- */

static uint32_t drawn_top, drawn_info, drawn_buttons, drawn_bottom;
static int drawn_static, mini_wait, mini_vx = -1, mini_vy = -1;

void pc_hud_invalidate(void) { drawn_static = 0, drawn_top = drawn_info = drawn_buttons = drawn_bottom = 0, mini_vx = -1; }

static uint32_t mix(uint32_t h, uint32_t v) { return (h ^ v) * 16777619u; }

static uint32_t info_sign(void) {
    uint32_t h = 2166136261u ^ (uint32_t)pc_g.nsel;
    int L = w2_local_slot;
    for (int i = 0; i < pc_g.nsel; i++) {
        const w2_unit *u = pc_g.sel[i];
        h = mix(h, (uint32_t)(uintptr_t)u), h = mix(h, u->type), h = mix(h, u->hp), h = mix(h, u->mp);
        h = mix(h, u->sflags & SFB_COMPLETED), h = mix(h, u->uflags & UFB_MAKING), h = mix(h, u->owner);
        h = mix(h, u->role.work.job), h = mix(h, u->role.work.job_arg), h = mix(h, u->task.bldg.gold);
        h = mix(h, (u->rage_time != 0) | (u->haste_time > 0) << 1 | (u->haste_time < 0) << 2 | (u->invis_time != 0) << 3 |
                       (u->armor_time != 0) << 4);
        if (w2_type_flags[u->type] & TFB_TRANSPORT)
            for (int r = 0; r < W2_PASSENGERS; r++) h = mix(h, u->role.cargo.riders[r]);
    }
    h = mix(h, w2_cnt_food[L]), h = mix(h, w2_cnt_total_men[L]), h = mix(h, w2_cnt_monsters[L]);
    h = mix(h, w2_cnt_castles[L]), h = mix(h, w2_cnt_keeps[L]), h = mix(h, w2_cnt_mills[L]), h = mix(h, w2_cnt_refineries[L]);
    h = mix(h, w2_lvl_swords[L]), h = mix(h, w2_lvl_shields[L]), h = mix(h, w2_lvl_arrows[L]);
    h = mix(h, w2_lvl_boat_attack[L]), h = mix(h, w2_lvl_boat_armor[L]), h = mix(h, w2_lvl_catapult[L]);
    h = mix(h, w2_spells_known[L]), h = mix(h, w2_lvl_longbow[L]), h = mix(h, w2_lvl_ranger[L]);
    return h | 1;
}

static uint32_t buttons_sign(void) {
    uint32_t h = 2166136261u;
    for (int k = 0; k < W2_CARD_LOCATIONS; k++) h = mix(h, (uint32_t)(uintptr_t)pc_g.shown[k]);
    h = mix(h, (uint32_t)(pc_g.pressed == pc_g.hover ? pc_g.pressed : -1));
    return h | 1;
}

static uint32_t bottom_sign(void) {
    const w2_button *b = pc_g.hover >= 0 ? pc_g.shown[pc_g.hover] : NULL;
    uint32_t h = mix(2166136261u, (uint32_t)(uintptr_t)b);
    return h | 1;
}

static uint32_t top_sign(void) {
    int L = w2_local_slot;
    uint32_t h = mix(2166136261u, (uint32_t)w2_gold[L]);
    h = mix(h, (uint32_t)w2_lumber[L]), h = mix(h, (uint32_t)w2_oil[L]);
    return h | 1;
}

/* what changed since it was drawn: found before the view, drawn with it */
static int redraw_info, redraw_buttons, redraw_bottom;

/* the rows above the view's first band, and the status line below its last: drawn first, just
 * after the scan has passed them */
void pc_hud_draw(void) {
    for (int i = 0; i < SAYS; i++)
        if (says[i].left) says[i].left--;
    pc_clip_all();
    if (!drawn_static) {
        pc_bitmap(panel[1], 624, 0);   /* right */
        pc_bitmap(panel[3], 0, 0);     /* the menu button's place */
        pc_bitmap(panel[4], 0, 24);    /* the minimap's frame */
        if (button_data) pc_blit(&button_grp, 4, PC_MENU_X, PC_MENU_Y, 0, NULL);
        centred(PC_MENU_X + PC_MENU_W / 2, PC_MENU_Y + 3, "Menu (F10)", PC_FONT_GAME, PC_INK_YELLOW);
        drawn_static = 1;
    }
    uint32_t h = top_sign();
    if (h != drawn_top) {
        pc_bitmap(panel[0], 176, 0);
        resources();
        drawn_top = h;
    }
    minimap_rows(MINI_ROWS_PER_FRAME);
    if (pc_g.vx != mini_vx || pc_g.vy != mini_vy || --mini_wait <= 0) {
        minimap();
        mini_wait = 6, mini_vx = pc_g.vx, mini_vy = pc_g.vy;
    }
    h = info_sign();
    redraw_info = h != drawn_info, drawn_info = h;
    h = buttons_sign();
    redraw_buttons = h != drawn_buttons, drawn_buttons = h;
    h = bottom_sign();
    redraw_bottom = redraw_buttons || h != drawn_bottom, drawn_bottom = h;
    if (redraw_bottom) {
        pc_clip = (pc_rect){0, PC_VIEW_Y + PC_VIEW_H, PC_W, PC_H};
        if (redraw_buttons) pc_bitmap(panel[5], 0, PC_BUTTONS_Y); /* its rows below the view's */
        pc_bitmap(panel[2], 176, 464);
        buttons();
        pc_clip_all();
    }
}

/* the selected units' box and the buttons, in the rows of the view's band being drawn: a part
 * cleared and drawn again a frame apart from the scan would show only its background */
static void panel_band(void) {
    pc_rect band = pc_clip;
    int y0 = band.y0, y1 = band.y1;
    if (redraw_info && y1 > IY && y0 < PC_BUTTONS_Y) {
        pc_clip = (pc_rect){0, y0 > IY ? y0 : IY, PC_VIEW_X, y1 < PC_BUTTONS_Y ? y1 : PC_BUTTONS_Y};
        info_box();
    }
    if (redraw_buttons && y1 > PC_BUTTONS_Y) {
        pc_clip = (pc_rect){0, y0 > PC_BUTTONS_Y ? y0 : PC_BUTTONS_Y, PC_VIEW_X, y1};
        pc_bitmap(panel[5], 0, PC_BUTTONS_Y);
        buttons();
    }
    pc_clip = band;
}
