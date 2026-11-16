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

/* frank-war2 engine: the order table. One record per order: animation kind,
 * range, flags. */
#include "orders.h"

int w2_order_can_retarget(int order) { return (w2_orders[order].flags & OF_RETARGET) != 0; }

const w2_order_info w2_orders[W2_ORDERS] = {
    /*  0 */ {0, RANGE_NONE, OF_ADJUST | OF_FIXED},
    /*  1 */ {1, RANGE_NONE, OF_ADJUST | OF_FIXED},
    /*  2 */ {2, RANGE_NONE, OF_ADJUST | OF_FIDGET | OF_FOLLOWABLE | OF_GUARD_MOVE | OF_NO_VISUAL | OF_RETARGET | OF_TO_RANGE},
    /*  3 */ {2, 0, OF_ADJUST | OF_FOLLOWABLE | OF_MOVE},
    /*  4 */ {2, 0, OF_ADJUST | OF_ATTACKS | OF_FOLLOWABLE | OF_MOVE | OF_PATROL_MOVE | OF_RETARGET},
    /*  5 */ {2, 0, OF_ADJUST | OF_ATTACKS | OF_FOLLOWABLE | OF_MOVE | OF_PATROL_MOVE | OF_RETARGET | OF_TO_RANGE},
    /*  6 */ {2, 1, OF_ADJUST | OF_FOLLOWABLE | OF_MOVE},
    /*  7 */ {2, 1, OF_ADJUST | OF_FIDGET | OF_FOLLOWABLE | OF_GUARD_MOVE | OF_MOVE | OF_NO_VISUAL | OF_RETARGET | OF_TO_RANGE},
    /*  8 */ {4, RANGE_UNIT, OF_ADJUST | OF_ATTACKS | OF_UNMASK},
    /*  9 */ {4, RANGE_UNIT, OF_ADJUST | OF_ATTACK | OF_ATTACKS | OF_MOVE | OF_TO_RANGE | OF_UNMASK},
    /* 10 */ {2, 0, OF_ADJUST | OF_ATTACKS | OF_FOLLOWABLE | OF_MOVE | OF_RESPOND},
    /* 11 */ {4, RANGE_UNIT, OF_ADJUST | OF_ATTACK | OF_ATTACKS | OF_MOVE | OF_TO_RANGE | OF_WALL},
    /* 12 */ {4, RANGE_UNIT, OF_ADJUST | OF_ATTACK | OF_ATTACKS | OF_MASKED | OF_MOVE | OF_PATROL_MOVE | OF_RETARGET | OF_SPLASH | OF_TO_RANGE | OF_UNMASK},
    /* 13 */ {2, RANGE_NONE, OF_ADJUST | OF_ATTACKS | OF_FIDGET | OF_RETARGET},
    /* 14 */ {4, RANGE_UNIT, OF_ADJUST | OF_ATTACKS | OF_RETARGET},
    /* 15 */ {4, RANGE_UNIT, OF_ADJUST | OF_ATTACK | OF_ATTACKS | OF_RETARGET | OF_SPLASH | OF_UNMASK},
    /* 16 */ {4, RANGE_UNIT, OF_ADJUST | OF_ATTACK | OF_ATTACKS | OF_GUARD_MOVE | OF_RETARGET | OF_SPLASH | OF_UNMASK},
    /* 17 */ {4, RANGE_UNIT, OF_ATTACK | OF_ATTACKS | OF_GROUND | OF_MOVE | OF_TO_RANGE | OF_UNMASK},
    /* 18 */ {3, 2, OF_ADJUST | OF_ATTACKS | OF_MOVE},
    /* 19 */ {4, 0, OF_ADJUST | OF_ATTACKS | OF_MOVE | OF_RESPOND | OF_UNMASK},
    /* 20 */ {4, 1, OF_ADJUST | OF_ATTACKS | OF_MOVE | OF_RESPOND | OF_UNMASK},
    /* 21 */ {4, 0, OF_ADJUST | OF_ATTACKS | OF_MOVE | OF_RESPOND | OF_UNMASK},
    /* 22 */ {2, 0, OF_ADJUST | OF_FIXED | OF_MOVE},
    /* 23 */ {4, 1, OF_ADJUST | OF_MOVE},
    /* 24 */ {2, 1, OF_ADJUST | OF_MOVE},
    /* 25 */ {3, 1, OF_ADJUST | OF_FIXED},
    /* 26 */ {2, RANGE_NONE, OF_ADJUST | OF_FIXED},
    /* 27 */ {4, 1, OF_ADJUST | OF_MOVE},
    /* 28 */ {2, 0, OF_ADJUST | OF_MOVE},
    /* 29 */ {2, RANGE_NONE, OF_ADJUST},
    /* 30 */ {6, 3, OF_MOVE},
    /* 31 */ {6, RANGE_NONE, OF_ADJUST},
    /* 32 */ {2, 0, OF_ADJUST | OF_FIDGET | OF_GUARD_MOVE | OF_NO_VISUAL | OF_RETARGET | OF_TO_RANGE},
    /* 33 */ {2, RANGE_NONE, OF_ADJUST},
    /* 34 */ {2, 1, OF_ADJUST | OF_MOVE},
    /* 35 */ {2, 0, OF_ADJUST},
    /* 36 */ {2, RANGE_NONE, OF_ADJUST | OF_FIXED},
    /* 37 */ {5, RANGE_NONE, OF_ADJUST | OF_FIXED},
    /* 38 */ {4, RANGE_NONE, OF_AREA | OF_MOVE | OF_TO_RANGE},
    /* 39 */ {4, 6, OF_MOVE | OF_TO_RANGE},
    /* 40 */ {4, 0, OF_AREA | OF_MOVE | OF_TO_RANGE},
    /* 41 */ {4, 10, OF_AREA | OF_MOVE | OF_TO_RANGE},
    /* 42 */ {4, 6, OF_MOVE | OF_TO_RANGE},
    /* 43 */ {4, 10, OF_AREA | OF_MOVE | OF_TO_RANGE},
    /* 44 */ {4, 10, OF_MOVE | OF_TO_RANGE | OF_UNMASK},
    /* 45 */ {4, 6, OF_MOVE | OF_TO_RANGE},
    /* 46 */ {4, 10, OF_MOVE | OF_TO_RANGE},
    /* 47 */ {4, 12, OF_AREA | OF_MOVE | OF_TO_RANGE},
    /* 48 */ {4, RANGE_NONE, OF_AREA | OF_MOVE | OF_TO_RANGE},
    /* 49 */ {4, 6, OF_MOVE | OF_TO_RANGE},
    /* 50 */ {4, 6, OF_AREA | OF_MOVE | OF_TO_RANGE},
    /* 51 */ {4, 10, OF_AREA | OF_MOVE | OF_TO_RANGE},
    /* 52 */ {4, 12, OF_AREA | OF_MOVE | OF_TO_RANGE},
    /* 53 */ {4, 6, OF_MOVE | OF_TO_RANGE | OF_UNMASK},
    /* 54 */ {4, 6, OF_MOVE | OF_TO_RANGE},
    /* 55 */ {4, 10, OF_AREA | OF_MOVE | OF_TO_RANGE},
    /* 56 */ {4, 12, OF_AREA | OF_MOVE | OF_TO_RANGE},
    /* 57 */ {5, RANGE_NONE, OF_ADJUST | OF_FIXED},
    /* 58 */ {2, 0, OF_ADJUST},
    /* 59 */ {2, 0, OF_ADJUST},
    /* 60 */ {2, RANGE_NONE, OF_ADJUST},
};
