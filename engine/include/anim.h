/* frank-war2 engine: the animation sequencer. */
#ifndef W2_ANIM_H
#define W2_ANIM_H

#include <stdint.h>
#include "state.h"

#define W2_MOBILE 58

/* the pass-wide states the sleeps read */
extern int8_t w2_anim_haste; /* -1 slowed, +1 hasted, 0 normal */
extern uint8_t w2_anim_loaded;
/* the unit the unit pass is processing: opcodes SOUND, ATTACK and NEUTRAL act on it */
extern w2_unit *w2_cur_unit;

/* the speed tables, per mobile type */
extern uint8_t w2_move_speed[W2_MOBILE], w2_attack_speed[W2_MOBILE], w2_attack_delay[W2_MOBILE];

/* read the script entry (MAINDAT 1115) and, the first time, the speed tables; 0 on success */
int w2_anim_load(void);
/* set animation */
void w2_anim_set_unit(w2_unit *u, int action);
void w2_anim_set_missile(w2_missile *m, int action);
/* one sequencer step; 1 if it reached END */
int w2_anim_step(w2_anim *a);

#endif
