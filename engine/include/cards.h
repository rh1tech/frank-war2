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

/* frank-war2 engine: the command cards (the buttons each unit offers, their tests), shared by the
 * interfaces. */
#ifndef W2_CARDS_H
#define W2_CARDS_H

#include "state.h"

#define W2_CARDS 120
#define W2_CARD_NONE 110
#define W2_CARD_TARGET 115
#define W2_CARD_PLACE 116
#define W2_CARD_GENERIC 118
#define W2_CARD_LOCATIONS 9

typedef struct w2_button {
    uint8_t loc, icon;
    uint16_t string; /* the help text, STRAMER 4001 */
    uint8_t test, tparm, act, a1, a2;
} w2_button;

enum { T_ALWAYS, T_LEVEL_SHIELDS, T_LEVEL_SWORDS, T_GROUND_ATTACK, T_UNLOADED, T_LOADED, T_BASIC_BUILDS, T_ADVANCED_BUILDS, T_KNOWS, T_LEVEL_ARROWS, T_LEVEL_BOAT_ARMOR, T_SINGLE, T_RIDERS, T_LEVEL_BOAT_ATTACK, T_TRAIN_SOLDIER, T_TRAIN_ARCHER, T_TRAIN_RANGER, T_TRAIN_CATAPULT, T_TRAIN_KNIGHT, T_TRAIN_CLERIC, T_SPELL_RESEARCH, T_HOLY_RESEARCH, T_TOWER_UPGRADE, T_TRAIN_FLYER, T_TRAIN_SAPPERS, T_TRAIN_DRAGON, T_TRAIN_TANKER, T_TRAIN_DESTROYER, T_TRAIN_TRANSPORT, T_TRAIN_BATTLESHIP, T_TRAIN_SUBMARINE, T_TRAIN_WORKER, T_HALL_UPGRADE, T_RESEARCH_ARROWS, T_RESEARCH_RANGER, T_RESEARCH_SCOUTS, T_RESEARCH_LONGBOW, T_RESEARCH_MARKS, T_RESEARCH_BOAT_ATTACK, T_RESEARCH_BOAT_ARMOR, T_TRAIN_MAGE, T_RESEARCH_SWORDS, T_RESEARCH_SHIELDS, T_RESEARCH_CATDMG, T_BUILD_FARM, T_BUILD_BARRACKS, T_BUILD_HALL, T_BUILD_MILL, T_BUILD_SMITHY, T_BUILD_TOWER, T_BUILD_WALL, T_BUILD_SHIPYARD, T_BUILD_FOUNDRY, T_BUILD_REFINERY, T_BUILD_INVENTOR, T_BUILD_STABLE, T_BUILD_CHURCH, T_BUILD_MAGE_TOWER, T_BUILD_AVIARY, T_UNFINISHED, T_RESEARCHING, T_TRAINING, T_AUTO_BUILD, T_AUTO_UPGRADE };
enum { A_AIM, A_NOW, A_RETURN, A_CARD, A_SPELL, A_PLACE, A_UNLOAD, A_MAKE, A_LEAVE, A_CANCEL_BUILDING, A_STOP, A_AUTO_BUILD, A_AUTO_UPGRADE };

/* card c's buttons (NULL, 0 when it has none) */
const w2_button *w2_card_buttons(int card, int *n);
/* whether button b shows for the selection sel[0..n-1] of slot `slot` */
int w2_button_test(const w2_button *b, w2_unit *const *sel, int n, int slot);
/* the interface's auto-build state: NULL when it has no such feature (its buttons never show) */
extern int (*w2_cards_auto_done)(w2_unit *u);

#endif
