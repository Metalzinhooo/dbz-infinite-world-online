/* The fight's rules that are ours, not the game's (config/hle.txt: each takes the place of a function of the game's).
 *
 * - The Aura Burst (L2): the disc's, the new one or none (burst.h).
 * - A match online between two games that know them: a tournament's rules, ranked or not (comp.h).
 * - A match online, of any kind: five health bars for both, whatever was set, and no health capsules (the green ones 108
 *   to 112, + 500 to + 4000). With those rules, none of the six is left but the transformations (300 to 452: 0x234bc0 takes
 *   them from these same six to a fighter's 0x2050; the attacks are elsewhere, its 0xba8). With a game that does not know the tournament's rules,
 *   only the yellow ones are out of a ranked one (kind 1 in the game's table: potions and the like), as before them. A fight's set-up has each player's health, its most, and six capsules (+ 0x10 + 0x50 * player: + 0x28, + 0x2c,
 *   + 0x3a); 0x20f000 goes over them once before the capsules count (0x22a670) and the fighters are made: there it is
 *   all put right, in both games and in who watches. */
#include "rt.h"
#include "game.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "netplay.h"

void F_00200e40(CPU *restrict c, uint8_t *restrict m);
void F_0020f000(CPU *restrict c, uint8_t *restrict m);

#include "burst.h"
#include "comp.h"
#ifdef IW_PC_DEBUG
#include "lab.h"
#endif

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
static int form(int id) { return id >= 300 && id <= 452; }     /* (as 0x234bc0 has it) */
void hle_fight_capsules(CPU *restrict c, uint8_t *restrict m) {
    uint32_t setup = c->r[4].w[0] & (IW_RAM_SIZE - 1u);
#ifdef IW_PC_DEBUG
    if (setup) lab_who(m, setup);
#endif
    F_0020f000(c, m);
    burst_begin(m);
#ifdef IW_ONLINE_MENU
    comp_begin(netplay_active() ? np_comp() : getenv("IW_COMP") ? atoi(getenv("IW_COMP")) : 0);     /* (IW_COMP: to try them alone) */
    if (s_comp || s_champ) s_burst = BU_OFF;
#endif
#ifdef IW_ONLINE_MENU
    if (!setup || setup > IW_RAM_SIZE - 0x100u || !netplay_active()) return;
#ifdef IW_PC_DEBUG
    if (getenv("IW_EQUIP")) for (uint32_t side = 0; side < 2; side++) memcpy(m + setup + 0x4au + 0x50u * side, (const int16_t[6]){5, 107, 112, 113, 77, 50}, 12);      /* (the test build: something to take out) */
#endif
    int yellows = 0, greens = 0, others = 0, forms = 0, was[2];
    for (uint32_t side = 0; side < 2; side++) {
        uint8_t *p = m + setup + 0x10u + 0x50u * side;
        int32_t health = ONLINE_BARS * 1000;
#ifdef IW_PC_DEBUG
        if (getenv("IW_LIFE")) health = atoi(getenv("IW_LIFE"));      /* (the test build: a short fight) */
#endif
        memcpy(&was[side], p + 0x28, 4);
        memcpy(p + 0x28, &health, 4), memcpy(p + 0x2c, &health, 4);
        for (int i = 0; i < 6; i++) {
            int16_t id, none = -1;
            memcpy(&id, p + 0x3a + 2 * i, 2);
            int y = (s_champ || np_is_ranked()) && yellow(m, id), g = health_up(id), o = s_champ && id > 0 && !y && !g && !form(id);
            if (y || g || o) memcpy(p + 0x3a + 2 * i, &none, 2);
            yellows += y, greens += g, others += o, forms += form(id);
        }
    }
    rt_log("online: five health bars (%d and %d were set); taken out: %d yellow capsules, %d of health, %d others; transformations kept: %d", was[0], was[1], yellows, greens, others, forms);
#else
    (void)setup;
#endif
}
