/* The Aura Burst (L2), part of balance.c (the config/hle.txt functions there each take the place of a function of the
 * game's). BU_GAME as the disc has it; BU_NEW once a fight, its teleports and dodges at their usual price (ki, and the
 * teleport's fatigue), its blow open to a teleport; BU_OFF not there. The story has the game's, versus and training what
 * the player chose, and a match online none. */
#include "../thor/config.h"
void F_00200e40(CPU *restrict c, uint8_t *restrict m);
void F_0022e090(CPU *restrict c, uint8_t *restrict m);
void F_00223830(CPU *restrict c, uint8_t *restrict m);
void F_00204ac0(CPU *restrict c, uint8_t *restrict m);
void F_0022e1d0(CPU *restrict c, uint8_t *restrict m);
void F_002165b0(CPU *restrict c, uint8_t *restrict m);
void F_00210e00(CPU *restrict c, uint8_t *restrict m);
void F_002351b0(CPU *restrict c, uint8_t *restrict m);
void F_00235010(CPU *restrict c, uint8_t *restrict m);
int np_comp(void);          /* netplay.c: both games of this match have the same rules of ours (comp.h): 0 none, 1 the mod's (not in use), 2 a tournament's */

enum { BU_GAME, BU_NEW, BU_OFF };
#define STEP_BURST 0x4000u  /* the mark of its step in a fighter's tree of moves (0x223f50 begins it) */
#define F_BURST 0x2091u     /* in a fighter: the burst is on */
#define SCREEN 0x5c0c90u    /* the progress's first byte: the screen (ux.c: 6 the duel, 8 training, 14 to 18 the story) */
static int s_burst = BU_OFF, s_used[2], s_comp, s_champ, s_ult_used[2];
static struct { uint32_t who, foe; } s_tp, s_dodge;      /* asked for in the burst: to be paid if it is done */

static uint32_t at(uint32_t a) { return a & (IW_RAM_SIZE - 1u); }
static uint32_t word(const uint8_t *m, uint32_t a) { uint32_t v; memcpy(&v, m + at(a), 4); return v; }
static float num(const uint8_t *m, uint32_t a) { float v; memcpy(&v, m + at(a), 4); return v; }
static int side_of(const uint8_t *m, uint32_t who) { return (int)(word(m, who + 0x1380u) & 1u); }

/* 0x2351b0 (ki) or 0x235010 (fatigue) of the game's, with every register given back */
static void give(CPU *restrict c, uint8_t *restrict m, void (*f)(CPU *restrict, uint8_t *restrict), uint32_t who, float n, int how) {
    const CPU was = *c;
    c->r[4].sd[0] = (int32_t)who, c->r[5].sd[0] = how, c->f[12] = n;
    f(c, m);
    *c = was;
}
static void pay(CPU *restrict c, uint8_t *restrict m, uint32_t who, uint32_t foe, float ki, int fatigue, const char *what) {
    const float had = num(m, who + 0x185cu);
    give(c, m, F_002351b0, who, ki, 8);                  /* (8: the capsules that make it cheaper) */
    if (fatigue) give(c, m, F_00235010, who, 100.f, 0);
    if (foe) give(c, m, F_002351b0, foe, -200.f, 0);
    rt_log("burst: player %d paid for a %s: ki %.0f to %.0f", side_of(m, who) + 1, what, had, num(m, who + 0x185cu));
}

/* a step that is an ultimate (a super of the sides has 0x10000 or 0x20000 as well); with the competitive rules, one a match */
static int ultimate(const uint8_t *m, uint32_t step) { return step && (word(m, step + 8u) & 0x38000u) == 0x8000u; }
static void dearer(uint8_t *m, uint32_t step);              /* comp.h */
void hle_step_may(CPU *restrict c, uint8_t *restrict m) {      /* (the step, the fighter) */
    dearer(m, c->r[4].w[0]);
    if ((word(m, c->r[4].w[0] + 8u) & STEP_BURST) && (s_burst == BU_OFF || (s_burst == BU_NEW && s_used[side_of(m, c->r[5].w[0])])))
        c->r[2].d[0] = 0;
    else if (s_comp && s_ult_used[side_of(m, c->r[5].w[0])] && ultimate(m, c->r[4].w[0]) && !ultimate(m, word(m, c->r[5].w[0] + 0x1830u))) c->r[2].d[0] = 0;
    else F_00200e40(c, m);
}
/* its run: from its first step the burst is on, and used */
void hle_burst_go(CPU *restrict c, uint8_t *restrict m) {
    const uint32_t who = c->r[4].w[0], was = m[at(who + F_BURST)];
    F_00210e00(c, m);
    if (!was && m[at(who + F_BURST)]) {
        s_used[side_of(m, who)] = 1;
        rt_log("burst: player %d has it, ki %.0f", side_of(m, who) + 1, num(m, who + 0x185cu));
    }
}
/* may the one hit teleport (the victim; the attacker, or none for a beam; the blow's marks, 0x80 no teleport)? In the
   burst the game says yes without the ki, and then takes none: asked as out of it, and paid when the buttons do it */
static void tp_may(CPU *restrict c, uint8_t *restrict m);
#ifdef IW_PC_DEBUG
static void lab_tp(int side, int may);
#endif
void hle_tp_may(CPU *restrict c, uint8_t *restrict m) {
#ifdef IW_PC_DEBUG
    const uint32_t who = c->r[4].w[0];
#endif
    tp_may(c, m);
#ifdef IW_PC_DEBUG
    lab_tp(side_of(m, who), (int)c->r[2].w[0]);
#endif
}
static void tp_may(CPU *restrict c, uint8_t *restrict m) {
    const uint32_t who = c->r[4].w[0], foe = c->r[5].w[0];
    const uint8_t on = m[at(who + F_BURST)];
    s_tp.who = 0;
    if (s_burst != BU_NEW) {
        /* (the disc has no teleport for Hercule, Videl, Great Saiyaman 2 and Pan while they are thrown: a tournament's rules do) */
        const uint32_t id = word(m, who + 0xb8cu), any = 0;
        const int late = s_champ && (id == 14u || id == 15u || id == 55u || id == 56u);
        if (late) memcpy(m + at(who + 0xb8cu), &any, 4);
        F_0022e090(c, m);
        if (late) memcpy(m + at(who + 0xb8cu), &id, 4);
        return;
    }
    if (foe && (c->r[6].w[0] & 0x80u)) {
        const uint32_t step = word(m, foe + 0x1830u);
        if (step && (word(m, step + 8u) & STEP_BURST)) c->r[6].w[0] &= ~0x80u;
    }
    m[at(who + F_BURST)] = 0;
    F_0022e090(c, m);
    m[at(who + F_BURST)] = on;
    if (on && c->r[2].w[0]) s_tp.who = who, s_tp.foe = foe;
}
static void tp_done(CPU *restrict c, uint8_t *restrict m, uint32_t who) {
    if (s_tp.who && s_tp.who == who && c->r[2].w[0]) pay(c, m, who, s_tp.foe, 3000.f, 1, "teleport");
    s_tp.who = 0;
}
void hle_tp_pad(CPU *restrict c, uint8_t *restrict m) { const uint32_t who = c->r[4].w[0]; F_00223830(c, m); tp_done(c, m, who); }
void hle_tp_cpu(CPU *restrict c, uint8_t *restrict m) { const uint32_t who = c->r[4].w[0]; F_00204ac0(c, m); tp_done(c, m, who); }
/* the same for the dodge: paid as its state begins */
void hle_dodge_may(CPU *restrict c, uint8_t *restrict m) {
    const uint32_t who = c->r[4].w[0], foe = c->r[5].w[0];
    const uint8_t on = m[at(who + F_BURST)];
    s_dodge.who = 0;
    if (s_burst != BU_NEW || !on) { F_0022e1d0(c, m); return; }
    m[at(who + F_BURST)] = 0;
    F_0022e1d0(c, m);
    m[at(who + F_BURST)] = on;
    if (c->r[2].w[0]) s_dodge.who = who, s_dodge.foe = foe;
}
void hle_dodge_go(CPU *restrict c, uint8_t *restrict m) {
    const uint32_t who = c->r[4].w[0];
    if (s_dodge.who && s_dodge.who == who) pay(c, m, who, s_dodge.foe, 300.f, 0, "dodge");
    s_dodge.who = 0;
    F_002165b0(c, m);
}
/* (hle_fight_capsules: a fight being set up) */
static void burst_begin(const uint8_t *m) {
    static const char *const say[] = {"the game's", "the new one", "off"};
    const int screen = m[SCREEN];
    s_burst = screen >= 14 && screen <= 18 ? BU_GAME : g_cfg[CF_BURST];
#ifdef IW_ONLINE_MENU
    if (netplay_active()) s_burst = BU_OFF;
#endif
    s_used[0] = s_used[1] = 0, s_tp.who = s_dodge.who = 0;
    rt_log("burst: %s in this fight (screen %d)", say[s_burst], screen);
}
