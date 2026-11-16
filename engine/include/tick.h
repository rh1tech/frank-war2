/* frank-war2 engine: one simulation tick. */
#ifndef W2_TICK_H
#define W2_TICK_H

#include <stdint.h>

extern int w2_mask_counter;
extern uint16_t w2_minimap_timer;

/* (the caller skips it while paused) */
void w2_tick(void);
/* the timer at set-up, and a forced redraw */
void w2_minimap_reset(void);
void w2_minimap_force(void);
/* each tick: 1 if the minimap is redrawn now (`scrolled`: the view moved) */
int w2_minimap_due(int scrolled);
/* after a redraw: the flags of the drawn units are cleared on a timed redraw */
void w2_minimap_drawn(void);

#endif
