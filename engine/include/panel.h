/* frank-war2 engine front end: the command buttons and the PSX command pop-up,
 * target and placement modes. */
#ifndef W2_PANEL_H
#define W2_PANEL_H

#include "state.h"
#include "ui.h"

/* the era's icons; 0 or -1 */
int w2_panel_load(unsigned grh_base);
/* the selection changed: special card, modes and pop-up off */
void w2_panel_reset(void);
/* a new game: everything off, nothing sent */
void w2_panel_clear(void);
/* Square: the pop-up for u */
void w2_panel_popup(w2_unit *u);
int w2_panel_popup_open(void);
int w2_panel_targeting(void);
int w2_panel_placing(void);
/* one frame of input for the pop-up and the modes; 1 if it took the input */
int w2_panel_frame(const w2_ui_input *in, w2_unit *const *sel, int n, int vx, int vy);
void w2_panel_tick(void); /* once a video frame: the highlight's growth */
void w2_panel_draw(w2_unit *const *sel, int n, int vx, int vy, int mx, int my);
void w2_panel_draw_map(w2_unit *const *sel, int n, int vx, int vy); /* the placement box */

#endif
