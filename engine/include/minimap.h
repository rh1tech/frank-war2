/* frank-war2 engine front end: the minimap. */
#ifndef W2_MINIMAP_H
#define W2_MINIMAP_H

extern int w2_minimap_shown;
extern int w2_minimap_held; /* a dialog is open: not drawn */

/* the era's palette, border and tile colours; 0 or -1 */
int w2_minimap_load(int era);
void w2_minimap_draw(int vx, int vy);
/* the map cell at screen (mx, my), 1 if it is on the minimap's area */
int w2_minimap_cell(int mx, int my, int *cx, int *cy);

#endif
