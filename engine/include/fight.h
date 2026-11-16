/* frank-war2 engine: the attack cycle and the move-type handlers
 *. */
#ifndef W2_FIGHT_H
#define W2_FIGHT_H

#include "state.h"

void w2_fidget(w2_unit *u);
int w2_attack_handler(w2_unit *u);
int w2_tower_handler(w2_unit *u);
int w2_demolish_handler(w2_unit *u);
int w2_arrival_handler(w2_unit *u);
int w2_ground_move_handler(w2_unit *u);
int w2_follow_handler(w2_unit *u);
int w2_follow_guard_handler(w2_unit *u);
int w2_patrol_handler(w2_unit *u);
void w2_anim_attack(w2_unit *u);       /* the damage opcode */

#endif
