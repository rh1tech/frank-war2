/* frank-war2 engine: the PK_CHEAT effects and the kill score
 *. */
#ifndef W2_CHEATS_H
#define W2_CHEATS_H

#include <stdint.h>
#include "state.h"
#include "world.h"

extern uint32_t w2_player_score[W2_PLAYER_SLOTS];
extern uint16_t w2_kills_men[W2_PLAYER_SLOTS], w2_kills_buildings[W2_PLAYER_SLOTS];

/* the new cheat word from player `from` */
void w2_apply_cheats(uint32_t bits, int from);

void w2_score_kill(int owner, const w2_unit *target);

#endif
