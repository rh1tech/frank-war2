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

/* frank-war2 PC interface: the game screen's input, as the PC game plays: the
 * left button selects (click, Shift-click, drag), the right button orders,
 * the nine command buttons with their hotkeys, the minimap, edge and arrow
 * scrolling, Ctrl+digit groups. Everything reaches the game as the same
 * command packets the PlayStation interface sends. */
#include "pcgame.h"
#include "casting.h"
#include "dropoff.h"
#include "footprint.h"
#include "host.h"
#include "ids.h"
#include "map.h"
#include "mapload.h"
#include "missiles.h"
#include "play.h"
#include "players.h"
#include "prilist.h"
#include "tables.h"
#include "training.h"
#include "voices.h"
#include "world.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { PK_SELECT = 27, PK_STOP_PEONS, PK_START_PEONS, PK_PLACEBOX, PK_ACTION, PK_ORDER_KILL, PK_ORDER_BUILD,
       PK_STOP_BUILD, PK_RIGHT_CLICK = 40 };
#define MARKER 28
#define MARKER_SLOT 2
#define TFB_MOBILE 0x1Fu
#define CELL 32
#define DRAG_CLICK 4
#define FLASH_TICKS 31
#define SCROLL_STEP 16
#define EDGE 2
#define CHEATB_MAGIC 0x08u
enum { FLASH_GREEN = 1, FLASH_YELLOW, FLASH_RED };
/* the PlayStation string numbers of the messages */
enum { S_MANA = 437, S_RETURN = 438, S_FOOD = 440 };
static const int16_t place_says[8] = {0, 444, 445, 449, 450, 446, 448, 447};

pc_ui pc_g;
static w2_unit *groups[10][PC_SELECT_MAX];
static int group_n[10];

int pc_mine(const w2_unit *u) { return u->owner == w2_local_slot; }

int pc_seen(const w2_unit *u) {
    uint8_t bit = (uint8_t)(1u << w2_local_slot);
    if (u->sflags & (SFB_DEAD | SFB_FREE | SFB_HIDDEN | SFB_DYING)) return 0;
    if (pc_view_all) return 1;
    if (w2_type_flags[u->type] & TFB_BUILDING) return !(u->masked & bit) || u->task.bldg.fog_frame != 0xFF;
    return !(u->masked & bit) && (u->seen_by & bit);
}

static void send(int type, const uint8_t *d, int len) { w2_host_send(type, d, len); }

/* ---- the view ---- */

static void clamp_view(void) {
    int max = w2_map_size * CELL - PC_VIEW_W;
    pc_g.vx = pc_g.vx < 0 ? 0 : pc_g.vx > max ? max : pc_g.vx;
    pc_g.vy = pc_g.vy < 0 ? 0 : pc_g.vy > max ? max : pc_g.vy;
}

static void centre_on(int cx, int cy) {
    pc_g.vx = cx * CELL + CELL / 2 - PC_VIEW_W / 2, pc_g.vy = cy * CELL + CELL / 2 - PC_VIEW_H / 2;
    clamp_view();
}

static int in_view(int x, int y) {
    return x >= PC_VIEW_X && y >= PC_VIEW_Y && x < PC_VIEW_X + PC_VIEW_W && y < PC_VIEW_Y + PC_VIEW_H;
}

/* the screen point as a simulation pixel */
static int map_x(int x) { return pc_g.vx + x - PC_VIEW_X; }
static int map_y(int y) { return pc_g.vy + y - PC_VIEW_Y; }

/* ---- units ---- */

/* the unit drawn on top whose selection box holds the simulation pixel (x, y) */
static w2_unit *unit_at(int x, int y) {
    for (int i = w2_pri_count - 1; i >= 0; i--) {
        w2_unit *u = w2_pri[i];
        if (!pc_seen(u)) continue;
        w2_point sz = w2_size[u->type], sb = w2_box[u->type];
        int x0 = u->anim.pix.x + 16 * sz.x - 1 - sb.x / 2, y0 = u->anim.pix.y + 16 * sz.y - 1 - sb.y / 2;
        if (x >= x0 && x <= x0 + sb.x && y >= y0 && y <= y0 + sb.y) return u;
    }
    return NULL;
}

/* the order's target at cell (cx, cy), the unit under the mouse first */
static w2_unit *map_target(int cx, int cy, int x, int y) {
    w2_unit *t = unit_at(x, y);
    if (cx < 0 || cy < 0 || cx >= w2_map_size || cy >= w2_map_size) return NULL;
    int k = cy * w2_map_size + cx;
    if (!t && w2_ground_units[k] && (w2_type_flags[w2_ground_units[k]->type] & TFB_BUILDING)) t = w2_ground_units[k];
    if (!t || (t->sflags & SFB_NEAR_DEAD)) return NULL;
    if (w2_cheats & CHEATB_SHOW_MAP) return t;
    if (w2_fog_grey[k] == FOG_UNSEEN) return NULL;
    if ((t->masked & (1u << w2_local_slot)) && !(w2_type_flags[t->type] & TFB_BUILDING)) return NULL;
    return t;
}

static void flash(w2_unit *u) {
    u->flash_count = FLASH_TICKS;
    u->flash_color = pc_mine(u) ? FLASH_GREEN : w2_enemy[w2_local_slot][u->owner] ? FLASH_RED : FLASH_YELLOW;
}

static void marker(int x, int y) {
    w2_missiles[MARKER_SLOT].flags = 0x01;
    w2_effect_at(x, y, MARKER);
}

/* ---- modes ---- */

static void leave_mode(void) {
    if (pc_g.mode != PC_MODE_NONE) send(PK_START_PEONS, NULL, 0);
    pc_g.mode = PC_MODE_NONE, pc_g.special = W2_CARD_NONE;
    pc_g.dirty = 1;
}

static void say_psx(int k) { pc_say(pc_str_psx(k)); }

static void aim(int order) {
    send(PK_STOP_PEONS, NULL, 0);
    pc_g.mode = PC_MODE_TARGET, pc_g.mode_order = order, pc_g.special = W2_CARD_TARGET;
    pc_g.dirty = 1;
}

static void send_action(int x, int y, const w2_unit *target, int order) {
    w2_sound_acknowledge(pc_g.sel[0]);
    int s = target ? (int)(target - w2_units) : -1;
    uint8_t d[8] = {(uint8_t)x, (uint8_t)(x >> 8), (uint8_t)y, (uint8_t)(y >> 8), (uint8_t)s, (uint8_t)(s >> 8),
                    (uint8_t)order, 0};
    send(PK_ACTION, d, sizeof d);
}

/* ---- selection ---- */

static void send_selection(void) {
    if (pc_g.mode != PC_MODE_NONE || pc_g.special != W2_CARD_NONE) leave_mode();
    uint8_t d[2 + 2 * PC_SELECT_MAX] = {0};
    int n = 0;
    for (int i = 0; i < W2_UNIT_SLOTS; i++) w2_units[i].sflags &= (uint16_t)~SFB_SELECTED;
    for (int i = 0; i < pc_g.nsel; i++) {
        pc_g.sel[i]->sflags |= SFB_SELECTED;
        if (!pc_mine(pc_g.sel[i])) continue;
        int s = (int)(pc_g.sel[i] - w2_units);
        d[2 + 2 * n] = (uint8_t)s, d[3 + 2 * n] = (uint8_t)(s >> 8);
        n++;
    }
    d[0] = (uint8_t)n;
    send(PK_SELECT, d, 2 + 2 * n);
    pc_g.dirty = 1;
}

static void prune(void) { /* units the game took away */
    int n = 0;
    for (int i = 0; i < pc_g.nsel; i++)
        if (pc_seen(pc_g.sel[i])) pc_g.sel[n++] = pc_g.sel[i];
    if (n != pc_g.nsel) pc_g.dirty = 1;
    pc_g.nsel = n;
}

static void click(w2_unit *u, int shift) {
    if (shift && u && pc_mine(u) && pc_g.nsel && pc_mine(pc_g.sel[0]) && !(w2_type_flags[u->type] & TFB_BUILDING)) {
        for (int i = 0; i < pc_g.nsel; i++)
            if (pc_g.sel[i] == u) {
                memmove(&pc_g.sel[i], &pc_g.sel[i + 1], sizeof *pc_g.sel * (size_t)(pc_g.nsel - i - 1));
                pc_g.nsel--;
                send_selection();
                return;
            }
        if (pc_g.nsel < PC_SELECT_MAX && !(w2_type_flags[pc_g.sel[0]->type] & TFB_BUILDING)) pc_g.sel[pc_g.nsel++] = u;
    } else {
        pc_g.nsel = 0;
        if (u) pc_g.sel[pc_g.nsel++] = u;
        w2_sound_select(u);
    }
    send_selection();
}

/* the local player's men inside the rectangle (simulation pixels), at most nine */
static void box_select(int x0, int y0, int x1, int y1, int shift) {
    w2_unit *pick[PC_SELECT_MAX];
    int n = 0;
    if (x0 > x1) { int t = x0; x0 = x1; x1 = t; }
    if (y0 > y1) { int t = y0; y0 = y1; y1 = t; }
    if (shift && pc_g.nsel && pc_mine(pc_g.sel[0]) && !(w2_type_flags[pc_g.sel[0]->type] & TFB_BUILDING))
        for (int i = 0; i < pc_g.nsel; i++) pick[n++] = pc_g.sel[i];
    for (int i = 0; i < w2_pri_count && n < PC_SELECT_MAX; i++) {
        w2_unit *u = w2_pri[i];
        if (!pc_mine(u) || !pc_seen(u) || !(w2_type_flags[u->type] & TFB_MOBILE)) continue;
        int cx = u->anim.pix.x + 16 * w2_size[u->type].x, cy = u->anim.pix.y + 16 * w2_size[u->type].y;
        if (cx < x0 || cx > x1 || cy < y0 || cy > y1) continue;
        int dup = 0;
        for (int j = 0; j < n; j++) dup |= pick[j] == u;
        if (!dup) pick[n++] = u;
    }
    if (!n) return;
    memcpy(pc_g.sel, pick, sizeof *pick * (size_t)n);
    pc_g.nsel = n;
    w2_sound_select(pick[0]);
    send_selection();
}

static void right_click(int cx, int cy, int x, int y) {
    w2_unit *t = map_target(cx, cy, x, y), *drawn = unit_at(x, y);
    int s = t ? (int)(t - w2_units) : -1;
    uint8_t d[6] = {(uint8_t)cx, (uint8_t)(cx >> 8), (uint8_t)cy, (uint8_t)(cy >> 8), (uint8_t)s, (uint8_t)(s >> 8)};
    if (drawn) flash(drawn);
    else marker(x, y);
    w2_sound_acknowledge(pc_g.sel[0]);
    send(PK_RIGHT_CLICK, d, sizeof d);
}

/* ---- the command buttons ---- */

static int card_shown(void) {
    if (pc_g.special != W2_CARD_NONE) return pc_g.special;
    for (int i = 1; i < pc_g.nsel; i++)
        if (pc_g.sel[i]->card != pc_g.sel[0]->card) return W2_CARD_GENERIC + (w2_side[w2_local_slot] & 1);
    return pc_g.sel[0]->card;
}

static void update_buttons(void) {
    memset(pc_g.shown, 0, sizeof pc_g.shown);
    if (!pc_g.nsel || !pc_mine(pc_g.sel[0])) return;
    int n;
    const w2_button *b = w2_card_buttons(card_shown(), &n);
    for (int i = 0; i < n; i++)
        if (b[i].loc < W2_CARD_LOCATIONS && !pc_g.shown[b[i].loc] && b[i].act != A_AUTO_BUILD &&
            b[i].act != A_AUTO_UPGRADE && w2_button_test(&b[i], pc_g.sel, pc_g.nsel, w2_local_slot))
            pc_g.shown[b[i].loc] = &b[i];
}

static void say_short(int code) {
    if (code) say_psx(S_FOOD + code - 1);
}

static void press(const w2_button *b) {
    w2_unit *u = pc_g.sel[0];
    w2_sound_play(38);
    switch (b->act) {
    case A_AIM: aim(b->a1); break;
    case A_NOW: send_action(0, 0, NULL, b->a1); break;
    case A_RETURN:
        if (w2_dropoff(u)) send_action(0, 0, NULL, ORD_RETURN);
        else say_psx(S_RETURN);
        break;
    case A_UNLOAD:
        if (u->order == ORD_WAIT || u->next_order == ORD_WAIT) send_action(u->at.x, u->at.y, NULL, ORD_UNLOAD_ALL);
        else aim(ORD_UNLOAD_ALL);
        break;
    case A_SPELL:
        if (!(w2_cheats & CHEATB_MAGIC) && u->mp < w2_spell_cost(b->a1)) say_psx(S_MANA);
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
        pc_g.mode = PC_MODE_PLACE, pc_g.mode_type = b->a1, pc_g.special = W2_CARD_PLACE;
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
        break;
    }
    case A_CARD: pc_g.special = b->a1; break;
    case A_STOP: send(PK_STOP_BUILD, NULL, 0); break;
    case A_CANCEL_BUILDING: send(PK_ORDER_KILL, NULL, 0); break;
    case A_LEAVE: leave_mode(); break;
    }
    pc_g.dirty = 1;
}

static int button_at(int x, int y) {
    for (int k = 0; k < W2_CARD_LOCATIONS; k++)
        if (x >= PC_BUTTON_X(k) && x < PC_BUTTON_X(k) + PC_ICON_W && y >= PC_BUTTON_Y(k) && y < PC_BUTTON_Y(k) + PC_ICON_H)
            return k;
    return -1;
}

/* a button's hotkey: its label's first letter in the PC strings */
static int hotkey(const w2_button *b) {
    const char *s = pc_str_psx(b->string);
    if (b->act == A_LEAVE || b->act == A_CANCEL_BUILDING || b->act == A_STOP ||
        (b->act == A_CARD && b->a1 == W2_CARD_NONE))
        return 27;
    int c = (unsigned char)s[0];
    return c >= 'A' && c <= 'Z' ? c + 32 : c;
}

/* ---- placement ---- */

static void place_box(int x, int y) {
    int t = pc_g.mode_type;
    w2_point sz = w2_size[t];
    /* the cursor in the box's middle */
    int cx = (map_x(x) - 16 * (sz.x - 1)) / CELL, cy = (map_y(y) - 16 * (sz.y - 1)) / CELL;
    if (w2_move_class[t] == MOV_WATER) {
        cx = (cx | 1) - 2, cy = (cy | 1) - 2;
        if (cx < 0) cx = 1;
        if (cy < 0) cy = 1;
    }
    cx = cx < 0 ? 0 : cx > w2_map_size - 1 ? w2_map_size - 1 : cx;
    cy = cy < 0 ? 0 : cy > w2_map_size - 1 ? w2_map_size - 1 : cy;
    pc_g.place_x = cx, pc_g.place_y = cy;
    memset(pc_g.place_cells, 0, sizeof pc_g.place_cells);
    pc_g.place_code = w2_build_check(pc_g.sel[0], cx, cy, t, pc_g.place_cells);
}

/* ---- groups ---- */

static void store_group(int k) {
    group_n[k] = 0;
    for (int i = 0; i < pc_g.nsel; i++)
        if (pc_mine(pc_g.sel[i])) groups[k][group_n[k]++] = pc_g.sel[i];
}

static void recall_group(int k, int again) {
    int n = 0;
    for (int i = 0; i < group_n[k]; i++)
        if (pc_seen(groups[k][i]) && pc_mine(groups[k][i])) pc_g.sel[n++] = groups[k][i];
    if (!n) return;
    pc_g.nsel = n;
    send_selection();
    if (again) centre_on(pc_g.sel[0]->at.x, pc_g.sel[0]->at.y);
}

/* ---- a frame ---- */

int pc_game_begin(void) {
    memset(&pc_g, 0, sizeof pc_g);
    memset(group_n, 0, sizeof group_n);
    pc_g.special = W2_CARD_NONE, pc_g.hover = pc_g.pressed = -1, pc_g.dirty = 1;
    pc_g.race = w2_side[w2_local_slot] & 1;
    if (pc_view_load(w2_era) || pc_view_map(w2_host_map()) || pc_hud_load(pc_g.race, w2_era)) return -1;
    pc_sounds_load(pc_g.race);
    pc_hud_messages_clear();
    pc_hud_invalidate();
    pc_minimap_reset();
    const w2_unit *u = w2_unit_list[w2_local_slot];
    if (u) centre_on(u->at.x, u->at.y);
    return 0;
}

/* a frame's map input (the mouse is in the view) */
static void map_input(const pc_input *in) {
    int x = map_x(in->mx), y = map_y(in->my), cx = x / CELL, cy = y / CELL;
    if (pc_g.mode == PC_MODE_PLACE) {
        place_box(in->mx, in->my);
        if (in->left_down) {
            if (pc_g.place_code) {
                say_psx(place_says[pc_g.place_code & 7]);
                w2_sound_play(1);
            } else {
                w2_sound_play(2);
                uint8_t d[6] = {(uint8_t)pc_g.place_x, (uint8_t)(pc_g.place_x >> 8), (uint8_t)pc_g.place_y,
                                (uint8_t)(pc_g.place_y >> 8), (uint8_t)pc_g.mode_type, 0};
                send(PK_PLACEBOX, d, sizeof d);
                pc_g.mode = PC_MODE_NONE, pc_g.special = W2_CARD_NONE, pc_g.dirty = 1;
            }
        }
        if (in->right_down) leave_mode();
        return;
    }
    if (pc_g.mode == PC_MODE_TARGET) {
        if (in->left_down) {
            w2_unit *drawn = unit_at(x, y), *t = map_target(cx, cy, x, y);
            if (drawn) flash(drawn);
            else marker(x, y);
            send_action(cx, cy, t, pc_g.mode_order);
            pc_g.mode = PC_MODE_NONE, pc_g.special = W2_CARD_NONE, pc_g.dirty = 1;
        }
        if (in->right_down) leave_mode();
        return;
    }
    if (in->left_down) pc_g.drag = 1, pc_g.drag_x = x, pc_g.drag_y = y;
    if (in->right_down && pc_g.nsel && pc_mine(pc_g.sel[0]) && !(pc_g.sel[0]->sflags & (SFB_DYING | SFB_HIDDEN)))
        right_click(cx, cy, x, y);
}

static void minimap_input(const pc_input *in, int cx, int cy) {
    if (in->left_down && pc_g.mode == PC_MODE_NONE) pc_g.mini_drag = 1;
    if (pc_g.mini_drag) centre_on(cx, cy);
    if (pc_g.mode == PC_MODE_TARGET && in->left_down) {
        send_action(cx, cy, NULL, pc_g.mode_order);
        pc_g.mode = PC_MODE_NONE, pc_g.special = W2_CARD_NONE, pc_g.dirty = 1;
    } else if (in->right_down && pc_g.nsel && pc_mine(pc_g.sel[0])) {
        uint8_t d[6] = {(uint8_t)cx, (uint8_t)(cx >> 8), (uint8_t)cy, (uint8_t)(cy >> 8), 0xFF, 0xFF};
        w2_sound_acknowledge(pc_g.sel[0]);
        send(PK_RIGHT_CLICK, d, sizeof d);
    }
}

static void keys(const pc_input *in) {
    int k = in->key;
    if (!k) return;
    if (k >= '0' && k <= '9') {
        static int last = -1, when;
        int g = k - '0';
        if (in->ctrl) store_group(g);
        else recall_group(g, last == g && when > 0);
        last = g, when = 30;
        return;
    }
    if (k == 27 && pc_g.mode != PC_MODE_NONE) {
        leave_mode();
        return;
    }
    for (int i = 0; i < W2_CARD_LOCATIONS; i++)
        if (pc_g.shown[i] && hotkey(pc_g.shown[i]) == k) {
            press(pc_g.shown[i]);
            return;
        }
    if (k == 27 && pc_g.special != W2_CARD_NONE) leave_mode();
}

int pc_game_frame(const pc_input *in) {
    prune();
    pc_g.mx = in->mx, pc_g.my = in->my;
    if (in->key == PC_KEY_F10) return PC_GAME_MENU;
    if (in->left_down && in->mx >= PC_MENU_X && in->mx < PC_MENU_X + PC_MENU_W && in->my >= PC_MENU_Y &&
        in->my < PC_MENU_Y + PC_MENU_H)
        return PC_GAME_MENU;

    /* scrolling: arrows, the screen's edges */
    pc_g.scroll_dx = in->mx < EDGE ? -1 : in->mx >= PC_W - EDGE ? 1 : 0;
    pc_g.scroll_dy = in->my < EDGE ? -1 : in->my >= PC_H - EDGE ? 1 : 0;
    pc_g.vx += (in->arrow_x + pc_g.scroll_dx) * SCROLL_STEP, pc_g.vy += (in->arrow_y + pc_g.scroll_dy) * SCROLL_STEP;
    clamp_view();

    update_buttons();
    keys(in);
    update_buttons();
    int mcx, mcy, on_mini = !pc_minimap_cell(in->mx, in->my, &mcx, &mcy);
    if (!in->left_held) pc_g.mini_drag = 0;
    pc_g.hover = button_at(in->mx, in->my);
    if (pc_g.hover >= 0 && !pc_g.shown[pc_g.hover]) pc_g.hover = -1;
    if (in->left_down && pc_g.hover >= 0) pc_g.pressed = pc_g.hover;
    if (in->left_up && pc_g.pressed >= 0) {
        if (pc_g.pressed == pc_g.hover && pc_g.shown[pc_g.pressed]) press(pc_g.shown[pc_g.pressed]);
        pc_g.pressed = -1;
        update_buttons();
    }
    if (on_mini || pc_g.mini_drag) {
        if (!on_mini) {
            int x = in->mx < PC_MINI_X ? PC_MINI_X : in->mx >= PC_MINI_X + PC_MINI ? PC_MINI_X + PC_MINI - 1 : in->mx;
            int y = in->my < PC_MINI_Y ? PC_MINI_Y : in->my >= PC_MINI_Y + PC_MINI ? PC_MINI_Y + PC_MINI - 1 : in->my;
            pc_minimap_cell(x, y, &mcx, &mcy);
        }
        minimap_input(in, mcx, mcy);
    } else if (in_view(in->mx, in->my)) {
        map_input(in);
    } else if (in->left_down && in->my >= PC_INFO_Y && in->my < PC_BUTTONS_Y && pc_g.nsel > 1) {
        /* a unit's icon in the selection: that unit alone */
        int col = (in->mx - 9) / 56, row = (in->my - PC_INFO_Y - 6) / 47, k = row * 3 + col;
        if (col >= 0 && col < 3 && k >= 0 && k < pc_g.nsel) {
            w2_unit *u = pc_g.sel[k];
            pc_g.nsel = 1, pc_g.sel[0] = u;
            send_selection();
        }
    }
    if (pc_g.drag && in->left_up) {
        pc_g.drag = 0;
        int x = map_x(in->mx < PC_VIEW_X ? PC_VIEW_X : in->mx), y = map_y(in->my < PC_VIEW_Y ? PC_VIEW_Y : in->my);
        if (abs(x - pc_g.drag_x) <= DRAG_CLICK && abs(y - pc_g.drag_y) <= DRAG_CLICK)
            click(unit_at(x, y), in->shift);
        else
            box_select(pc_g.drag_x, pc_g.drag_y, x, y, in->shift);
    }
    update_buttons();

    uint32_t t0 = pc_clock_us ? pc_clock_us() : 0;
    w2_play_frame();
    pc_palette_cycle();
    w2_sound_frame(pc_g.vx / 2, pc_g.vy / 2); /* in the PlayStation's pixels */
    if (pc_clock_us) pc_perf_us[0] = pc_clock_us() - t0;
    int r = w2_host_result();
    return r > 0 ? PC_GAME_WON : r < 0 ? PC_GAME_LOST : PC_GAME_ON;
}

uint32_t (*pc_clock_us)(void);
void (*pc_before_view)(void);
uint32_t pc_perf_us[6];

void pc_game_draw(void) {
    /* from when the scan has passed the view: the panels (rows far from the scan), then the view
     * in bands ahead of it, with the side panel's rows of each band */
    if (pc_before_view) pc_before_view();
    uint32_t t0 = pc_clock_us ? pc_clock_us() : 0;
    pc_hud_draw();
    uint32_t t1 = pc_clock_us ? pc_clock_us() : 0;
    pc_view_draw(pc_g.vx, pc_g.vy);
    if (pc_clock_us) pc_perf_us[1] = pc_clock_us() - t0, pc_perf_us[5] = t1 - t0;
}

void pc_game_view(int *vx, int *vy) { *vx = pc_g.vx, *vy = pc_g.vy; }

void pc_game_set_view(int vx, int vy) {
    pc_g.vx = vx, pc_g.vy = vy;
    clamp_view();
}
