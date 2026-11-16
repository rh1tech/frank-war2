/* frank-war2 engine: the victory check, the mission routines and set-ups, and
 * the rescue counters. */
#ifndef W2_VICTORY_H
#define W2_VICTORY_H

#include <stdint.h>
#include "world.h"


extern uint16_t w2_rescued[W2_PLAYER_SLOTS], w2_captured[W2_PLAYER_SLOTS];
/* the condition word C, the rescue target, O9's target region */
extern uint16_t w2_vic_condition, w2_vic_target, w2_vic_region;

/* choose C, the target and the routine for the game (mission index, or
 * -1 for a custom or multiplayer game) */
void w2_victory_choose(int mission);
/* the set-ups, before tick 0 */
void w2_victory_setup(void);

void w2_victory_step(void);
/* O9 needs the circle of power's region */
int w2_victory_wants_region(void);

#endif
