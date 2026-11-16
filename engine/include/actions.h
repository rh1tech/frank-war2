/* frank-war2 engine: the action routines. */
#ifndef W2_ACTIONS_H
#define W2_ACTIONS_H

#include "state.h"

void w2_act_guard(w2_unit *u);
void w2_act_move(w2_unit *u);
void w2_act_patrol_move(w2_unit *u);
void w2_act_patrol(w2_unit *u);
void w2_act_follow(w2_unit *u);
void w2_act_attack(w2_unit *u);
void w2_act_attack_target(w2_unit *u);
void w2_act_attack_area(w2_unit *u);
void w2_act_attack_wall(w2_unit *u);
void w2_act_defend(w2_unit *u);
void w2_act_stand_ground(w2_unit *u);
void w2_act_stand_attack(w2_unit *u);
void w2_act_defend_stopped(w2_unit *u);
void w2_act_defend_ground(w2_unit *u);
void w2_act_computer_defend(w2_unit *u);
void w2_act_attack_ground(w2_unit *u);
void w2_act_attack_ground_only(w2_unit *u);
void w2_act_demolish(w2_unit *u);
void w2_act_harvest(w2_unit *u);
void w2_act_return(w2_unit *u);
void w2_act_repair(w2_unit *u);
void w2_act_create_building(w2_unit *u);
void w2_act_unload_all(w2_unit *u);

#endif
