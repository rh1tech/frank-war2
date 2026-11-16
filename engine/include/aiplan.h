/* frank-war2 engine: the AI's build-list marks, its unit alerts and the
 * strategy pass schedule. */
#ifndef W2_AIPLAN_H
#define W2_AIPLAN_H

#include "state.h"

/* "at map start", steps 1–3 */
void w2_ai_start(void);
/* the built-flag recompute from existing buildings (step 4) */
void w2_ai_mark_existing(void);
/* the strategy pass, every tick */
void w2_ai_strategy_pass(void);
/* and the kill side */
void w2_ai_unit_created(w2_unit *u);
void w2_ai_unit_killed(w2_unit *u);
/* "requesting" for a slot without workers */
void w2_ai_request_next(int slot);

#endif
