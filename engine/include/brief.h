/* frank-war2 engine front end: the PSX mission start: the travel map and the briefing desk
 *. */
#ifndef W2_BRIEF_H
#define W2_BRIEF_H

#include "ui.h"

void w2_brief_start(int mission); /* mission index 0..51 */
void w2_brief_finale(int race, int portal);
void w2_brief_credits(void);
int w2_brief_frame(const w2_ui_input *in); /* one frame; 0 when the mission should start */
int w2_brief_desk(void);                   /* past the travel map (no music: the speech) */
int w2_brief_music(void);                  /* the travel map: the act theme plays */

#endif
