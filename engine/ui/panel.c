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

/* frank-war2 engine front end: the command buttons, target and placement modes
 * and the message line. */
#include "panel.h"
#include "autobuild.h"
#include "aiworkers.h"
#include "archive.h"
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

#define W2_CARDS 120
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

typedef struct w2_button {
    uint8_t loc, icon;
    uint16_t string; /* the help text, STRAMER 4001 */
    uint8_t test, tparm, act, a1, a2;
} w2_button;

/* the card list */
enum { T_ALWAYS, T_LEVEL_SHIELDS, T_LEVEL_SWORDS, T_GROUND_ATTACK, T_UNLOADED, T_LOADED, T_BASIC_BUILDS, T_ADVANCED_BUILDS, T_KNOWS, T_LEVEL_ARROWS, T_LEVEL_BOAT_ARMOR, T_SINGLE, T_RIDERS, T_LEVEL_BOAT_ATTACK, T_TRAIN_SOLDIER, T_TRAIN_ARCHER, T_TRAIN_RANGER, T_TRAIN_CATAPULT, T_TRAIN_KNIGHT, T_TRAIN_CLERIC, T_SPELL_RESEARCH, T_HOLY_RESEARCH, T_TOWER_UPGRADE, T_TRAIN_FLYER, T_TRAIN_SAPPERS, T_TRAIN_DRAGON, T_TRAIN_TANKER, T_TRAIN_DESTROYER, T_TRAIN_TRANSPORT, T_TRAIN_BATTLESHIP, T_TRAIN_SUBMARINE, T_TRAIN_WORKER, T_HALL_UPGRADE, T_RESEARCH_ARROWS, T_RESEARCH_RANGER, T_RESEARCH_SCOUTS, T_RESEARCH_LONGBOW, T_RESEARCH_MARKS, T_RESEARCH_BOAT_ATTACK, T_RESEARCH_BOAT_ARMOR, T_TRAIN_MAGE, T_RESEARCH_SWORDS, T_RESEARCH_SHIELDS, T_RESEARCH_CATDMG, T_BUILD_FARM, T_BUILD_BARRACKS, T_BUILD_HALL, T_BUILD_MILL, T_BUILD_SMITHY, T_BUILD_TOWER, T_BUILD_WALL, T_BUILD_SHIPYARD, T_BUILD_FOUNDRY, T_BUILD_REFINERY, T_BUILD_INVENTOR, T_BUILD_STABLE, T_BUILD_CHURCH, T_BUILD_MAGE_TOWER, T_BUILD_AVIARY, T_UNFINISHED, T_RESEARCHING, T_TRAINING, T_AUTO_BUILD, T_AUTO_UPGRADE };
enum { A_AIM, A_NOW, A_RETURN, A_CARD, A_SPELL, A_PLACE, A_UNLOAD, A_MAKE, A_LEAVE, A_CANCEL_BUILDING, A_STOP, A_AUTO_BUILD, A_AUTO_UPGRADE };
static const w2_button card0[] = {
    {0, 83, 394, T_ALWAYS, 0, A_AIM, 3, 0},
    {1, 164, 395, T_LEVEL_SHIELDS, 0, A_NOW, 2, 0},
    {1, 165, 395, T_LEVEL_SHIELDS, 1, A_NOW, 2, 0},
    {1, 166, 395, T_LEVEL_SHIELDS, 2, A_NOW, 2, 0},
    {2, 116, 396, T_LEVEL_SWORDS, 0, A_AIM, 8, 0},
    {2, 117, 396, T_LEVEL_SWORDS, 1, A_AIM, 8, 0},
    {2, 118, 396, T_LEVEL_SWORDS, 2, A_AIM, 8, 0},
    {3, 178, 406, T_ALWAYS, 0, A_AIM, 5, 0},
    {4, 180, 405, T_ALWAYS, 0, A_NOW, 13, 0},
    {5, 182, 404, T_GROUND_ATTACK, 0, A_AIM, 17, 0},
};
static const w2_button card1[] = {
    {0, 84, 394, T_ALWAYS, 0, A_AIM, 3, 0},
    {1, 167, 395, T_LEVEL_SHIELDS, 0, A_NOW, 2, 0},
    {1, 168, 395, T_LEVEL_SHIELDS, 1, A_NOW, 2, 0},
    {1, 169, 395, T_LEVEL_SHIELDS, 2, A_NOW, 2, 0},
    {2, 119, 396, T_LEVEL_SWORDS, 0, A_AIM, 8, 0},
    {2, 120, 396, T_LEVEL_SWORDS, 1, A_AIM, 8, 0},
    {2, 121, 396, T_LEVEL_SWORDS, 2, A_AIM, 8, 0},
    {3, 179, 406, T_ALWAYS, 0, A_AIM, 5, 0},
    {4, 181, 405, T_ALWAYS, 0, A_NOW, 13, 0},
    {5, 183, 404, T_GROUND_ATTACK, 0, A_AIM, 17, 0},
};
static const w2_button card2[] = {
    {0, 83, 394, T_ALWAYS, 0, A_AIM, 3, 0},
    {1, 164, 395, T_ALWAYS, 0, A_NOW, 2, 0},
    {2, 116, 396, T_ALWAYS, 0, A_AIM, 8, 0},
    {3, 85, 397, T_ALWAYS, 0, A_AIM, 27, 0},
    {4, 86, 398, T_UNLOADED, 0, A_AIM, 23, 0},
    {5, 89, 403, T_LOADED, 0, A_RETURN, 0, 0},
    {6, 87, 400, T_BASIC_BUILDS, 0, A_CARD, 111, 0},
    {7, 88, 401, T_ADVANCED_BUILDS, 0, A_CARD, 112, 0},
};
static const w2_button card3[] = {
    {0, 84, 394, T_ALWAYS, 0, A_AIM, 3, 0},
    {1, 167, 395, T_ALWAYS, 0, A_NOW, 2, 0},
    {2, 119, 396, T_ALWAYS, 0, A_AIM, 8, 0},
    {3, 85, 397, T_ALWAYS, 0, A_AIM, 27, 0},
    {4, 86, 398, T_UNLOADED, 0, A_AIM, 23, 0},
    {5, 90, 403, T_LOADED, 0, A_RETURN, 0, 0},
    {6, 87, 400, T_BASIC_BUILDS, 0, A_CARD, 113, 0},
    {7, 88, 401, T_ADVANCED_BUILDS, 0, A_CARD, 114, 0},
};
static const w2_button card4[] = {
    {0, 83, 394, T_ALWAYS, 0, A_AIM, 3, 0},
    {1, 164, 395, T_LEVEL_SHIELDS, 0, A_NOW, 2, 0},
    {1, 165, 395, T_LEVEL_SHIELDS, 1, A_NOW, 2, 0},
    {1, 166, 395, T_LEVEL_SHIELDS, 2, A_NOW, 2, 0},
    {2, 116, 396, T_LEVEL_SWORDS, 0, A_AIM, 8, 0},
    {2, 117, 396, T_LEVEL_SWORDS, 1, A_AIM, 8, 0},
    {2, 118, 396, T_LEVEL_SWORDS, 2, A_AIM, 8, 0},
    {3, 178, 406, T_ALWAYS, 0, A_AIM, 5, 0},
    {4, 180, 405, T_ALWAYS, 0, A_NOW, 13, 0},
    {5, 182, 404, T_GROUND_ATTACK, 0, A_AIM, 17, 0},
};
static const w2_button card5[] = {
    {0, 84, 394, T_ALWAYS, 0, A_AIM, 3, 0},
    {1, 167, 395, T_LEVEL_SHIELDS, 0, A_NOW, 2, 0},
    {1, 168, 395, T_LEVEL_SHIELDS, 1, A_NOW, 2, 0},
    {1, 169, 395, T_LEVEL_SHIELDS, 2, A_NOW, 2, 0},
    {2, 119, 396, T_LEVEL_SWORDS, 0, A_AIM, 8, 0},
    {2, 120, 396, T_LEVEL_SWORDS, 1, A_AIM, 8, 0},
    {2, 121, 396, T_LEVEL_SWORDS, 2, A_AIM, 8, 0},
    {3, 179, 406, T_ALWAYS, 0, A_AIM, 5, 0},
    {4, 181, 405, T_ALWAYS, 0, A_NOW, 13, 0},
    {5, 183, 404, T_GROUND_ATTACK, 0, A_AIM, 17, 0},
};
static const w2_button card6[] = {
    {0, 83, 394, T_ALWAYS, 0, A_AIM, 3, 0},
    {1, 164, 395, T_LEVEL_SHIELDS, 0, A_NOW, 2, 0},
    {1, 165, 395, T_LEVEL_SHIELDS, 1, A_NOW, 2, 0},
    {1, 166, 395, T_LEVEL_SHIELDS, 2, A_NOW, 2, 0},
    {2, 116, 396, T_LEVEL_SWORDS, 0, A_AIM, 8, 0},
    {2, 117, 396, T_LEVEL_SWORDS, 1, A_AIM, 8, 0},
    {2, 118, 396, T_LEVEL_SWORDS, 2, A_AIM, 8, 0},
    {3, 178, 406, T_ALWAYS, 0, A_AIM, 5, 0},
    {4, 180, 405, T_ALWAYS, 0, A_NOW, 13, 0},
    {6, 106, 361, T_KNOWS, 0, A_SPELL, 38, 0},
    {7, 107, 362, T_KNOWS, 1, A_SPELL, 39, 0},
    {8, 110, 364, T_KNOWS, 3, A_SPELL, 41, 0},
};
static const w2_button card7[] = {
    {0, 84, 394, T_ALWAYS, 0, A_AIM, 3, 0},
    {1, 167, 395, T_LEVEL_SHIELDS, 0, A_NOW, 2, 0},
    {1, 168, 395, T_LEVEL_SHIELDS, 1, A_NOW, 2, 0},
    {1, 169, 395, T_LEVEL_SHIELDS, 2, A_NOW, 2, 0},
    {2, 119, 396, T_LEVEL_SWORDS, 0, A_AIM, 8, 0},
    {2, 120, 396, T_LEVEL_SWORDS, 1, A_AIM, 8, 0},
    {2, 121, 396, T_LEVEL_SWORDS, 2, A_AIM, 8, 0},
    {3, 179, 406, T_ALWAYS, 0, A_AIM, 5, 0},
    {4, 181, 405, T_ALWAYS, 0, A_NOW, 13, 0},
    {6, 111, 365, T_KNOWS, 10, A_SPELL, 48, 0},
    {7, 112, 366, T_KNOWS, 11, A_SPELL, 49, 0},
    {8, 97, 359, T_KNOWS, 18, A_SPELL, 55, 0},
};
static const w2_button card8[] = {
    {0, 83, 394, T_ALWAYS, 0, A_AIM, 3, 0},
    {1, 164, 395, T_LEVEL_SHIELDS, 0, A_NOW, 2, 0},
    {1, 165, 395, T_LEVEL_SHIELDS, 1, A_NOW, 2, 0},
    {1, 166, 395, T_LEVEL_SHIELDS, 2, A_NOW, 2, 0},
    {2, 124, 396, T_LEVEL_ARROWS, 0, A_AIM, 8, 0},
    {2, 125, 396, T_LEVEL_ARROWS, 1, A_AIM, 8, 0},
    {2, 126, 396, T_LEVEL_ARROWS, 2, A_AIM, 8, 0},
    {3, 178, 406, T_ALWAYS, 0, A_AIM, 5, 0},
    {4, 180, 405, T_ALWAYS, 0, A_NOW, 13, 0},
};
static const w2_button card9[] = {
    {0, 84, 394, T_ALWAYS, 0, A_AIM, 3, 0},
    {1, 167, 395, T_LEVEL_SHIELDS, 0, A_NOW, 2, 0},
    {1, 168, 395, T_LEVEL_SHIELDS, 1, A_NOW, 2, 0},
    {1, 169, 395, T_LEVEL_SHIELDS, 2, A_NOW, 2, 0},
    {2, 127, 396, T_LEVEL_ARROWS, 0, A_AIM, 8, 0},
    {2, 128, 396, T_LEVEL_ARROWS, 1, A_AIM, 8, 0},
    {2, 129, 396, T_LEVEL_ARROWS, 2, A_AIM, 8, 0},
    {3, 179, 406, T_ALWAYS, 0, A_AIM, 5, 0},
    {4, 181, 405, T_ALWAYS, 0, A_NOW, 13, 0},
};
static const w2_button card10[] = {
    {0, 83, 394, T_ALWAYS, 0, A_AIM, 3, 0},
    {1, 164, 395, T_ALWAYS, 0, A_NOW, 2, 0},
    {2, 99, 347, T_ALWAYS, 0, A_AIM, 8, 0},
    {3, 101, 348, T_KNOWS, 5, A_SPELL, 43, 0},
    {4, 94, 350, T_KNOWS, 6, A_SPELL, 44, 0},
    {5, 100, 349, T_KNOWS, 4, A_SPELL, 42, 0},
    {6, 95, 351, T_KNOWS, 7, A_SPELL, 45, 0},
    {7, 115, 352, T_KNOWS, 8, A_SPELL, 46, 0},
    {8, 105, 353, T_KNOWS, 9, A_SPELL, 47, 0},
};
static const w2_button card11[] = {
    {0, 84, 394, T_ALWAYS, 0, A_AIM, 3, 0},
    {1, 167, 395, T_ALWAYS, 0, A_NOW, 2, 0},
    {2, 102, 354, T_ALWAYS, 0, A_AIM, 8, 0},
    {3, 103, 356, T_KNOWS, 14, A_SPELL, 51, 0},
    {4, 96, 357, T_KNOWS, 16, A_SPELL, 53, 0},
    {5, 114, 368, T_KNOWS, 13, A_SPELL, 50, 0},
    {6, 104, 360, T_KNOWS, 15, A_SPELL, 52, 0},
    {7, 98, 358, T_KNOWS, 17, A_SPELL, 54, 0},
    {8, 108, 355, T_KNOWS, 19, A_SPELL, 56, 0},
};
static const w2_button card12[] = {
    {0, 83, 394, T_ALWAYS, 0, A_AIM, 3, 0},
    {1, 164, 395, T_LEVEL_SHIELDS, 0, A_NOW, 2, 0},
    {1, 165, 395, T_LEVEL_SHIELDS, 1, A_NOW, 2, 0},
    {1, 166, 395, T_LEVEL_SHIELDS, 2, A_NOW, 2, 0},
    {2, 116, 396, T_LEVEL_SWORDS, 0, A_AIM, 8, 0},
    {2, 117, 396, T_LEVEL_SWORDS, 1, A_AIM, 8, 0},
    {2, 118, 396, T_LEVEL_SWORDS, 2, A_AIM, 8, 0},
    {3, 178, 406, T_ALWAYS, 0, A_AIM, 5, 0},
    {4, 180, 405, T_ALWAYS, 0, A_NOW, 13, 0},
    {6, 106, 361, T_KNOWS, 0, A_SPELL, 38, 0},
    {7, 107, 362, T_KNOWS, 1, A_SPELL, 39, 0},
    {8, 110, 364, T_KNOWS, 3, A_SPELL, 41, 0},
};
static const w2_button card13[] = {
    {0, 84, 394, T_ALWAYS, 0, A_AIM, 3, 0},
    {1, 167, 395, T_LEVEL_SHIELDS, 0, A_NOW, 2, 0},
    {1, 168, 395, T_LEVEL_SHIELDS, 1, A_NOW, 2, 0},
    {1, 169, 395, T_LEVEL_SHIELDS, 2, A_NOW, 2, 0},
    {2, 119, 396, T_LEVEL_SWORDS, 0, A_AIM, 8, 0},
    {2, 120, 396, T_LEVEL_SWORDS, 1, A_AIM, 8, 0},
    {2, 121, 396, T_LEVEL_SWORDS, 2, A_AIM, 8, 0},
    {3, 179, 406, T_ALWAYS, 0, A_AIM, 5, 0},
    {4, 181, 405, T_ALWAYS, 0, A_NOW, 13, 0},
    {6, 111, 365, T_KNOWS, 10, A_SPELL, 48, 0},
    {7, 112, 366, T_KNOWS, 11, A_SPELL, 49, 0},
    {8, 97, 359, T_KNOWS, 18, A_SPELL, 55, 0},
};
static const w2_button card14[] = {
    {0, 83, 394, T_ALWAYS, 0, A_AIM, 3, 0},
    {1, 164, 395, T_LEVEL_SHIELDS, 0, A_NOW, 2, 0},
    {1, 165, 395, T_LEVEL_SHIELDS, 1, A_NOW, 2, 0},
    {1, 166, 395, T_LEVEL_SHIELDS, 2, A_NOW, 2, 0},
    {2, 116, 396, T_LEVEL_SWORDS, 0, A_AIM, 8, 0},
    {2, 117, 396, T_LEVEL_SWORDS, 1, A_AIM, 8, 0},
    {2, 118, 396, T_LEVEL_SWORDS, 2, A_AIM, 8, 0},
    {8, 142, 408, T_ALWAYS, 0, A_AIM, 19, 0},
};
static const w2_button card15[] = {
    {0, 84, 394, T_ALWAYS, 0, A_AIM, 3, 0},
    {1, 167, 395, T_LEVEL_SHIELDS, 0, A_NOW, 2, 0},
    {1, 168, 395, T_LEVEL_SHIELDS, 1, A_NOW, 2, 0},
    {1, 169, 395, T_LEVEL_SHIELDS, 2, A_NOW, 2, 0},
    {2, 119, 396, T_LEVEL_SWORDS, 0, A_AIM, 8, 0},
    {2, 120, 396, T_LEVEL_SWORDS, 1, A_AIM, 8, 0},
    {2, 121, 396, T_LEVEL_SWORDS, 2, A_AIM, 8, 0},
    {8, 143, 408, T_ALWAYS, 0, A_AIM, 19, 0},
};
static const w2_button card16[] = {
    {0, 83, 394, T_ALWAYS, 0, A_AIM, 3, 0},
    {1, 164, 395, T_ALWAYS, 0, A_NOW, 2, 0},
};
static const w2_button card17[] = {
    {0, 84, 394, T_ALWAYS, 0, A_AIM, 3, 0},
    {1, 167, 395, T_ALWAYS, 0, A_NOW, 2, 0},
};
static const w2_button card18[] = {
    {0, 157, 394, T_ALWAYS, 0, A_AIM, 3, 0},
    {1, 153, 395, T_LEVEL_BOAT_ARMOR, 0, A_NOW, 2, 0},
    {1, 154, 395, T_LEVEL_BOAT_ARMOR, 1, A_NOW, 2, 0},
    {1, 155, 395, T_LEVEL_BOAT_ARMOR, 2, A_NOW, 2, 0},
    {3, 54, 308, T_SINGLE, 0, A_PLACE, 86, 0},
    {4, 161, 399, T_UNLOADED, 0, A_AIM, 23, 0},
    {5, 158, 403, T_LOADED, 0, A_RETURN, 0, 0},
};
static const w2_button card19[] = {
    {0, 156, 394, T_ALWAYS, 0, A_AIM, 3, 0},
    {1, 150, 395, T_LEVEL_BOAT_ARMOR, 0, A_NOW, 2, 0},
    {1, 151, 395, T_LEVEL_BOAT_ARMOR, 1, A_NOW, 2, 0},
    {1, 152, 395, T_LEVEL_BOAT_ARMOR, 2, A_NOW, 2, 0},
    {3, 55, 308, T_SINGLE, 0, A_PLACE, 87, 0},
    {4, 160, 399, T_UNLOADED, 0, A_AIM, 23, 0},
    {5, 159, 403, T_LOADED, 0, A_RETURN, 0, 0},
};
static const w2_button card20[] = {
    {0, 157, 394, T_ALWAYS, 0, A_AIM, 3, 0},
    {1, 153, 395, T_LEVEL_BOAT_ARMOR, 0, A_NOW, 2, 0},
    {1, 154, 395, T_LEVEL_BOAT_ARMOR, 1, A_NOW, 2, 0},
    {1, 155, 395, T_LEVEL_BOAT_ARMOR, 2, A_NOW, 2, 0},
    {2, 162, 407, T_RIDERS, 0, A_UNLOAD, 0, 0},
};
static const w2_button card21[] = {
    {0, 156, 394, T_ALWAYS, 0, A_AIM, 3, 0},
    {1, 150, 395, T_LEVEL_BOAT_ARMOR, 0, A_NOW, 2, 0},
    {1, 151, 395, T_LEVEL_BOAT_ARMOR, 1, A_NOW, 2, 0},
    {1, 152, 395, T_LEVEL_BOAT_ARMOR, 2, A_NOW, 2, 0},
    {2, 163, 407, T_RIDERS, 0, A_UNLOAD, 0, 0},
};
static const w2_button card22[] = {
    {0, 157, 394, T_ALWAYS, 0, A_AIM, 3, 0},
    {1, 153, 395, T_LEVEL_BOAT_ARMOR, 0, A_NOW, 2, 0},
    {1, 154, 395, T_LEVEL_BOAT_ARMOR, 1, A_NOW, 2, 0},
    {1, 155, 395, T_LEVEL_BOAT_ARMOR, 2, A_NOW, 2, 0},
    {2, 144, 396, T_LEVEL_BOAT_ATTACK, 0, A_AIM, 8, 0},
    {2, 145, 396, T_LEVEL_BOAT_ATTACK, 1, A_AIM, 8, 0},
    {2, 146, 396, T_LEVEL_BOAT_ATTACK, 2, A_AIM, 8, 0},
    {3, 184, 406, T_ALWAYS, 0, A_AIM, 5, 0},
    {4, 180, 405, T_ALWAYS, 0, A_NOW, 13, 0},
    {5, 182, 404, T_GROUND_ATTACK, 0, A_AIM, 17, 0},
};
static const w2_button card23[] = {
    {0, 156, 394, T_ALWAYS, 0, A_AIM, 3, 0},
    {1, 150, 395, T_LEVEL_BOAT_ARMOR, 0, A_NOW, 2, 0},
    {1, 151, 395, T_LEVEL_BOAT_ARMOR, 1, A_NOW, 2, 0},
    {1, 152, 395, T_LEVEL_BOAT_ARMOR, 2, A_NOW, 2, 0},
    {2, 147, 396, T_LEVEL_BOAT_ATTACK, 0, A_AIM, 8, 0},
    {2, 148, 396, T_LEVEL_BOAT_ATTACK, 1, A_AIM, 8, 0},
    {2, 149, 396, T_LEVEL_BOAT_ATTACK, 2, A_AIM, 8, 0},
    {3, 185, 406, T_ALWAYS, 0, A_AIM, 5, 0},
    {4, 181, 405, T_ALWAYS, 0, A_NOW, 13, 0},
    {5, 183, 404, T_GROUND_ATTACK, 0, A_AIM, 17, 0},
};
static const w2_button card24[] = {
    {0, 157, 394, T_ALWAYS, 0, A_AIM, 3, 0},
    {1, 153, 395, T_LEVEL_BOAT_ARMOR, 0, A_NOW, 2, 0},
    {1, 154, 395, T_LEVEL_BOAT_ARMOR, 1, A_NOW, 2, 0},
    {1, 155, 395, T_LEVEL_BOAT_ARMOR, 2, A_NOW, 2, 0},
    {2, 144, 396, T_LEVEL_BOAT_ATTACK, 0, A_AIM, 8, 0},
    {2, 145, 396, T_LEVEL_BOAT_ATTACK, 1, A_AIM, 8, 0},
    {2, 146, 396, T_LEVEL_BOAT_ATTACK, 2, A_AIM, 8, 0},
    {3, 184, 406, T_ALWAYS, 0, A_AIM, 5, 0},
    {4, 180, 405, T_ALWAYS, 0, A_NOW, 13, 0},
};
static const w2_button card25[] = {
    {0, 156, 394, T_ALWAYS, 0, A_AIM, 3, 0},
    {1, 150, 395, T_LEVEL_BOAT_ARMOR, 0, A_NOW, 2, 0},
    {1, 151, 395, T_LEVEL_BOAT_ARMOR, 1, A_NOW, 2, 0},
    {1, 152, 395, T_LEVEL_BOAT_ARMOR, 2, A_NOW, 2, 0},
    {2, 147, 396, T_LEVEL_BOAT_ATTACK, 0, A_AIM, 8, 0},
    {2, 148, 396, T_LEVEL_BOAT_ATTACK, 1, A_AIM, 8, 0},
    {2, 149, 396, T_LEVEL_BOAT_ATTACK, 2, A_AIM, 8, 0},
    {3, 185, 406, T_ALWAYS, 0, A_AIM, 5, 0},
    {4, 181, 405, T_ALWAYS, 0, A_NOW, 13, 0},
};
static const w2_button card26[] = {
    {0, 83, 394, T_ALWAYS, 0, A_AIM, 3, 0},
    {1, 164, 395, T_LEVEL_SHIELDS, 0, A_NOW, 2, 0},
    {1, 165, 395, T_LEVEL_SHIELDS, 1, A_NOW, 2, 0},
    {1, 166, 395, T_LEVEL_SHIELDS, 2, A_NOW, 2, 0},
};
static const w2_button card27[] = {
    {0, 84, 394, T_ALWAYS, 0, A_AIM, 3, 0},
    {1, 167, 395, T_LEVEL_SHIELDS, 0, A_NOW, 2, 0},
    {1, 168, 395, T_LEVEL_SHIELDS, 1, A_NOW, 2, 0},
    {1, 169, 395, T_LEVEL_SHIELDS, 2, A_NOW, 2, 0},
};
static const w2_button card28[] = {
    {0, 84, 394, T_ALWAYS, 0, A_AIM, 3, 0},
    {1, 167, 395, T_LEVEL_SHIELDS, 0, A_NOW, 2, 0},
    {1, 168, 395, T_LEVEL_SHIELDS, 1, A_NOW, 2, 0},
    {1, 169, 395, T_LEVEL_SHIELDS, 2, A_NOW, 2, 0},
    {2, 119, 396, T_LEVEL_SWORDS, 0, A_AIM, 8, 0},
    {2, 120, 396, T_LEVEL_SWORDS, 1, A_AIM, 8, 0},
    {2, 121, 396, T_LEVEL_SWORDS, 2, A_AIM, 8, 0},
    {3, 179, 406, T_ALWAYS, 0, A_AIM, 5, 0},
    {4, 181, 405, T_ALWAYS, 0, A_NOW, 13, 0},
    {6, 111, 365, T_ALWAYS, 0, A_SPELL, 48, 0},
    {7, 112, 366, T_ALWAYS, 0, A_SPELL, 49, 0},
    {8, 97, 359, T_ALWAYS, 0, A_SPELL, 55, 0},
};
static const w2_button card29[] = {
    {0, 2, 282, T_TRAIN_SOLDIER, 0, A_MAKE, 0, 0},
    {1, 4, 271, T_TRAIN_ARCHER, 0, A_MAKE, 0, 8},
    {1, 6, 272, T_TRAIN_RANGER, 0, A_MAKE, 0, 18},
    {2, 16, 283, T_TRAIN_CATAPULT, 0, A_MAKE, 0, 4},
    {3, 8, 274, T_TRAIN_KNIGHT, 0, A_MAKE, 0, 6},
    {3, 10, 276, T_TRAIN_CLERIC, 0, A_MAKE, 0, 12},
    {7, 196, 391, T_AUTO_BUILD, 0, A_AUTO_BUILD, 0, 0},
};
static const w2_button card30[] = {
    {0, 3, 281, T_TRAIN_SOLDIER, 0, A_MAKE, 0, 1},
    {1, 5, 270, T_TRAIN_ARCHER, 0, A_MAKE, 0, 9},
    {1, 7, 273, T_TRAIN_RANGER, 0, A_MAKE, 0, 19},
    {2, 17, 284, T_TRAIN_CATAPULT, 0, A_MAKE, 0, 5},
    {3, 9, 275, T_TRAIN_KNIGHT, 0, A_MAKE, 0, 7},
    {3, 11, 277, T_TRAIN_CLERIC, 0, A_MAKE, 0, 13},
    {7, 200, 391, T_AUTO_BUILD, 0, A_AUTO_BUILD, 0, 0},
};
static const w2_button card31[] = {
    {0, 10, 369, T_SPELL_RESEARCH, 20, A_MAKE, 1, 33},
    {0, 107, 384, T_HOLY_RESEARCH, 1, A_MAKE, 1, 35},
    {1, 110, 386, T_HOLY_RESEARCH, 3, A_MAKE, 1, 36},
    {6, 197, 392, T_AUTO_UPGRADE, 0, A_AUTO_UPGRADE, 0, 0},
    {6, 199, 393, T_AUTO_UPGRADE, 1, A_AUTO_UPGRADE, 1, 0},
};
static const w2_button card32[] = {
    {0, 11, 370, T_SPELL_RESEARCH, 20, A_MAKE, 1, 32},
    {0, 112, 388, T_HOLY_RESEARCH, 11, A_MAKE, 1, 44},
    {1, 97, 381, T_HOLY_RESEARCH, 18, A_MAKE, 1, 50},
    {6, 201, 392, T_AUTO_UPGRADE, 0, A_AUTO_UPGRADE, 0, 0},
    {6, 203, 393, T_AUTO_UPGRADE, 1, A_AUTO_UPGRADE, 1, 0},
};
static const w2_button card33[] = {
    {0, 75, 318, T_TOWER_UPGRADE, 0, A_MAKE, 3, 96},
    {1, 76, 319, T_TOWER_UPGRADE, 1, A_MAKE, 3, 98},
};
static const w2_button card34[] = {
    {0, 77, 318, T_TOWER_UPGRADE, 0, A_MAKE, 3, 97},
    {1, 78, 319, T_TOWER_UPGRADE, 1, A_MAKE, 3, 99},
};
static const w2_button card35[] = {
    {0, 28, 293, T_TRAIN_FLYER, 0, A_MAKE, 0, 40},
    {1, 12, 296, T_TRAIN_SAPPERS, 0, A_MAKE, 0, 14},
    {7, 196, 391, T_AUTO_BUILD, 0, A_AUTO_BUILD, 0, 0},
};
static const w2_button card36[] = {
    {0, 29, 292, T_TRAIN_FLYER, 0, A_MAKE, 0, 41},
    {1, 13, 297, T_TRAIN_SAPPERS, 0, A_MAKE, 0, 15},
    {7, 200, 391, T_AUTO_BUILD, 0, A_AUTO_BUILD, 0, 0},
};
static const w2_button card37[] = {
    {0, 30, 294, T_TRAIN_DRAGON, 0, A_MAKE, 0, 42},
    {7, 196, 391, T_AUTO_BUILD, 0, A_AUTO_BUILD, 0, 0},
};
static const w2_button card38[] = {
    {0, 31, 295, T_TRAIN_DRAGON, 0, A_MAKE, 0, 43},
    {7, 200, 391, T_AUTO_BUILD, 0, A_AUTO_BUILD, 0, 0},
};
static const w2_button card39[] = {
    {0, 18, 285, T_TRAIN_TANKER, 0, A_MAKE, 0, 26},
    {1, 22, 286, T_TRAIN_DESTROYER, 0, A_MAKE, 0, 30},
    {2, 20, 287, T_TRAIN_TRANSPORT, 0, A_MAKE, 0, 28},
    {3, 24, 288, T_TRAIN_BATTLESHIP, 0, A_MAKE, 0, 32},
    {4, 26, 290, T_TRAIN_SUBMARINE, 0, A_MAKE, 0, 38},
    {7, 196, 391, T_AUTO_BUILD, 0, A_AUTO_BUILD, 0, 0},
};
static const w2_button card40[] = {
    {0, 19, 285, T_TRAIN_TANKER, 0, A_MAKE, 0, 27},
    {1, 23, 286, T_TRAIN_DESTROYER, 0, A_MAKE, 0, 31},
    {2, 21, 287, T_TRAIN_TRANSPORT, 0, A_MAKE, 0, 29},
    {3, 25, 289, T_TRAIN_BATTLESHIP, 0, A_MAKE, 0, 33},
    {4, 27, 291, T_TRAIN_SUBMARINE, 0, A_MAKE, 0, 39},
    {7, 200, 391, T_AUTO_BUILD, 0, A_AUTO_BUILD, 0, 0},
};
static const w2_button card41[] = {
    {0, 0, 269, T_TRAIN_WORKER, 0, A_MAKE, 0, 2},
    {1, 66, 316, T_HALL_UPGRADE, 0, A_MAKE, 3, 88},
    {1, 68, 314, T_HALL_UPGRADE, 1, A_MAKE, 3, 90},
    {6, 197, 392, T_AUTO_UPGRADE, 0, A_AUTO_UPGRADE, 0, 0},
    {6, 199, 393, T_AUTO_UPGRADE, 1, A_AUTO_UPGRADE, 1, 0},
    {7, 196, 391, T_AUTO_BUILD, 0, A_AUTO_BUILD, 0, 0},
};
static const w2_button card42[] = {
    {0, 1, 268, T_TRAIN_WORKER, 0, A_MAKE, 0, 3},
    {1, 67, 317, T_HALL_UPGRADE, 0, A_MAKE, 3, 89},
    {1, 69, 315, T_HALL_UPGRADE, 1, A_MAKE, 3, 91},
    {6, 201, 392, T_AUTO_UPGRADE, 0, A_AUTO_UPGRADE, 0, 0},
    {6, 203, 393, T_AUTO_UPGRADE, 1, A_AUTO_UPGRADE, 1, 0},
    {7, 200, 391, T_AUTO_BUILD, 0, A_AUTO_BUILD, 0, 0},
};
static const w2_button card43[] = {
    {0, 125, 331, T_RESEARCH_ARROWS, 0, A_MAKE, 2, 4},
    {0, 126, 331, T_RESEARCH_ARROWS, 1, A_MAKE, 2, 5},
    {3, 6, 337, T_RESEARCH_RANGER, 0, A_MAKE, 2, 24},
    {3, 133, 339, T_RESEARCH_SCOUTS, 0, A_MAKE, 2, 26},
    {4, 132, 338, T_RESEARCH_LONGBOW, 0, A_MAKE, 2, 25},
    {5, 134, 340, T_RESEARCH_MARKS, 0, A_MAKE, 2, 27},
    {6, 197, 392, T_AUTO_UPGRADE, 0, A_AUTO_UPGRADE, 0, 0},
    {6, 199, 393, T_AUTO_UPGRADE, 1, A_AUTO_UPGRADE, 1, 0},
};
static const w2_button card44[] = {
    {0, 128, 329, T_RESEARCH_ARROWS, 0, A_MAKE, 2, 6},
    {0, 129, 329, T_RESEARCH_ARROWS, 1, A_MAKE, 2, 7},
    {3, 7, 341, T_RESEARCH_RANGER, 0, A_MAKE, 2, 28},
    {3, 136, 343, T_RESEARCH_SCOUTS, 0, A_MAKE, 2, 30},
    {4, 135, 342, T_RESEARCH_LONGBOW, 0, A_MAKE, 2, 29},
    {5, 137, 344, T_RESEARCH_MARKS, 0, A_MAKE, 2, 31},
    {6, 201, 392, T_AUTO_UPGRADE, 0, A_AUTO_UPGRADE, 0, 0},
    {6, 203, 393, T_AUTO_UPGRADE, 1, A_AUTO_UPGRADE, 1, 0},
};
static const w2_button card45[] = {
    {0, 145, 334, T_RESEARCH_BOAT_ATTACK, 0, A_MAKE, 2, 12},
    {0, 146, 334, T_RESEARCH_BOAT_ATTACK, 1, A_MAKE, 2, 13},
    {1, 154, 335, T_RESEARCH_BOAT_ARMOR, 0, A_MAKE, 2, 16},
    {1, 155, 335, T_RESEARCH_BOAT_ARMOR, 1, A_MAKE, 2, 17},
    {6, 197, 392, T_AUTO_UPGRADE, 0, A_AUTO_UPGRADE, 0, 0},
    {6, 199, 393, T_AUTO_UPGRADE, 1, A_AUTO_UPGRADE, 1, 0},
};
static const w2_button card46[] = {
    {0, 148, 334, T_RESEARCH_BOAT_ATTACK, 0, A_MAKE, 2, 14},
    {0, 149, 334, T_RESEARCH_BOAT_ATTACK, 1, A_MAKE, 2, 15},
    {1, 151, 335, T_RESEARCH_BOAT_ARMOR, 0, A_MAKE, 2, 18},
    {1, 152, 335, T_RESEARCH_BOAT_ARMOR, 1, A_MAKE, 2, 19},
    {6, 201, 392, T_AUTO_UPGRADE, 0, A_AUTO_UPGRADE, 0, 0},
    {6, 203, 393, T_AUTO_UPGRADE, 1, A_AUTO_UPGRADE, 1, 0},
};
static const w2_button card47[] = {
    {0, 14, 280, T_TRAIN_MAGE, 0, A_MAKE, 0, 10},
    {1, 94, 373, T_SPELL_RESEARCH, 6, A_MAKE, 1, 39},
    {2, 100, 372, T_SPELL_RESEARCH, 4, A_MAKE, 1, 37},
    {3, 95, 374, T_SPELL_RESEARCH, 7, A_MAKE, 1, 40},
    {4, 115, 375, T_SPELL_RESEARCH, 8, A_MAKE, 1, 41},
    {5, 105, 376, T_SPELL_RESEARCH, 9, A_MAKE, 1, 42},
    {6, 197, 392, T_AUTO_UPGRADE, 0, A_AUTO_UPGRADE, 0, 0},
    {6, 199, 393, T_AUTO_UPGRADE, 1, A_AUTO_UPGRADE, 1, 0},
    {7, 196, 391, T_AUTO_BUILD, 0, A_AUTO_BUILD, 0, 0},
};
static const w2_button card48[] = {
    {0, 15, 278, T_TRAIN_MAGE, 0, A_MAKE, 0, 11},
    {1, 96, 379, T_SPELL_RESEARCH, 16, A_MAKE, 1, 48},
    {2, 114, 390, T_SPELL_RESEARCH, 13, A_MAKE, 1, 45},
    {3, 104, 382, T_SPELL_RESEARCH, 15, A_MAKE, 1, 47},
    {4, 98, 380, T_SPELL_RESEARCH, 17, A_MAKE, 1, 49},
    {5, 108, 377, T_SPELL_RESEARCH, 19, A_MAKE, 1, 51},
    {6, 201, 392, T_AUTO_UPGRADE, 0, A_AUTO_UPGRADE, 0, 0},
    {6, 203, 393, T_AUTO_UPGRADE, 1, A_AUTO_UPGRADE, 1, 0},
    {7, 200, 391, T_AUTO_BUILD, 0, A_AUTO_BUILD, 0, 0},
};
static const w2_button card49[] = {
    {0, 117, 328, T_RESEARCH_SWORDS, 0, A_MAKE, 2, 0},
    {0, 118, 328, T_RESEARCH_SWORDS, 1, A_MAKE, 2, 1},
    {1, 165, 332, T_RESEARCH_SHIELDS, 0, A_MAKE, 2, 8},
    {1, 166, 332, T_RESEARCH_SHIELDS, 1, A_MAKE, 2, 9},
    {2, 140, 346, T_RESEARCH_CATDMG, 0, A_MAKE, 2, 22},
    {2, 141, 346, T_RESEARCH_CATDMG, 1, A_MAKE, 2, 23},
    {6, 197, 392, T_AUTO_UPGRADE, 0, A_AUTO_UPGRADE, 0, 0},
    {6, 199, 393, T_AUTO_UPGRADE, 1, A_AUTO_UPGRADE, 1, 0},
};
static const w2_button card50[] = {
    {0, 120, 330, T_RESEARCH_SWORDS, 0, A_MAKE, 2, 2},
    {0, 121, 330, T_RESEARCH_SWORDS, 1, A_MAKE, 2, 3},
    {1, 168, 333, T_RESEARCH_SHIELDS, 0, A_MAKE, 2, 10},
    {1, 169, 333, T_RESEARCH_SHIELDS, 1, A_MAKE, 2, 11},
    {2, 138, 345, T_RESEARCH_CATDMG, 0, A_MAKE, 2, 20},
    {2, 139, 345, T_RESEARCH_CATDMG, 1, A_MAKE, 2, 21},
    {6, 201, 392, T_AUTO_UPGRADE, 0, A_AUTO_UPGRADE, 0, 0},
    {6, 203, 393, T_AUTO_UPGRADE, 1, A_AUTO_UPGRADE, 1, 0},
};
static const w2_button card51[] = {
    {0, 38, 305, T_BUILD_FARM, 0, A_PLACE, 58, 0},
    {1, 42, 298, T_BUILD_BARRACKS, 0, A_PLACE, 60, 0},
    {2, 40, 306, T_BUILD_HALL, 0, A_PLACE, 74, 0},
    {3, 44, 299, T_BUILD_MILL, 0, A_PLACE, 76, 0},
    {4, 46, 313, T_BUILD_SMITHY, 0, A_PLACE, 82, 0},
    {6, 60, 302, T_BUILD_TOWER, 0, A_PLACE, 64, 0},
    {7, 92, 311, T_BUILD_WALL, 0, A_PLACE, 103, 0},
    {8, 91, 409, T_ALWAYS, 0, A_CARD, 110, 0},
};
static const w2_button card52[] = {
    {0, 48, 312, T_BUILD_SHIPYARD, 0, A_PLACE, 72, 0},
    {1, 52, 310, T_BUILD_FOUNDRY, 0, A_PLACE, 78, 0},
    {2, 50, 309, T_BUILD_REFINERY, 0, A_PLACE, 84, 0},
    {3, 58, 320, T_BUILD_INVENTOR, 0, A_PLACE, 68, 0},
    {4, 56, 300, T_BUILD_STABLE, 0, A_PLACE, 66, 0},
    {5, 62, 303, T_BUILD_CHURCH, 0, A_PLACE, 62, 0},
    {6, 64, 324, T_BUILD_MAGE_TOWER, 0, A_PLACE, 80, 0},
    {7, 72, 322, T_BUILD_AVIARY, 0, A_PLACE, 70, 0},
    {8, 91, 409, T_ALWAYS, 0, A_CARD, 110, 0},
};
static const w2_button card53[] = {
    {0, 39, 305, T_BUILD_FARM, 0, A_PLACE, 59, 0},
    {1, 43, 298, T_BUILD_BARRACKS, 0, A_PLACE, 61, 0},
    {2, 41, 307, T_BUILD_HALL, 0, A_PLACE, 75, 0},
    {3, 45, 299, T_BUILD_MILL, 0, A_PLACE, 77, 0},
    {4, 47, 313, T_BUILD_SMITHY, 0, A_PLACE, 83, 0},
    {6, 61, 302, T_BUILD_TOWER, 0, A_PLACE, 65, 0},
    {7, 93, 311, T_BUILD_WALL, 0, A_PLACE, 104, 0},
    {8, 91, 409, T_ALWAYS, 0, A_CARD, 110, 0},
};
static const w2_button card54[] = {
    {0, 49, 312, T_BUILD_SHIPYARD, 0, A_PLACE, 73, 0},
    {1, 53, 310, T_BUILD_FOUNDRY, 0, A_PLACE, 79, 0},
    {2, 51, 309, T_BUILD_REFINERY, 0, A_PLACE, 85, 0},
    {3, 59, 321, T_BUILD_INVENTOR, 0, A_PLACE, 69, 0},
    {4, 57, 301, T_BUILD_STABLE, 0, A_PLACE, 67, 0},
    {5, 63, 304, T_BUILD_CHURCH, 0, A_PLACE, 63, 0},
    {6, 65, 325, T_BUILD_MAGE_TOWER, 0, A_PLACE, 81, 0},
    {7, 73, 323, T_BUILD_AVIARY, 0, A_PLACE, 71, 0},
    {8, 91, 409, T_ALWAYS, 0, A_CARD, 110, 0},
};
static const w2_button card55[] = {
    {8, 91, 409, T_ALWAYS, 0, A_LEAVE, 0, 0},
};
static const w2_button card56[] = {
    {8, 91, 409, T_ALWAYS, 0, A_LEAVE, 0, 0},
};
static const w2_button card57[] = {
    {6, 199, 393, T_AUTO_UPGRADE, 1, A_AUTO_UPGRADE, 1, 0},
    {7, 196, 391, T_AUTO_BUILD, 0, A_AUTO_BUILD, 1, 0},
    {8, 91, 410, T_UNFINISHED, 0, A_CANCEL_BUILDING, 0, 0},
    {8, 91, 412, T_RESEARCHING, 0, A_STOP, 0, 0},
    {8, 91, 411, T_TRAINING, 0, A_STOP, 0, 0},
};
static const w2_button card58[] = {
    {0, 83, 394, T_ALWAYS, 0, A_AIM, 3, 0},
    {1, 164, 395, T_LEVEL_SHIELDS, 0, A_NOW, 2, 0},
    {1, 165, 395, T_LEVEL_SHIELDS, 1, A_NOW, 2, 0},
    {1, 166, 395, T_LEVEL_SHIELDS, 2, A_NOW, 2, 0},
    {2, 116, 396, T_ALWAYS, 0, A_AIM, 8, 0},
    {3, 178, 406, T_ALWAYS, 0, A_AIM, 5, 0},
    {4, 180, 405, T_ALWAYS, 0, A_NOW, 13, 0},
    {5, 182, 404, T_GROUND_ATTACK, 0, A_AIM, 17, 0},
};
static const w2_button card59[] = {
    {0, 84, 394, T_ALWAYS, 0, A_AIM, 3, 0},
    {1, 167, 395, T_LEVEL_SHIELDS, 0, A_NOW, 2, 0},
    {1, 168, 395, T_LEVEL_SHIELDS, 1, A_NOW, 2, 0},
    {1, 169, 395, T_LEVEL_SHIELDS, 2, A_NOW, 2, 0},
    {2, 119, 396, T_ALWAYS, 0, A_AIM, 8, 0},
    {3, 179, 406, T_ALWAYS, 0, A_AIM, 5, 0},
    {4, 181, 405, T_ALWAYS, 0, A_NOW, 13, 0},
    {5, 183, 404, T_GROUND_ATTACK, 0, A_AIM, 17, 0},
};
static const struct { const w2_button *b; uint8_t n; } cards[W2_CARDS] = {
    [0] = {card0, 10},
    [22] = {card0, 10},
    [36] = {card0, 10},
    [42] = {card0, 10},
    [46] = {card0, 10},
    [1] = {card1, 10},
    [25] = {card1, 10},
    [35] = {card1, 10},
    [37] = {card1, 10},
    [43] = {card1, 10},
    [47] = {card1, 10},
    [55] = {card1, 10},
    [56] = {card1, 10},
    [2] = {card2, 8},
    [3] = {card3, 8},
    [4] = {card4, 10},
    [5] = {card5, 10},
    [6] = {card6, 12},
    [7] = {card7, 12},
    [8] = {card8, 9},
    [18] = {card8, 9},
    [20] = {card8, 9},
    [9] = {card9, 9},
    [19] = {card9, 9},
    [53] = {card9, 9},
    [10] = {card10, 9},
    [24] = {card10, 9},
    [11] = {card11, 9},
    [21] = {card11, 9},
    [51] = {card11, 9},
    [12] = {card12, 12},
    [44] = {card12, 12},
    [50] = {card12, 12},
    [52] = {card12, 12},
    [13] = {card13, 12},
    [23] = {card13, 12},
    [14] = {card14, 8},
    [15] = {card15, 8},
    [16] = {card16, 2},
    [17] = {card17, 2},
    [26] = {card18, 7},
    [27] = {card19, 7},
    [28] = {card20, 5},
    [29] = {card21, 5},
    [30] = {card22, 10},
    [32] = {card22, 10},
    [34] = {card22, 10},
    [31] = {card23, 10},
    [33] = {card23, 10},
    [38] = {card24, 9},
    [39] = {card25, 9},
    [40] = {card26, 4},
    [41] = {card27, 4},
    [45] = {card27, 4},
    [49] = {card28, 12},
    [60] = {card29, 7},
    [61] = {card30, 7},
    [62] = {card31, 5},
    [63] = {card32, 5},
    [64] = {card33, 2},
    [96] = {card33, 2},
    [98] = {card33, 2},
    [65] = {card34, 2},
    [97] = {card34, 2},
    [99] = {card34, 2},
    [68] = {card35, 3},
    [69] = {card36, 3},
    [70] = {card37, 2},
    [71] = {card38, 2},
    [72] = {card39, 6},
    [73] = {card40, 6},
    [74] = {card41, 6},
    [88] = {card41, 6},
    [90] = {card41, 6},
    [75] = {card42, 6},
    [89] = {card42, 6},
    [91] = {card42, 6},
    [76] = {card43, 8},
    [77] = {card44, 8},
    [78] = {card45, 6},
    [79] = {card46, 6},
    [80] = {card47, 9},
    [81] = {card48, 9},
    [82] = {card49, 8},
    [83] = {card50, 8},
    [111] = {card51, 8},
    [112] = {card52, 9},
    [113] = {card53, 8},
    [114] = {card54, 9},
    [115] = {card55, 1},
    [116] = {card56, 1},
    [117] = {card57, 5},
    [118] = {card58, 8},
    [119] = {card59, 8},
};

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


static int making(const w2_unit *u) { return (u->uflags & UFB_MAKING) != 0; }
static int complete(const w2_unit *u) { return (u->sflags & SFB_COMPLETED) != 0; }
static int can_make(uint32_t bit) { return complete(S[0]) && !making(S[0]) && (w2_allowed_units[L] & bit); }
static int knows(uint32_t bit) { return (w2_spells_known[L] & bit) != 0; }

static int research(int level, uint32_t bit, int p) {
    return !making(S[0]) && (w2_tech_allowed[L] & bit) && !(w2_tech_researching[L] & bit) && level == p;
}

static int spell_research(int b) {
    uint32_t bit = 1u << b;
    return !making(S[0]) && !knows(bit) && !(w2_spells_researching[L] & bit) && (w2_spells_allowed[L] & bit);
}

static int cargo_state(int loaded) {
    for (int i = 0; i < N; i++) {
        if (!(w2_type_flags[S[i]->type] & (TFB_WORKER | TFB_TANKER))) return 0;
        if (((S[i]->role.man.flags & MANB_LOADED) != 0) == loaded) return 1;
    }
    return 0;
}

static int build(int type) { return w2_can_build(L, type); }

static int test(const w2_button *b);

/* a train button of u's current card is shown */
static int any_train(const w2_unit *u) {
    if (u->card >= W2_CARDS) return 0;
    for (int i = 0; i < cards[u->card].n; i++) {
        const w2_button *b = &cards[u->card].b[i];
        if (b->act == A_MAKE && b->a1 == KIND_TRAIN && test(b)) return 1;
    }
    return 0;
}

static int test(const w2_button *b) {
    w2_unit *u = S[0];
    int p = b->tparm;
    switch (b->test) {
    case T_ALWAYS: return 1;
    case T_SINGLE: return N == 1;
    case T_UNFINISHED: return !complete(u);
    case T_TRAINING: return making(u) && u->role.work.job == KIND_TRAIN;
    case T_RESEARCHING: return making(u) && u->role.work.job != KIND_TRAIN && !u->task.bldg.auto_upgrade;
    case T_LEVEL_SHIELDS: return w2_lvl_shields[L] == p;
    case T_LEVEL_SWORDS: return w2_lvl_swords[L] == p;
    case T_LEVEL_ARROWS: return w2_lvl_arrows[L] == p;
    case T_LEVEL_BOAT_ARMOR: return w2_lvl_boat_armor[L] == p;
    case T_LEVEL_BOAT_ATTACK: return w2_lvl_boat_attack[L] == p;
    case T_RESEARCH_ARROWS: return research(w2_lvl_arrows[L], 0x1u << p, p);
    case T_RESEARCH_SWORDS: return research(w2_lvl_swords[L], 0x4u << p, p);
    case T_RESEARCH_SHIELDS: return research(w2_lvl_shields[L], 0x10u << p, p);
    case T_RESEARCH_BOAT_ATTACK: return research(w2_lvl_boat_attack[L], 0x40u << p, p);
    case T_RESEARCH_BOAT_ARMOR: return research(w2_lvl_boat_armor[L], 0x100u << p, p);
    case T_RESEARCH_CATDMG: return research(w2_lvl_catapult[L], 0x1000u << p, p);
    case T_RESEARCH_RANGER:
        return (w2_cnt_keeps[L] || w2_cnt_castles[L]) && research(w2_lvl_ranger[L], 0x10000u, 0);
    case T_RESEARCH_LONGBOW: return w2_lvl_ranger[L] && research(w2_lvl_longbow[L], 0x20000u, 0);
    case T_RESEARCH_SCOUTS: return w2_lvl_ranger[L] && research(w2_lvl_scouts[L], 0x40000u, 0);
    case T_RESEARCH_MARKS: return w2_lvl_ranger[L] && research(w2_lvl_marks[L], 0x80000u, 0);
    case T_GROUND_ATTACK:
        for (int i = 0; i < N; i++) {
            int t = S[i]->type;
            if (t == 4 || t == 5 || t == 32 || t == 33) return 1;
        }
        return 0;
    case T_KNOWS: return N == 1 && knows(1u << p);
    case T_SPELL_RESEARCH: return spell_research(p);
    case T_HOLY_RESEARCH: return knows(0x100000u) && spell_research(p);
    case T_UNLOADED: return cargo_state(0);
    case T_LOADED: return cargo_state(1);
    case T_RIDERS:
        if (N != 1) return 0;
        for (int i = 0; i < W2_PASSENGERS; i++)
            if (u->role.cargo.riders[i] != NO_RIDER) return 1;
        return 0;
    case T_TRAIN_WORKER: return can_make(0x2);
    case T_TRAIN_SOLDIER: return can_make(0x1);
    case T_TRAIN_ARCHER: return w2_cnt_mills[L] && !w2_lvl_ranger[L] && can_make(0x10);
    case T_TRAIN_RANGER: return w2_cnt_mills[L] && w2_lvl_ranger[L] && can_make(0x10);
    case T_TRAIN_CATAPULT: return w2_cnt_smithies[L] && w2_cnt_mills[L] && can_make(0x4);
    case T_TRAIN_KNIGHT: return w2_cnt_smithies[L] && w2_cnt_stables[L] && !knows(0x100000u) && can_make(0x8);
    case T_TRAIN_CLERIC: return w2_cnt_smithies[L] && w2_cnt_stables[L] && knows(0x100000u) && can_make(0x8);
    case T_TRAIN_MAGE: return can_make(0x20);
    case T_TRAIN_TANKER: return can_make(0x40);
    case T_TRAIN_DESTROYER: return can_make(0x80);
    case T_TRAIN_TRANSPORT: return w2_cnt_foundries[L] && can_make(0x100);
    case T_TRAIN_BATTLESHIP: return w2_cnt_foundries[L] && can_make(0x200);
    case T_TRAIN_SUBMARINE: return w2_cnt_inventors[L] && can_make(0x400);
    case T_TRAIN_FLYER: return w2_cnt_mills[L] && w2_cnt_inventors[L] && can_make(0x800);
    case T_TRAIN_SAPPERS: return w2_cnt_inventors[L] && can_make(0x4000);
    case T_TRAIN_DRAGON: return w2_cnt_aviaries[L] && can_make(0x1000);
    case T_HALL_UPGRADE:
        if (u->type == 74 || u->type == 75) return p == 0 && can_make(0x08000000u) && w2_cnt_barracks[L];
        if (u->type == 88 || u->type == 89)
            return p == 1 && can_make(0x10000000u) && w2_cnt_stables[L] && w2_cnt_mills[L] && w2_cnt_smithies[L];
        return 0;
    case T_TOWER_UPGRADE:
        if (u->type != 64 && u->type != 65) return 0;
        return p == 0 ? w2_cnt_mills[L] != 0 : w2_cnt_smithies[L] != 0;
    case T_BUILD_FARM: return build(58);
    case T_BUILD_BARRACKS: return build(60);
    case T_BUILD_HALL: return build(74);
    case T_BUILD_MILL: return build(76);
    case T_BUILD_SMITHY: return build(82);
    case T_BUILD_TOWER: return build(64);
    case T_BUILD_WALL: return build(103);
    case T_BUILD_SHIPYARD: return build(72);
    case T_BUILD_FOUNDRY: return build(78);
    case T_BUILD_REFINERY: return build(84);
    case T_BUILD_INVENTOR: return build(68);
    case T_BUILD_STABLE: return build(66);
    case T_BUILD_CHURCH: return build(62);
    case T_BUILD_MAGE_TOWER: return build(80);
    case T_BUILD_AVIARY: return build(70);
    case T_BASIC_BUILDS:
        return N == 1 && (build(58) || build(60) || build(74) || build(76) || build(82) || build(103) || build(64));
    case T_AUTO_BUILD:
        if (making(u) && u->role.work.job == KIND_UPGRADE) return 0;
        return u->role.work.auto_bits || any_train(u);
    case T_AUTO_UPGRADE: return p ? u->task.bldg.auto_upgrade != 0 : !u->task.bldg.auto_upgrade && !w2_auto_all_done(u);
    case T_ADVANCED_BUILDS:
        return N == 1 && (build(84) || build(68) || build(66) || build(78) || build(62) || build(70) || build(80) ||
                          build(72));
    }
    return 0;
}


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
    if (c >= W2_CARDS) return;
    for (int i = 0; i < cards[c].n; i++) {
        const w2_button *b = &cards[c].b[i];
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

int w2_card_size(int card) { return card >= 0 && card < W2_CARDS ? cards[card].n : 0; }

int w2_card_loc(int card, int i) { return cards[card].b[i].loc; }

int w2_card_kind(int card, int i) {
    const w2_button *b = &cards[card].b[i];
    return b->act == A_MAKE ? b->a1 : -1;
}

int w2_card_parm(int card, int i) { return cards[card].b[i].a2; }


int w2_card_possible(int card, int i) {
    const w2_button *b = &cards[card].b[i];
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
    int r = test(&cards[card].b[i]);
    UNPOSE;
    return r;
}

int w2_card_press(w2_unit *u, int card, int i) {
    POSE(u);
    int r = press(&cards[card].b[i]);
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
