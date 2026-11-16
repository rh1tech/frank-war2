/* frank-war2 engine front end: the PSX language select. */
#ifndef W2_LANGUAGE_H
#define W2_LANGUAGE_H

#include "ui.h"

void w2_lang_start(void);
int w2_lang_frame(const w2_ui_input *in); /* 0 when chosen */
int w2_lang_chosen(void);                 /* 0 English, 1 German, 2 French, 3 Spanish, 4 Italian */

#endif
