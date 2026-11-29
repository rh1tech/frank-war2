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

/* frank-war2 PC interface: the game flow, as the PC game's: the title, the
 * main menu, single player (campaigns, saved games, custom scenarios), the
 * mission briefing with its speech, the game with its menu (save, load,
 * options, objectives, end scenario), victory or defeat, the statistics, the
 * campaign's end and the credits. No films, no multi player. */
#include "pcmenu.h"
#include "pcgame.h"
#include "archive.h"
#include "cheats.h"
#include "counts.h"
#include "flow.h"
#include "host.h"
#include "ids.h"
#include "map.h"
#include "mapload.h"
#include "menus.h"
#include "players.h"
#include "savegame.h"
#include "tick.h"
#include "voices.h"
#include "world.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define TIDES 1046
#define TIDES_MISSIONS 14
#define PORTAL 1255
#define PORTAL_MISSIONS 12
#define FIRST_CUSTOM 1281
#define CUSTOM_MAPS 96
#define SAVES 8
#define TITLE_FRAMES 240

enum { S_TITLE, S_MAIN, S_SINGLE, S_CAMPAIGN, S_LOAD_MAIN, S_CUSTOM, S_BRIEF, S_GAME, S_MENU, S_RESULT, S_STATS,
       S_ENDING, S_CREDITS, S_SETTINGS, S_ACT };
static int settings_from; /* the screen under the settings window */
enum { D_NONE, D_MENU, D_END, D_OPTIONS, D_SOUND, D_SPEED, D_OBJECTIVES, D_SAVE, D_LOAD, D_CONFIRM };
enum { C_RESTART, C_SURRENDER, C_QUIT, C_EXIT };

static int state = -1, dialog, confirm, title_left, result, campaign, mission, in_game;
static uint32_t campaign_score, saved_score;
static int custom_map, custom_race, custom_res, custom_opp, custom_era, custom_units;
static int song_serial, song_when = W2_SONG_NONE, song_race;
static int scroll, scroll_wait, brief_lines;
static uint8_t *speech; /* the speech part's file (its 8-bit samples played in place) */
static int speech_part, speech_parts, speech_first;
static char save_name[24];
static int save_slot = -1;
static char slot_title[SAVES][33];
static int quit_now;

void w2_flow_song(int *serial, int *when, int *race) { *serial = song_serial, *when = song_when, *race = song_race; }
static void song(int when, int race) { song_serial++, song_when = when, song_race = race; }

/* ---- strings ---- */

#define TABLES 127
static uint8_t *tables[2][TABLES];
static uint32_t table_size[2][TABLES];

const char *pcm_string(int sdat, unsigned t, int k) {
    if (t >= TABLES) return "";
    uint8_t *d = tables[sdat][t];
    if (!d) d = tables[sdat][t] = pc_dat_load(sdat ? PC_SND : PC_STR, t, &table_size[sdat][t]);
    if (!d || table_size[sdat][t] < 2 || k < 0 || k >= (d[0] | d[1] << 8)) return "";
    unsigned at = d[2 + 2 * k] | d[3 + 2 * k] << 8;
    return at < table_size[sdat][t] ? (const char *)d + at : "";
}

/* a string with an English fallback when the file lacks it */
static const char *str_or(int sdat, unsigned t, int k, const char *fallback) {
    const char *s = pcm_string(sdat, t, k);
    return *s ? s : fallback;
}

/* ---- missions ---- */

static int is_portal(int m) { return m >= 28; }
static int race_of(int m) { return m & 1; }
static unsigned map_of(int m) { return is_portal(m) ? PORTAL + (unsigned)(m - 28) : TIDES + (unsigned)m; }
static int number_of(int m) { return (is_portal(m) ? m - 28 : m) / 2 + 1; }
static int last_mission(int m) { return number_of(m) == (is_portal(m) ? PORTAL_MISSIONS : TIDES_MISSIONS); }

/* the briefing's speech: per mission the number of parts (SNDDAT); the parts follow each other,
 * the human missions' from entry 4 (expansion 55), the orcs' from 27 (83) */
static const uint8_t speech_count[52] = {2, 1, 2, 1, 2, 2, 2, 1, 2, 1, 1, 1, 2, 2, 2, 1, 1, 1, 1, 1, 2, 2, 1, 2, 2, 2,
                                         1, 1, 2, 3, 2, 2, 2, 2, 3, 2, 2, 2, 3, 2, 3, 3, 2, 1, 2, 2, 3, 3, 2, 2, 2, 3};

static int speech_entry(int m) {
    int portal = is_portal(m), base = portal ? 28 : 0, k = portal ? (race_of(m) ? 83 : 55) : (race_of(m) ? 27 : 4);
    for (int i = base + race_of(m); i < m; i += 2) k += speech_count[i];
    return k;
}

static void speech_stop(void) {
    w2_sound_play_pcm(NULL, 0, 0);
    free(speech), speech = NULL;
}

static void speech_play(int part) {
    speech_stop();
    if (part >= speech_parts) return;
    uint32_t n;
    uint8_t *d = pc_dat_load(PC_SND, (unsigned)(speech_first + part), &n);
    const uint8_t *data;
    int len, rate, bits;
    if (d && !pc_wav_data(d, n, &data, &len, &rate, &bits) && bits == 8) {
        speech = d;
        w2_sound_play_pcm8(data, len, (unsigned)(rate * 4096 / 44100));
    } else {
        free(d);
    }
    speech_part = part;
}

/* the briefing's picture by act: human the book, orc the scroll; the expansion's own */
static void brief_picture(int m) {
    static const uint16_t human[5] = {369, 375, 376, 377, 378}, orc[5] = {370, 371, 372, 373, 374};
    if (is_portal(m)) {
        if (race_of(m)) pcm_picture(PC_REZ, 28, PC_REZ, 27);
        else pcm_picture(PC_REZ, 30, PC_REZ, 32);
        return;
    }
    int n = number_of(m), act = n <= 4 ? 0 : n <= 7 ? 1 : n <= 10 ? 2 : 3;
    if (race_of(m)) pcm_picture(PC_MAIN, orc[act], PC_MAIN, 368);
    else pcm_picture(PC_MAIN, human[act], PC_MAIN, 367);
}

/* ---- the game ---- */

static void enter(int s) {
    state = s, dialog = D_NONE;
    pcm_refresh();
}

static int start_game(void) {
    speech_stop();
    pcm_forget();
    if (campaign) {
        if (w2_host_game(1, map_of(mission), 0, 0)) return -1;
    } else {
        w2_host_custom(custom_opp, custom_units, custom_era - 1);
        if (w2_host_game(0, FIRST_CUSTOM + (unsigned)custom_map, custom_race == 0 ? 2 : custom_race - 1, custom_res))
            return -1;
    }
    if (pc_game_begin()) return -1;
    saved_score = campaign_score, in_game = 1, result = 0;
    uint8_t speed = (uint8_t)w2_set_game_speed;
    w2_host_send(39, &speed, 1); /* PK_SET_SPEED */
    song(W2_SONG_GAME, w2_side[w2_local_slot] & 1);
    enter(S_GAME);
    return 0;
}

static void main_menu(void) {
    speech_stop();
    in_game = 0;
    pcm_style(0);
    song(W2_SONG_TITLE, rand() % 7);
    enter(S_MAIN);
}

static void briefing(int m) {
    campaign = 1, mission = m;
    if (number_of(m) == 1) campaign_score = 0;
    scroll = 0, scroll_wait = 240, brief_lines = 0;
    speech_first = speech_entry(m), speech_parts = speech_count[m];
    speech_play(0);
    pcm_style(race_of(m));
    song(W2_SONG_BRIEFING, race_of(m));
    enter(S_BRIEF);
}

/* ---- an act's title: before the first briefing of each act ---- */

/* the frames of the title: on black, the map coming up, then the title on the map, then the
 * briefing by itself */
#define ACT_DARK 60
#define ACT_FADE 40
#define ACT_WHITE 180
#define ACT_END 400
#define ACT_PICTURES 19        /* REZDAT: human act I, orc act I, human act II, ... */
#define ACT_PORTAL_PICTURES 96 /* the same for the expansion */
#define ACT_PALETTE 17
#define ACT_TITLES 62          /* STRDAT: per act its number and name; Tides human, orc; Portal orc, human */
#define ACT_SOUND 433          /* MAINDAT: the human fanfare, the orc's next */
static int act_mission, act_time;

/* the act of a mission: the Tides acts start at missions 1, 5, 8, 12, the expansion's every three */
static int act_of(int m) {
    int n = number_of(m);
    return is_portal(m) ? (n - 1) / 3 : n <= 4 ? 0 : n <= 7 ? 1 : n <= 11 ? 2 : 3;
}
static int opens_act(int m) { return number_of(m) == 1 || act_of(m) != act_of(m - 2); }

static void next_mission(int m) {
    if (!opens_act(m)) {
        briefing(m);
        return;
    }
    act_mission = m, act_time = 0;
    speech_stop();
    uint32_t n;
    uint8_t *d = pc_dat_load(PC_MAIN, ACT_SOUND + (unsigned)race_of(m), &n);
    const uint8_t *data;
    int len, rate, bits;
    if (d && !pc_wav_data(d, n, &data, &len, &rate, &bits) && bits == 8)
        speech = d, w2_sound_play_pcm8(data, len, (unsigned)(rate * 4096 / 44100));
    else
        free(d);
    pcm_style(race_of(m));
    song(W2_SONG_NONE, race_of(m));
    enter(S_ACT);
}

static void screen_act(void) {
    int m = act_mission, a = act_of(m), r = race_of(m), dark = act_time < ACT_DARK, white = act_time >= ACT_WHITE;
    unsigned picture = (unsigned)((is_portal(m) ? ACT_PORTAL_PICTURES : ACT_PICTURES) + 2 * a + r);
    int k = (is_portal(m) ? (r ? 16 : 24) : (r ? 8 : 0)) + 2 * a;
    pcm_note((uint32_t)dark), pcm_note((uint32_t)white);
    pcm_picture(PC_REZ, picture, PC_REZ, ACT_PALETTE);
    if (dark && pcm_drawing()) pc_fill(0, 0, PC_W, PC_H, pc_nearest(0, 0, 0));
    if (dark || white) {
        int ink = dark ? PC_INK_RED : PC_INK_WHITE;
        pcm_text(PC_FONT_LARGE, 320, 173, pcm_string(0, ACT_TITLES, k), ink, 1);
        pcm_text(PC_FONT_HUGE, 320, 215, pcm_string(0, ACT_TITLES, k + 1), ink, 1);
    }
    if (pcm_button(1, 455, 440, PCM_MEDIUM, str_or(0, 22, 1, "Continue"), 1) || pcm_button(2, -500, -500, PCM_SMALL, "\x0d", 1) ||
        pcm_button(3, -500, -500, PCM_SMALL, "\x10", 1) || act_time >= ACT_END)
        briefing(m);
}

/* ---- saved games ---- */

typedef struct saved_pc {
    int campaign, mission, custom_map, custom_race, custom_res, custom_opp, custom_era, custom_units, vx, vy;
    uint32_t campaign_score, saved_score;
} saved_pc;

static void slot_path(int k, char *path, size_t n) {
    snprintf(path, n, "%s/W2PC%d.SAV", getenv("W2_SAVES") ? getenv("W2_SAVES") : "saves", k);
}

static void read_titles(void) {
    for (int k = 0; k < SAVES; k++) {
        char path[256];
        slot_path(k, path, sizeof path);
        if (w2_save_title(path, slot_title[k]) || w2_save_check(path, sizeof(saved_pc))) slot_title[k][0] = 0;
    }
}

static int save_to(int k) {
    char path[256];
    saved_pc s;
    memset(&s, 0, sizeof s);
    s.campaign = campaign, s.mission = mission, s.custom_map = custom_map, s.custom_race = custom_race;
    s.custom_res = custom_res, s.custom_opp = custom_opp, s.custom_era = custom_era, s.custom_units = custom_units;
    pc_game_view(&s.vx, &s.vy);
    s.campaign_score = campaign_score, s.saved_score = saved_score;
    slot_path(k, path, sizeof path);
    return w2_save_write(path, save_name[0] ? save_name : "Game", &s, sizeof s);
}

static int load_from(int k) {
    char path[256];
    saved_pc s;
    slot_path(k, path, sizeof path);
    if (w2_save_read(path, &s, sizeof s)) return -1;
    campaign = s.campaign, mission = s.mission, custom_map = s.custom_map, custom_race = s.custom_race;
    custom_res = s.custom_res, custom_opp = s.custom_opp, custom_era = s.custom_era, custom_units = s.custom_units;
    campaign_score = s.campaign_score, saved_score = s.saved_score;
    speech_stop();
    pcm_forget();
    if (pc_game_begin()) return -1;
    pc_game_set_view(s.vx, s.vy);
    pc_minimap_reset();
    w2_mask_counter = 1;
    in_game = 1, result = 0;
    song(W2_SONG_GAME, w2_side[w2_local_slot] & 1);
    enter(S_GAME);
    return 0;
}

/* ---- the screens ---- */

static void screen_title(void) { pcm_picture(PC_MAIN, 299, PC_MAIN, 300); }

static void version(void) {
#ifdef W2_VERSION
    pcm_text(PC_FONT_SMALL, 8, PC_H - 12, "FRANK War2 " W2_VERSION, PC_INK_GREY, 0);
#endif
}

static void screen_main(void) {
    pcm_picture(PC_REZ, 13, PC_REZ, 14);
    int x = 208, y = 240;
    if (pcm_button(1, x, y, PCM_LARGE, str_or(0, 4, 1, "sSingle Player Game"), 1)) state = S_SINGLE, pcm_refresh();
    pcm_button(2, x, y + 36, PCM_LARGE, str_or(0, 4, 2, "mMulti Player Game"), 0);
    pcm_button(3, x, y + 72, PCM_LARGE, str_or(0, 4, 3, "rReplay Introduction"), 0);
    if (pcm_button(4, x, y + 108, PCM_LARGE, str_or(0, 4, 4, "cShow Credits"), 1)) scroll = 0, enter(S_CREDITS);
    if (pcm_button(5, x, y + 144, PCM_LARGE, str_or(0, 4, 5, "xExit Program"), 1)) quit_now = 1;
    version();
}

static void screen_single(void) {
    pcm_picture(PC_REZ, 13, PC_REZ, 14);
    int x = 208, y = 240;
    if (pcm_button(1, x, y, PCM_LARGE, str_or(1, 47, 1, "nNew Campaign"), 1)) enter(S_CAMPAIGN);
    if (pcm_button(2, x, y + 36, PCM_LARGE, str_or(1, 47, 2, "lLoad Game"), 1)) read_titles(), enter(S_LOAD_MAIN);
    if (pcm_button(3, x, y + 72, PCM_LARGE, str_or(1, 47, 3, "cCustom Scenario"), 1)) enter(S_CUSTOM);
    if (pcm_button(4, x, y + 108, PCM_LARGE, str_or(1, 47, 4, "pPrevious Menu"), 1) ||
        pcm_button(9, -500, -500, PCM_SMALL, "\x10", 1))
        main_menu();
}

static void screen_campaign(void) {
    pcm_picture(PC_REZ, 13, PC_REZ, 14);
    int x = 208, y = 160;
    pcm_text(PC_FONT_MEDIUM, 320, y, str_or(0, 6, 1, "Tides of Darkness"), PC_INK_YELLOW, 1);
    if (pcm_button(1, x, y + 24, PCM_LARGE, str_or(0, 6, 2, "oOrc Campaign"), 1)) next_mission(1);
    if (pcm_button(2, x, y + 60, PCM_LARGE, str_or(0, 6, 3, "hHuman Campaign"), 1)) next_mission(0);
    pcm_text(PC_FONT_MEDIUM, 320, y + 110, str_or(0, 6, 4, "Beyond the Dark Portal"), PC_INK_YELLOW, 1);
    if (pcm_button(3, x, y + 134, PCM_LARGE, str_or(0, 6, 5, "rOrc Campaign"), 1)) next_mission(29);
    if (pcm_button(4, x, y + 170, PCM_LARGE, str_or(0, 6, 6, "uHuman Campaign"), 1)) next_mission(28);
    if (pcm_button(5, x, y + 230, PCM_LARGE, str_or(0, 6, 7, "pPrevious Menu"), 1) ||
        pcm_button(9, -500, -500, PCM_SMALL, "\x10", 1))
        enter(S_SINGLE);
}

/* the saved games: a list of slots; picks one (save: then the name) */
static int slot_list(int x, int y, int saving) {
    int picked = -1;
    for (int k = 0; k < SAVES; k++) {
        char label[48];
        snprintf(label, sizeof label, " %d. %s", k + 1, slot_title[k][0] ? slot_title[k] : saving ? "(empty)" : "-");
        int enabled = saving || slot_title[k][0];
        if (pcm_button(10 + k, x, y + 30 * k, PCM_WIDE + 0, label, enabled)) picked = k;
        if (save_slot == k) pcm_text(PC_FONT_GAME, x - 14, y + 30 * k + 7, ">", PC_INK_WHITE, 0);
    }
    return picked;
}

static void screen_load_main(void) {
    pcm_picture(PC_REZ, 15, PC_REZ, 16);
    pcm_text(PC_FONT_LARGE, 320, 40, str_or(0, 27, 3, "Load Game"), PC_INK_YELLOW, 1);
    int k = slot_list(238, 100, 0);
    if (k >= 0 && load_from(k)) main_menu();
    if (pcm_button(30, 268, 420, PCM_MEDIUM, str_or(0, 27, 2, "cCancel"), 1) || pcm_button(31, -500, -500, PCM_SMALL, "\x10", 1))
        enter(S_SINGLE);
}

/* the custom scenarios' names, read once from the maps' headers */
static char custom_names[CUSTOM_MAPS][33];
static int custom_named;

static void name_customs(void) {
    if (custom_named) return;
    for (int i = 0; i < CUSTOM_MAPS; i++) {
        uint8_t h[128];
        size_t n = w2_arc_read(FIRST_CUSTOM + (unsigned)i, 0, h, sizeof h);
        snprintf(custom_names[i], sizeof custom_names[i], "Map %d", i + 1);
        for (size_t at = 0; at + 8 <= n;) {
            uint32_t len = h[at + 4] | h[at + 5] << 8 | h[at + 6] << 16 | (uint32_t)h[at + 7] << 24;
            if (!memcmp(h + at, "DESC", 4) && at + 8 + 32 <= n) {
                memcpy(custom_names[i], h + at + 8, 32), custom_names[i][32] = 0;
                break;
            }
            at += 8 + len;
        }
    }
    custom_named = 1;
}

static void screen_custom(void) {
    static const char *const races[3] = {"Map Default", "Human", "Orc"};
    static const char *const res[4] = {"Map Default", "Low", "Medium", "High"};
    static const char *const eras[5] = {"Map Default", "Forest", "Winter", "Wasteland", "Swamp"};
    static const char *const units[2] = {"Map Default", "One Peasant Only"};
    char opp[16];
    name_customs();
    pcm_picture(PC_REZ, 15, PC_REZ, 16);
    pcm_text(PC_FONT_LARGE, 320, 30, str_or(1, 0, 4, "Custom Game Setup"), PC_INK_YELLOW, 1);
    int x = 150, w = 340, y = 100;
    pcm_text(PC_FONT_GAME, x - 8, y + 4, str_or(1, 0, 10, "Scenario:"), PC_INK_YELLOW, -1);
    pcm_choice(1, x, y, w, custom_names[custom_map], &custom_map, CUSTOM_MAPS);
    pcm_text(PC_FONT_GAME, x - 8, y + 44, str_or(1, 0, 5, "Your Race:"), PC_INK_YELLOW, -1);
    pcm_choice(3, x, y + 40, w, races[custom_race], &custom_race, 3);
    pcm_text(PC_FONT_GAME, x - 8, y + 84, str_or(1, 0, 7, "Resources:"), PC_INK_YELLOW, -1);
    pcm_choice(5, x, y + 80, w, res[custom_res], &custom_res, 4);
    snprintf(opp, sizeof opp, custom_opp ? "%d" : "Map Default", custom_opp);
    pcm_text(PC_FONT_GAME, x - 8, y + 124, str_or(1, 0, 6, "Opponents:"), PC_INK_YELLOW, -1);
    pcm_choice(7, x, y + 120, w, opp, &custom_opp, 8);
    pcm_text(PC_FONT_GAME, x - 8, y + 164, str_or(1, 0, 8, "Map Tileset:"), PC_INK_YELLOW, -1);
    pcm_choice(9, x, y + 160, w, eras[custom_era], &custom_era, 5);
    pcm_text(PC_FONT_GAME, x - 8, y + 204, str_or(1, 0, 9, "Units:"), PC_INK_YELLOW, -1);
    pcm_choice(11, x, y + 200, w, units[custom_units], &custom_units, 2);
    if (pcm_button(20, 140, 400, PCM_WIDE, str_or(1, 0, 1, "sStart Game"), 1)) {
        campaign = 0;
        if (start_game()) main_menu();
    }
    if (pcm_button(21, 336, 400, PCM_WIDE, str_or(1, 0, 3, "cCancel Game"), 1) || pcm_button(22, -500, -500, PCM_SMALL, "\x10", 1))
        enter(S_SINGLE);
}

static void screen_brief(void) {
    int m = mission;
    brief_picture(m);
    const char *title = pcm_string(0, 54, 59 + m);
    pcm_text(PC_FONT_LARGE, 320, 14, title, PC_INK_YELLOW, 1);
    const char *text = pcm_string(0, is_portal(m) ? 99u + (unsigned)(m - 28) : 65u + (unsigned)m, 0);
    brief_lines = pcm_wrapped(PC_FONT_MEDIUM, 64, 70, 300, text, PC_INK_YELLOW, scroll, 12);
    pcm_text(PC_FONT_MEDIUM, 384, 308, str_or(0, race_of(m) ? 56 : 55, 2, "Objectives:"), PC_INK_WHITE, 0);
    pcm_wrapped(PC_FONT_GAME, 384, 330, 232, pcm_string(0, 54, m), PC_INK_YELLOW, 0, 6);
    if (pcm_button(1, 516, 446, PCM_MEDIUM, str_or(0, race_of(m) ? 56 : 55, 1, "Continue"), 1) ||
        pcm_button(2, -500, -500, PCM_SMALL, "\x10", 1) || pcm_button(3, -500, -500, PCM_SMALL, "c", 1)) {
        if (start_game()) main_menu();
    }
}

/* ---- the game's menu ---- */

static void dialog_menu(void) {
    pcm_dialog(PCM_DLG_TALL, 400, 240);
    pcm_text(PC_FONT_MEDIUM, 400, 108, str_or(0, 7, 8, "Game Menu"), PC_INK_YELLOW, 1);
    int x = 288, y = 136;
    if (pcm_button(1, x, y, PCM_LARGE, str_or(0, 7, 2, "\x1eSave (F11)"), 1)) read_titles(), save_slot = -1, dialog = D_SAVE;
    if (pcm_button(2, x, y + 34, PCM_LARGE, str_or(0, 7, 3, "\x1fLoad (F12)"), 1)) read_titles(), dialog = D_LOAD;
    if (pcm_button(3, x, y + 68, PCM_LARGE, str_or(0, 7, 4, "\x18Options (F5)"), 1)) dialog = D_OPTIONS;
    if (pcm_button(4, x, y + 102, PCM_LARGE, str_or(0, 7, 6, "oScenario Objectives"), 1)) dialog = D_OBJECTIVES;
    if (pcm_button(5, x, y + 136, PCM_LARGE, str_or(0, 7, 7, "eEnd Scenario"), 1)) dialog = D_END;
    if (pcm_button(6, x, y + 190, PCM_LARGE, str_or(0, 7, 1, "\x10Return to Game (Esc)"), 1)) dialog = D_NONE;
}

static void dialog_end(void) {
    pcm_dialog(PCM_DLG_TALL, 400, 240);
    pcm_text(PC_FONT_MEDIUM, 400, 108, str_or(0, 9, 8, "End Scenario"), PC_INK_YELLOW, 1);
    int x = 288, y = 136;
    if (pcm_button(1, x, y, PCM_LARGE, str_or(0, 9, 2, "rRestart Scenario"), 1)) confirm = C_RESTART, dialog = D_CONFIRM;
    if (pcm_button(2, x, y + 34, PCM_LARGE, str_or(0, 9, 5, "sSurrender"), 1)) confirm = C_SURRENDER, dialog = D_CONFIRM;
    if (pcm_button(3, x, y + 68, PCM_LARGE, str_or(0, 9, 6, "qQuit to Menu"), 1)) confirm = C_QUIT, dialog = D_CONFIRM;
    if (pcm_button(4, x, y + 102, PCM_LARGE, str_or(0, 9, 7, "xExit Program"), 1)) confirm = C_EXIT, dialog = D_CONFIRM;
    if (pcm_button(5, x, y + 190, PCM_LARGE, str_or(0, 9, 1, "\x10Previous (Esc)"), 1)) dialog = D_MENU;
}

static void dialog_confirm(void) {
    static const uint8_t table[4] = {15, 18, 19, 14};
    unsigned t = table[confirm];
    pcm_dialog(PCM_DLG_LOW, 400, 240);
    pcm_text(PC_FONT_GAME, 400, 196, pcm_string(0, t, 3), PC_INK_YELLOW, 1);
    pcm_text(PC_FONT_GAME, 400, 212, pcm_string(0, t, 4), PC_INK_YELLOW, 1);
    pcm_text(PC_FONT_GAME, 400, 228, pcm_string(0, t, 5), PC_INK_YELLOW, 1);
    if (pcm_button(1, 270, 256, PCM_MEDIUM, pcm_string(0, t, 1), 1)) {
        dialog = D_NONE;
        if (confirm == C_RESTART && start_game()) main_menu();
        if (confirm == C_SURRENDER) result = -1, enter(S_RESULT);
        if (confirm == C_QUIT) main_menu();
        if (confirm == C_EXIT) quit_now = 1;
    }
    if (pcm_button(2, 424, 256, PCM_MEDIUM, str_or(0, t, 2, "\x10" "Cancel (Esc)"), 1)) dialog = D_END;
}

static void dialog_options(void) {
    pcm_dialog(PCM_DLG_TALL, 400, 240);
    pcm_text(PC_FONT_MEDIUM, 400, 108, str_or(0, 10, 5, "Game Options"), PC_INK_YELLOW, 1);
    int x = 288, y = 150;
    if (pcm_button(1, x, y, PCM_LARGE, str_or(0, 10, 2, "\x1aSound (F7)"), 1)) dialog = D_SOUND;
    if (pcm_button(2, x, y + 34, PCM_LARGE, str_or(0, 10, 3, "\x1bSpeeds (F8)"), 1)) dialog = D_SPEED;
    if (pcm_button(3, x, y + 176, PCM_LARGE, str_or(0, 10, 1, "\x10Previous (Esc)"), 1)) dialog = D_MENU;
}

static int sfx_level, music_level, speed_level;

static void dialog_sound(void) {
    pcm_dialog(PCM_DLG_BIG, 400, 240);
    pcm_text(PC_FONT_MEDIUM, 400, 78, str_or(0, 11, 7, "Sound Options"), PC_INK_YELLOW, 1);
    pcm_text(PC_FONT_GAME, 270, 112, str_or(0, 11, 9, "Digital Volume"), PC_INK_YELLOW, 0);
    if (pcm_slider(1, 290, 130, &sfx_level, 255)) w2_set_sfx = sfx_level * 0x3FFF / 255;
    pcm_text(PC_FONT_GAME, 270, 162, str_or(0, 11, 10, "CD Audio Volume"), PC_INK_YELLOW, 0);
    if (pcm_slider(2, 290, 180, &music_level, 255)) w2_set_music = music_level * 0x3000 / 255;
    pcm_check(3, 270, 220, str_or(0, 11, 4, "uUnit Speech On"), &w2_set_speech);
    pcm_check(4, 270, 246, str_or(0, 11, 5, "aUnit Acknowledgements On"), &w2_set_ack);
    pcm_check(5, 270, 272, str_or(0, 11, 6, "bBuilding Sounds On"), &w2_set_building);
    if (pcm_button(6, 347, 360, PCM_MEDIUM, str_or(0, 11, 1, "oOK"), 1) || pcm_button(7, -500, -500, PCM_SMALL, "\x10", 1))
        dialog = D_OPTIONS;
}

static void dialog_speed(void) {
    pcm_dialog(PCM_DLG_SQUARE, 400, 240);
    pcm_text(PC_FONT_MEDIUM, 400, 126, str_or(0, 13, 3, "Speed Settings"), PC_INK_YELLOW, 1);
    pcm_text(PC_FONT_GAME, 290, 170, str_or(0, 13, 4, "Game Speed"), PC_INK_YELLOW, 0);
    if (pcm_slider(1, 314, 190, &speed_level, 6)) w2_set_game_speed = speed_level;
    pcm_text(PC_FONT_SMALL, 296, 214, "slow", PC_INK_GREY, 0);
    pcm_text(PC_FONT_SMALL, 486, 214, "fast", PC_INK_GREY, -1);
    if (pcm_button(2, 347, 300, PCM_MEDIUM, str_or(0, 13, 1, "oOK"), 1) || pcm_button(3, -500, -500, PCM_SMALL, "\x10", 1))
        dialog = D_OPTIONS;
}

static void dialog_objectives(void) {
    pcm_dialog(PCM_DLG_TALL, 400, 240);
    pcm_text(PC_FONT_MEDIUM, 400, 108, str_or(0, 53, 2, "SCENARIO"), PC_INK_YELLOW, 1);
    pcm_text(PC_FONT_MEDIUM, 400, 126, str_or(0, 53, 3, "OBJECTIVES"), PC_INK_YELLOW, 1);
    pcm_wrapped(PC_FONT_GAME, 290, 156, 220, campaign ? pcm_string(0, 54, mission) : pcm_string(0, 54, 58), PC_INK_YELLOW,
                0, 10);
    if (pcm_button(1, 288, 326, PCM_LARGE, str_or(0, 53, 1, "\x10Previous (Esc)"), 1)) dialog = D_MENU;
}

static void dialog_slots(int saving) {
    pcm_dialog(PCM_DLG_BIG, 400, 240);
    pcm_text(PC_FONT_MEDIUM, 400, 72, saving ? str_or(0, 26, 4, "Save Game") : str_or(0, 27, 3, "Load Game"), PC_INK_YELLOW, 1);
    int k = slot_list(318, 92, saving);
    if (k >= 0 && !saving) {
        if (load_from(k)) main_menu();
        return;
    }
    if (k >= 0) {
        save_slot = k;
        snprintf(save_name, sizeof save_name, "%s", slot_title[k][0] ? slot_title[k] : "");
    }
    if (saving && save_slot >= 0) {
        char shown[40];
        snprintf(shown, sizeof shown, "%s_", save_name);
        pcm_text(PC_FONT_GAME, 318, 340, shown, PC_INK_WHITE, 0);
    }
    if (saving && pcm_button(40, 270, 372, PCM_SMALL, str_or(0, 26, 1, "sSave"), save_slot >= 0 && save_name[0])) {
        if (!save_to(save_slot)) dialog = D_NONE;
    }
    if (pcm_button(41, saving ? 450 : 360, 372, PCM_SMALL, str_or(0, saving ? 26 : 27, saving ? 3 : 2, "cCancel"), 1) ||
        pcm_button(42, -500, -500, PCM_SMALL, "\x10", 1))
        dialog = D_MENU;
}

/* the game, paused, drawn whole into the dialogs' back buffer */
static void game_under(void) {
    void (*wait)(void) = pc_before_view;
    pc_before_view = NULL;
    pc_hud_invalidate();
    pc_game_draw();
    pc_before_view = wait;
}

static void screen_menu(void) {
    switch (dialog) {
    case D_MENU: dialog_menu(); break;
    case D_END: dialog_end(); break;
    case D_CONFIRM: dialog_confirm(); break;
    case D_OPTIONS: dialog_options(); break;
    case D_SOUND: dialog_sound(); break;
    case D_SPEED: dialog_speed(); break;
    case D_OBJECTIVES: dialog_objectives(); break;
    case D_SAVE: dialog_slots(1); break;
    case D_LOAD: dialog_slots(0); break;
    }
}

/* the save name being typed: its keys are not the buttons' hotkeys */
static void type_name(pc_input *in) {
    if (dialog != D_SAVE || save_slot < 0 || !in->key || in->key == 27 || in->key == 13) return;
    size_t n = strlen(save_name);
    int k = in->key;
    if (k == 8 && n) save_name[n - 1] = 0;
    else if (n + 1 < sizeof save_name && ((k >= 'a' && k <= 'z') || (k >= '0' && k <= '9') || k == ' '))
        save_name[n] = (char)(in->shift && k >= 'a' && k <= 'z' ? k - 32 : k), save_name[n + 1] = 0;
    in->key = 0;
}

/* ---- the end of a game ---- */

static void screen_result(void) {
    int race = w2_side[w2_local_slot] & 1, won = result > 0;
    static const uint16_t pictures[2][2] = {{361, 359}, {362, 360}}; /* [race][won] */
    pcm_picture(PC_MAIN, pictures[race][won], PC_MAIN, pictures[race][won] + 4u);
    if (won) {
        pcm_text(PC_FONT_LARGE, 320, 380, pcm_string(0, 20, 3), PC_INK_YELLOW, 1);
        pcm_text(PC_FONT_MEDIUM, 320, 416, pcm_string(0, 20, 4), PC_INK_YELLOW, 1);
    } else {
        pcm_text(PC_FONT_LARGE, 320, 380, pcm_string(0, 21, 2), PC_INK_YELLOW, 1);
        pcm_text(PC_FONT_MEDIUM, 320, 416, pcm_string(0, 21, 3), PC_INK_YELLOW, 1);
    }
    if (pcm_button(1, 267, 446, PCM_MEDIUM, won ? str_or(0, 20, 1, "vVictory") : str_or(0, 21, 1, "oOK"), 1) ||
        pcm_button(2, -500, -500, PCM_SMALL, "\x10", 1) || pcm_button(3, -500, -500, PCM_SMALL, "\x0d", 1)) {
        int me = w2_local_slot;
        campaign_score += w2_player_score[me] + (won ? 500u : 0u);
        enter(S_STATS);
    }
}

static const uint32_t rank_at[19] = {2000,   5000,   8000,   18000,  28000,  40000,  55000,  70000,  85000, 105000,
                                     125000, 145000, 165000, 185000, 205000, 230000, 255000, 280000, 300000};

static void screen_stats(void) {
    int me = w2_local_slot, race = w2_side[me] & 1, won = result > 0;
    pcm_picture(PC_REZ, 94, PC_REZ, 93);
    char s[64];
    pcm_text(PC_FONT_GAME, 160, 24, str_or(0, 22, 2, "Outcome"), PC_INK_YELLOW, 1);
    pcm_text(PC_FONT_MEDIUM, 160, 40, won ? "Victory!" : "Defeat!", PC_INK_WHITE, 1);
    int r = 0;
    while (r < 19 && campaign_score >= rank_at[r]) r++;
    pcm_text(PC_FONT_GAME, 320, 24, str_or(0, 22, 3, "Rank"), PC_INK_YELLOW, 1);
    pcm_text(PC_FONT_MEDIUM, 320, 40, pcm_string(0, 59, 2 * r + race), PC_INK_WHITE, 1);
    snprintf(s, sizeof s, "%u", (unsigned)campaign_score);
    pcm_text(PC_FONT_GAME, 480, 24, str_or(0, 22, 4, "Score"), PC_INK_YELLOW, 1);
    pcm_text(PC_FONT_MEDIUM, 480, 40, s, PC_INK_WHITE, 1);
    /* the local player and up to two others: a bar each per count */
    int list[3], n = 0;
    list[n++] = me;
    for (int i = 0; i < 8 && n < 3; i++)
        if (i != me && (w2_owner_type[i] == OWNER_HUMAN || w2_owner_type[i] == OWNER_COMPUTER)) list[n++] = i;
    static const char *const fallback[7] = {"Units", "Buildings", "Gold", "Lumber", "Oil", "Kills", "Razings"};
    long v[3][7];
    for (int k = 0; k < n; k++) {
        int i = list[k];
        long row[7] = {w2_cnt_total_men[i] + w2_cnt_dead_men[i], w2_cnt_total_bldgs[i] + w2_cnt_dead_bldgs[i],
                       w2_gathered_gold[i], w2_gathered_lumber[i], w2_gathered_oil[i], w2_kills_men[i],
                       w2_kills_buildings[i]};
        memcpy(v[k], row, sizeof row);
    }
    for (int c = 0; c < 7; c++) {
        int y = 80 + 50 * c;
        long top = 1;
        for (int k = 0; k < n; k++) top = v[k][c] > top ? v[k][c] : top;
        pcm_text(PC_FONT_GAME, 150, y + 12, str_or(0, 22, 5 + c, fallback[c]), PC_INK_YELLOW, -1);
        for (int k = 0; k < n; k++) {
            int by = y + 13 * k, w = (int)(v[k][c] * 280 / top);
            pcm_note((uint32_t)v[k][c]);
            if (pcm_drawing()) {
                pc_fill(160, by, 282, 11, 0);
                static const uint8_t colour[8][3] = {{164, 0, 0},   {12, 72, 204}, {44, 180, 148}, {152, 72, 176},
                                                     {248, 140, 20}, {40, 40, 60},  {224, 224, 224}, {252, 252, 72}};
                const uint8_t *c = colour[list[k] & 7];
                if (w) pc_fill(161, by + 1, w, 9, pc_nearest(c[0], c[1], c[2]));
            }
            snprintf(s, sizeof s, "%ld", v[k][c]);
            pcm_text(PC_FONT_SMALL, 450, by + 2, s, PC_INK_WHITE, 0);
        }
    }
    if (pcm_button(1, 267, 446, PCM_MEDIUM, str_or(0, 22, 1, "Continue"), 1) || pcm_button(2, -500, -500, PCM_SMALL, "\x0d", 1) ||
        pcm_button(3, -500, -500, PCM_SMALL, "\x10", 1)) {
        in_game = 0;
        if (!campaign) main_menu();
        else if (!won) campaign_score = saved_score, briefing(mission);
        else if (last_mission(mission)) scroll = 0, song(W2_SONG_FINAL, race_of(mission)), enter(S_ENDING);
        else next_mission(mission + 2);
    }
}

static void screen_ending(void) {
    pcm_picture(PC_REZ, 29, PC_REZ, 31);
    int k = is_portal(mission) ? 2 + race_of(mission) : race_of(mission);
    pcm_wrapped(PC_FONT_MEDIUM, 60, 40, 300, pcm_string(0, 93, k), PC_INK_YELLOW, 0, 24);
    if (pcm_button(1, 516, 446, PCM_MEDIUM, "\x0d" "Continue", 1) || pcm_button(2, -500, -500, PCM_SMALL, "\x10", 1))
        main_menu();
}

static void screen_credits(void) {
    pcm_picture(PC_REZ, 15, PC_REZ, 16);
    const char *t = pcm_string(0, 58, 0);
    int lines = pcm_wrapped(PC_FONT_GAME, 120, 40, 400, t, PC_INK_YELLOW, scroll / 30, 26);
    pcm_note((uint32_t)(scroll / 30));
    if (lines > 0 && scroll / 30 >= lines) scroll = 0;
    if (pcm_button(1, 516, 446, PCM_MEDIUM, str_or(0, 57, 1, "\x0d" "Continue"), 1) || pcm_button(2, -500, -500, PCM_SMALL, "\x10", 1))
        main_menu();
}

/* testing: the running game ends now, won or lost */
void pc_flow_test_result(int won) {
    if (state != S_GAME) return;
    result = won ? 1 : -1;
    song(won ? W2_SONG_VICTORY : W2_SONG_DEFEAT, w2_side[w2_local_slot] & 1);
    enter(S_RESULT);
}

/* ---- the frame ---- */

int pc_flow_begin(void) {
    if (pcm_load()) return -1;
    sfx_level = w2_set_sfx * 255 / 0x3FFF, music_level = w2_set_music * 255 / 0x3000, speed_level = w2_set_game_speed;
    state = S_TITLE, title_left = TITLE_FRAMES;
    song(W2_SONG_TITLE, rand() % 7);
    pcm_refresh();
    return 0;
}

static void (*const screens[])(void);

/* the settings window over the screen it was opened from (that one drawn, never used) */
static void screen_settings(void) {
    if (pcm_drawing() && settings_from != S_GAME) screens[settings_from]();
    pc_settings_screen();
    if (pc_settings_closed()) {
        state = settings_from;
        pcm_refresh();
        if (state == S_GAME) pc_hud_invalidate();
    }
}

static void (*const screens[])(void) = {
    [S_SETTINGS] = screen_settings,
    [S_TITLE] = screen_title, [S_MAIN] = screen_main, [S_SINGLE] = screen_single, [S_CAMPAIGN] = screen_campaign,
    [S_LOAD_MAIN] = screen_load_main, [S_CUSTOM] = screen_custom, [S_BRIEF] = screen_brief, [S_MENU] = screen_menu,
    [S_RESULT] = screen_result, [S_STATS] = screen_stats, [S_ENDING] = screen_ending, [S_CREDITS] = screen_credits,
    [S_ACT] = screen_act,
};

int pc_flow_frame(const pc_input *in) {
    if (quit_now) return 0;
    /* F12: the settings window over any screen but the game's menu (F12 is Load there) */
    if (in->key == PC_KEY_F1 + 11 && state != S_MENU && state != S_SETTINGS) {
        settings_from = state;
        pc_settings_open(state == S_GAME ? 400 : 320);
        state = S_SETTINGS;
        pcm_refresh();
    }
    if (state == S_GAME) {
        pc_menu_cursor = -1;
        int r = pc_game_frame(in);
        if (r == PC_GAME_MENU) {
            pcm_style(w2_side[w2_local_slot] & 1);
            state = S_MENU, dialog = D_MENU;
            pcm_refresh();
        } else {
            pc_game_draw();
            if (r == PC_GAME_WON || r == PC_GAME_LOST) {
                result = r == PC_GAME_WON ? 1 : -1;
                song(r == PC_GAME_WON ? W2_SONG_VICTORY : W2_SONG_DEFEAT, w2_side[w2_local_slot] & 1);
                enter(S_RESULT);
            }
            return 1;
        }
    }
    if (state == S_TITLE && (--title_left <= 0 || in->left_down || in->key)) main_menu();
    if (state == S_BRIEF && speech && !w2_sound_busy_pcm() && speech_part + 1 < speech_parts) speech_play(speech_part + 1);
    if (state == S_CREDITS) scroll++;
    if (state == S_ACT) act_time++;
    if (state == S_BRIEF && --scroll_wait <= 0) { /* the briefing's text moves up a line at a time */
        scroll_wait = 120;
        if (brief_lines - scroll > 12) scroll++;
    }
    pc_input typed = *in;
    if (state == S_MENU) type_name(&typed);
    int was = state;
    pc_menu_cursor = pcm_cursor_race();
    pcm_frame(&typed, screens[state]);
    if (quit_now) return 0;
    if (state == S_GAME && was == S_SETTINGS) { /* the settings closed over the game */
        pc_menu_cursor = -1;
        return 1;
    }
    if (state == S_GAME) { /* a dialog closed: the game again */
        pc_menu_cursor = -1;
        pc_hud_invalidate();
        if (was == S_MENU) {
            uint8_t speed = (uint8_t)w2_set_game_speed;
            w2_host_send(39, &speed, 1); /* PK_SET_SPEED */
            w2_mask_counter = 1;
        }
        return 1;
    }
    if (state == S_MENU && dialog == D_NONE) {
        state = S_GAME, pc_menu_cursor = -1;
        pc_hud_invalidate();
        uint8_t speed = (uint8_t)w2_set_game_speed;
        w2_host_send(39, &speed, 1);
        return 1;
    }
    pcm_under(state == S_MENU || (state == S_SETTINGS && settings_from == S_GAME) ? game_under : NULL);
    pcm_draw(screens[state]);
    if (state == S_ACT && act_time >= ACT_DARK && act_time <= ACT_DARK + ACT_FADE)
        pcm_fade(256 * (act_time - ACT_DARK) / ACT_FADE); /* the map comes up out of the black */
    return 1;
}
