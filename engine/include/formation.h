/* frank-war2 engine: group orders and the formation. */
#ifndef W2_FORMATION_H
#define W2_FORMATION_H

#include "state.h"

/* for the active player's selection and the cell (x, y) */
void w2_formation_start(int x, int y);
/* the cell for unit u (x, y in: the clicked cell) */
void w2_formation_cell(const w2_unit *u, int16_t *x, int16_t *y);
/* the whole group order */
void w2_group_order(int x, int y, w2_unit *target, int order);

void w2_deselect(w2_unit *u);

void w2_right_click(int x, int y, w2_unit *target);

#endif
