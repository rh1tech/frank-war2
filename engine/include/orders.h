/* frank-war2 engine: the order table. */
#ifndef W2_ORDERS_H
#define W2_ORDERS_H

#include <stdint.h>

#define W2_ORDERS 61
#define RANGE_NONE (-1) /* no range: always in range */
#define RANGE_UNIT (-2) /* the unit type's attack range */

/* behaviour and table flags */
enum {
    OF_RESPOND = 1u << 0, OF_RETARGET = 1u << 1, OF_MOVE = 1u << 2, OF_TO_RANGE = 1u << 3,
    OF_GROUND = 1u << 4, OF_WALL = 1u << 5, OF_MASKED = 1u << 6, OF_FIDGET = 1u << 7,
    OF_ATTACK = 1u << 8, OF_PATROL_MOVE = 1u << 9, OF_NO_VISUAL = 1u << 10, OF_SPLASH = 1u << 11,
    OF_GUARD_MOVE = 1u << 12,
    OF_UNMASK = 1u << 16,     /* U: the hit unmasks the target */
    OF_ATTACKS = 1u << 17,    /* A: an attack order */
    OF_FOLLOWABLE = 1u << 18, /* F */
    OF_ADJUST = 1u << 19,     /* the target is adjusted to a reachable cell */
    OF_AREA = 1u << 20,       /* Z: an area spell */
    OF_FIXED = 1u << 21,      /* N: cannot be changed */
};

typedef struct {
    uint8_t anim;   /* animation kind 0..6 */
    int8_t range;   /* cells, RANGE_NONE or RANGE_UNIT */
    uint32_t flags; /* OF_* */
} w2_order_info;

extern const w2_order_info w2_orders[W2_ORDERS];

/* the order's "can retarget" flag */
int w2_order_can_retarget(int order);

#endif
