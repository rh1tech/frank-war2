/* frank-war2 engine: the AI's casters. */
#ifndef W2_AISPELLS_H
#define W2_AISPELLS_H

#include "state.h"

/* "nearest enemy" */
w2_unit *w2_ai_nearest_enemy(const w2_unit *u);
/* 1 if a cast (or the eye, attack back, go home) was ordered */
int w2_ai_cast(w2_unit *caster);

#endif
