/* A match online (netplay.c): what the game takes from the clock and the disc made alike in both games.
 * The pads alone do not make two games run the same. The game also asks, each step:
 *   - how many vertical blanks have gone by since the last one (its step of time, gp - 0x7610): a machine that was
 *     late once would have moved a little more than the other;
 *   - whether a file has been read yet (its loader, F_0014cff0, one look a step): the faster disc would start the
 *     fight some steps before.
 * While a match goes on, the step of time is the one the scene asks for, and a step that finds a file being read
 * waits for it, so that a file takes the same steps in both. */
#include "game.h"
#ifdef IW_ONLINE_MENU
#include <string.h>
#include "rt.h"
#include "target.h"
#include "netplay.h"

#define GPA(o) ((IW_GP - (o)) & (IW_RAM_SIZE - 1u))
void __real_F_0014cff0(CPU *restrict c, uint8_t *restrict m);
void __real_F_001425f0(CPU *restrict c, uint8_t *restrict m);
void F_00156438(CPU *restrict c, uint8_t *restrict m);      /* ADXF_GetStat(handle) */
void F_001544c8(CPU *restrict c, uint8_t *restrict m);      /* ADXF_GetPtStat(partition) */
void F_00159298(CPU *restrict c, uint8_t *restrict m);      /* ADXM_ExecMain() */
void F_001593e0(CPU *restrict c, uint8_t *restrict m);      /* ADXM_WaitVsync(): this thread sleeps until the next blank */

static int32_t rd32(const uint8_t *m, uint32_t a) { int32_t v; memcpy(&v, m + (a & (IW_RAM_SIZE - 1u)), 4); return v; }
static int16_t rd16(const uint8_t *m, uint32_t a) { int16_t v; memcpy(&v, m + (a & (IW_RAM_SIZE - 1u)), 2); return v; }

/* the loader's look at the file being read (the queue's first, *(gp - 0x7468); its state at + 4: 1, 2 = being read) */
void __wrap_F_0014cff0(CPU *restrict c, uint8_t *restrict m) {
    for (int blanks = 0; netplay_active() && blanks < 60 * 20; blanks++) {
        uint32_t q = (uint32_t)rd32(m, GPA(0x7468));
        if (!q || rd32(m, GPA(0x7484)) != 0) break;         /* (nothing asked for; the drive's error being looked at) */
        int st = rd16(m, q + 4u), kind = m[q & (IW_RAM_SIZE - 1u)];
        if (st != 1 && st != 2) break;
        c->r[4].d[0] = (uint64_t)(int64_t)(kind == 0 ? rd32(m, GPA(0x7450)) : rd32(m, q + 0x44u));
        if (kind == 0) F_00156438(c, m);
        else if (kind == 1) F_001544c8(c, m);
        else break;
        st = (int16_t)c->r[2].w[0];
        if (st != 1 && st != 2) break;
        F_001593e0(c, m);
        F_00159298(c, m);
    }
    __real_F_0014cff0(c, m);
}

/* the end of a step: the wait for its blank, then its time (blanks gone by * gp - 0x7614's length of one) */
void __wrap_F_001425f0(CPU *restrict c, uint8_t *restrict m) {
    __real_F_001425f0(c, m);
    if (!netplay_active()) return;
    float one, t;
    memcpy(&one, m + GPA(0x7614), 4);
    t = (float)(rd32(m, GPA(0x761c)) + 1) * one;
    memcpy(m + GPA(0x7610), &t, 4);
}
#endif
