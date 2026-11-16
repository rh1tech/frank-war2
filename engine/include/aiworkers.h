/* frank-war2 engine: the computer's worker and tanker strategy. */
#ifndef W2_AIWORKERS_H
#define W2_AIWORKERS_H

#include "state.h"

void w2_ai_workers_reset(void);
/* a dying computer worker: its tasks are cleared */
void w2_ai_worker_lost(w2_unit *u);
/* 1 if an order was given */
int w2_worker_strategy(w2_unit *u);
/* the "can build" table: slot p may build type (either race's number) */
int w2_can_build(int p, int type);

#endif
