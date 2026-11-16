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

/* frank-war2 engine: the game's numbers: square bits, state and unit flags,
 * type flags, owner types and unit types. */
#ifndef W2_IDS_H
#define W2_IDS_H

/* square bits */
enum {
    SQB_LAND = 0x0001,
    SQB_SHORE = 0x0002,
    SQB_PLAYER_WALL = 0x0004,
    SQB_COMPUTER_WALL = 0x0008,
    SQB_UNBUILDABLE = 0x0010,
    SQB_WATER = 0x0040,
    SQB_UNPASSABLE = 0x0080,
    SQB_MAN = 0x0100,
    SQB_AIR_UNIT = 0x0200,
    SQB_AI_RESERVED = 0x0400,
    SQB_BUILDING = 0x0800,
    SQB_OCCUPIED = SQB_MAN | SQB_AIR_UNIT | SQB_BUILDING,
};

/* movement classes and what blocks them */
enum { MOV_LAND, MOV_AIR, MOV_WATER, MOV_DOCKING };
#define SQB_BLOCKS_LAND                                                                                          \
    (SQB_BUILDING | SQB_MAN | SQB_UNPASSABLE | SQB_WATER | SQB_SHORE | SQB_PLAYER_WALL | SQB_COMPUTER_WALL)
#define SQB_BLOCKS_AIR SQB_AIR_UNIT
#define SQB_BLOCKS_WATER (SQB_BUILDING | SQB_MAN | SQB_SHORE | SQB_LAND)
#define SQB_BLOCKS_DOCKING (SQB_BUILDING | SQB_MAN | SQB_LAND)

/* state flags */
enum {
    SFB_FREE = 0x0001,
    SFB_DYING = 0x0002,
    SFB_DEAD = 0x0004,
    SFB_HIDDEN = 0x0008,
    SFB_PREPLACED = 0x0020,
    SFB_COMPLETED = 0x0080,
    SFB_FOUNDATION = 0x0100,
    SFB_SELECTED = 0x2000,
    SFB_UNDER_ATTACK = 0x8000,
    SFB_NEAR_DEAD = SFB_FREE | SFB_DYING | SFB_DEAD,
};

/* unit flags */
enum { UFB_EVEN = 0x0002, UFB_AIR_MAP = 0x0004, UFB_IN_WATER = 0x0008, UFB_RESCUE = 0x0100 };

/* unit type flags */
#define TFB_FLYER 0x00000002u
#define TFB_SHIP 0x00000008u
#define TFB_BUILDING 0x00000020u
#define TFB_OIL_PLATFORM 0x00000800u
#define TFB_TOWN_HALL 0x00001000u /* "accepts gold" */
#define TFB_SHORE_BUILDING 0x00010000u
#define TFB_OIL_PATCH 0x00200000u
#define TFB_GOLD_MINE 0x00400000u

/* owner types */
enum { OWNER_HUMAN, OWNER_COMPUTER, OWNER_NEUTRAL, OWNER_NONE };

/* unit types */
enum {
    TYPE_LAST_MOBILE = 57,
    TYPE_FOUNDRY_HUMAN = 78,
    TYPE_FOUNDRY_ORC = 79,
    TYPE_GOLD_MINE = 92,
    TYPE_OIL_PATCH = 93,
    TYPE_CIRCLE = 100,
};

/* cheat bits */
#define CHEATB_SHOW_MAP 0x00000001u

/* the grey map value of a never-seen cell */
#define FOG_UNSEEN 16

/* orders */
#define ORD_DEAD 0
#define ORD_DIE 1
#define ORD_GUARD 2
#define ORD_MOVE 3
#define ORD_PATROL_MOVE 4
#define ORD_PATROL 5
#define ORD_FOLLOW 6
#define ORD_FOLLOW_GUARD 7
#define ORD_ATTACK 8
#define ORD_ATTACK_TARGET 9
#define ORD_ATTACK_AREA 10
#define ORD_ATTACK_WALL 11
#define ORD_DEFEND 12
#define ORD_STAND 13
#define ORD_STAND_ATTACK 14
#define ORD_DEFEND_GROUND 15
#define ORD_DEFEND_STOPPED 16
#define ORD_ATTACK_GROUND 17
#define ORD_ATTACK_GROUND_MOVE 18
#define ORD_DEMOLISH 19
#define ORD_DEMOLISH_NEAR 20
#define ORD_DEMOLISH_AT 21
#define ORD_PEON_BUILD 22
#define ORD_HARVEST 23
#define ORD_RETURN 24
#define ORD_ENTER 25
#define ORD_LEAVE 26
#define ORD_REPAIR 27
#define ORD_CREATE_BUILDING 28
#define ORD_UNLOAD_ALL 29
#define ORD_DOCK 30
#define ORD_UNDOCK 31
#define ORD_WAIT 32
#define ORD_BUILDING_WAIT 33
#define ORD_ENTER_TRANSPORT 34
#define ORD_TRAVELING 36
#define ORD_BUILDING_BUILDS 37

/* more unit type flags */
#define TFB_SUB 0x00000040u
#define TFB_WORKER 0x00000100u
#define TFB_TANKER 0x00000200u
#define TFB_TRANSPORT 0x00000400u
#define TFB_CAN_ATTACK 0x00080000u
#define TFB_NON_AGGRESSIVE (TFB_WORKER | TFB_TANKER | 0x04000000u | 0x02000000u)

/* man flags */
/* draw flags, drawing only */
#define DRAWB_REDRAW 0x20
#define DRAWB_INVALIDATE 0x40

#define MANB_GOLD 0x80
#define MANB_LUMBER 0x40
#define MANB_LOADED 0x20
#define MANB_ENTERED 0x10
#define MANB_SAVED 0x08

#endif
