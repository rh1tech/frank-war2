/* frank-war2 engine: gold, lumber and oil. */
#ifndef W2_HARVEST_H
#define W2_HARVEST_H

#include "state.h"

int w2_harvest_handler(w2_unit *u); /* order 23 */
int w2_return_handler(w2_unit *u);  /* order 24 */
int w2_enter_handler(w2_unit *u);   /* order 25 */
int w2_leave_handler(w2_unit *u);   /* order 26 */
/* start entering the target building */
void w2_start_entering(w2_unit *u);
/* 1 if the target building took the cargo */
int w2_deliver(w2_unit *u);
/* inside the target building, then current order `order` */
void w2_go_inside(w2_unit *u, int order);

#endif
