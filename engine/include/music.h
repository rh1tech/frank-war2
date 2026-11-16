/* frank-war2 engine: the music streams of REDDAT.
 *
 * w2_music_follow and w2_music_pump read the archive (the thread that reads
 * the other archives); w2_music_mix only takes decoded samples, so a front
 * may call it from its audio thread with the other two under its lock. */
#ifndef W2_MUSIC_H
#define W2_MUSIC_H

#include <stdint.h>

int w2_music_have(void);  /* REDDAT is open */
void w2_music_follow(void); /* the song the flow asks for (w2_flow_song) */
void w2_music_pump(void);   /* decode ahead */
/* add the music to n output samples at `rate` (right NULL: one mono channel) */
void w2_music_mix(int16_t *left, int16_t *right, int n, int rate);

#endif
