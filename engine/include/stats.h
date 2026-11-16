/* frank-war2 engine front end: the PSX mission-end statistics screen. */
#ifndef W2_STATS_H
#define W2_STATS_H

#include <stdint.h>
#include "ui.h"

/* victory or not; mission: the campaign mission index, or -1 in a custom game; the campaign score
 * after this game; cheated: the local player sent a cheat word */
void w2_stats_start(int victory, int mission, uint32_t campaign_score, int cheated);
int w2_stats_frame(const w2_ui_input *in); /* 0 when it is over */

#endif
