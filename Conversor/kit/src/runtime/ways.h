/* The arrows of a menu, of a pad's cross and its left stick: one way at a time.
   The stick: the way it leans the most to; that one stays till it is let go or clearly leans another way (a thumb is never
   quite straight). The cross: a second arrow that comes with the first (a thumb that rolls) waits till the first is let go. */
#pragma once
#include <stdint.h>
typedef struct { uint32_t stick, all, late, now, since; } Ways;
static inline uint32_t ways_one(Ways *w, uint32_t b, const uint8_t st[4], uint32_t t) {      /* st: right x, y, left x, y; t: ms */
    enum { UP_ = 0x1000, RIGHT_ = 0x2000, DOWN_ = 0x4000, LEFT_ = 0x8000, PUSH = 72, KEEP = 44, ROLL = 120 };
    const int x = st[2] - 128, y = st[3] - 128, ax = x < 0 ? -x : x, ay = y < 0 ? -y : y;
    const int on = w->stick == UP_ ? -y : w->stick == DOWN_ ? y : w->stick == LEFT_ ? -x : w->stick == RIGHT_ ? x : 0;
    const int aside = w->stick & (UP_ | DOWN_) ? ax : ay;
    if (!w->stick || on < KEEP || (aside >= PUSH && aside * 2 > on * 3))
        w->stick = ax < PUSH && ay < PUSH ? 0 : ax >= ay ? x < 0 ? LEFT_ : RIGHT_ : y < 0 ? UP_ : DOWN_;
    const uint32_t all = (b & 0xF000u) | w->stick, fresh = all & ~w->all;
    uint32_t pick = fresh;
    w->all = all, w->late &= all;
    if (!(w->now & all)) w->now = 0;
    if (w->now && t - w->since <= ROLL) w->late |= fresh, pick = 0;
    else if (!w->now && !fresh) pick = w->late;
    if (pick) w->late &= ~pick, w->now = pick & (~pick + 1), w->since = t;
    return w->now;
}
