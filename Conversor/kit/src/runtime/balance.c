/* The fight's rules that are ours, not the game's (config/hle.txt: each takes the place of a function of the game's).
 *
 * - The Aura Burst (L2): the disc's, the new one or none (burst.h).
 * - A match online between two games that know them: a tournament's rules, ranked or not (comp.h); offline, in training and versus too.
 * - A match online, of any kind: five health bars for both, whatever was set, and no health capsules (the green ones 108
 *   to 112, + 500 to + 4000). With those rules, none of the six is left but the transformations (300 to 452: 0x234bc0 takes
 *   them from these same six to a fighter's 0x2050; the attacks are elsewhere, its 0xba8). With a game that does not know the tournament's rules,
 *   only the yellow ones are out of a ranked one (kind 1 in the game's table: potions and the like), as before them. A fight's set-up has each player's health, its most, and six capsules (+ 0x10 + 0x50 * player: + 0x28, + 0x2c,
 *   + 0x3a); 0x20f000 goes over them once before the capsules count (0x22a670) and the fighters are made: there it is
 *   all put right, in both games and in who watches.
 * - A room's own rules (netplay.h, NR_), over all this: other bars, every capsule, no transformations, the mod's set.
 * - Frieza's and Cooler's Spaceship (63 to 72: beaten, he comes back with his health as Mecha Frieza, as Meta Cooler) are locked in a
 *   ranked match, and count in any other, online as well when both games know it (np_again). */
#include "rt.h"
#include "game.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "netplay.h"
#include "tune.h"

int select_free_fight(void);              /* select.c: training and versus have the same damage as online */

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
static int again(int id) { return id >= 63 && id <= 72; }
void hle_fight_capsules(CPU *restrict c, uint8_t *restrict m) {
    uint32_t setup = c->r[4].w[0] & (IW_RAM_SIZE - 1u);
#ifdef IW_PC_DEBUG
    if (setup) lab_who(m, setup);
    if (setup && getenv("IW_LAB_CAPS")) { const char *e = getenv("IW_LAB_CAPS"); for (uint32_t k = 0; k < 3 && *e; k++) { const int16_t id = (int16_t)strtol(e, (char **)&e, 10); if (*e == ',') e++; memcpy(m + setup + 0x2au + 2u * k, &id, 2); } }      /* (the bench's: worn from the start, for their moves to be read) */
#endif
    F_0020f000(c, m);
    if (setup && setup < IW_RAM_SIZE - 0x100u && getenv("IW_SF_LOG"))
        for (int s = 0; s < 2; s++) { const uint8_t *q = m + setup + 0x10 + 0x50 * s; char h[0x50 * 2 + 1]; for (int i = 0; i < 0x50; i++) snprintf(h + 2 * i, 3, "%02x", q[i]); rt_log("sf: setup %d: %s", s, h); snprintf(h, 33, "%s", ""); for (int i = 0; i < 16; i++) snprintf(h + 2 * i, 3, "%02x", m[setup + i]); rt_log("sf: top %s", h); }
    burst_begin(m);
#ifdef IW_ONLINE_MENU
    const uint32_t own = netplay_active() ? np_rules() : 0;
    comp_begin(netplay_active() ? np_comp() && nr_get(own, NR_STYLE) ? 1 : np_comp() : getenv("IW_COMP") ? atoi(getenv("IW_COMP")) : select_free_fight() ? 2 : 0);     /* (IW_COMP: to try them alone) */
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
        const Tune *tune = np_tune();
        int32_t health = (nr_get(own, NR_LIFE) || !tune ? nr_bars(own) : tune->v[T_BARS]) * 1000;
#ifdef IW_PC_DEBUG
        if (getenv("IW_LIFE")) health = atoi(getenv("IW_LIFE"));      /* (the test build: a short fight) */
#endif
        memcpy(&was[side], p + 0x28, 4);
        memcpy(p + 0x28, &health, 4), memcpy(p + 0x2c, &health, 4);
        for (int i = 0; i < 6; i++) {
            int16_t id, none = -1;
            memcpy(&id, p + 0x3a + 2 * i, 2);
            const int strict = np_comp() && !nr_get(own, NR_CAPS), out = (form(id) && nr_get(own, NR_FORMS)) || (again(id) && nr_get(own, NR_SHIPS));
            const int let = tune && tune_has(tune->on, id), shut = tune && tune_has(tune->off, id);
            int y = (strict || np_is_ranked()) && yellow(m, id), g = !nr_get(own, NR_CAPS) && health_up(id) && !let, o = out || (shut && id > 0) || (strict && id > 0 && !let && !y && !g && !form(id) && !(np_again() && again(id)));
            if (y || g || o) memcpy(p + 0x3a + 2 * i, &none, 2);
            yellows += y, greens += g, others += o, forms += form(id) && !out;
        }
        for (int i = 0; tune && i < 3; i++) {      /* (the red ones: the ultimate and the two powers) */
            int16_t id, none = 0;              /* (+0x1a the ultimate, +0x1c and +0x1e the powers; 0: none) */
            memcpy(&id, p + 0x1a + 2 * i, 2);
            if (tune_has(tune->off, id)) memcpy(p + 0x1a + 2 * i, &none, 2), others++;
        }
    }
    rt_log("online: %d health bars (%d and %d were set); taken out: %d yellow capsules, %d of health, %d others; transformations kept: %d", nr_bars(own), was[0], was[1], yellows, greens, others, forms);
#else
    (void)setup;
#endif
}
