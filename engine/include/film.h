/* frank-war2 engine front end: the PSX films. */
#ifndef W2_FILM_H
#define W2_FILM_H

#include "ui.h"

int w2_film_start(unsigned id);           /* 0, or -1 when the film is not on hand */
int w2_film_frame(const w2_ui_input *in); /* one video frame; 0 when it has ended */
int w2_film_stopped(void);                /* it was stopped (Cross or Start) */

#endif
