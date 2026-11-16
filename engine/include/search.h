/* frank-war2 engine: the path search and a path's steps. */
#ifndef W2_SEARCH_H
#define W2_SEARCH_H

#include "state.h"

/* compute a path if the unit's is used up; 1 if it has a next step */
int w2_path_compute(w2_unit *u);
/* the cell of the path's next step; 0 if the path is used up */
int w2_path_next(const w2_unit *u, w2_point *next);
/* take the next step if its cell is passable: face it and advance the index */
int w2_path_take(w2_unit *u, w2_point *next);
/* mark the path used up */
void w2_path_reset(w2_unit *u);

#endif
