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

/* frank-war2 engine front end: the screens around a game: the legal screen, the title, the
 * front-end dialogs, the briefing, the in-game menu and the end screens. */
#include "flow.h"
#include "film.h"
#include "savegame.h"
#include "language.h"
#include "cheats.h"
#include "stats.h"
#include "brief.h"
#include "hud.h"
#include "autobuild.h"
#include "archive.h"
#include "host.h"
#include "ids.h"
#include "map.h"
#include "mapload.h"
#include "minimap.h"
#include "panel.h"
#include "menus.h"
#include "play.h"
#include "render.h"
#include "tick.h"
#include "view.h"
#include "voices.h"
#include "world.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define FRONT_IMAGE 1561
#define FRONT_ORG 1562
#define FRONT_CURSORS 1563
#define FRONT_FONT8 1564
#define FRONT_FONT16 1565
#define FRONT_DIALOG 1566
#define FRONT_FLAMES 1567
#define TITLE_PICTURE 1568
#define LEGAL_PICTURE 1590
#define TITLE_HEADER 8 /* u16 width, u16 height, u32 0 */
#define TIDES 1046
#define TIDES_MISSIONS 14
#define PORTAL 1255
#define PORTAL_MISSIONS 12
#define FIRST_CUSTOM 1281
#define CUSTOM_MAPS 96
#define ORG_DOOR_MID 1
#define ORG_LOGO 2
#define ORG_DOOR_LEFT 3
#define ORG_DOOR_RIGHT 4

enum { S_LEGAL, S_TITLE, S_FRONT, S_BRIEFING, S_GAME, S_GAME_MENU, S_END, S_FINALE, S_LANGUAGE, S_FILM };
static int film_then; /* S_FILM: the screen after the film (S_TITLE, S_FRONT, or -1: the demo goes on) */

/* the attract demo */
#define DEMO_IDLE 1800
#define DEMO_GAME_FRAMES 900
enum { D_INTRO, D_MAP, D_HUMAN, D_ORC };
static const int8_t demo_turns[6] = {D_INTRO, D_MAP, D_HUMAN, D_MAP, D_ORC, D_MAP};
static const uint16_t human_films[7] = {6020, 6032, 6021, 6033, 6022, 6034, 6023};
static const uint16_t orc_films[7] = {6026, 6035, 6027, 6036, 6028, 6037, 6025};
static int demo_idle = DEMO_IDLE, demo_turn = -1, demo_on, demo_game, demo_left, human_film = -1, orc_film = -1;
static int demo_steps[3], demo_nsteps, demo_at; /* films (ids), 0: the title */
enum { LEGAL_IN, LEGAL_HOLD, LEGAL_OUT, TITLE_IN, TITLE_LOGO, TITLE_OUT };
static int state = -1, phase, phase_left, bright, result, campaign;
static unsigned map;    /* the campaign mission's map */
static uint32_t campaign_score, saved_score;
static int custom_race, custom_res, quick;
static int vx, vy;
static int song_serial, song_when = W2_SONG_NONE, song_race; /* no music until a screen asks */
static uint16_t *title, *legal;
static w2_grh font_file8, font_file16, tiles_file, flames_file, cursor_file;
static w2_group font8, font16, tiles, flames, cursor;
static int flame_l, flame_r;

/* the frame's parts, timed when the platform gives a clock (the board's "perf") */
uint32_t (*w2_clock_us)(void);
uint32_t w2_flow_us[3];
#define TIMED(k, stmt)                                         \
    do {                                                       \
        uint32_t t0_ = w2_clock_us ? w2_clock_us() : 0;        \
        stmt;                                                  \
        if (w2_clock_us) w2_flow_us[k] = w2_clock_us() - t0_;  \
    } while (0)

static void song(int when, int r) { song_serial++, song_when = when, song_race = r; }

void w2_flow_song(int *serial, int *when, int *r) { *serial = song_serial, *when = song_when, *r = song_race; }

void w2_flow_view(int *x, int *y) { *x = vx, *y = vy; }

/* ---- data ---- */

/* the title picture (a packed entry on the disc): u16 width, u16 height, u32 0,
 * then the pixels */
static void load_title(void) {
    title = calloc(1, W2_SCREEN_W * W2_SCREEN_H * 2);
    if (title && w2_arc_read(TITLE_PICTURE, TITLE_HEADER, title, W2_SCREEN_W * W2_SCREEN_H * 2) != W2_SCREEN_W * W2_SCREEN_H * 2)
        memset(title, 0, W2_SCREEN_W * W2_SCREEN_H * 2);
}

/* a RAW picture (an 8-byte header, then 320 x 240 BGR555) */
static uint16_t *raw_picture(unsigned id) {
    uint16_t *p = calloc(1, W2_SCREEN_W * W2_SCREEN_H * 2);
    uint8_t *d = malloc(W2_SCREEN_W * W2_SCREEN_H * 2);
    if (p && d && w2_arc_read(id, TITLE_HEADER, d, W2_SCREEN_W * W2_SCREEN_H * 2) == W2_SCREEN_W * W2_SCREEN_H * 2)
        for (int i = 0; i < W2_SCREEN_W * W2_SCREEN_H; i++) p[i] = (uint16_t)(d[2 * i] | d[2 * i + 1] << 8);
    free(d);
    return p;
}

static void group_of(w2_grh *file, unsigned id, w2_group *g) {
    if (!file->data && !w2_grh_load(file, id)) w2_grh_group(file, 0, g);
}

static void compose_door(void);

static void front_art(void) {
    w2_vram_load(FRONT_IMAGE);
    group_of(&font_file8, FRONT_FONT8, &font8);
    group_of(&font_file16, FRONT_FONT16, &font16);
    group_of(&tiles_file, FRONT_DIALOG, &tiles);
    group_of(&flames_file, FRONT_FLAMES, &flames);
    group_of(&cursor_file, FRONT_CURSORS, &cursor);
    w2_dialog_load(&tiles, &font8, &font16);
    w2_hud_load();
    w2_sound_load_front();
    compose_door();
    if (!title) load_title();
    if (!legal) legal = raw_picture(LEGAL_PICTURE);
}

/* ---- drawing ---- */

static void picture(const uint16_t *p, int b) {
    for (int y = 0; y < W2_SCREEN_H; y++)
        for (int x = 0; x < W2_SCREEN_W; x++) w2_screen[y][x] = w2_bright(p ? p[y * W2_SCREEN_W + x] & 0x7FFF : 0, b);
}

static void org_picture(int k, int w, int h, int x, int y, int b) {
    int o[4];
    if (!w2_org(FRONT_ORG, k, o)) w2_draw_vram8(o[0], o[1], o[2], o[3], w, h, x, y, b);
}

/* the flames and the door; the door (which does not change) composed once */
static uint16_t *door;

static void compose_door(void) {
    if (!door) door = malloc(sizeof(uint16_t) * W2_SCREEN_W * W2_SCREEN_H);
    if (!door) return;
    w2_fill(0, 0, W2_SCREEN_W, W2_SCREEN_H, 0);
    org_picture(ORG_DOOR_LEFT, 95, 104, 0, 136, 128);
    org_picture(ORG_DOOR_MID, 130, 240, 95, 0, 128);
    org_picture(ORG_DOOR_RIGHT, 95, 104, 225, 136, 128);
    memcpy(door, w2_screen, sizeof(uint16_t) * W2_SCREEN_W * W2_SCREEN_H);
}

static void backdrop(void) {
    if (door) memcpy(w2_screen, door, sizeof(uint16_t) * W2_SCREEN_W * W2_SCREEN_H);
    else w2_fill(0, 0, W2_SCREEN_W, W2_SCREEN_H, 0);
    flame_l = (flame_l + (rand() & 0x3F)) & 0x7FF;
    flame_r = (flame_r + (rand() & 0x3F)) & 0x7FF;
    w2_draw_frame(&flames, flame_l >> 8, 0, 0, 0, 0);
    w2_draw_frame(&flames, 8 + (flame_r >> 8), 225, 0, 0, 0);
}

static void front_cursor(int mx, int my) {
    if (!cursor.frames) return;
    const uint8_t *fr = cursor.frame;
    w2_draw_frame(&cursor, 0, mx - fr[0] / 2 - fr[0], my - fr[1] / 2 - fr[1], 0, 0);
}


/* ---- the game ---- */

static unsigned jump_map; /* a level password's map, else 0 */

static int portal(unsigned m) { return m >= PORTAL; }
static int mission_index(unsigned m) { return portal(m) ? 28 + (int)(m - PORTAL) : (int)(m - TIDES); }

static int start(void) {
    unsigned m = map;
    if (jump_map) m = map = jump_map, jump_map = 0, campaign = 1;
    if (w2_host_game(campaign, m, campaign ? 0 : custom_race, campaign ? 0 : custom_res)) return -1;
    if (campaign && (m == TIDES || m == TIDES + 1 || m == PORTAL || m == PORTAL + 1)) campaign_score = 0;
    saved_score = campaign_score, w2_dialog_cheated = 0;
    w2_ui_reset();
    w2_auto_start();
    if (w2_view_load(w2_era)) return -1;
    int me = w2_side[w2_local_slot] & 1;
    w2_sound_load(me);
    vx = vy = 0;
    if (w2_unit_list[w2_local_slot]) {
        const w2_unit *u = w2_unit_list[w2_local_slot];
        vx = (u->at.x - 10) * 16, vy = (u->at.y - 7) * 16;
        vx = vx < 0 ? 0 : vx, vy = vy < 0 ? 0 : vy;
    }
    song(W2_SONG_GAME, me);
    state = S_GAME;
    return 0;
}


static void finale(void) {
    state = S_FINALE;
    front_art();
    w2_brief_finale((int)((map - (portal(map) ? PORTAL : TIDES)) & 1), portal(map));
    song(W2_SONG_NONE, 0);
}


static void stats(void) {
    int me = w2_local_slot, won = result > 0;
    campaign_score += w2_player_score[me] + (won ? 500u : 0u);
    state = S_END;
    w2_stats_start(won, campaign ? mission_index(map) : -1, campaign_score, w2_dialog_cheated);
    w2_sound_load_front();
    song(W2_SONG_VICTORY, w2_side[me] & 1);
}

static void front(void) {
    state = S_FRONT;
    front_art();
    w2_dialog_front_open();
    song(W2_SONG_TITLE, rand() % 7);
}

static void briefing(void) {
    state = S_BRIEFING;
    front_art();
    w2_brief_start(mission_index(map));
    song(W2_SONG_BRIEFING, (int)((map - (portal(map) ? PORTAL : TIDES)) & 1));
}

static void campaign_start(unsigned m) {
    campaign = 1, map = m;
    briefing();
}

/* Start Game */
static void custom_start(void) {
    campaign = 0;
    int m = w2_front.map;
    quick = m < 0;
    if (quick) m = rand() % (CUSTOM_MAPS - 1), custom_race = rand() & 1;
    else custom_race = w2_front.race == 1 ? 1 : w2_front.race == 2 ? 0 : 2;
    custom_res = w2_front.resources;
    w2_host_custom(quick ? 0 : w2_front.opponents, quick ? 0 : w2_front.units, quick || !w2_front.terrain ? -1 : w2_front.terrain - 1);
    map = FIRST_CUSTOM + (unsigned)m;
    if (start()) front();
}

static void demo_next(void);

static void demo_abort(void) {
    demo_on = demo_game = 0, demo_turn = -1, demo_idle = DEMO_IDLE, human_film = orc_film = -1;
    front();
}

/* the next step of the current demo, or the next demo */
static void demo_step(void) {
    while (demo_at < demo_nsteps) {
        int s = demo_steps[demo_at++];
        if (!s) {
            front_art();
            state = S_TITLE, phase = TITLE_IN, bright = 0;
            return;
        }
        if (!w2_film_start((unsigned)s)) {
            state = S_FILM, film_then = -1;
            song(W2_SONG_NONE, 0);
            return;
        }
    }
    demo_next();
}

static void demo_next(void) {
    demo_turn = (demo_turn + 1) % 6, demo_on = 1, demo_nsteps = demo_at = 0;
    switch (demo_turns[demo_turn]) {
    case D_INTRO: demo_steps[demo_nsteps++] = 6024, demo_steps[demo_nsteps++] = 0; break;
    case D_HUMAN:
        human_film = (human_film + 1) % 7;
        demo_steps[demo_nsteps++] = 6039, demo_steps[demo_nsteps++] = human_films[human_film], demo_steps[demo_nsteps++] = 0;
        break;
    case D_ORC:
        orc_film = (orc_film + 1) % 7;
        demo_steps[demo_nsteps++] = 6039, demo_steps[demo_nsteps++] = orc_films[orc_film], demo_steps[demo_nsteps++] = 0;
        break;
    case D_MAP:
        if (!w2_host_demo(1110u + (unsigned)(rand() % 4))) {
            w2_ui_reset();
            w2_auto_start();
            if (!w2_view_load(w2_era)) {
                int me = w2_side[w2_local_slot] & 1;
                w2_sound_load(me);
                vx = vy = 0;
                if (w2_unit_list[w2_local_slot]) {
                    const w2_unit *u = w2_unit_list[w2_local_slot];
                    vx = (u->at.x - 10) * 16, vy = (u->at.y - 7) * 16;
                }
                /* the map's border kept off the screen */
                int right = w2_map_size * 16 - W2_SCREEN_W, bottom = w2_map_size * 16 - W2_SCREEN_H;
                vx = vx > right ? right : vx, vy = vy > bottom ? bottom : vy;
                vx = vx < 0 ? 0 : vx, vy = vy < 0 ? 0 : vy;
                song(W2_SONG_GAME, me);
                state = S_GAME, demo_game = 1, demo_left = DEMO_GAME_FRAMES, campaign = 0;
                return;
            }
        }
        break;
    }
    demo_step();
}

/* ---- saved games ---- */

typedef struct saved_ui {
    int campaign, custom_race, custom_res, vx, vy, cheated, autobuild[4];
    unsigned map;
    uint32_t campaign_score, saved_score;
} saved_ui;

int w2_flow_save(const char *path, const char *title) {
    saved_ui s;
    memset(&s, 0, sizeof s);
    s.campaign = campaign, s.custom_race = custom_race, s.custom_res = custom_res, s.vx = vx, s.vy = vy;
    s.cheated = w2_dialog_cheated, s.map = map, s.campaign_score = campaign_score, s.saved_score = saved_score;
    w2_auto_state(s.autobuild);
    return w2_save_write(path, title, &s, sizeof s);
}

size_t w2_flow_save_size(void) {
    saved_ui s;
    memset(&s, 0, sizeof s);
    return w2_save_size(&s, sizeof s);
}

int w2_flow_check(const char *path) { return w2_save_check(path, sizeof(saved_ui)); }

int w2_flow_load(const char *path) {
    saved_ui s;
    if (w2_save_read(path, &s, sizeof s)) return -1;
    campaign = s.campaign, custom_race = s.custom_race, custom_res = s.custom_res, map = s.map;
    campaign_score = s.campaign_score, saved_score = s.saved_score, w2_dialog_cheated = s.cheated;
    w2_ui_reset();
    w2_auto_restore(s.autobuild);
    if (w2_view_load(w2_era)) return -1;
    int me = w2_side[w2_local_slot] & 1;
    w2_sound_load(me);
    vx = s.vx, vy = s.vy;
    w2_minimap_force();
    w2_mask_counter = 1;
    song(W2_SONG_GAME, me);
    state = S_GAME;
    return 0;
}

/* ---- the screens ---- */

int w2_flow_frame(const w2_ui_input *in) {
    if (state < 0) {
        front_art();
        state = S_LEGAL, phase = LEGAL_IN, bright = 0;
    }
    int cross = in->key == W2_KEY_ENTER || in->left_down;
    switch (state) {
    case S_LEGAL:
    case S_TITLE:
        switch (phase) {
        case LEGAL_IN:
            if ((bright += 4) >= 128) bright = 128, phase = LEGAL_HOLD, phase_left = 240;
            break;
        case LEGAL_HOLD:
            if (!--phase_left) phase = LEGAL_OUT;
            break;
        case LEGAL_OUT:
            if ((bright -= 4) < 0) {
                state = S_LANGUAGE;
                w2_lang_start();
                return w2_flow_frame(in);
            }
            break;
        case TITLE_IN:
            if ((bright += 2) >= 128) bright = 128, phase = TITLE_LOGO, phase_left = 120;
            break;
        case TITLE_LOGO:
            if (demo_on && cross) {
                demo_abort();
                return 1;
            }
            if (!--phase_left || cross) phase = TITLE_OUT;
            break;
        case TITLE_OUT:
            if ((bright -= 2) < 0) {
                if (demo_on) demo_step();
                else front();
                return 1;
            }
            break;
        }
        picture(phase <= LEGAL_OUT ? legal : title, bright);
        if (phase >= TITLE_LOGO) org_picture(ORG_LOGO, 227, 75, 47, 18, bright);
        return 1;
    case S_LANGUAGE:
        if (!w2_lang_frame(in)) {
            if (w2_lang_chosen()) w2_host_language(w2_lang_chosen()), w2_hud_reload();
            front_art();
            state = S_TITLE, phase = TITLE_IN, bright = 0;
            if (!w2_film_start(6024)) state = S_FILM, film_then = S_TITLE;
        }
        return 1;
    case S_FILM:
        if (!w2_film_frame(in)) {
            if (film_then < 0) { /* the demo */
                if (w2_film_stopped()) demo_abort();
                else demo_step();
                return 1;
            }
            front_art();
            if (film_then == S_FRONT) front();
            else state = S_TITLE, phase = TITLE_IN, bright = 0;
        }
        return 1;
    case S_FRONT: {
        static int last_mx, last_my;
        int input = in->key || in->left_down || in->right_down || in->scroll_x || in->scroll_y || in->mx != last_mx ||
                    in->my != last_my;
        last_mx = in->mx, last_my = in->my;
        if (input || !w2_dialog_at_main()) demo_idle = DEMO_IDLE;
        else if (!--demo_idle) {
            demo_idle = DEMO_IDLE;
            w2_dialog_close();
            demo_next();
            return 1;
        }
        TIMED(0, backdrop());
        int r = w2_dialog_frame(in);
        TIMED(1, w2_dialog_draw());
        front_cursor(in->mx, in->my);
        if (r == W2_DLG_CAMPAIGN || r == W2_DLG_JUMP) campaign_start((unsigned)w2_dialog_jump_map);
        else if (r == W2_DLG_CUSTOM_GAME) custom_start();
        else if (r == W2_DLG_FILM) {
            if (!w2_film_start((unsigned)w2_dialog_film)) state = S_FILM, film_then = S_FRONT, song(W2_SONG_NONE, 0);
            else front();
        } else if (r == W2_DLG_LOAD_GAME) {
            if (w2_flow_load(w2_dialog_load_path)) front();
        }
        else if (r == W2_DLG_CREDITS) {
            state = S_FINALE;
            w2_brief_credits();
            song(W2_SONG_CREDITS, 0);
        } else if (r != W2_DLG_STAY) front();
        return 1;
    }
    case S_BRIEFING:
        if (!w2_brief_frame(in)) {
            if (start()) front();
        } else if (!w2_brief_music() && song_when != W2_SONG_NONE) {
            song(W2_SONG_NONE, 0);
        } else if (w2_brief_music() && song_when != W2_SONG_BRIEFING) {
            song(W2_SONG_BRIEFING, (int)((map - (portal(map) ? PORTAL : TIDES)) & 1));
        }
        return 1;
    case S_GAME: {
        if (demo_game) {
            if (in->key || in->left_down || in->right_down) {
                demo_abort();
                return 1;
            }
            w2_play_frame();
            w2_sound_frame(vx, vy);
            w2_view_draw(vx, vy);
            w2_minimap_held = 1, w2_ui_no_cursor = 1;
            w2_ui_draw(vx, vy, -100, -100);
            w2_minimap_held = 0, w2_ui_no_cursor = 0;
            w2_text_in(&w2_ui_font16, 160 - w2_text_width(&w2_ui_font16, "DEMO", 1 << 30) / 2, 180, "DEMO", 0);
            if (!--demo_left || w2_host_demo_over()) demo_game = 0, front_art(), demo_step();
            return 1;
        }
        int auto_dlg = w2_dialog_running(); /* dialog 27: the game runs, the input is the dialog's */
        int r = auto_dlg ? w2_auto_frame(in) : W2_DLG_NONE;
        if (r == W2_DLG_PAUSE_OVER ||
            (!auto_dlg && (in->key == W2_KEY_MENU || (in->key == W2_KEY_ENTER && !w2_panel_popup_open())))) { /* Start */
            state = S_GAME_MENU;
            w2_dialog_custom = !campaign;
            w2_dialog_mission = campaign ? mission_index(map) : -1;
            w2_dialog_open(W2_DLG_PAUSE);
            return 1;
        }
        w2_panel_tick();
        if (!auto_dlg) w2_ui_frame(in, &vx, &vy);
        TIMED(0, w2_play_frame());
        w2_sound_frame(vx, vy);
        TIMED(1, w2_view_draw(vx, vy));
        TIMED(2, w2_ui_draw(vx, vy, in->mx, in->my));
        if (w2_dialog_running()) w2_dialog_draw();
        if ((result = w2_host_result()) != 0) stats();
        else if (w2_auto_finale && campaign) w2_auto_finale = 0, finale(); /* the finale cheat */
        return 1;
    }
    case S_GAME_MENU: {
        w2_view_draw(vx, vy);
        w2_minimap_held = 1;
        w2_ui_draw(vx, vy, -100, -100);
        w2_minimap_held = 0;
        int r = w2_dialog_frame(in);
        w2_dialog_draw();
        if (r == W2_DLG_RESUME) {
            state = S_GAME;
            w2_mask_counter = 1;
            w2_minimap_force();
            w2_sound_play(76);
            uint8_t speed = (uint8_t)w2_set_game_speed;
            if (w2_ui_send) w2_ui_send(39, &speed, 1); /* PK_SET_SPEED */
            w2_unit *b;
            if (w2_auto_unit_open(&b) && !(b->sflags & SFB_NEAR_DEAD)) w2_auto_open(b, 1);
        }
        if (r == W2_DLG_RESTART && start()) front();
        if (r == W2_DLG_SURRENDER) result = -1, stats();
        if (r == W2_DLG_QUIT) front();
        if (r == W2_DLG_JUMP) campaign_start((unsigned)w2_dialog_jump_map);
        if (r == W2_DLG_LOAD_GAME && w2_flow_load(w2_dialog_load_path)) front();
        return 1;
    }
    case S_FINALE:
        if (!w2_brief_frame(in)) front();
        return 1;
    case S_END:
        if (!w2_stats_frame(in)) {
            unsigned last = portal(map) ? PORTAL + 2 * (PORTAL_MISSIONS - 1) : TIDES + 2 * (TIDES_MISSIONS - 1);
            if (!campaign) front();
            else if (result < 0) campaign_score = saved_score, campaign_start(map);
            else if (map >= last) finale();
            else campaign_start(map + 2);
        }
        return 1;
    }
    return 1;
}
