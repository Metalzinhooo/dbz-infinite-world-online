/* The sounds of the port's own screens: the game's, each where the game itself uses it (sfx.c) */
#ifndef IW_SFX_H
#define IW_SFX_H

enum { SFX_NONE,
       SFX_MOVE, SFX_OK, SFX_BACK, SFX_NO, SFX_WINDOW, SFX_WINDOW_SHUT, SFX_PUT_ON, SFX_TICK,      /* menus */
       SFX_SCREEN, SFX_WHO, SFX_STAGE,                                                          /* the selection */
       SFX_ENTER, SFX_STAND, SFX_CHARGE, SFX_CLASH, SFX_GO,                                                /* the VS screen */
       SFX_LAND, SFX_KEY, SFX_OPEN, SFX_COIN, SFX_PRIZE, SFX_RARE,                             /* the chests */
       SFX_CALL, SFX_END };                                                                     /* a friend's invitation: rung twice */
void sfx_play(int id);
void sfx_play_at(int id, float volume);                    /* 1: as it is */
#endif
