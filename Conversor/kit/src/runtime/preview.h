/* The shop's fighters in three dimensions (preview.c). */
#ifndef IW_PREVIEW_H
#define IW_PREVIEW_H
#include <stdint.h>
#ifndef PREVIEW_K                                            /* (a test's: how much larger) */
#define PREVIEW_K 1
#endif
enum { PREVIEW_W = 160 * PREVIEW_K, PREVIEW_H = 138 * PREVIEW_K, FIGHTER_W = 420, FIGHTER_H = 356 };
/* him in this skin (0: in his own clothes), as he is now: R G B A. 0: not yet, or his model cannot be read. To be called
   again and again while he is seen; focus: from nearer */
int preview_get(int skin, int focus, uint32_t *px);
/* a fighter in a skin, standing still, for a small picture: as preview_get's. The last sixty or so are kept */
int preview_thumb(int skin, int chr, uint32_t *px);
/* the profile's: a fighter in the game's own stance for a fight, moving, going round, in a skin (0, or not for him: his own
   clothes). 0: not yet; -1: his model cannot be read */
int preview_fighter(int chr, int skin, uint32_t *px);
void preview_of(int chr);            /* whose demon is shown; -1: each of them */
#endif
