/* The menu after a fight of a match online, as thor/ui_again.h shows it (runtime/rematch.c has what it does). */
#ifndef REMATCH_H
#define REMATCH_H
#include <stdint.h>
#include "netplay.h"
typedef struct {
    NpVote v;                       /* the judge's board; row and ok: with this player's own arrow as it is now */
    uint32_t since, closed;         /* ms: when it opened, when what was decided began (0: still open) */
    int gone;                       /* the other player went away */
    int won[2], need;               /* the fights each has won since they met; how many decide the set, 0 there is none */
    int winner;                     /* the last fight's: 0, 1, anything else a draw */
    int ranked, room, stake;
    int points[7], counted;         /* a ranked fight's points (np_points), once they are told */
    char text[96];                  /* what was decided, in words */
} Rematch;
int rematch_view(Rematch *out);     /* 0: it is not on the screen */
int rematch_on(void);
void rematch_point(int row, int hit);       /* the pointer is over this row; a click */
/* the entrances before a fight online: they are left out when both players ask for it */
int skip_view(int asked[2], int *side);     /* 0: nothing to show; 1 they are on, 2 both asked. side: this player's, -1 who watches */
/* the winner's scene, of any fight: who (0, 1) and which fighter; -1: it is not on */
int winner_view(int *chr);
#endif
