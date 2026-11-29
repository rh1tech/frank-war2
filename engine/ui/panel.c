/*
 * FRANK War2 — Warcraft II, reimplemented: RP2350 boards, macOS, Windows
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

/* frank-war2 engine front end: the command buttons, target and placement modes
 * and the message line. */
#include "panel.h"
#include "autobuild.h"
#include "aiworkers.h"
#include "archive.h"
#include "cards.h"
#include "casting.h"
#include "counts.h"
#include "dropoff.h"
#include "footprint.h"
#include "ids.h"
#include "map.h"
#include "players.h"
#include "hud.h"
#include "minimap.h"
#include "render.h"
#include "voices.h"
#include "tables.h"
#include "training.h"
#include "view.h"
#include "world.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CARD_NONE 110
#define CARD_TARGET 115
#define CARD_PLACE 116
#define CARD_GENERIC 118
#define LOCATIONS 9
#define ICON_W 24
#define ICON_H 19
#define ICON_BYTES (ICON_W * ICON_H / 2)
#define ICONS 204
#define CELL 16
#define UFB_MAKING 0x0010
#define NO_RIDER 0xFFFF
#define CHEATB_MAGIC 0x08u
enum { PK_STOP_PEONS = 28, PK_START_PEONS, PK_PLACEBOX, PK_ACTION, PK_ORDER_KILL, PK_ORDER_BUILD, PK_STOP_BUILD };
enum { S_MANA = 437, S_RETURN = 438, S_FOOD = 440 };
static const int16_t place_says[8] = {0, 444, 445, 449, 450, 446, 448, 447};


static uint8_t *icon_texels, *icon_colours, *icon_trans;
static int icon_count;
static int special = CARD_NONE, mode_order, mode_type = -1;
enum { MODE_NONE, MODE_TARGET, MODE_PLACE };
static int mode;
static int box_x, box_y, box_code;
static uint8_t box_cells[W2_BLDG_MAX][W2_BLDG_MAX];
static int L;              /* the local slot */
static w2_unit *const *S;  /* the selection */
static int N;
static w2_unit *popup_unit; /* the command pop-up's unit, or NULL */
static int lit, scale = 128; /* the highlighted location and its scale */
static int ox, oy;           /* the pop-up's screen origin */

static uint8_t *entry(unsigned id, int32_t *size) {
    int32_t n = w2_arc_size(id);
    uint8_t *p = n > 0 ? malloc((size_t)n) : NULL;
    if (p && w2_arc_read(id, 0, p, (size_t)n) != (size_t)n) free(p), p = NULL;
    if (size) *size = p ? n : 0;
    return p;
}

int w2_panel_load(unsigned grh_base) {
    w2_cards_auto_done = w2_auto_all_done;
    free(icon_texels), free(icon_colours), free(icon_trans);
    int32_t nt, nc, ng;
    uint8_t *grh = entry(grh_base + 12, &ng);
    icon_texels = entry(grh_base + 13, &nt);
    icon_colours = entry(grh_base + 14, &nc);
    icon_trans = NULL, icon_count = 0;
    if (grh && ng >= 24) { /* the group's translation table: icon -> frame */
        uint32_t to = grh[20] | grh[21] << 8 | grh[22] << 16 | (uint32_t)grh[23] << 24;
        icon_count = ICONS;
        if (to + 2u * ICONS <= (uint32_t)ng && (icon_trans = malloc(2 * ICONS))) memcpy(icon_trans, grh + to, 2 * ICONS);
    }
    free(grh);
    return icon_texels && icon_colours && icon_trans ? 0 : -1;
}

static int icon_frame(int icon) {
    if (icon < 0 || icon >= icon_count) return -1;
    return icon_trans[2 * icon] | icon_trans[2 * icon + 1] << 8;
}

static void send(int type, const uint8_t *d, int len) {
    if (w2_ui_send) w2_ui_send(type, d, len);
}

static void send_action(int x, int y, const w2_unit *target, int order) {
    w2_sound_acknowledge(S[0]);
    int s = target ? (int)(target - w2_units) : -1;
    uint8_t d[8] = {(uint8_t)x, (uint8_t)(x >> 8), (uint8_t)y, (uint8_t)(y >> 8), (uint8_t)s, (uint8_t)(s >> 8),
                    (uint8_t)order, 0};
    send(PK_ACTION, d, sizeof d);
}

static void popup_close(void) { popup_unit = NULL, lit = 0, scale = 128; }

static void leave_mode(void) {
    if (mode != MODE_NONE) send(PK_START_PEONS, NULL, 0);
    if (mode == MODE_TARGET) w2_hud_say(-1);
    mode = MODE_NONE;
    special = CARD_NONE;
}

void w2_panel_reset(void) {
    leave_mode();
    popup_close();
}

void w2_panel_clear(void) { mode = MODE_NONE, special = CARD_NONE, popup_close(); }

int w2_panel_placing(void) { return mode == MODE_PLACE; }
int w2_panel_targeting(void) { return mode == MODE_TARGET; }
int w2_panel_popup_open(void) { return popup_unit != NULL; }

void w2_panel_popup(w2_unit *u) {
    w2_hud_info_off();
    popup_unit = u, lit = 0, scale = 128;
}

/* ---- tests ---- */



static int test(const w2_button *b) { return w2_button_test(b, S, N, L); }

/* card c's buttons */
static const w2_button *buttons(int c, int *n) { return w2_card_buttons(c, n); }

static int card_shown(void) {
    if (special != CARD_NONE) return special;
    for (int i = 1; i < N; i++)
        if (S[i]->card != S[0]->card) return CARD_GENERIC + (w2_side[L] & 1);
    return S[0]->card;
}

/* the shown button at each location (NULL: none) */
static void shown(const w2_button *at[LOCATIONS]) {
    memset(at, 0, sizeof *at * LOCATIONS);
    int c = card_shown();
    int nb;
    const w2_button *bs = buttons(c, &nb);
    for (int i = 0; i < nb; i++) {
        const w2_button *b = &bs[i];
        if (b->loc < LOCATIONS && !at[b->loc] && test(b)) at[b->loc] = b;
    }
}

/* ---- actions ---- */

static void say_short(int code) { /* unless inhibited */
    if (code && !(w2_auto_inhibit & w2_auto_short_bit(code))) w2_hud_say(S_FOOD + code - 1);
}

static void aim(int order) {
    send(PK_STOP_PEONS, NULL, 0);
    mode = MODE_TARGET, mode_order = order, special = CARD_TARGET;
    w2_hud_say_select_target();
}

/* 1 if a make button sent its packet */
static int press(const w2_button *b) {
    w2_unit *u = S[0];
    switch (b->act) {
    case A_AIM: aim(b->a1); break;
    case A_NOW: send_action(0, 0, NULL, b->a1); break;
    case A_RETURN:
        if (w2_dropoff(u)) send_action(0, 0, NULL, ORD_RETURN);
        else w2_hud_say(S_RETURN);
        break;
    case A_UNLOAD:
        if (u->order == ORD_WAIT || u->next_order == ORD_WAIT) send_action(u->at.x, u->at.y, NULL, ORD_UNLOAD_ALL);
        else aim(ORD_UNLOAD_ALL);
        break;
    case A_SPELL:
        if (!(w2_cheats & CHEATB_MAGIC) && u->mp < w2_spell_cost(b->a1)) w2_hud_say(S_MANA);
        else if (b->a1 == 48) send_action(0, 0, NULL, b->a1);
        else aim(b->a1);
        break;
    case A_PLACE: {
        int code = w2_cost_of_type(u, b->a1);
        if (code) {
            say_short(code);
            break;
        }
        send(PK_STOP_PEONS, NULL, 0);
        mode = MODE_PLACE, mode_type = b->a1, special = CARD_PLACE;
        break;
    }
    case A_MAKE: {
        int kind = b->a1, parm = b->a2;
        int code = kind == KIND_TRAIN || kind == KIND_UPGRADE ? w2_cost_of_type(u, parm) : w2_cost_of_upgrade(u, parm);
        if (code) {
            say_short(code);
            break;
        }
        int s = (int)(u - w2_units);
        uint8_t d[4] = {(uint8_t)kind, (uint8_t)parm, (uint8_t)s, (uint8_t)(s >> 8)};
        send(PK_ORDER_BUILD, d, sizeof d);
        return 1;
    }
    case A_CARD: special = b->a1; break;
    case A_STOP: send(PK_STOP_BUILD, NULL, 0); break;
    case A_CANCEL_BUILDING: send(PK_ORDER_KILL, NULL, 0); break;
    case A_LEAVE: leave_mode(); break;
    case A_AUTO_BUILD: w2_auto_open(u, b->a1); break;
    case A_AUTO_UPGRADE:
        if (b->a1) send(PK_STOP_BUILD, NULL, 0);
        u->task.bldg.auto_upgrade = !b->a1;
        break;
    }
    return 0;
}

/* ---- the cards for the auto features ---- */

static w2_unit *posed[1];

static const w2_button *button_ptr(int card, int i) {
    int n;
    return buttons(card, &n) + i;
}
#define button_of(c, i) (*button_ptr(c, i))

int w2_card_size(int card) {
    int n;
    buttons(card, &n);
    return n;
}

int w2_card_loc(int card, int i) { return button_of(card, i).loc; }

int w2_card_kind(int card, int i) {
    const w2_button *b = button_ptr(card, i);
    return b->act == A_MAKE ? b->a1 : -1;
}

int w2_card_parm(int card, int i) { return button_of(card, i).a2; }


int w2_card_possible(int card, int i) {
    const w2_button *b = button_ptr(card, i);
    int p = b->tparm, l = w2_local_slot;
    uint32_t units = w2_allowed_units[l], tech = w2_tech_allowed[l];
    int ranger = (units & 0x20000u) && (units & 0x08000000u) && (tech & 0x10000u);
    switch (b->test) {
    case T_RESEARCH_ARROWS: return (tech & (0x1u << p)) != 0;
    case T_RESEARCH_SWORDS: return (tech & (0x4u << p)) != 0;
    case T_RESEARCH_SHIELDS: return (tech & (0x10u << p)) != 0;
    case T_RESEARCH_BOAT_ATTACK: return (tech & (0x40u << p)) != 0;
    case T_RESEARCH_BOAT_ARMOR: return (tech & (0x100u << p)) != 0;
    case T_RESEARCH_CATDMG: return (tech & (0x1000u << p)) != 0;
    case T_RESEARCH_RANGER: return ranger;
    case T_RESEARCH_LONGBOW: return ranger && (tech & 0x20000u);
    case T_RESEARCH_SCOUTS: return ranger && (tech & 0x40000u);
    case T_RESEARCH_MARKS: return ranger && (tech & 0x80000u);
    case T_SPELL_RESEARCH: case T_HOLY_RESEARCH: return (w2_spells_allowed[l] & (1u << p)) != 0;
    case T_HALL_UPGRADE:
        if (!p) return (units & 0x08000000u) && (units & 0x20000u);
        return (units & 0x10000000u) && (units & 0x80000u) && (units & 0x40000u) && (units & 0x20000000u);
    case T_TOWER_UPGRADE: {
        const w2_unit *s = w2_ui_first();
        if (!s || (s->type != 64 && s->type != 65)) return 0;
        return (units & (p ? 0x20000000u : 0x40000u)) != 0;
    }
    }
    return 0;
}

#define POSE(u) \
    w2_unit *const *s0 = S; \
    int n0 = N, l0 = L; \
    posed[0] = (u), S = posed, N = 1, L = w2_local_slot
#define UNPOSE S = s0, N = n0, L = l0

int w2_card_test(w2_unit *u, int card, int i) {
    POSE(u);
    int r = test(button_ptr(card, i));
    UNPOSE;
    return r;
}

int w2_card_press(w2_unit *u, int card, int i) {
    POSE(u);
    int r = press(button_ptr(card, i));
    UNPOSE;
    return r;
}

/* ---- the command pop-up ---- */

/* 's box of the pop-up's unit, logic units */
static void unit_box(const w2_unit *u, int vx, int vy, int *x0, int *y0, int *x1, int *y1) {
    w2_point sz = w2_size[u->type], sb = w2_box[u->type];
    *x0 = u->anim.pix.x - 2 * vx + 16 * sz.x - 1 - sb.x / 2, *x1 = *x0 + sb.x;
    *y0 = u->anim.pix.y - 2 * vy + 16 * sz.y - 1 - sb.y / 2, *y1 = *y0 + sb.y;
}


static void place_popup(int vx, int vy) {
    int x0, y0, x1, y1;
    unit_box(popup_unit, vx, vy, &x0, &y0, &x1, &y1);
    int ax = x1 + 1 + 72 < 608 ? x1 + 1 : x0 - 72;
    int ay = y0 + 1 + 68 < 448 ? (y0 < 48 ? y1 + 3 : y0 + 1) : 380;
    ax = ax < 32 ? 32 : ax > 544 ? 544 : ax;
    ay = ay < 32 ? 32 : ay > 416 ? 416 : ay;
    if (w2_minimap_shown && ax < 312 && ay < 106) ax = 312;
    ox = ax / 2, oy = ay / 2;
}

static int location_at(int x, int y) {
    if (x < ox || y < oy || x >= ox + 36 || y >= oy + 36) return -1;
    return ((y - oy) / 12) * 3 + (x - ox) / 12;
}

/* the first location with a button, from these lists */
static int first_of(const w2_button *at[LOCATIONS], const int8_t *list, int n) {
    for (int i = 0; i < n; i++)
        if (list[i] >= 0 && list[i] < LOCATIONS && at[list[i]]) return list[i];
    return -1;
}

static void move_lit(const w2_button *at[LOCATIONS], int dx, int dy) {
    static const int8_t down[6][8] = {{3, 6, 4, 5, 7, 8, 0, -1}, {4, 7, 3, 5, 6, 8, 1, -1}, {5, 8, 4, 3, 7, 6, 2, -1},
                                      {6, 7, 8, 3, -1}, {7, 6, 8, 4, -1}, {8, 7, 6, 8, 0, -1}};
    static const int8_t up[6][8] = {{0, 1, 2, 0, 1, 2, 3, -1}, {1, 0, 2, 1, 0, 2, 4, -1}, {2, 1, 0, 2, 1, 0, 5, -1},
                                    {3, 0, 4, 5, 1, 2, 6, -1}, {4, 1, 3, 5, 0, 2, 7, -1}, {5, 2, 4, 3, 1, 0, 8, -1}};
    int to = -1;
    if (dx > 0) {
        for (int k = lit + 1; k < LOCATIONS && to < 0; k++)
            if (at[k]) to = k;
    } else if (dx < 0) {
        for (int k = lit - 1; k >= 0 && to < 0; k--)
            if (at[k]) to = k;
    } else if (dy > 0 && lit < 6) {
        to = first_of(at, down[lit], 8);
    } else if (dy < 0 && lit >= 3) {
        to = first_of(at, up[lit - 3], 8);
    }
    if (to >= 0 && to != lit) lit = to, scale = 128, w2_sound_play(38);
}

static void press_lit(const w2_button *at[LOCATIONS]) {
    const w2_button *b = at[lit];
    if (!b) return;
    int card_change = b->act == A_CARD;
    w2_sound_play(38);
    lit = 0, scale = 128;
    press(b);
    if (!card_change) popup_close();
}

/* ---- target and placement ---- */

static void place_box(int x, int y, int vx, int vy) {
    int cx = (2 * (vx + x)) / 32, cy = (2 * (vy + y)) / 32;
    if (w2_move_class[mode_type] == MOV_WATER) {
        cx = (cx | 1) - 2, cy = (cy | 1) - 2;
        if (cx < 0) cx = 1;
        if (cy < 0) cy = 1;
    }
    if (cx > w2_map_size - 1) cx = w2_map_size - 1;
    if (cy > w2_map_size - 1) cy = w2_map_size - 1;
    box_x = cx, box_y = cy;
    memset(box_cells, 0, sizeof box_cells);
    box_code = w2_build_check(S[0], cx, cy, mode_type, box_cells);
}

int w2_panel_frame(const w2_ui_input *in, w2_unit *const *sel, int n, int vx, int vy) {
    L = w2_local_slot, S = sel, N = n;
    if (!n || sel[0]->owner != L) {
        if (mode || special != CARD_NONE) leave_mode();
        popup_close();
        return 0;
    }
    if (popup_unit && popup_unit != sel[0]) popup_close(); /* its unit left the selection */
    if (mode == MODE_PLACE) {
        place_box(in->mx, in->my, vx, vy);
        if (in->left_down) {
            if (box_code) {
                w2_hud_say(place_says[box_code & 7]);
                w2_sound_play(1);
            } else {
                w2_sound_play(2);
                uint8_t d[6] = {(uint8_t)box_x, (uint8_t)(box_x >> 8), (uint8_t)box_y, (uint8_t)(box_y >> 8),
                                (uint8_t)mode_type, 0};
                send(PK_PLACEBOX, d, sizeof d);
                mode = MODE_NONE, special = CARD_NONE;
            }
            return 1;
        }
        if (in->right_down || in->key == W2_KEY_ESC) leave_mode();
        return in->right_down || in->key == W2_KEY_ESC || in->left_up;
    }
    if (mode == MODE_TARGET) {
        if (in->left_down) {
            int cx = (2 * (vx + in->mx)) / 32, cy = (2 * (vy + in->my)) / 32;
            w2_unit *drawn = w2_ui_unit_at(in->mx, in->my, vx, vy), *t = w2_ui_map_target(cx, cy);
            if (drawn) w2_ui_flash(drawn);
            else w2_ui_marker(2 * (vx + in->mx), 2 * (vy + in->my));
            send_action(cx, cy, t, mode_order); /* leaves without PK_START_PEONS */
            mode = MODE_NONE, special = CARD_NONE;
            w2_hud_say(-1);
            return 1;
        }
        if (in->right_down || in->key == W2_KEY_ESC) {
            leave_mode();
            return 1;
        }
        return in->left_up;
    }
    if (!popup_unit) return 0;
    const w2_button *at[LOCATIONS];
    shown(at);
    int any = 0;
    for (int k = 0; k < LOCATIONS; k++) any |= at[k] != NULL;
    if (!any) {
        popup_close();
        return 0;
    }
    if (!at[lit]) /* the highlight moves to the first button */
        for (int k = 0; k < LOCATIONS; k++)
            if (at[k]) {
                lit = k;
                break;
            }
    place_popup(vx, vy);
    int over = location_at(in->mx, in->my);
    if (over >= 0 && at[over] && over != lit) lit = over, scale = 128;
    if (in->scroll_x || in->scroll_y) move_lit(at, in->scroll_x, in->scroll_y);
    if (in->key == W2_KEY_ENTER || (in->left_down && over >= 0)) {
        if (in->left_down && !at[over]) return 1;
        press_lit(at);
        return 1;
    }
    if (in->key == 'i') { /* Triangle: close, info box */
        popup_close(), special = CARD_NONE;
        w2_hud_info_toggle();
        return 1;
    }
    if (in->key == W2_KEY_ESC || in->right_down || in->left_down) { /* Circle, or a click elsewhere */
        popup_close(), special = CARD_NONE;
        return 1;
    }
    return over >= 0;
}

/* ---- drawing ---- */

/* card 117's auto icons follow the local player's race */
static int icon_of(const w2_button *b) {
    if (card_shown() == 117 && (w2_side[L] & 1) && (b->icon == 196 || b->icon == 199)) return b->icon + 4;
    return b->icon;
}

/* an icon (portrait frame) scaled into w x h at (x, y) */
void w2_panel_icon(int icon, int x, int y, int w, int h) {
    int f = icon_frame(icon);
    if (f < 0 || w <= 0 || h <= 0) return;
    const uint8_t *tx = icon_texels + ICON_BYTES * f, *pal = icon_colours + 32 * f;
    for (int j = 0; j < h; j++)
        for (int i = 0; i < w; i++) {
            int sx = x + i, sy = y + j, u = i * ICON_W / w, v = j * ICON_H / h;
            if (sx < 0 || sy < 0 || sx >= W2_SCREEN_W || sy >= W2_SCREEN_H) continue;
            int k = (tx[v * (ICON_W / 2) + u / 2] >> (4 * (u & 1))) & 15;
            w2_screen[sy][sx] = (uint16_t)((pal[2 * k] | pal[2 * k + 1] << 8) & 0x7FFF);
        }
}

static const char *button_text(int string, int *kind) {
    const char *s = w2_hud_string(string);
    if (!s[0]) return *kind = 0, s;
    *kind = (unsigned char)s[1];
    return *kind ? s + 2 : s + 2; /* the hotkey, the kind byte (0 is itself the terminator), the text */
}


static void help_line(const w2_button *b) {
    int kind;
    const char *text = button_text(b->string, &kind);
    if (!kind) text = w2_hud_string(b->string) + 2;
    w2_text(16, 192, text, 0);
    char s[16];
    int cost[3] = {0, 0, 0};
    if (kind == 1 || kind == 2) {
        int t = b->act == A_PLACE ? b->a1 : b->a2;
        if (kind == 1) cost[0] = w2_gold10[t] * 10, cost[1] = w2_lumber10[t] * 10, cost[2] = w2_oil10[t] * 10;
        else cost[0] = w2_up_gold[t], cost[1] = w2_up_lumber[t], cost[2] = w2_up_oil[t];
        for (int r = 0; r < 3; r++) {
            if (!cost[r]) continue;
            char icon[2] = {(char)(0xA9 + r), 0};
            w2_text(32 + 48 * r, 200, icon, 0);
            snprintf(s, sizeof s, "%d", cost[r]);
            w2_text(44 + 48 * r, 200, s, 0);
        }
    } else if (kind == 3) {
        w2_text(32, 200, "\xAC", 0);
        snprintf(s, sizeof s, "%d", w2_spell_cost(b->a1));
        w2_text(44, 200, s, 0);
    }
}

void w2_panel_draw(w2_unit *const *sel, int n, int vx, int vy, int mx, int my) {
    (void)vx, (void)vy, (void)mx, (void)my;
    L = w2_local_slot, S = sel, N = n;
    if (!popup_unit || !n) return;
    const w2_button *at[LOCATIONS];
    shown(at);
    w2_quad(ox, oy, ox + 36, oy + 33, 0, 1);
    for (int k = 0; k < LOCATIONS; k++)
        if (at[k] && k != lit) w2_panel_icon(icon_of(at[k]), ox + 12 * (k % 3), oy + 12 * (k / 3), 12, 9);
    if (at[lit]) {
        int w = 24 * scale / 256, h = 19 * scale / 256;
        int cx = ox + 12 * (lit % 3) + 6, cy = oy + 12 * (lit / 3) + 4, x = cx - w / 2, y = cy - h / 2;
        w2_panel_icon(icon_of(at[lit]), x, y, w, h);
        w2_outline(x - 1, y - 1, x + w, y + h, W2_RGB(207, 207, 207));
        help_line(at[lit]);
    }
}

/* once a video frame */
void w2_panel_tick(void) {
    if (!popup_unit) scale = 128;
    else scale = scale < 256 ? scale + 12 : 256;
    if (scale > 256) scale = 256;
}

/* the placement box, over the map */
void w2_panel_draw_map(w2_unit *const *sel, int n, int vx, int vy) {
    static int red, rising = 1;
    (void)sel, (void)n;
    if (mode != MODE_PLACE) return;
    red += rising ? 10 : -10;
    if (red >= 255) red = 255, rising = 0;
    if (red <= 0) red = 0, rising = 1;
    int sx = box_x * CELL - vx, sy = box_y * CELL - vy;
    w2_view_ghost(mode_type, sx, sy);
    w2_point sz = w2_size[mode_type];
    for (int j = 0; j < sz.y && j < W2_BLDG_MAX; j++)
        for (int i = 0; i < sz.x && i < W2_BLDG_MAX; i++) {
            uint16_t c = box_cells[j][i] ? W2_RGB(red, 0, 0) : W2_RGB(63, 131, 11);
            int x = sx + CELL * i, y = sy + CELL * j;
            w2_quad(x, y, x + CELL, y + CELL, c, 1);
        }
}
