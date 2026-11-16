/* frank-war2 engine: the AI's tactics. */
#ifndef W2_AITACTICS_H
#define W2_AITACTICS_H

#include "state.h"

/* with a destination; 1 on success */
int w2_ai_set_order(w2_unit *u, int order, w2_point at);
/* without one (the destination is the unit's cell) */
int w2_ai_set_order_here(w2_unit *u, int order);

void w2_ai_unit_init(w2_unit *u);
/* a unit got on its transport */
void w2_ai_boarded(w2_unit *u);
/* a passive unit called to help */
void w2_ai_set_attack(w2_unit *u);

void w2_ai_sub_alert(w2_unit *u);

void w2_ai_tactics_step(void);

#endif
