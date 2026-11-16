/* frank-war2 engine: the y-sorted unit list and its window search
 *. */
#ifndef W2_PRILIST_H
#define W2_PRILIST_H

#include "state.h"

extern w2_unit *w2_pri[W2_UNIT_SLOTS + 1]; /* NULL after the last entry */
extern int w2_pri_count;

void w2_pri_clear(void);
void w2_pri_insert(w2_unit *u);
void w2_pri_remove(const w2_unit *u);
void w2_pri_sort(void);
/* the entries for cell rows y0..y1; 0 if none, else *first..*last (indices) */
int w2_pri_window(int y0, int y1, int *first, int *last);

#endif
