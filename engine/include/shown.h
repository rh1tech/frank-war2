/* frank-war2 engine: the display update's effects on the state. */
#ifndef W2_SHOWN_H
#define W2_SHOWN_H

/* after the snapshot of a tick, before the next tick: the seen markers and the missiles'
 * drawn flags, from the state at the end of the tick */
void w2_shown_pass(void);

#endif
