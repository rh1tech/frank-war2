/* frank-war2 engine: the frames of a game. */
#ifndef W2_PLAY_H
#define W2_PLAY_H

#include <stdint.h>

/* ticks 0 and 1 with the forced minimap between. The caller then installs
 * its packet handling and processes the first packet turn itself (step 6). */
void w2_play_start(void);

/* one video frame of the main loop: 1 if it ran a game step (a packet turn and a tick) */
int w2_play_frame(void);

#endif
