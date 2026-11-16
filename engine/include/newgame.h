/* frank-war2 engine: a new game, everything before tick 0. */
#ifndef W2_NEWGAME_H
#define W2_NEWGAME_H

#include <stdint.h>

/* set while the map loads: units created then are pre-placed and complete */
extern uint8_t w2_map_loading;
int w2_in_setup(void); /* w2_map_loading */

/* runs steps 1-17; 0, or -1 if the map could not be read */
int w2_new_game(void);

#endif
