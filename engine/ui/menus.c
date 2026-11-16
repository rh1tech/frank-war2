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

/* frank-war2 engine front end: the PSX dialogs (the pause menu and its
 * sub-menus): items on the 40 x 30 cell grid, tiles, fixed-width text,
 * alerts, help, keyboard-and-mouse input. */
#include "menus.h"
#include "flow.h"
#include "savegame.h"
#include "archive.h"
#include "fog.h"
#include "hud.h"
#include "minimap.h"
#include "render.h"
#include "ui.h"
#include "voices.h"
#include "world.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define COLS 40
#define ROWS 30
#define PLANES 4
#define MAX_ITEMS 48
#define END 0xFFFFFFFFu
#define FILL 4
#define RED_FILL 33
#define KNOB 31
#define DARK 2
#define RED 3
#define WHITE 1
enum { F_BORDER = 1, F_BUTTON = 2, F_TEXT16 = 4, F_SLIDER = 8, F_SUBMENU = 16, F_TEXT_ITEM = 32, F_RADIO = 64,
       F_BOOLEAN = 128, F_LIST = 256, F_ENTRY = 512, F_LIST_SLIDER = 1024, F_RADIO_RESULT = 2048, F_CENTRE = 4096,
       F_STAYBACK = 8192, F_NO_VOWELS = 16384, F_NOT_SELECTABLE = 32768, F_NEXT = 1 << 17 };
#define SELECTABLE (F_BUTTON | F_SLIDER | F_BOOLEAN | F_ENTRY | F_LIST | F_LIST_SLIDER | F_TEXT_ITEM)
enum { R_NONE, R_SAVE, R_LOAD, R_PASSWORD, R_OPTIONS, R_END, R_SETTINGS, R_TIPS, R_SPEED, R_AUDIO, R_RESTART,
       R_SURRENDER, R_QUIT, R_YES, R_NO, R_NEXT, R_PREV,
       /* the front end's */
       R_NEW_GAME, R_LOAD_GAME, R_FRONT_OPTIONS, R_CAMPAIGN, R_CUSTOM, R_TIDES_ORC, R_TIDES_HUMAN, R_PORTAL_ORC,
       R_PORTAL_HUMAN, R_CUSTOM_SETTINGS, R_SELECT, R_BEGIN, R_RACE, R_RESOURCES, R_UNITS, R_OPPONENTS, R_TERRAIN,
       R_MAP, R_MAP_SIZE, R_CREDITS, R_FRONT_TIPS,
       /* the saved games' */
       R_SAVE_BUTTON, R_SAVE_NAME, R_LOAD_BUTTON, R_DELETE, R_SWAP, R_SAVE_SLOT };
/* the dialog sounds */
enum { SND_CLICK, SND_BUZZ, SND_CHIMES, SND_SOFT_CLICK, SND_HIT };
enum { V_NONE, V_FOG, V_MINIMAP_HIDDEN, V_CURSOR, V_SPEED, V_MUSIC, V_SFX, V_SPEECH, V_ACK, V_BUILDING, V_OBJECTIVES };

typedef struct item {
    uint32_t flags;
    int8_t tx, ty, bx1, by1, bx2, by2;
    int16_t text; /* STRAMER 4001 disc index, or -1: `lit` */
    const char *lit;
    uint8_t ret, var;
    int value; /* slider 0..256, boolean 0/1 */
} item;

#define T(f, tx, ty, s) {f, tx, ty, 0, 0, 0, 0, s, NULL, 0, 0, 0}
#define L(f, tx, ty, s) {f, tx, ty, 0, 0, 0, 0, -1, s, 0, 0, 0}
#define B(f, tx, ty, x1, y1, x2, y2, s, r) {f, tx, ty, x1, y1, x2, y2, s, NULL, r, 0, 0}
#define V(f, tx, ty, x1, y1, x2, y2, s, v) {f, tx, ty, x1, y1, x2, y2, s, NULL, 0, v, 0}
#define E {END, 0, 0, 0, 0, 0, 0, 0, NULL, 0, 0, 0}
#define BTN (F_BUTTON | F_BORDER | F_CENTRE)
#define HELP_LINE T(F_CENTRE, 0, 25, 492)

static char pause_word[9] = "        ";
static const item d_pause[] = {
    T(F_TEXT16 | F_CENTRE, 0, 3, 747),
    B(BTN, 0, 6, 7, 5, 30, 7, 563, R_SAVE),
    B(BTN, 0, 10, 7, 9, 30, 11, 564, R_LOAD),
    B(BTN | F_SUBMENU | F_STAYBACK, 0, 14, 7, 13, 30, 15, 485, 0),
    {F_ENTRY | F_TEXT16 | F_NO_VOWELS | F_BORDER | F_CENTRE, 0, 18, 5, 8, 32, 20, -1, pause_word, R_PASSWORD, 0, 0},
    E,
    B(BTN, 0, 18, 7, 17, 30, 19, 491, R_OPTIONS),
    B(BTN, 0, 22, 7, 21, 30, 23, 570, R_END),
    HELP_LINE,
    E};
static const item d_options[] = {
    T(F_TEXT16 | F_CENTRE, 0, 3, 491), B(BTN, 0, 11, 4, 10, 33, 12, 695, R_SETTINGS),
    B(BTN, 0, 15, 4, 14, 33, 16, 616, R_TIPS), HELP_LINE, E};
static const item d_settings[] = {
    T(F_TEXT16 | F_CENTRE, 0, 3, 695),
    B(BTN, 0, 8, 4, 7, 33, 9, 696, R_SPEED),
    B(BTN, 0, 12, 4, 11, 33, 13, 697, R_AUDIO),
    {F_CENTRE, 0, 16, 2, 0, 22, 0, 608, NULL, 0, 0, 0},
    V(F_BOOLEAN | F_BORDER | F_CENTRE, 0, 16, 23, 15, 35, 17, 604, V_FOG),
    {F_CENTRE, 0, 16, 23, 15, 35, 17, 605, NULL, 0, 0, 0},
    {F_CENTRE, 0, 20, 2, 0, 22, 0, 609, NULL, 0, 0, 0},
    V(F_BOOLEAN | F_BORDER | F_CENTRE, 0, 20, 23, 19, 35, 21, 610, V_MINIMAP_HIDDEN),
    {F_CENTRE, 0, 20, 21, 19, 33, 21, 611, NULL, 0, 0, 0},
    HELP_LINE,
    E};
static const item d_speed[] = {
    T(F_TEXT16 | F_CENTRE, 0, 3, 696),
    V(F_SLIDER | F_BORDER, 0, 0, 18, 8, 33, 10, -1, V_CURSOR),
    {F_CENTRE, 4, 9, 4, 0, 17, 0, 593, NULL, 0, 0, 0},
    L(0, 19, 9, "-"), L(0, 32, 9, "+"),
    V(F_SLIDER | F_BORDER, 0, 0, 18, 14, 33, 16, -1, V_SPEED),
    {F_CENTRE, 4, 15, 4, 0, 17, 0, 600, NULL, 0, 0, 0},
    L(0, 19, 15, "-"), L(0, 32, 15, "+"),
    HELP_LINE,
    E};
static const item d_audio[] = {
    T(F_TEXT16 | F_CENTRE, 0, 3, 697),
    V(F_SLIDER | F_BORDER, 0, 0, 18, 6, 33, 8, -1, V_MUSIC),
    T(0, 4, 7, 596), L(0, 19, 7, "-"), L(0, 32, 7, "+"),
    V(F_SLIDER | F_BORDER, 0, 0, 18, 10, 33, 12, -1, V_SFX),
    T(0, 4, 11, 599), L(0, 19, 11, "-"), L(0, 32, 11, "+"),
    T(0, 4, 14, 603), V(F_BOOLEAN | F_BORDER | F_CENTRE, 0, 14, 21, 13, 33, 15, 604, V_SPEECH),
    {F_CENTRE, 0, 14, 21, 13, 33, 15, 605, NULL, 0, 0, 0},
    T(0, 4, 17, 606), V(F_BOOLEAN | F_BORDER | F_CENTRE, 0, 17, 21, 16, 33, 18, 604, V_ACK),
    {F_CENTRE, 0, 17, 21, 16, 33, 18, 605, NULL, 0, 0, 0},
    T(0, 4, 20, 607), V(F_BOOLEAN | F_BORDER | F_CENTRE, 0, 20, 21, 19, 33, 21, 604, V_BUILDING),
    {F_CENTRE, 0, 20, 21, 19, 33, 21, 605, NULL, 0, 0, 0},
    HELP_LINE,
    E};
static const item d_end[] = {
    T(F_TEXT16 | F_CENTRE, 0, 3, 570), B(BTN, 0, 9, 4, 8, 33, 10, 613, R_RESTART),
    B(BTN, 0, 13, 4, 12, 33, 14, 614, R_SURRENDER), B(BTN, 0, 17, 4, 16, 33, 18, 615, R_QUIT), HELP_LINE, E};
static const item d_end_custom[] = {
    T(F_TEXT16 | F_CENTRE, 0, 3, 570), B(BTN, 0, 13, 4, 12, 33, 14, 614, R_SURRENDER),
    B(BTN, 0, 17, 4, 16, 33, 18, 615, R_QUIT), HELP_LINE, E};

static char tip_counter[12] = "  ?\?/?\?  ";
static const item d_tips[] = {
    T(F_TEXT16 | F_CENTRE, 0, 3, 567),
    B(BTN, 0, 19, 23, 18, 30, 20, 619, R_NEXT),
    {F_BORDER, 5, 19, 4, 18, 14, 20, -1, tip_counter, 0, 0, 0},
    {F_BORDER | F_LIST | F_NOT_SELECTABLE, 0, 0, 4, 7, 30, 17, -1, NULL, 0, 0, 0},
    {F_LIST_SLIDER | F_BORDER, 0, 0, 31, 7, 33, 20, -1, NULL, 0, 0, 0},
    B(BTN, 0, 19, 15, 18, 22, 20, 618, R_PREV),
    T(F_TEXT16 | F_CENTRE, 0, 5, 568),
    V(BTN | F_BOOLEAN, 0, 22, 4, 21, 33, 23, 620, V_OBJECTIVES),
    {F_CENTRE, 0, 22, 5, 0, 32, 0, 621, NULL, 0, 0, 0},
    HELP_LINE,
    E};

/* the list's lines and the hold text come from autobuild.c */
static char hold_text[16];
static const item d_auto[] = {
    {F_BORDER, 0, 0, 1, 0, 36, 2, -1, NULL, 0, 0, 0},
    {F_LIST | F_BORDER | F_CENTRE, 0, 0, 1, 3, 36, 10, -1, NULL, 0, 0, 0},
    L(0, 10, 1, hold_text),
    T(0, 3, 1, 623),
    T(0, 22, 1, 624),
    {F_BORDER, 0, 0, 1, 11, 36, 14, -1, NULL, 0, 0, 0},
    {F_CENTRE, 0, 12, 0, 0, 21, 0, 625, NULL, 0, 0, 0},
    {F_CENTRE, 0, 12, 16, 0, 36, 0, 759, NULL, 0, 0, 0},
    {F_CENTRE, 0, 13, 0, 0, 21, 0, 626, NULL, 0, 0, 0},
    {F_CENTRE, 0, 13, 16, 0, 36, 0, 628, NULL, 0, 0, 0},
    E};
static const char (*list_lines)[32];
static int list_n;

/* the front end's dialogs */
#define TI (F_TEXT_ITEM | F_CENTRE)
#define RADIO(y1, y2, ty, r) {F_TEXT_ITEM | F_RADIO | F_BORDER | F_CENTRE, 0, ty, 0, y1, 21, y2, 506, NULL, r, 0, 0}
#define CHOICE(ty, x1, x2, s) {TI, 0, ty, x1, 0, x2, 0, s, NULL, 0, 0, 0}
#define RESULT(y) {F_RADIO_RESULT, 19, y, 19, (y) - 1, 27, (y) + 1, -1, NULL, 0, 0, 0}
#define SUB(y, s) {BTN | F_SUBMENU | F_STAYBACK, 0, y, 4, (y) - 1, 17, (y) + 1, s, NULL, 0, 0, 0}
static char front_word[9] = "        ";
static char map_info[160] = "  ";
static const item f_main[] = {
    T(F_TEXT16 | F_CENTRE, 8, 6, 482),
    B(BTN, 0, 11, 4, 10, 33, 12, 551, R_NEW_GAME),
    B(BTN, 0, 15, 4, 14, 33, 16, 484, R_LOAD_GAME),
    B(BTN | F_SUBMENU | F_STAYBACK, 0, 19, 4, 18, 33, 20, 485, 0),
    {F_ENTRY | F_TEXT16 | F_NO_VOWELS | F_BORDER | F_CENTRE, 0, 21, 8, 11, 29, 23, -1, front_word, R_PASSWORD, 0, 0},
    E,
    B(BTN, 0, 23, 4, 22, 33, 24, 491, R_FRONT_OPTIONS),
    T(F_CENTRE, 0, 29, 492),
    E};
static const item f_new[] = {
    T(F_TEXT16 | F_CENTRE, 0, 6, 551), B(BTN, 0, 14, 4, 13, 33, 15, 483, R_CAMPAIGN),
    B(BTN, 0, 20, 4, 19, 33, 21, 489, R_CUSTOM), T(F_CENTRE, 0, 29, 492), E};
static const item f_campaign[] = {
    T(F_TEXT16 | F_CENTRE, 0, 4, 483), T(F_CENTRE, 11, 7, 552),
    B(BTN, 0, 10, 4, 9, 33, 11, 494, R_TIDES_ORC), B(BTN, 0, 13, 4, 12, 33, 14, 495, R_TIDES_HUMAN),
    T(F_CENTRE, 8, 18, 553),
    B(BTN, 0, 21, 4, 20, 33, 22, 494, R_PORTAL_ORC), B(BTN, 0, 24, 4, 23, 33, 25, 495, R_PORTAL_HUMAN),
    T(F_CENTRE, 0, 27, 492), E};
static const item f_custom[] = {
    T(F_TEXT16 | F_CENTRE, 0, 3, 487), T(F_TEXT16 | F_CENTRE, 0, 5, 488),
    B(BTN, 0, 10, 4, 9, 33, 11, 504, R_CUSTOM_SETTINGS), B(BTN, 0, 15, 4, 14, 33, 16, 532, R_SELECT),
    B(BTN, 0, 20, 4, 19, 33, 21, 531, R_BEGIN), T(F_CENTRE, 0, 25, 492), E};
static const item f_custom_settings[] = {
    T(F_TEXT16 | F_CENTRE, 0, 3, 504),
    RESULT(7), SUB(7, 505),
    RADIO(9, 15, 10, R_RACE), CHOICE(12, 0, 21, 507), CHOICE(14, 0, 20, 508), E,
    RESULT(11), SUB(11, 509),
    RADIO(13, 21, 14, R_RESOURCES), CHOICE(16, 0, 20, 511), CHOICE(18, 0, 20, 512), CHOICE(20, 0, 20, 513), E,
    RESULT(15), SUB(15, 514),
    RADIO(17, 21, 18, R_UNITS), CHOICE(20, 0, 21, 515), E,
    RESULT(19), SUB(19, 516),
    {F_TEXT_ITEM | F_RADIO | F_BORDER | F_CENTRE | F_NEXT, 0, 10, 0, 9, 21, 17, 506, NULL, R_OPPONENTS, 0, 0},
    {TI | F_NEXT, 0, 12, 1, 0, 20, 0, 517, NULL, 0, 0, 0}, {TI | F_NEXT, 0, 13, 1, 0, 7, 0, 518, NULL, 0, 0, 0},
    {TI | F_NEXT, 0, 13, 13, 0, 20, 0, 519, NULL, 0, 0, 0}, {TI | F_NEXT, 0, 14, 1, 0, 20, 0, 520, NULL, 0, 0, 0},
    {TI | F_NEXT, 0, 15, 1, 0, 7, 0, 521, NULL, 0, 0, 0}, {TI | F_NEXT, 0, 15, 13, 0, 20, 0, 522, NULL, 0, 0, 0},
    {TI | F_NEXT, 0, 16, 1, 0, 20, 0, 523, NULL, 0, 0, 0}, E,
    RESULT(23), SUB(23, 524),
    RADIO(11, 21, 12, R_TERRAIN), CHOICE(14, 0, 20, 525), CHOICE(16, 0, 20, 526), CHOICE(18, 0, 20, 527),
    CHOICE(20, 0, 20, 528), E,
    T(F_CENTRE, 0, 26, 492),
    E};
static const item f_select[] = {
    T(F_TEXT16 | F_CENTRE, 0, 2, 496), T(F_TEXT16 | F_CENTRE, 0, 5, 497),
    {F_LIST | F_BORDER, 0, 0, 6, 8, 28, 14, -1, NULL, R_MAP, 0, 0},
    {F_LIST_SLIDER | F_BORDER, 0, 0, 29, 8, 31, 14, -1, NULL, 0, 0, 0},
    {F_BORDER, 3, 16, 2, 15, 35, 20, -1, map_info, 0, 0, 0},
    {F_RADIO_RESULT, 20, 22, 0, 0, 0, 0, -1, NULL, 0, 0, 0},
    {BTN | F_SUBMENU | F_STAYBACK, 0, 22, 3, 21, 18, 23, 534, NULL, 0, 0, 0},
    {F_RADIO | F_BORDER | TI, 0, 15, 2, 14, 19, 20, 535, NULL, R_MAP_SIZE, 0, 0},
    {TI, 0, 16, 2, 0, 19, 0, -1, "32x32", 0, 0, 0}, {TI, 0, 17, 2, 0, 19, 0, -1, "64x64", 0, 0, 0},
    {TI, 0, 18, 2, 0, 19, 0, -1, "96x96", 0, 0, 0}, {TI, 0, 19, 2, 0, 19, 0, -1, "128x128", 0, 0, 0},
    E,
    T(F_CENTRE, 0, 25, 492),
    E};
static const item f_options[] = {
    T(F_TEXT16 | F_CENTRE, 0, 3, 491), B(BTN, 0, 8, 4, 7, 33, 9, 695, R_SETTINGS),
    B(BTN, 0, 13, 4, 12, 33, 14, 550, R_CREDITS), B(BTN, 0, 18, 4, 17, 33, 19, 555, R_FRONT_TIPS),
    T(F_CENTRE, 0, 25, 492), E};
static const item f_tips[] = {
    T(F_TEXT16 | F_CENTRE, 0, 3, 555),
    B(BTN, 0, 19, 23, 18, 30, 20, 619, R_NEXT),
    {F_BORDER, 5, 19, 4, 18, 14, 20, -1, tip_counter, 0, 0, 0},
    {F_BORDER | F_LIST | F_NOT_SELECTABLE, 0, 0, 4, 7, 30, 17, -1, NULL, 0, 0, 0},
    {F_LIST_SLIDER | F_BORDER, 0, 0, 31, 7, 33, 20, -1, NULL, 0, 0, 0},
    B(BTN, 0, 19, 15, 18, 22, 20, 618, R_PREV),
    L(F_TEXT16, 0, 5, " "),
    T(F_CENTRE, 0, 25, 492),
    E};


static char name_word[13] = "            ", slot_text[16] = "Slot 1", sel_text[24] = "                     ";
static const item d_save[] = {
    T(F_TEXT16 | F_CENTRE, 0, 3, 563),
    B(BTN, 10, 20, 6, 19, 17, 21, 503, R_SAVE_BUTTON),
    {F_SUBMENU | F_NOT_SELECTABLE, 0, 0, 0, 0, 0, 0, -1, NULL, 0, 0, 0},
    {F_ENTRY | F_TEXT16 | F_BORDER | F_CENTRE, 0, 21, 5, 11, 32, 23, -1, name_word, R_SAVE_NAME, 0, 0},
    E,
    {F_BORDER, 8, 7, 6, 6, 31, 8, -1, slot_text, 0, 0, 0},
    L(0, 15, 7, " "),
    {F_LIST | F_BORDER, 0, 0, 6, 9, 29, 15, -1, NULL, R_SAVE_SLOT, 0, 0},
    {F_LIST_SLIDER | F_BORDER, 0, 0, 30, 9, 31, 15, -1, NULL, 0, 0, 0},
    {F_BORDER, 7, 17, 6, 16, 31, 18, -1, sel_text, 0, 0, 0},
    B(BTN, 22, 20, 19, 19, 31, 21, 500, R_DELETE),
    B(BTN, 7, 23, 6, 22, 31, 24, 572, R_SWAP),
    T(F_CENTRE, 0, 26, 492),
    E};
static const item d_load[] = {
    T(F_TEXT16 | F_CENTRE, 0, 3, 564),
    B(BTN, 10, 20, 6, 19, 17, 21, 499, R_LOAD_BUTTON),
    B(BTN, 22, 20, 19, 19, 31, 21, 500, R_DELETE),
    B(BTN, 7, 23, 6, 22, 31, 24, 572, R_SWAP),
    {F_BORDER, 8, 7, 6, 6, 31, 8, -1, slot_text, 0, 0, 0},
    L(0, 15, 7, " "),
    {F_LIST | F_BORDER, 0, 0, 6, 9, 29, 15, -1, NULL, R_SAVE_SLOT, 0, 0},
    {F_LIST_SLIDER | F_BORDER, 0, 0, 30, 9, 31, 15, -1, NULL, 0, 0, 0},
    {F_BORDER, 7, 17, 6, 16, 31, 18, -1, sel_text, 0, 0, 0},
    T(F_CENTRE, 0, 26, 492),
    E};

static const struct { int id; const item *src; } sources[] = {
    {W2_DLG_SAVE, d_save}, {W2_DLG_LOAD, d_load},
    {W2_DLG_TIPS, d_tips}, {W2_DLG_AUTO, d_auto},
    {W2_DLG_FRONT_MAIN, f_main}, {W2_DLG_FRONT_NEW, f_new}, {W2_DLG_FRONT_CAMPAIGN, f_campaign},
    {W2_DLG_FRONT_CUSTOM, f_custom}, {W2_DLG_FRONT_CUSTOM_SETTINGS, f_custom_settings},
    {W2_DLG_FRONT_SELECT, f_select}, {W2_DLG_FRONT_OPTIONS, f_options}, {W2_DLG_FRONT_TIPS, f_tips},
    {W2_DLG_PAUSE, d_pause}, {W2_DLG_OPTIONS, d_options}, {W2_DLG_SETTINGS, d_settings}, {W2_DLG_SPEED, d_speed},
    {W2_DLG_AUDIO, d_audio}, {W2_DLG_END, d_end}, {W2_DLG_END_CUSTOM, d_end_custom}};
#define NSOURCES (int)(sizeof sources / sizeof *sources)
/* the help tables, in a game and in the front end */
static const uint8_t help_of[26] = {6, 9, 9, 9, 9, 10, 10, 9, 9, 9, 11, 9, 6, 10, 10, 9, 9, 12, 13, 12, 9, 9, 10, 10, 6, 6};
static const uint8_t front_help_of[26] = {0, 1, 1, 1, 1, 2, 2, 1, 1, 1, 3, 1, 6, 2, 2, 1, 1, 4, 5, 4, 1, 1, 2, 2, 0, 0};
static int front; /* the front end's dialogs are open */
static const uint8_t game_sound[5] = {56, 1, 76, 34, 17};

static void dsound(int kind) {
    if (front) w2_sound_play_entry(kind, 0x800);
    else w2_sound_play(game_sound[kind]);
}

/* the custom game's choices and the custom maps */
w2_front_choice w2_front;
#define CUSTOM_MAPS 96
#define CUSTOM_INFO 1280
static struct { char name[17], desc[33]; int w, h, players; } maps[CUSTOM_MAPS];
static int maps_loaded, map_size_choice, nshown, shown_map[CUSTOM_MAPS];

/* the settings; the front end reads them */
int w2_set_cursor_speed = 96, w2_set_game_speed = 6, w2_set_music = 0x1800, w2_set_sfx = 0x3FFF;
int w2_set_speech = 1, w2_set_ack = 1, w2_set_building = 1;

static item laid[NSOURCES][MAX_ITEMS];
/* the tip, the mode and the wrapped lines */
int w2_dialog_mission = -1;
static int tip = 1, objectives;
static char tip_lines[24][32];
static int ntip_lines;
static int laid_out;
static item alert[MAX_ITEMS];
static char alert_text[8][40];
static int alert_on, alert_kind, help_on;
static int16_t planes[PLANES][ROWS][COLS];
static w2_group tiles, font8, font16;
static int have_art;

/* the open dialog and its history */
static int current = -1, sub; /* sub: index of the open submenu item, or -1 */
static int lit = -1;
static int stack[8], stack_lit[8], depth;
static int pending; /* what the flow must do */

static const char *text_of(const item *it) { return it->text >= 0 ? w2_hud_string(it->text) : it->lit ? it->lit : ""; }

static int len_of(const item *it) { return (int)strlen(text_of(it)); }

/* ---- layout ---- */

/* the index of the dialog's final end mark (a sub-menu ends with its own mark first) */
static int count(const item *d) {
    int depth = 0, i = 0;
    for (;; i++) {
        if (d[i].flags == END) { /* (the mark has every flag bit set: tested first) */
            if (depth-- == 0) return i;
        } else if (d[i].flags & F_SUBMENU) {
            depth++;
        }
    }
}

static void layout(item *d) {
    const item *last = NULL;
    for (item *it = d; it < d + count(d); it++) {
        if (it->flags == END) continue;
        if (it->flags & F_BORDER) last = it;
        if (it->flags & F_CENTRE) {
            int bx1 = 0, bx2 = 38;
            if (it->bx1 || it->bx2) bx1 = it->bx1, bx2 = it->bx2, last = it;
            else if (last) bx1 = last->bx1, bx2 = last->bx2;
            int len = it->flags & F_TEXT16 ? len_of(it) : len_of(it) / 2;
            int off = (bx2 + 1 - bx1) / 2 - len;
            it->tx = (int8_t)(bx1 + (off < 0 ? 0 : off));
        }
    }
    int ymin = ROWS, n = count(d);
    for (item *it = d; it < d + n; it++) {
        if (it->flags == END) continue;
        if ((it->flags & F_BORDER) && it->by1 < ymin) ymin = it->by1;
        if ((it->text >= 0 || it->lit) && it->ty < ymin) ymin = it->ty;
    }
    for (item *it = d; it < d + n; it++) {
        if (it->flags == END) continue;
        if (it->flags & F_BORDER) it->bx1++, it->bx2++, it->by1 = (int8_t)(it->by1 - ymin + 4), it->by2 = (int8_t)(it->by2 - ymin + 4);
        it->tx++, it->ty = (int8_t)(it->ty - ymin + 4);
    }
}

static void lay_out_all(void) {
    for (int k = 0; k < NSOURCES; k++) {
        int n = count(sources[k].src);
        if (n + 1 > MAX_ITEMS) n = MAX_ITEMS - 1; /* (none is this long) */
        memcpy(laid[k], sources[k].src, sizeof(item) * (size_t)(n + 1));
        layout(laid[k]);
    }
    laid_out = 1;
}

static item *dialog_items(int id) {
    for (int k = 0; k < NSOURCES; k++)
        if (sources[k].id == id) return laid[k];
    return NULL;
}

/* ---- settings ---- */

static int read_setting(int v) {
    switch (v) {
    case V_FOG: return w2_fog_enabled != 0;
    case V_MINIMAP_HIDDEN: return !w2_minimap_shown;
    case V_CURSOR: return w2_set_cursor_speed * 256 / 192;
    case V_SPEED: return (w2_set_game_speed << 5) * 256 / 192;
    case V_MUSIC: return w2_set_music * 256 / 0x3000;
    case V_SFX: return w2_set_sfx * 256 / 0x3FFF;
    case V_SPEECH: return w2_set_speech;
    case V_ACK: return w2_set_ack;
    case V_BUILDING: return w2_set_building;
    case V_OBJECTIVES: return objectives;
    }
    return 0;
}

static void write_setting(int v, int value) {
    switch (v) {
    case V_FOG: w2_fog_enabled = (uint8_t)value; break;
    case V_MINIMAP_HIDDEN: w2_minimap_shown = !value; break;
    case V_CURSOR: w2_set_cursor_speed = value * 192 / 256; break;
    case V_SPEED: w2_set_game_speed = (value * 192 / 256) >> 5; break;
    case V_MUSIC: w2_set_music = value * 0x3000 / 256; break;
    case V_SFX: w2_set_sfx = value * 0x3FFF / 256; break;
    case V_SPEECH: w2_set_speech = value; break;
    case V_ACK: w2_set_ack = value; break;
    case V_BUILDING: w2_set_building = value; break;
    case V_OBJECTIVES: objectives = value; break;
    }
}

static void wrap24(const char *s) {
    ntip_lines = 0;
    while (*s && ntip_lines < 24) {
        while (*s == ' ' || *s == '\n') s++;
        if (!*s) break;
        int x = 0, last = -1;
        while (x < 24 && s[x] && s[x] != '\n') {
            if (s[x] == ' ') last = x;
            x++;
        }
        int len = (s[x] && s[x] != '\n' && last > 0) ? last : x;
        snprintf(tip_lines[ntip_lines++], 32, "%*s%.*s", (24 - len) / 2, "", len, s);
        s += len;
    }
}

static void make_tips(void) {
    if (tip < 1) tip = 36;
    if (tip > 36) tip = 1;
    if (objectives) {
        int pad = (9 - 9) / 2;
        snprintf(tip_counter, sizeof tip_counter, "%*s%s", pad, "", w2_hud_string(569));
        wrap24(w2_dialog_mission >= 0 ? w2_hud_table_string(4054, w2_dialog_mission) : w2_hud_table_string(4054, 66));
    } else {
        snprintf(tip_counter, sizeof tip_counter, "  ?\?/?\?  "); /* never filled in on the PSX */
        wrap24(w2_hud_table_string(4043, tip - 1));
    }
    item *d = dialog_items(W2_DLG_TIPS);
    if (d) d[4].value = 0;
    if ((d = dialog_items(W2_DLG_FRONT_TIPS))) d[4].value = 0;
}

/* ---- the password entry ---- */

static const char grid_short[] = "BCDFGHJKLMNPQRSTVWXYZ\xad\xae";
static const char grid_full[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_\xad\xae";
static const char *grid_of(const item *it) { return it->flags & F_NO_VOWELS ? grid_short : grid_full; }
static int grid_n(const item *it) { return (int)strlen(grid_of(it)); }
static char *word_of(const item *it) { return (char *)(uintptr_t)it->lit; } /* the entries' own buffers */
static int word_len_of(const item *it) { return (int)strcspn(word_of(it), " "); }
static const char *const passwords[4][14] = {
    {"HLLBRD", "MBSHTM", "HSTHSH", "TTCKNZ", "HTLBRD", "DNLGZ", "GRMBTL", "TYRHND", "BTTLTD", "PRSNRS", "BTRYLN",
     "BTTLTC", "SSLTNB", "GRTPRT"},
    {"ZLDR", "RDTHLL", "RCSTHS", "SSLTNH", "RCTLBR", "BDLNDS", "FLLFST", "RNSTNT", "RZNGFT", "DSTRCT", "DDRSSQ",
     "TMBFSR", "SGFDLR", "FLLFLR"},
    {"LLRSJR", "BTTLFR", "NCMRNT", "BYNDTH", "SHDWSS", "FLLFCH", "DTHWNG", "CSTFBN", "HRTFVL", "BTTLFH", "DNCFTH",
     "BTTRTS"},
    {"SLYRFT", "SKLLFG", "THNDRL", "RFTWKN", "DRGNSF", "NWSTRM", "SSFZRT", "SSLTNK", "DPTMBF", "LTRC", "YFDLRN",
     "DPDRKP"}};
static const int password_count[4] = {14, 14, 12, 12};
static const struct { const char *w; uint32_t bit; } cheat_words[] = {
    {"TGRLLY", 0x2000}, {"GLTTRNG", 0x20}, {"VLDZ", 0x1000}, {"VRYLTTL", 0x08}, {"DCKMT", 0x10},
    {"NSCRN", 0x01}, {"MKTS", 0x02}, {"TSGDDYTD", 0x04}, {"HTCHTXNS", 0x800}, {"NTTCLNS", 0x100},
    {"YPTFLWRM", 0x80}, {"THRCNBNL", 0x40}, {"NVRWNNR", 0x200}};
int w2_dialog_jump_map, w2_dialog_jump_race, w2_dialog_cheated, w2_dialog_film;

const char *w2_dialog_password(int m) { /* mission index m's password */
    int j = m < 28 ? (m & 1) : 2 + (m & 1), i = (m < 28 ? m : m - 28) >> 1;
    return i >= 0 && i < password_count[j] ? passwords[j][i] : "";
}

static void clear_word(const item *it) { memset(word_of(it), ' ', strlen(word_of(it))); }

static void save_named(const char *name);

static void submit(const item *it) {
    char w[16];
    snprintf(w, sizeof w, "%.*s", word_len_of(it), word_of(it));
    clear_word(it);
    if (it->ret == R_SAVE_NAME) return save_named(w);
    item *d = dialog_items(current);
    if (sub >= 0) d[sub].value = 0, lit = sub, sub = -1;
    if (!w2_dialog_custom)
        for (int j = 0; j < 4; j++)
            for (int i = 0; i < password_count[j]; i++)
                if (!strcmp(w, passwords[j][i])) {
                    w2_dialog_jump_map = (j < 2 ? 1046 : 1255) + 2 * i + (j & 1);
                    w2_dialog_jump_race = j & 1;
                    pending = W2_DLG_JUMP;
                    if (front) dsound(SND_CHIMES);
                    return;
                }
    static const char *const films[] = {"RCKHZM", "NRTHLN", "TDSFDR", "HTDVCT", "CLMX",   "RCTDVC", "RTNTZR",
                                        "HKHZMD", "QLTHLS", "TDPNNG", "HDPVCT", "RCDPVC", "DRNRTH", "HWRNTH",
                                        "HMSRFV", "BRNNGF", "RCGRTS", "PRLDTN", "DPPNNG"};
    for (int k = 0; front && k < (int)(sizeof films / sizeof *films); k++)
        if (!strcmp(w, films[k])) {
            w2_dialog_film = 6020 + k;
            pending = W2_DLG_FILM;
            return;
        }
    for (size_t k = 0; !front && k < sizeof cheat_words / sizeof *cheat_words; k++)
        if (!strcmp(w, cheat_words[k].w)) {
            uint32_t bits = w2_cheats ^ cheat_words[k].bit;
            uint8_t b[4] = {(uint8_t)bits, (uint8_t)(bits >> 8), (uint8_t)(bits >> 16), (uint8_t)(bits >> 24)};
            if (w2_ui_send) w2_ui_send(36, b, 4); /* PK_CHEAT */
            if (bits) w2_dialog_cheated = 1;
            dsound(SND_CHIMES);
            pending = W2_DLG_RESUME;
            return;
        }
    dsound(SND_BUZZ);
}

/* a character of the grid chosen (index), or a typed letter */
static void entry_char(const item *it, int c) {
    char *w = word_of(it);
    int n = word_len_of(it), cap = (int)strlen(w);
    if (c == (unsigned char)'\xae') return submit(it);
    if (c == (unsigned char)'\xad') {
        if (n) w[n - 1] = ' ', dsound(SND_CLICK);
        else dsound(SND_BUZZ);
        return;
    }
    if (n < cap) w[n] = (char)c, dsound(SND_CLICK);
    else dsound(SND_BUZZ);
}

static int row_step(const item *it) { return (it->bx2 - it->bx1 - 1) / 2; }

static int entry_at(const item *it, int x, int y) { /* the grid character under (x, y), or -1 */
    if (x < 8 * (it->bx1 + 1) || y < 8 * (it->by1 + 1)) return -1;
    int k = (x - 8 * (it->bx1 + 1)) / 16 + ((y - 8 * (it->by1 + 1)) / 16) * row_step(it);
    return k < grid_n(it) ? k : -1;
}

/* ---- the custom game ---- */

static void load_maps(void) {
    if (maps_loaded) return;
    uint8_t r[68];
    for (int i = 0; i < CUSTOM_MAPS; i++) {
        if (w2_arc_read(CUSTOM_INFO, 68u * (unsigned)i, r, sizeof r) != sizeof r) break;
        memcpy(maps[i].name, r, 16), memcpy(maps[i].desc, r + 16, 32);
        maps[i].w = r[48] | r[49] << 8, maps[i].h = r[50] | r[51] << 8, maps[i].players = 0;
        for (int s = 0; s < 16; s++)
            if (r[52 + s] == 0 || r[52 + s] == 1 || r[52 + s] == 4 || r[52 + s] == 5) maps[i].players++;
    }
    maps_loaded = 1;
}

static void filter_maps(void) {
    static const int size[5] = {0, 32, 64, 96, 128};
    nshown = 0;
    for (int i = 0; i < CUSTOM_MAPS; i++)
        if (!map_size_choice || maps[i].w == size[map_size_choice]) shown_map[nshown++] = i;
    item *d = dialog_items(W2_DLG_FRONT_SELECT);
    if (d) d[3].value = 0; /* the list's slider */
}

static void choose_map(int k) {
    if (k < 0 || k >= nshown) return;
    int m = shown_map[k];
    w2_front.map = m;
    snprintf(map_info, sizeof map_info, "%s: %s  %s: %dx%d\n%s: %d\n%s", w2_hud_string(762), maps[m].name,
             w2_hud_string(763), maps[m].w, maps[m].h, w2_hud_string(516), maps[m].players - 1, maps[m].desc);
}

static void reset_custom(void) {
    w2_front = (w2_front_choice){-1, 0, 0, 0, 0, 0};
    map_size_choice = 0;
    snprintf(map_info, sizeof map_info, "  ");
    for (int id = W2_DLG_FRONT_CUSTOM_SETTINGS; id <= W2_DLG_FRONT_SELECT; id++) {
        item *d = dialog_items(id);
        for (int i = 0, n = d ? count(d) : 0; i < n; i++)
            if (d[i].flags != END && (d[i].flags & F_RADIO)) d[i].value = 0;
    }
    filter_maps();
}

static void radio_chosen(int ret, int v) {
    switch (ret) {
    case R_RACE: w2_front.race = v; break;
    case R_RESOURCES: w2_front.resources = v; break;
    case R_UNITS: w2_front.units = v; break;
    case R_OPPONENTS: w2_front.opponents = v; break;
    case R_TERRAIN: w2_front.terrain = v; break;
    case R_MAP_SIZE: map_size_choice = v, filter_maps(); break;
    }
}

/* the radio list an item belongs to, and the item's number in it */
static int is_end(const item *it) { return it->flags == END; }

static item *radio_head(item *d, int i) {
    while (i > 0 && (is_end(&d[i]) || !(d[i].flags & F_RADIO))) i--;
    return &d[i];
}

static int radio_number(item *d, int i) {
    int k = 0;
    for (item *p = radio_head(d, i); p < &d[i]; p++)
        if (!is_end(p) && (p->flags & F_TEXT_ITEM)) k++;
    return k;
}

/* a radio result's text: item v of the next radio list */
static const item *radio_shown(const item *it) {
    const item *r = it + 1;
    for (int guard = 0; guard < MAX_ITEMS && (is_end(r) || !(r->flags & F_RADIO)); guard++) r++;
    if (is_end(r) || !(r->flags & F_RADIO)) return it;
    int k = 0;
    for (const item *p = r; !is_end(p); p++)
        if (p->flags & F_TEXT_ITEM) {
            if (k == r->value) return p;
            k++;
        }
    return r;
}

/* a selectable list's lines */
static int nslots;
static char titles[15][33];

static int list_count(const item *it) {
    if (it->flags & F_NOT_SELECTABLE) return ntip_lines;
    if (current == W2_DLG_AUTO) return list_n;
    if (current == W2_DLG_SAVE || current == W2_DLG_LOAD) return nslots;
    return nshown;
}

static const char *list_line(const item *it, int k) {
    if (it->flags & F_NOT_SELECTABLE) return tip_lines[k];
    if (current == W2_DLG_AUTO) return list_lines[k];
    if (current == W2_DLG_SAVE || current == W2_DLG_LOAD) return titles[k];
    return maps[shown_map[k]].name;
}

static int list_rows(const item *it) { return it->by2 - it->by1 - 1; }

static int list_from(const item *it) {
    int extra = list_count(it) - list_rows(it);
    int slider = !is_end(&it[1]) && (it[1].flags & F_LIST_SLIDER) ? it[1].value : 0;
    return extra > 0 ? extra * slider / 256 : 0;
}

/* ---- the emulated memory cards ---- */

#define CARD_FILES 15
static int card, slot_file[CARD_FILES], selected = -1, replace = -1;

static void card_path(int k, char *out, size_t size) {
    snprintf(out, size, "%s/CARD%d_%02d.W2S", getenv("W2_SAVES") ? getenv("W2_SAVES") : "saves", card + 1, k);
}

static void read_card(void) {
    char path[256];
    nslots = 0, selected = -1, memset(sel_text, ' ', sizeof sel_text - 3), sel_text[sizeof sel_text - 3] = 0;
    for (int k = 0; k < CARD_FILES; k++) {
        card_path(k, path, sizeof path);
        char title[33];
        if (w2_save_title(path, title)) continue;
        if (strlen(title) > 20) title[17] = 0, strcat(title, "...");
        snprintf(titles[nslots], sizeof titles[nslots], "%s", title);
        slot_file[nslots++] = k;
    }
    const char *s = w2_hud_string(742);
    snprintf(slot_text, sizeof slot_text, "%s", s);
    if (slot_text[0]) slot_text[strlen(slot_text) - 1] = (char)('1' + card);
}

static void select_slot(int k) {
    if (k < 0 || k >= nslots) return;
    if (k == selected) {
        selected = -1, memset(sel_text, ' ', sizeof sel_text - 3), sel_text[sizeof sel_text - 3] = 0;
    } else {
        selected = k;
        snprintf(sel_text, sizeof sel_text, "%s", titles[k]);
    }
}

/* ---- open, close ---- */

static item *items(void) { return alert_on ? alert : dialog_items(current); }

static int selectable(const item *it) { return (it->flags & SELECTABLE) && !(it->flags & F_NOT_SELECTABLE); }

/* the items of one level: the dialog's own (a sub-menu's items left out), or the open
 * sub-menu's (its stayback button left out); indices into d */
static int collect(item *d, int open_sub, int *out) {
    int n = 0;
    if (open_sub >= 0) {
        item *s = &d[open_sub];
        int i = (s->flags & F_STAYBACK) ? open_sub + 1 : open_sub;
        for (; d[i].flags != END; i++) out[n++] = i;
        return n;
    }
    for (int i = 0; d[i].flags != END; i++) {
        out[n++] = i;
        if (d[i].flags & F_SUBMENU) { /* skip its items */
            int j = i + 1;
            while (d[j].flags != END) j++;
            i = j;
        }
    }
    return n;
}

/* the open level: what the input works on */
static int open_level(int *out) { return alert_on ? collect(alert, -1, out) : collect(items(), sub, out); }

static void first_control(void) {
    int idx[MAX_ITEMS], n = open_level(idx);
    lit = -1;
    for (int k = 0; k < n; k++)
        if (selectable(&items()[idx[k]])) {
            lit = idx[k];
            return;
        }
}

static void open_dialog(int id) {
    current = id, sub = -1;
    item *d = dialog_items(id);
    for (int i = 0, n = count(d); i < n; i++)
        if (d[i].var) d[i].value = read_setting(d[i].var);
    first_control();
}

void w2_dialog_open(int id) {
    if (!laid_out) lay_out_all();
    front = 0, depth = 0, alert_on = help_on = 0, pending = W2_DLG_STAY;
    open_dialog(id);
    if (id != W2_DLG_AUTO) dsound(SND_CHIMES);
}

void w2_dialog_front_open(void) {
    if (!laid_out) lay_out_all();
    load_maps();
    front = 1, depth = 0, alert_on = help_on = 0, pending = W2_DLG_STAY;
    open_dialog(W2_DLG_FRONT_MAIN);
}

void w2_dialog_close(void) { current = -1, alert_on = 0; }

int w2_dialog_open_now(void) { return current >= 0; }

int w2_dialog_running(void) { return current == W2_DLG_AUTO; }

int w2_dialog_at_main(void) { return front && current == W2_DLG_FRONT_MAIN && sub < 0 && !alert_on; }

void w2_dialog_list(const char (*lines)[32], int n, int sel, int hold) {
    list_lines = lines, list_n = n;
    item *d = dialog_items(W2_DLG_AUTO);
    if (d) d[1].value = sel;
    snprintf(hold_text, sizeof hold_text, "%s", hold ? w2_hud_string(760) : "");
}

int w2_dialog_list_row(int x, int y) {
    item *d = dialog_items(W2_DLG_AUTO);
    if (!d) return -1;
    const item *it = &d[1];
    int row = y / 8 - (it->by1 + 1);
    if (x < 8 * it->bx1 || x >= 8 * (it->bx2 + 1) || row < 0 || row >= it->by2 - it->by1 - 1) return -1;
    return row;
}

static void go_to(int id) {
    if (depth < 8) stack[depth] = current, stack_lit[depth] = lit, depth++;
    open_dialog(id);
}

static void back(void) {
    if (sub >= 0) {
        item *d = dialog_items(current);
        d[sub].value = 0, lit = sub, sub = -1;
        dsound(SND_CLICK);
        return;
    }
    if (front && !depth) return; /* the main menu stays */
    if (current == W2_DLG_PAUSE || !depth) {
        pending = W2_DLG_RESUME;
        return;
    }
    depth--;
    open_dialog(stack[depth]);
    lit = stack_lit[depth];
    dsound(SND_CLICK);
}


static void open_alert(const char *text, int kind) {
    memset(alert, 0, sizeof alert);
    int n = 0, row = 1;
    const char *s = text;
    while (*s && n < 7) {
        while (*s == '\n' || *s == ' ') s++;
        if (!*s) break;
        int len = 0, end = 0;
        while (s[len] && s[len] != '\n' && len < 30) {
            if (s[len] == ' ') end = len;
            len++;
        }
        if (!s[len] || s[len] == '\n') end = len;
        if (!end) end = len;
        snprintf(alert_text[n], sizeof alert_text[n], "%.*s", end, s);
        alert[n + 1].flags = 0, alert[n + 1].text = -1, alert[n + 1].lit = alert_text[n];
        alert[n + 1].tx = (int8_t)((32 - end) / 2 + 1), alert[n + 1].ty = (int8_t)row++;
        n++, s += end;
    }
    int k = n + 1;
    if (kind == 0) { /* yes / no */
        row += 2;
        alert[k++] = (item){F_BUTTON | F_BORDER, 15 + 2, (int8_t)row, 15 + 1, (int8_t)(row - 1), 15 + 4, (int8_t)(row + 1), 693, NULL, R_NO, 0, 0};
        alert[k++] = (item){F_BUTTON | F_BORDER, 15 - 3, (int8_t)row, 15 - 4, (int8_t)(row - 1), 15, (int8_t)(row + 1), 694, NULL, R_YES, 0, 0};
        row += 2;
    } else { /* help */
        row += 3;
        alert[k] = (item){0, 0, (int8_t)row, 0, 0, 0, 0, kind == 2 ? 684 : 685, NULL, 0, 0, 0}; /* message, help */
        alert[k].tx = (int8_t)((34 - len_of(&alert[k])) / 2 + 1);
        k++, row++;
    }
    alert[0] = (item){F_BORDER, 0, 0, 0, 0, 33, (int8_t)row, -1, NULL, 0, 0, 0};
    alert[k].flags = END;
    /* centred both ways */
    int ox = (COLS - 34) / 2, oy = (ROWS - (row + 1)) / 2;
    for (int i = 0; i < k; i++) {
        alert[i].tx = (int8_t)(alert[i].tx + ox), alert[i].ty = (int8_t)(alert[i].ty + oy);
        if (alert[i].flags & F_BORDER)
            alert[i].bx1 = (int8_t)(alert[i].bx1 + ox), alert[i].bx2 = (int8_t)(alert[i].bx2 + ox),
            alert[i].by1 = (int8_t)(alert[i].by1 + oy), alert[i].by2 = (int8_t)(alert[i].by2 + oy);
    }
    alert_on = 1, alert_kind = kind, help_on = kind != 0;
    dsound(SND_CHIMES);
    lit = -1;
    if (kind == 0) lit = k - 1; /* Yes */
}

static int asked; /* the return an alert confirms */
int w2_dialog_custom;
char w2_dialog_load_path[256];

static void message(int a, int b) {
    char s[160];
    snprintf(s, sizeof s, b >= 0 ? "%s\n%s" : "%s", w2_hud_string(a), b >= 0 ? w2_hud_string(b) : "");
    open_alert(s, 2);
}

static void open_name_entry(void) {
    item *d = dialog_items(current);
    for (int i = 0; d && d[i].flags != END; i++)
        if (d[i].flags & F_SUBMENU) {
            d[i].value = 1, sub = i;
            first_control();
            return;
        }
}

static char pending_name[16];
static void do_save(void);

static void save_named(const char *name) {
    item *d = dialog_items(current);
    if (sub >= 0 && d) d[sub].value = 0, sub = -1, first_control();
    if (!name[0]) return;
    snprintf(pending_name, sizeof pending_name, "%s", name);
    if (!w2_hud_string(765)[0]) { /* the disc's strings have no such question */
        do_save();
        return;
    }
    char s[160], n[4];
    snprintf(s, sizeof s, "%s", w2_hud_string(765));
    snprintf(n, sizeof n, "%2d", (int)((w2_flow_save_size() + 32 + 8191) / 8192));
    char *z = strstr(s, "00");
    if (z) z[0] = n[0], z[1] = n[1];
    asked = R_SAVE_NAME;
    open_alert(s, 0);
}

static void do_save(void) {
    char path[256];
    int used[CARD_FILES] = {0}, k = 0;
    for (int i = 0; i < nslots; i++) used[slot_file[i]] = 1;
    if (replace >= 0 && replace < nslots) {
        card_path(slot_file[replace], path, sizeof path);
        remove(path), used[slot_file[replace]] = 0;
    }
    replace = -1;
    while (k < CARD_FILES && used[k]) k++;
    card_path(k, path, sizeof path);
    int ok = k < CARD_FILES && !w2_flow_save(path, pending_name);
    read_card();
    if (ok) message(660, -1);
    else message(659, 653);
}

static void card_action(int ret) {
    char path[256];
    switch (ret) {
    case R_SWAP: card ^= 1, read_card(); break;
    case R_SAVE_BUTTON:
        if (selected < 0) replace = -1, open_name_entry();
        else asked = R_SAVE_BUTTON, open_alert(w2_hud_string(716), 0);
        break;
    case R_LOAD_BUTTON:
        if (selected < 0) {
            dsound(SND_BUZZ);
            break;
        }
        card_path(slot_file[selected], path, sizeof path);
        if (w2_flow_check(path)) {
            message(707, 708);
            break;
        }
        snprintf(w2_dialog_load_path, sizeof w2_dialog_load_path, "%s", path);
        pending = W2_DLG_LOAD_GAME;
        break;
    case R_DELETE:
        if (selected < 0) dsound(SND_BUZZ);
        else asked = R_DELETE, open_alert(w2_hud_string(716), 0);
        break;
    }
}

/* Yes on a card alert */
static void card_yes(void) {
    char path[256];
    alert_on = 0;
    switch (asked) {
    case R_SAVE_BUTTON:
        replace = selected, select_slot(selected), open_name_entry();
        break;
    case R_SAVE_NAME: do_save(); break;
    case R_DELETE:
        card_path(slot_file[selected], path, sizeof path);
        if (remove(path)) message(709, -1);
        read_card();
        break;
    }
}

static void pressed(item *it) {
    if (it->flags & F_SUBMENU) {
        it->value ^= 1;
        if (it->value) {
            sub = (int)(it - items());
            dsound(SND_CHIMES);
            first_control();
        } else {
            back();
        }
        return;
    }
    if (it->flags & F_TEXT_ITEM) { /* a radio choice */
        item *d = items();
        int i = (int)(it - d);
        item *h = radio_head(d, i);
        h->value = radio_number(d, i);
        dsound(SND_CLICK);
        if (sub >= 0) d[sub].value = 0, lit = sub, sub = -1;
        radio_chosen(h->ret, h->value);
        return;
    }
    if ((it->flags & F_LIST) && it->ret == R_MAP) {
        dsound(SND_CLICK);
        choose_map(list_from(it) + it->value);
        return;
    }
    if ((it->flags & F_LIST) && it->ret == R_SAVE_SLOT) {
        dsound(SND_CLICK);
        select_slot(list_from(it) + it->value);
        return;
    }
    if (it->flags & F_BOOLEAN) {
        dsound(SND_CLICK);
        it->value ^= 1;
        write_setting(it->var, it->value);
        if (it->var == V_OBJECTIVES) make_tips();
        return;
    }
    if (it->flags & (F_SLIDER | F_LIST | F_LIST_SLIDER)) return;
    if (it->flags & F_ENTRY) return entry_char(it, (unsigned char)grid_of(it)[it->value]);
    dsound(SND_CLICK);
    switch (it->ret) {
    case R_OPTIONS: go_to(W2_DLG_OPTIONS); break;
    case R_END: go_to(w2_dialog_custom ? W2_DLG_END_CUSTOM : W2_DLG_END); break;
    case R_SETTINGS: go_to(W2_DLG_SETTINGS); break;
    case R_TIPS: go_to(W2_DLG_TIPS), make_tips(); break;
    case R_NEXT: if (!objectives) tip++, make_tips(); break;
    case R_PREV: if (!objectives) tip--, make_tips(); break;
    case R_SPEED: go_to(W2_DLG_SPEED); break;
    case R_AUDIO: go_to(W2_DLG_AUDIO); break;
    case R_RESTART: case R_SURRENDER: case R_QUIT:
        asked = it->ret;
        open_alert(w2_hud_string(651), 0);
        break;
    case R_YES:
        if (asked == R_SAVE_BUTTON || asked == R_SAVE_NAME || asked == R_DELETE) {
            card_yes();
            break;
        }
        alert_on = 0;
        pending = asked == R_RESTART ? W2_DLG_RESTART : asked == R_SURRENDER ? W2_DLG_SURRENDER : W2_DLG_QUIT;
        break;
    case R_NO: alert_on = 0, first_control(); break;
    case R_NEW_GAME: go_to(W2_DLG_FRONT_NEW); break;
    case R_LOAD_GAME: case R_LOAD: go_to(W2_DLG_LOAD), read_card(); break;
    case R_SAVE: go_to(W2_DLG_SAVE), read_card(); break;
    case R_SAVE_BUTTON: case R_LOAD_BUTTON: case R_DELETE: case R_SWAP: card_action(it->ret); break;
    case R_FRONT_OPTIONS: go_to(W2_DLG_FRONT_OPTIONS); break;
    case R_CAMPAIGN: go_to(W2_DLG_FRONT_CAMPAIGN); break;
    case R_CUSTOM: reset_custom(), go_to(W2_DLG_FRONT_CUSTOM); break;
    case R_TIDES_ORC: case R_TIDES_HUMAN: case R_PORTAL_ORC: case R_PORTAL_HUMAN: {
        int orc = it->ret == R_TIDES_ORC || it->ret == R_PORTAL_ORC;
        w2_dialog_jump_map = (it->ret <= R_TIDES_HUMAN ? 1046 : 1255) + orc, w2_dialog_jump_race = orc;
        pending = W2_DLG_CAMPAIGN;
        break;
    }
    case R_CUSTOM_SETTINGS: go_to(W2_DLG_FRONT_CUSTOM_SETTINGS); break;
    case R_SELECT: go_to(W2_DLG_FRONT_SELECT); break;
    case R_BEGIN: pending = W2_DLG_CUSTOM_GAME; break;
    case R_CREDITS: pending = W2_DLG_CREDITS; break;
    case R_FRONT_TIPS: go_to(W2_DLG_FRONT_TIPS), make_tips(); break;
    default: break;
    }
}

/* ---- input ---- */

static int boxed(const item *it) { return (it->flags & F_BORDER) && !(it->flags & F_TEXT_ITEM); }

static void span(const item *it, int *x1, int *y1, int *x2, int *y2) {
    if (boxed(it)) *x1 = it->bx1, *y1 = it->by1, *x2 = it->bx2 - 1, *y2 = it->by2 - 1;
    else *x1 = it->tx, *y1 = it->ty, *x2 = it->tx + len_of(it), *y2 = it->ty;
}

static void move(int dx, int dy) {
    item *d = items();
    int idx[MAX_ITEMS], n = open_level(idx);
    if (lit < 0) return first_control();
    item *cur = &d[lit], *best = NULL;
    if (cur->flags & F_ENTRY) {
        int v = cur->value + dx + dy * row_step(cur);
        cur->value = v < 0 ? 0 : v >= grid_n(cur) ? grid_n(cur) - 1 : v;
        dsound(SND_SOFT_CLICK);
        return;
    }
    if ((cur->flags & F_LIST) && dy) { /* Up / Down within the list first */
        if (dy > 0 && cur->value + 1 < list_rows(cur) && list_from(cur) + cur->value + 1 < list_count(cur)) {
            cur->value++, dsound(SND_SOFT_CLICK);
            return;
        }
        if (dy < 0 && cur->value > 0) {
            cur->value--, dsound(SND_SOFT_CLICK);
            return;
        }
    }
    if ((cur->flags & F_NEXT) && (dx || dy)) {
        item *to = cur + (dx > 0 || dy > 0 ? 1 : -1);
        if (to >= d && !is_end(to) && (to->flags & F_NEXT)) {
            lit = (int)(to - d);
            dsound(SND_SOFT_CLICK);
            return;
        }
    }
    if ((cur->flags & F_LIST_SLIDER) && dy) { /* the list's scroll bar takes Up / Down */
        int rows = list_rows(&cur[-1]), extra = list_count(&cur[-1]) - rows;
        if (extra > 0) {
            cur->value += dy * 256 / extra;
            cur->value = cur->value < 0 ? 0 : cur->value > 256 ? 256 : cur->value;
            return;
        }
    }
    if (cur->flags & F_SLIDER && dx) { /* a slider takes Left / Right */
        cur->value += 8 * dx;
        cur->value = cur->value < 0 ? 0 : cur->value > 256 ? 256 : cur->value;
        write_setting(cur->var, cur->value);
        return;
    }
    int ax1, ay1, ax2, ay2;
    span(cur, &ax1, &ay1, &ax2, &ay2);
    int amid = (ax1 + ax2) / 2;
    for (int k = 0; k < n; k++) {
        item *it = &d[idx[k]];
        if (it == cur || !selectable(it)) continue;
        int x1, y1, x2, y2, bx1 = 0, by1 = 0, bx2 = 0, by2 = 0;
        span(it, &x1, &y1, &x2, &y2);
        if (best) span(best, &bx1, &by1, &bx2, &by2);
        if (dx > 0 && (y1 == ay1 || y2 == ay2) && x1 >= ax2 && (!best || x1 < bx1)) best = it;
        else if (dx < 0 && (y1 == ay1 || y2 == ay2) && x2 <= ax1 && (!best || x2 > bx2)) best = it;
        else if (dy > 0 && y1 > ay2 &&
                 (!best || y1 < by1 || (y1 == by1 && abs((x1 + x2) / 2 - amid) < abs((bx1 + bx2) / 2 - amid))))
            best = it;
        else if (dy < 0 && y2 < ay1 &&
                 (!best || y2 > by2 || (y2 == by2 && abs((x1 + x2) / 2 - amid) < abs((bx1 + bx2) / 2 - amid))))
            best = it;
    }
    if (best) {
        lit = (int)(best - d);
        dsound(SND_SOFT_CLICK);
    } else if (dx && (cur->flags & F_BOOLEAN)) {
        pressed(cur);
    }
}

static int under(int x, int y) {
    int idx[MAX_ITEMS], n = open_level(idx);
    for (int k = 0; k < n; k++) {
        item *it = &items()[idx[k]];
        if (!selectable(it)) continue;
        int x1 = 8 * it->bx1, y1 = 8 * it->by1, x2 = 8 * it->bx2, y2 = 8 * it->by2;
        if (!boxed(it)) x1 = 8 * it->tx, y1 = 8 * it->ty, x2 = x1 + 8 * len_of(it), y2 = y1 + 8;
        if (!(x >= x1 && x <= x2 && y >= y1 && y <= y2)) continue;
        if ((it->flags & F_LIST) && current != W2_DLG_AUTO) { /* the row under the pointer */
            int row = (y - y1) / 8;
            if (row) row--;
            if (list_from(it) + row >= list_count(it)) continue;
            it->value = row;
        }
        return idx[k];
    }
    return -1;
}

int w2_dialog_frame(const w2_ui_input *in) {
    if (current < 0) return W2_DLG_NONE;
    static int last_mx = -1, last_my = -1;
    if (in->mx != last_mx || in->my != last_my) { /* the mouse highlights */
        int u = under(in->mx, in->my);
        if (u >= 0) lit = u;
        last_mx = in->mx, last_my = in->my;
    }
    item *e = (!alert_on && lit >= 0 && (items()[lit].flags & F_ENTRY)) ? &items()[lit] : NULL;
    if (e) { /* the keyboard types, the mouse picks */
        int k = entry_at(e, in->mx, in->my);
        if (k >= 0 && (in->mx != last_mx || in->my != last_my)) e->value = k;
        int c = in->key >= 'a' && in->key <= 'z' ? in->key - 'a' + 'A'
                : (in->key >= '0' && in->key <= '9') || in->key == '_' ? in->key : 0;
        if (c && strchr(grid_of(e), c)) {
            entry_char(e, c);
            goto done;
        }
        if (in->key == 8) { entry_char(e, 0xAD); goto done; }
        if (in->key == W2_KEY_ENTER) { submit(e); goto done; }
        if (in->left_down && k >= 0) { e->value = k; entry_char(e, (unsigned char)grid_of(e)[k]); goto done; }
    }
    if (help_on) {
        if (in->key || in->left_down || in->right_down) alert_on = help_on = 0, first_control();
    } else if (in->key == W2_KEY_MENU) {
        pending = W2_DLG_RESUME;
    } else if (in->key == W2_KEY_ESC || in->right_down) {
        if (alert_on) alert_on = 0, first_control();
        else back();
    } else if (in->key == W2_KEY_F1) {
        if (!alert_on && current >= 0 && current < 26)
            open_alert(w2_hud_string(678 + (front ? front_help_of[current]
                                                  : help_of[(sub >= 0 && current == W2_DLG_PAUSE) ? 10 : current])),
                       1);
    } else if (in->key == W2_KEY_ENTER && lit >= 0) {
        pressed(&items()[lit]);
    } else if (in->left_down) {
        int u = under(in->mx, in->my);
        if (u >= 0) {
            item *it = &items()[u];
            lit = u;
            if (it->flags & F_SLIDER) {
                int x1 = 8 * (it->bx1 + 1), x2 = 8 * (it->bx2 - 1);
                int v = (in->mx - x1) * 256 / (x2 - x1);
                it->value = v < 0 ? 0 : v > 256 ? 256 : v;
                write_setting(it->var, it->value);
            } else {
                pressed(it);
            }
        }
    } else if (in->scroll_x || in->scroll_y) {
        move(in->scroll_x, in->scroll_y);
    }
done:;
    int r = pending;
    pending = W2_DLG_STAY;
    if (r != W2_DLG_STAY) current = -1, alert_on = 0;
    return r;
}

/* ---- drawing ---- */

int w2_dialog_load(const w2_group *t, const w2_group *f8, const w2_group *f16) {
    tiles = *t, font8 = *f8, font16 = *f16, have_art = 1;
    return 0;
}

static void put(int p, int x, int y, int t) {
    if (x < 0 || y < 0 || x >= COLS || y >= ROWS) return;
    int16_t *c = &planes[p][y][x];
    if (t == 7 || t == 10 || t == 15 || t == 18) {
        if (*c < 0) *c = (int16_t)t;
        else if (*c == 15) *c = 29;
        else if (*c == 18) *c = 30;
        return;
    }
    *c = (int16_t)t;
}

static void border(int p, const item *it, int fill) {
    int x1 = it->bx1, y1 = it->by1, x2 = it->bx2, y2 = it->by2;
    put(p, x1, y1 - 1, 7), put(p, x2, y1 - 1, 10), put(p, x1, y2 + 1, 15), put(p, x2, y2 + 1, 18);
    put(p, x1, y1, 8), put(p, x2, y1, 12), put(p, x1, y2, 13), put(p, x2, y2, 17);
    if (x2 - x1 >= 2) {
        for (int y = y1 + 1; y < y2; y++)
            for (int x = x1 + 1; x < x2; x++) put(p, x, y, fill);
        put(p, x1 + 1, y1, 9), put(p, x2 - 1, y1, 11), put(p, x1 + 1, y2, 14), put(p, x2 - 1, y2, 16);
        for (int x = x1 + 1, k = 0; x < x2; x++, k = (k + 1) % 5) put(p, x, y1, 19 + k), put(p, x, y2, 24 + k);
    }
    if (y2 - y1 == 2) put(p, x1, y1 + 1, 1), put(p, x2, y1 + 1, 3);
    else
        for (int y = y1 + 1, k = 0; y < y2; y++, k ^= 1) put(p, x1, y, 0 + k), put(p, x2, y, 2 + k);
}

static void text(const w2_group *g, int cell, int x, int y, const char *s, int pal) {
    if (s[0] == '@') return;
    int x0 = x;
    for (; *s; s++, x += cell) {
        if (*s == '\n') {
            x = x0 - cell, y += cell;
            continue;
        }
        if ((unsigned char)*s < 7) { /* a colour change: not drawn */
            x -= cell;
            continue;
        }
        int k = (unsigned char)*s - 0x20;
        if (*s == ' ' || k < 0 || k >= g->frames) continue;
        int f = g->trans[2 * k] | g->trans[2 * k + 1] << 8;
        if (f < g->frames) w2_draw_frame(g, f, x, y, pal, 0);
    }
}

static int on_parchment(int p, int x, int y) { return x >= 0 && y >= 0 && x < COLS && y < ROWS && planes[p][y][x] >= 0; }

static void draw_tiles(item *d, int p, const int *idx, int n, int hl) {
    for (int k = 0; k < n; k++) {
        item *it = &d[idx[k]];
        if (it->flags & F_BORDER) border(p, it, FILL);
        if (!(it->flags & (F_BORDER | F_TEXT_ITEM)) && idx[k] == hl && selectable(it))
            for (int x = it->tx; x < it->tx + len_of(it) && x < COLS; x++) put(p, x, it->ty, FILL);
    }
}

static void draw_texts(item *d, int p, const int *idx, int n, int hl) {
    for (int k = 0; k < n; k++) {
        int i = idx[k];
        item *it = &d[i];
        if (it->flags & F_SLIDER) {
            int x1 = 8 * (it->bx1 + 2), x2 = 8 * (it->bx2 - 2);
            int f = KNOB + (i == hl);
            if (f < tiles.frames) w2_draw_frame(&tiles, f, x1 + (x2 - x1) * it->value / 256, 8 * (it->by1 + 1), 0, 0);
            continue;
        }
        if (it->flags & F_ENTRY) {
            int k = 0;
            const char *g = grid_of(it);
            int gn = grid_n(it);
            for (int y = it->by1 + 1; k < gn && y < it->by2; y += 2)
                for (int x = it->bx1 + 1; k < gn && x < it->bx2; x += 2, k++) {
                    char s[2] = {g[k], 0};
                    text(&font16, 16, 8 * x, 8 * y, s, k == it->value && i == hl ? WHITE : DARK);
                }
            text(&font16, 16, 8 * it->tx, 8 * it->ty, word_of(it), WHITE);
            continue;
        }
        if ((it->flags & F_LIST) && !(it->flags & F_NOT_SELECTABLE)) {
            int rows = list_rows(it), from = list_from(it), n = list_count(it);
            for (int r = 0; r < rows && from + r < n; r++)
                text(&font8, 8, 8 * (it->bx1 + 2), 8 * (it->by1 + 1) + 8 * r, list_line(it, from + r),
                     r == it->value ? RED : DARK);
            continue;
        }
        if (it->flags & F_LIST) {
            int rows = it->by2 - it->by1 - 1, extra = ntip_lines - rows, from = extra > 0 ? extra * it[1].value / 256 : 0;
            for (int r = 0; r < rows && from + r < ntip_lines; r++)
                text(&font8, 8, 8 * (it->bx1 + 2), 8 * (it->by1 + 1) + 8 * r, tip_lines[from + r], DARK);
            continue;
        }
        if (it->flags & F_LIST_SLIDER) {
            int y1 = 8 * (it->by1 + 1), y2 = 8 * (it->by2 - 1), f = KNOB + (i == hl);
            if (f < tiles.frames) w2_draw_frame(&tiles, f, 8 * it->bx1 + 8, y1 + (y2 - y1) * it->value / 256, 0, 0);
            continue;
        }
        const item *shown = (it->flags & F_BOOLEAN) && it->value ? it + 1 : it;
        if (it->flags & F_RADIO_RESULT) { /* the chosen text, at this item's place */
            const item *c = radio_shown(it);
            if (c != it) text(&font8, 8, 8 * it->tx, 8 * it->ty, text_of(c), on_parchment(p, it->tx, it->ty) ? DARK : WHITE);
            continue;
        }
        if (it->text < 0 && !it->lit) continue;
        int pal = DARK;
        if (selectable(it) && i == hl) pal = RED;
        else if ((it->flags & F_TEXT16) || !on_parchment(p, shown->tx, shown->ty)) pal = WHITE;
        if (it->flags & F_TEXT16) text(&font16, 16, 8 * shown->tx, 8 * shown->ty, text_of(shown), pal);
        else text(&font8, 8, 8 * shown->tx, 8 * shown->ty, text_of(shown), pal);
        if (it->flags & F_BOOLEAN) k++; /* its "on" text is drawn with it */
    }
}

static void clear_planes(void) {
    for (int p = 0; p < PLANES; p++)
        for (int y = 0; y < ROWS; y++)
            for (int x = 0; x < COLS; x++) planes[p][y][x] = -1;
}

static void blit_planes(void) {
    for (int p = 0; p < PLANES; p++)
        for (int y = 0; y < ROWS; y++)
            for (int x = 0; x < COLS; x++)
                if (planes[p][y][x] >= 0 && planes[p][y][x] < tiles.frames)
                    w2_draw_frame(&tiles, planes[p][y][x], 8 * x, 8 * y, 0, 0);
}

void w2_dialog_draw(void) {
    if (current < 0 || !have_art) return;
    for (int y = 0; y < W2_SCREEN_H && current != W2_DLG_AUTO && !front; y++) /* the darkening */
        for (int x = 0; x < W2_SCREEN_W; x++) {
            uint16_t c = w2_screen[y][x];
            int r = (c & 31) - 12, g = ((c >> 5) & 31) - 12, b = ((c >> 10) & 31) - 12;
            w2_screen[y][x] = (uint16_t)((r < 0 ? 0 : r) | (g < 0 ? 0 : g) << 5 | (b < 0 ? 0 : b) << 10);
        }
    item *d = dialog_items(current);
    int main_idx[MAX_ITEMS], sub_idx[MAX_ITEMS], nm = collect(d, -1, main_idx), ns = sub >= 0 ? collect(d, sub, sub_idx) : 0;
    int hl = alert_on ? -1 : lit;
    clear_planes(); /* each level: its tiles, then its texts, above the level below */
    draw_tiles(d, 0, main_idx, nm, hl);
    blit_planes();
    draw_texts(d, 0, main_idx, nm, sub >= 0 ? -1 : hl);
    if (ns) {
        clear_planes();
        draw_tiles(d, 1, sub_idx, ns, hl);
        blit_planes();
        draw_texts(d, 1, sub_idx, ns, hl);
    }
    if (alert_on) {
        int al[MAX_ITEMS], na = collect(alert, -1, al);
        clear_planes();
        draw_tiles(alert, 3, al, na, lit);
        blit_planes();
        draw_texts(alert, 3, al, na, lit);
    }
}
