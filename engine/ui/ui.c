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

/* frank-war2 engine front end: the PSX game's in-game interface on keyboard
 * and mouse: the pointer, Cross/Circle and their rules, selection, scrolling,
 * the selection boxes and bars, the cursor. The
 * command pop-up, target and placement modes are panel.c; the status bar,
 * the info box and the messages hud.c. */
#include "ui.h"
#include "hud.h"
#include "ids.h"
#include "map.h"
#include "minimap.h"
#include "missiles.h"
#include "panel.h"
#include "players.h"
#include "prilist.h"
#include "voices.h"
#include "tables.h"
#include "view.h"
#include "world.h"

#include <stdio.h>
#include <string.h>

#define CELL 16
#define DRAG_CLICK 2 /* screen pixels each way: a click */
#define MAX_PICK 9
#define PK_SELECT 27
#define PK_RIGHT_CLICK 40
#define MARKER 28
#define MARKER_SLOT 2
#define TFB_MOBILE 0x1Fu
#define BORDER 2 /* cells of black the view may show beyond the map */
#define FLASH_TICKS 31
enum { FLASH_GREEN = 1, FLASH_YELLOW, FLASH_RED };
enum { SHAPE_ARROW = 0, SHAPE_TARGET = 4, SHAPE_TARGET_ENEMY = 6, SHAPE_TARGET_OWN = 8, SHAPE_MAGNIFIER = 10,
       SHAPE_CROSSHAIR = 11, SHAPE_SCROLL = 14 };

void (*w2_ui_send)(int type, const uint8_t *data, int len);

static w2_unit *chosen[W2_SELECT_MAX];
static int nchosen, drag, drag_x, drag_y; /* the drag's start, map logic units */
static int px = 160, py = 120;            /* the pointer, screen pixels */
static int scroll_dx, scroll_dy, scroll_phase;
static struct { int on, vx, vy; } views[3], back;
static int jumped = -1;

/* ---- text (conventions) ---- */

static int glyph(const w2_group *g, int c) {
    int k = c - 0x20;
    if (k < 0 || k >= g->frames) return -1;
    int f = g->trans[2 * k] | g->trans[2 * k + 1] << 8;
    return f < g->frames ? f : -1;
}

static int advance(const w2_group *g, int c) {
    if (c == ' ') return 5;
    int f = glyph(g, c);
    return f < 0 ? 0 : g->frame[8 * f] + g->frame[8 * f + 2] + 1;
}

int w2_text_in(const w2_group *g, int x, int y, const char *s, int palette) {
    for (; *s; s++) {
        int c = (unsigned char)*s, f = glyph(g, c);
        if (c != ' ' && f >= 0) w2_draw_frame(g, f, x - g->frame[8 * f], y, palette, 0);
        x += advance(g, c);
    }
    return x;
}

int w2_text_width(const w2_group *g, const char *s, int n) {
    int w = 0;
    for (int i = 0; s[i] && i < n; i++) w += advance(g, (unsigned char)s[i]);
    return w;
}

int w2_text(int x, int y, const char *s, int palette) { return w2_text_in(&w2_ui_font, x, y, s, palette); }

w2_unit *w2_ui_first(void) { return nchosen ? chosen[0] : NULL; }

int w2_ui_no_cursor; /* the attract demo */

void w2_ui_reset(void) {
    nchosen = 0, drag = 0, px = 160, py = 120, jumped = -1;
    memset(views, 0, sizeof views);
    w2_panel_clear();
    w2_hud_reset();
}

/* ---- units on screen ---- */

static int seen(const w2_unit *u) {
    uint8_t bit = (uint8_t)(1u << w2_local_slot);
    if (u->sflags & (SFB_DEAD | SFB_FREE | SFB_HIDDEN | SFB_DYING)) return 0;
    if (w2_view_all) return 1;
    if (w2_type_flags[u->type] & TFB_BUILDING) return !(u->masked & bit) || u->task.bldg.fog_frame != 0xFF;
    return !(u->masked & bit) && (u->seen_by & bit);
}

/* the selection box in logic units (twice screen pixels) */
static void box_of(const w2_unit *u, int vx, int vy, int *x0, int *y0, int *x1, int *y1) {
    w2_point sz = w2_size[u->type], sb = w2_box[u->type];
    *x0 = u->anim.pix.x - 2 * vx + 16 * sz.x - 1 - sb.x / 2, *x1 = *x0 + sb.x;
    *y0 = u->anim.pix.y - 2 * vy + 16 * sz.y - 1 - sb.y / 2, *y1 = *y0 + sb.y;
}

w2_unit *w2_ui_unit_at(int x, int y, int vx, int vy) {
    int lx = 2 * x, ly = 2 * y;
    for (int i = w2_pri_count - 1; i >= 0; i--) {
        w2_unit *u = w2_pri[i];
        if (!seen(u)) continue;
        int x0, y0, x1, y1;
        box_of(u, vx, vy, &x0, &y0, &x1, &y1);
        if (lx >= x0 && lx <= x1 && ly >= y0 && ly <= y1) return u;
    }
    return NULL;
}

static int view_x, view_y; /* this frame's view, for the map target */

w2_unit *w2_ui_map_target(int cx, int cy) {
    w2_unit *t = w2_ui_unit_at(px, py, view_x, view_y);
    if (cx < 0 || cy < 0 || cx >= w2_map_size || cy >= w2_map_size) return NULL;
    int k = cy * w2_map_size + cx;
    if (!t && w2_ground_units[k] && (w2_type_flags[w2_ground_units[k]->type] & TFB_BUILDING)) t = w2_ground_units[k];
    if (!t || (t->sflags & SFB_NEAR_DEAD)) return NULL;
    if (w2_cheats & CHEATB_SHOW_MAP) return t;
    if (w2_fog_grey[k] == FOG_UNSEEN) return NULL;
    if ((t->masked & (1u << w2_local_slot)) && !(w2_type_flags[t->type] & TFB_BUILDING)) return NULL;
    return t;
}

static int mine(const w2_unit *u) { return u->owner == w2_local_slot; }

void w2_ui_flash(w2_unit *u) {
    u->flash_count = FLASH_TICKS;
    u->flash_color = mine(u) ? FLASH_GREEN : w2_enemy[w2_local_slot][u->owner] ? FLASH_RED : FLASH_YELLOW;
}

/* ---- selection ---- */

static void send_selection(void) {
    w2_panel_reset();
    uint8_t d[2 + 2 * W2_SELECT_MAX] = {0};
    int n = 0;
    for (int i = 0; i < W2_UNIT_SLOTS; i++) w2_units[i].sflags &= (uint16_t)~SFB_SELECTED;
    for (int i = 0; i < nchosen; i++) {
        chosen[i]->sflags |= SFB_SELECTED;
        if (!mine(chosen[i])) continue;
        int s = (int)(chosen[i] - w2_units);
        d[2 + 2 * n] = (uint8_t)s, d[3 + 2 * n] = (uint8_t)(s >> 8);
        n++;
    }
    d[0] = (uint8_t)n;
    if (w2_ui_send) w2_ui_send(PK_SELECT, d, 2 + 2 * n);
}

static void prune(void) { /* units the simulation took away */
    int n = 0;
    for (int i = 0; i < nchosen; i++)
        if (seen(chosen[i])) chosen[n++] = chosen[i];
    nchosen = n;
}

/* the drag's end as a click: the unit under the pointer, Shift adding or removing */
static void click(w2_unit *u, int shift) {
    if (shift && u && mine(u) && nchosen && mine(chosen[0])) {
        for (int i = 0; i < nchosen; i++)
            if (chosen[i] == u) {
                memmove(&chosen[i], &chosen[i + 1], sizeof *chosen * (size_t)(nchosen - i - 1));
                nchosen--;
                send_selection();
                return;
            }
        if (nchosen < MAX_PICK) chosen[nchosen++] = u;
    } else {
        nchosen = 0;
        if (u) chosen[nchosen++] = u;
        w2_sound_select(u);
    }
    send_selection();
}

static void box(int x0, int y0, int x1, int y1) { /* cells */
    w2_unit *pick[MAX_PICK];
    int n = 0;
    if (x0 > x1) { int t = x0; x0 = x1; x1 = t; }
    if (y0 > y1) { int t = y0; y0 = y1; y1 = t; }
    for (int i = 0; i < w2_pri_count && n < MAX_PICK; i++) {
        w2_unit *u = w2_pri[i];
        if (!mine(u) || !seen(u) || !(w2_type_flags[u->type] & TFB_MOBILE)) continue;
        if (u->at.x >= x0 && u->at.x <= x1 && u->at.y >= y0 && u->at.y <= y1) pick[n++] = u;
    }
    if (!n) return;
    memcpy(chosen, pick, sizeof *pick * (size_t)n);
    nchosen = n;
    send_selection();
}

static void deselect_all(void) { /* Circle: local only, no packet */
    for (int i = 0; i < nchosen; i++) chosen[i]->sflags &= (uint16_t)~SFB_SELECTED;
    nchosen = 0;
    w2_sound_select(NULL);
    w2_panel_reset();
}

void w2_ui_marker(int mx, int my) {
    w2_missiles[MARKER_SLOT].flags = 0x01;
    w2_effect_at(mx, my, MARKER);
}

static void right_click(int cx, int cy, int vx, int vy) {
    w2_unit *t = w2_ui_map_target(cx, cy), *drawn = w2_ui_unit_at(px, py, vx, vy);
    int s = t ? (int)(t - w2_units) : -1;
    uint8_t d[6] = {(uint8_t)cx, (uint8_t)(cx >> 8), (uint8_t)cy, (uint8_t)(cy >> 8), (uint8_t)s, (uint8_t)(s >> 8)};
    if (drawn) w2_ui_flash(drawn);
    else w2_ui_marker(2 * (vx + px), 2 * (vy + py));
    w2_sound_acknowledge(chosen[0]);
    if (w2_ui_send) w2_ui_send(PK_RIGHT_CLICK, d, sizeof d);
}

static int is_type(const w2_unit *u, int t) { return (u->type & ~1) == t; }

/* Cross in normal mode */
static void cross(int cx, int cy, int vx, int vy, int shift) {
    w2_unit *s = nchosen ? chosen[0] : NULL, *t = w2_ui_map_target(cx, cy);
    uint32_t sf = s ? w2_type_flags[s->type] : 0, tf = t ? w2_type_flags[t->type] : 0;
    int start_drag = 0;
    if (!s) start_drag = 1;
    else if (s->sflags & (SFB_DYING | SFB_HIDDEN)) return;
    else if (!mine(s)) {
        for (int i = 0; i < nchosen; i++) chosen[i]->sflags &= (uint16_t)~SFB_SELECTED;
        nchosen = 0;
        if (t && t != s) start_drag = 1;
        else return;
    } else if (t && !(t->seen_by & (1u << w2_local_slot)) && !w2_view_all) return;
    else if (t && (sf & TFB_TANKER) && mine(t) && (tf & TFB_OIL_PLATFORM)) right_click(cx, cy, vx, vy);
    else if (t && (sf & TFB_TANKER) && (s->role.man.flags & MANB_LOADED) && mine(t) &&
             (is_type(t, 72) || is_type(t, 84)))
        right_click(cx, cy, vx, vy);
    else if (t && (((tf & TFB_TRANSPORT) && !(sf & TFB_SHIP)) || ((sf & TFB_TRANSPORT) && !(tf & TFB_SHIP)))) {
        if (shift) start_drag = 1;
        else right_click(cx, cy, vx, vy);
    } else if (t && (sf & TFB_WORKER) && mine(t) && (tf & TFB_BUILDING) && t->hp < w2_hp[t->type])
        right_click(cx, cy, vx, vy);
    else if (nchosen == 1 && t == s) {
        deselect_all();
        return;
    } else if (t && (sf & TFB_WORKER) && (s->role.man.flags & MANB_LOADED) &&
               ((tf & TFB_TOWN_HALL) || is_type(t, 76)))
        right_click(cx, cy, vx, vy);
    else if (t && mine(t)) start_drag = 1;
    else if (sf & TFB_BUILDING) return;
    else if (shift) start_drag = 1;
    else right_click(cx, cy, vx, vy);
    if (start_drag) drag = 1, drag_x = 2 * (vx + px), drag_y = 2 * (vy + py);
}

static void end_drag(int vx, int vy, int shift) {
    drag = 0;
    int ex = 2 * (vx + px), ey = 2 * (vy + py);
    if (ex - drag_x <= 2 * DRAG_CLICK && drag_x - ex <= 2 * DRAG_CLICK && ey - drag_y <= 2 * DRAG_CLICK &&
        drag_y - ey <= 2 * DRAG_CLICK)
        click(w2_ui_unit_at(px, py, vx, vy), shift);
    else
        box(drag_x / 32, drag_y / 32, ex / 32, ey / 32);
}

/* ---- the view ---- */

static void clamp_view(int *vx, int *vy) {
    int minv = -BORDER * CELL, maxx = (w2_map_size - 20 + BORDER) * CELL, maxy = (w2_map_size - 15 + BORDER) * CELL;
    *vx = *vx > maxx ? maxx : *vx < minv ? minv : *vx;
    *vy = *vy > maxy ? maxy : *vy < minv ? minv : *vy;
}

static void moved(void) { jumped = -1; }

/* F1..F3 jump, with Ctrl store ('s L2 / R2 with Square, Triangle, Circle) */
static void view_key(int k, int ctrl, int *vx, int *vy) {
    if (ctrl) {
        views[k].on = 1, views[k].vx = *vx, views[k].vy = *vy;
        return;
    }
    if (!views[k].on) return;
    if (jumped == k) {
        *vx = back.vx, *vy = back.vy, jumped = -1;
        return;
    }
    if (jumped < 0) back.vx = *vx, back.vy = *vy;
    *vx = views[k].vx, *vy = views[k].vy, jumped = k;
}

void w2_ui_frame(const w2_ui_input *in, int *vx, int *vy) {
    prune();
    view_x = *vx, view_y = *vy;
    px = in->mx < 8 ? 8 : in->mx > 307 ? 307 : in->mx;
    py = in->my < 12 ? 12 : in->my > 227 ? 227 : in->my;
    if (in->key == '\t') w2_minimap_shown = !w2_minimap_shown;

    /* scrolling: arrow keys, and the pointer in a margin, a cell every other pass */
    int ox = *vx, oy = *vy;
    *vx += in->scroll_x * CELL, *vy += in->scroll_y * CELL;
    int placing = w2_panel_placing();
    scroll_dx = px <= 40 ? -1 : px >= 280 ? 1 : 0;
    scroll_dy = py <= 30 ? -1 : py >= 210 ? 1 : 0;
    if (w2_panel_popup_open() && !placing) scroll_dx = scroll_dy = 0;
    if ((scroll_dx || scroll_dy) && (scroll_phase ^= 1)) *vx += scroll_dx * CELL, *vy += scroll_dy * CELL;
    if (in->key == W2_KEY_HOME && nchosen) *vx = (chosen[0]->at.x - 10) * CELL, *vy = (chosen[0]->at.y - 7) * CELL;
    if (in->key >= W2_KEY_F1 && in->key < W2_KEY_F1 + 3) view_key(in->key - W2_KEY_F1, in->ctrl, vx, vy);
    clamp_view(vx, vy);
    if ((*vx != ox || *vy != oy) && in->key < W2_KEY_F1) moved();
    view_x = *vx, view_y = *vy;

    w2_ui_input pointer = *in;
    pointer.mx = px, pointer.my = py;
    if (w2_panel_frame(&pointer, chosen, nchosen, *vx, *vy)) return; /* pop-up, target, placement */
    int cx = (2 * (*vx + px)) / 32, cy = (2 * (*vy + py)) / 32;
    if (in->key == ' ' && nchosen) w2_panel_popup(chosen[0]); /* Square */
    if (in->key == 'i') w2_hud_info_toggle();                /* Triangle */
    if (in->key == W2_KEY_ESC || in->right_down) {            /* Circle */
        deselect_all();
        drag = 0;
        return;
    }
    if (in->left_down) cross(cx, cy, *vx, *vy, in->shift);
    if (in->left_up && drag) end_drag(*vx, *vy, in->shift);
}

/* ---- drawing ---- */

/* a bar of value v over full, under (or over) a box */
static void bar(int x0, int x1, int y, int v, int full, uint16_t colour) {
    int w = ((x1 - x0) + 1) / 2, f = v >= full ? (x1 - x0) / 2 : (v * w - 1) / full;
    if (f < 0) f = 0;
    w2_quad(x0 / 2, y, (x0 + 1) / 2 + 1 + f, y + 2, colour, 0);
    w2_quad(x0 / 2 + 1 + f, y, x1 / 2 + 1, y + 2, 0, 0);
}

static uint16_t hp_colour(int hp, int full) {
    static const uint16_t c[5] = {W2_RGB(160, 0, 0), W2_RGB(160, 55, 0), W2_RGB(160, 160, 0), W2_RGB(0, 160, 0),
                                  W2_RGB(0, 160, 0)};
    int k = full ? hp * 4 / full : 0;
    return c[k < 0 ? 0 : k > 4 ? 4 : k];
}

static void boxes(int vx, int vy) {
    int grid = w2_panel_placing();
    for (int i = 0; i < w2_pri_count; i++) {
        const w2_unit *u = w2_pri[i];
        if (!seen(u) || (u->sflags & SFB_NEAR_DEAD)) continue;
        int own_building = grid && mine(u) && (w2_type_flags[u->type] & TFB_BUILDING);
        if (!u->flash_count && !(u->sflags & SFB_SELECTED) && !own_building) continue;
        int x0, y0, x1, y1;
        box_of(u, vx, vy, &x0, &y0, &x1, &y1);
        if (x0 >= 640 || x1 < 0 || y0 >= 480 || y1 < 0) continue;
        uint16_t c;
        int draw = 1;
        if (u->flash_count) {
            static const uint16_t fc[4] = {0, W2_RGB(0, 255, 0), W2_RGB(255, 255, 0), W2_RGB(255, 0, 0)};
            c = fc[u->flash_color & 3];
            draw = (u->flash_count & 8) != 0;
        } else if (own_building && !(u->sflags & SFB_SELECTED)) {
            c = W2_RGB(255, 255, 255);
        } else {
            c = mine(u) ? W2_RGB(0, 255, 0) : w2_enemy[w2_local_slot][u->owner] ? W2_RGB(255, 0, 0) : W2_RGB(255, 255, 0);
        }
        if (grid) c = W2_RGB(255, 255, 255);
        if (draw) w2_outline(x0 >> 1, y0 >> 1, x1 >> 1, y1 >> 1, c);
        if (grid || !u->hp) continue;
        bar(x0, x1, (y1 >> 1) + 2, u->hp, w2_hp[u->type], hp_colour(u->hp, w2_hp[u->type]));
        if (mine(u) && w2_has_mana[u->type]) bar(x0, x1, (y0 >> 1) - 3, u->mp, 255, W2_RGB(60, 60, 140));
    }
}


static int shape(int vx, int vy) {
    if (scroll_dx || scroll_dy) {
        static const int8_t dir[3][3] = {{7, 0, 1}, {6, -1, 2}, {5, 4, 3}}; /* [dy + 1][dx + 1] */
        return SHAPE_SCROLL + dir[scroll_dy + 1][scroll_dx + 1];
    }
    if (drag) return SHAPE_CROSSHAIR;
    int race = w2_side[w2_local_slot] & 1, cx, cy;
    if (w2_minimap_shown && w2_minimap_cell(px, py, &cx, &cy))
        return (w2_panel_targeting() ? SHAPE_TARGET : SHAPE_ARROW) + race;
    w2_unit *u = w2_ui_unit_at(px, py, vx, vy);
    if (w2_panel_targeting()) {
        if (!u) return SHAPE_TARGET + race;
        if (mine(u)) return SHAPE_TARGET_OWN + race;
        if (u->owner == W2_NEUTRAL_SLOT) return SHAPE_TARGET + race;
        return SHAPE_TARGET_ENEMY + race;
    }
    if (u && !w2_panel_popup_open()) return SHAPE_MAGNIFIER;
    return SHAPE_ARROW + race;
}

void w2_ui_draw(int vx, int vy, int mx, int my) {
    (void)mx, (void)my;
    boxes(vx, vy);
    if (drag) {
        int x0 = drag_x / 2 - vx, y0 = drag_y / 2 - vy;
        w2_outline(x0 < px ? x0 : px, y0 < py ? y0 : py, x0 < px ? px : x0, y0 < py ? py : y0, W2_RGB(0, 255, 0));
    }
    w2_panel_draw_map(chosen, nchosen, vx, vy); /* the placement box, over the fog */
    w2_minimap_draw(vx, vy);
    w2_hud_draw(chosen, nchosen, vx, vy);
    w2_panel_draw(chosen, nchosen, vx, vy, px, py);
    if (w2_panel_placing()) return; /* the pointer is hidden */
    int f = shape(vx, vy);
    if (f < w2_ui_cursor.frames && !w2_ui_no_cursor) {
        const uint8_t *fr = w2_ui_cursor.frame + 8 * f;
        /* the frame's (dx, dy) is its hotspot in logic units; drawn without other offset */
        w2_draw_frame(&w2_ui_cursor, f, px - fr[0] / 2 - fr[0], py - fr[1] / 2 - fr[1], 0, 0);
    }
}
