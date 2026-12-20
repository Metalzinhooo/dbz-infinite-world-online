/* The fight's rules that are ours, not the game's (config/hle.txt: each takes the place of a function of the game's).
 *
 * - The Aura Burst (L2) does not exist, in any mode and for nobody, the computer included. The game has it as one more
 *   step of each fighter's tree of moves, marked 0x4000 (0x223f50 begins it, its action 0x35), and 0x200e40 says whether
 *   a step may be done (the form, the ki, the capsules): for that one, never. Pressing L2 is as without the ki for it.
 * - A match online, of any kind: five health bars for both, whatever was set, and no health capsules (the green ones 108
 *   to 112, + 500 to + 4000). A ranked one has no yellow capsules either (kind 1 in the game's table: potions and the
 *   like). A fight's set-up has each player's health, its most, and six capsules (+ 0x10 + 0x50 * player: + 0x28, + 0x2c,
 *   + 0x3a); 0x20f000 goes over them once before the capsules count (0x22a670) and the fighters are made: there it is
 *   all put right, in both games and in who watches. */
#include "rt.h"
#include "game.h"
#include <stdio.h>
#include <string.h>
#include "netplay.h"

void F_00200e40(CPU *restrict c, uint8_t *restrict m);
void F_0020f000(CPU *restrict c, uint8_t *restrict m);

#define STEP_BURST 0x4000u
void hle_step_may(CPU *restrict c, uint8_t *restrict m) {      /* (the step, the fighter) */
    uint32_t what;
    memcpy(&what, m + ((c->r[4].w[0] + 8u) & (IW_RAM_SIZE - 1u)), 4);
    if (what & STEP_BURST) c->r[2].d[0] = 0;
    else F_00200e40(c, m);
}

#define CAPSULES 0x473b40u   /* the game's table: 793 of 16 bytes, + 2 its number, + 4 its kind */
static int yellow(const uint8_t *m, int id) {
    for (uint32_t a = CAPSULES; id > 0 && a < CAPSULES + 793u * 16u; a += 16) {
        int16_t n;
        memcpy(&n, m + a + 2, 2);
        if (n == id) return m[a + 4] == 1;
    }
    return 0;
}
static int health_up(int id) { return id >= 108 && id <= 112; }
void hle_fight_capsules(CPU *restrict c, uint8_t *restrict m) {
    uint32_t setup = c->r[4].w[0] & (IW_RAM_SIZE - 1u);
    F_0020f000(c, m);
#ifdef IW_ONLINE_MENU
    if (!setup || setup > IW_RAM_SIZE - 0x100u || !netplay_active()) return;
    int yellows = 0, greens = 0, was[2];
    for (uint32_t side = 0; side < 2; side++) {
        uint8_t *p = m + setup + 0x10u + 0x50u * side;
        int32_t health = ONLINE_BARS * 1000;
        memcpy(&was[side], p + 0x28, 4);
        memcpy(p + 0x28, &health, 4), memcpy(p + 0x2c, &health, 4);
        for (int i = 0; i < 6; i++) {
            int16_t id, none = -1;
            memcpy(&id, p + 0x3a + 2 * i, 2);
            int y = np_is_ranked() && yellow(m, id), g = health_up(id);
            if (y || g) memcpy(p + 0x3a + 2 * i, &none, 2);
            yellows += y, greens += g;
        }
    }
    rt_log("online: five health bars (%d and %d were set); taken out: %d yellow capsules, %d of health", was[0], was[1], yellows, greens);
#else
    (void)setup;
#endif
}
