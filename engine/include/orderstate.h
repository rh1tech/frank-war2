/* frank-war2 engine: a unit's order state. */
#ifndef W2_ORDERSTATE_H
#define W2_ORDERSTATE_H

#include "hooks.h"
#include "state.h"

#define OD_NONE 60

void w2_set_current(w2_unit *u, int order);
void w2_set_next(w2_unit *u, int order);
/* "take the next order": 1 if one was taken */
int w2_take_next(w2_unit *u);
/* give a target (cell and/or unit) with an action routine */
void w2_give_target(w2_unit *u, int x, int y, w2_unit *target, w2_action action);
/* the player's give-a-target */
void w2_player_target(w2_unit *u, int x, int y, w2_unit *target, w2_action action);
/* a worker stops chopping (its tree is released) */
void w2_release_tree(w2_unit *u);

#endif
