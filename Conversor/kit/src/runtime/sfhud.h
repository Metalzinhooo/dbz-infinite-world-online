/* The "Modern" fight bars (Fight bars in the menu): the port's own health, ki, names and faces, drawn over the game's
   picture by ui.c (sfhud_draw.h) while the game's own panels and timer are moved off the screen (ux.c). Only this
   player's screen: nothing the two games of an online fight compare is touched. */
#ifndef IW_SFHUD_H
#define IW_SFHUD_H
#include <stdint.h>
typedef struct { float hp, max, ki, kimax, tired; int chr, look, big; } SfSide;   /* big: how many of the seven blocks of ki stand tall, the level of the form he is in */
typedef struct { SfSide s[2]; float time; char name[2][16]; uint64_t at; int blows[2]; float hurt[2]; } SfHud;   /* time below 0: no limit; the combo each one is TAKING: its blows, 0 none, and what it took */
void sfhud_hurt(int side, float lost);   /* comp.h: a blow took this much from him */
int sfhud_get(SfHud *out);               /* ux.c: 1 while a fight's bars are on the screen and the style is this one */
const char *np_hud_name(int side);       /* netplay.c: "" when nobody is known by name */
#endif
