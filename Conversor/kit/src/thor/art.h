/* The game's own pictures, read from the player's disc while the game runs: none are stored with the port. */
#ifndef THOR_ART_H
#define THOR_ART_H
#include <stdint.h>
typedef struct { int w, h; uint32_t *px; } Img;          /* bytes R G B A */
enum { ART_CMN, ART_USA };                               /* USR/DATA_CMN.AFS, USR/DATA_USA.AFS */
int art_open(const char *iso);                           /* 0: the disc is there */
Img *art_load(int afs, int file, int sub, int index);    /* sub: the part of a file of several (-1: none); NULL when missing */
uint8_t *art_file(int afs, int file, uint32_t *n);       /* a file whole, its size in n (to be freed) */
Img *art_decode(const uint8_t *b, uint32_t n, uint32_t index);   /* a picture of an #AMT */
Img *art_scale(const Img *s, int w, int h, int flip);    /* a smooth copy, w x h, mirrored when flip */
Img *art_crop(const Img *s, int x, int y, int w, int h);
void art_free(Img *i);
int art_restore(uint32_t *px, const uint32_t pal[256], int w, int h);   /* 1: a picture with its colours out of order, put right */
#endif
