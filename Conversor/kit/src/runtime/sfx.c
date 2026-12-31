/* The sounds of the port's own screens (sfx.h): all of them the game's, from its menus' bank (always loaded) and its character
   select's (kept by ams.c from the first time it is there). What each is in the game was seen with IW_AMS_LOG=1. */
#include <stdlib.h>
#include "rt.h"
#include "sfx.h"

/* bank, number; the second pair: in the menus' bank, for when the other is not there */
static const struct { int8_t bank, seq, also; float vol; } k_sfx[SFX_END] = {
    [SFX_MOVE] = {0, 2, -1, 1}, [SFX_OK] = {0, 3, -1, 1}, [SFX_BACK] = {0, 5, -1, 1}, [SFX_NO] = {0, 6, -1, 1},
    [SFX_WINDOW] = {0, 21, -1, 1}, [SFX_WINDOW_SHUT] = {0, 22, -1, 1},      /* Skill Edit's list comes and goes */
    [SFX_PUT_ON] = {0, 16, -1, 1},                                          /* a capsule into its place */
    [SFX_TICK] = {0, 18, -1, 1},                                            /* the shop's count */
    [SFX_SCREEN] = {1, 9, 21, 1},                                           /* the two wheels come in */
    [SFX_WHO] = {1, 11, 2, 1}, [SFX_STAGE] = {1, 29, 2, 1},                 /* the wheels turn */
    [SFX_ENTER] = {1, 9, 21, 1}, [SFX_CHARGE] = {1, 10, -1, 1}, [SFX_STAND] = {0, 23, -1, 1}, [SFX_CLASH] = {1, 13, 23, 1}, [SFX_GO] = {0, 22, -1, 1},
    [SFX_LAND] = {0, 23, -1, 1}, [SFX_KEY] = {0, 16, -1, 1}, [SFX_OPEN] = {0, 17, -1, 1},      /* 17: a capsule opens */
    [SFX_COIN] = {0, 18, -1, 1}, [SFX_PRIZE] = {0, 15, -1, 1}, [SFX_RARE] = {0, 0, -1, 1},     /* 15: the results' total, 0: the title's */
    [SFX_CALL] = {0, 20, -1, 1},                                            /* a clear bell of the menus' */
};

void sfx_play_at(int id, float volume) {
    static int log = -1;
    if (log < 0) log = getenv("IW_SFX_LOG") != NULL;
    if (id <= SFX_NONE || id >= SFX_END) return;
    const float vol = k_sfx[id].vol * volume;
    int r = ams_play(k_sfx[id].bank, k_sfx[id].seq, vol);
    if (r < 0 && k_sfx[id].also >= 0) r = ams_play(0, k_sfx[id].also, vol);
    if (log) rt_log("sfx: %d (%d %d) %s at %u ms", id, k_sfx[id].bank, k_sfx[id].seq, r < 0 ? "missing" : "heard", (unsigned)(plat_time_us() / 1000));
}
void sfx_play(int id) { sfx_play_at(id, 1); }
