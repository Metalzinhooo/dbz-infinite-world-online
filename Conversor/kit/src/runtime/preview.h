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
/* the same as large as it is shown (w x h, not over SHARP_MOST points), drawn with the selection's care */
enum { SHARP_MOST = 400 * 400 };
int preview_sharp(int skin, int chr, int w, int h, uint32_t *px);
/* his head and shoulders, for the fight's modern bars (skin 0: his own clothes); as preview_thumb's */
int preview_face(int skin, int chr, uint32_t *px);
/* the same in pixel art, for the classic bars: PIXEL_W x PIXEL_H, 0 where there is nothing of him (px has room for a whole
   PREVIEW_W x PREVIEW_H; the first PIXEL_W * PIXEL_H are written in rows of PIXEL_W) */
enum { PIXEL_W = 60, PIXEL_H = 69 };
int preview_pixel(int chr, uint32_t *px);
/* the profile's: a fighter in the game's own stance for a fight, moving, going round, in a skin (0, or not for him: his own
   clothes). 0: not yet; -1: his model cannot be read */
int preview_fighter(int chr, int skin, uint32_t *px);
/* the training menu's: the two who fight, side by side, the first looking right and the second left, to one scale. Each in a
   move of the game's own (those all of them have; below 0 his stance), at: how far into it, 0 to 1. Bits 1 and 2: whose
   picture there is; to be called again and again while they are seen */
enum { PAIR_W = 480, PAIR_H = 300, PAIR_BLOW = 237, PAIR_OWN = 1000 };
#define PAIR_HIT .4f                      /* a blow of his own (move: PAIR_OWN, PAIR_OWN + 1) lands at this part of it */
typedef struct { int chr, skin, costume, form, move; float at; } PvActor;
int preview_pair(const PvActor a[2], uint32_t px[2][PAIR_W * PAIR_H]);
/* the selection's and the VS screen's: a fighter in a picture as large as asked for (w x h), drawn with more care. Odd slots are
   turned round, to look left; two slots of the same parity share his model. a.at below 0: moving in his stance (a.move below 0),
   and to be called again and again. close: 0 all of him, else his face alone, that near; rim: the light from behind. have: the
   number of the picture px holds already; returns the number of the one there is now (written to px if it is another), 0 none */
enum { LARGE_N = 6 };
typedef struct { PvActor a; int w, h; float close, turn; uint32_t rim; } PvLarge;
float preview_low(int slot);              /* slots 0 and 1 are drawn at their height in the game: how far his head is below the tallest's, in heights of the picture */
int preview_large(int slot, const PvLarge *l, uint32_t *px, int have);
void preview_of(int chr);            /* whose demon is shown; -1: each of them */
#endif
