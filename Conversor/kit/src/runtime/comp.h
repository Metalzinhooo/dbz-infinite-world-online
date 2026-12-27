/* The rules of a match online, part of balance.c (the config/hle.txt functions there each take the place of a function of
 * the game's), only when both games know them (np_comp). There are two sets:
 *
 * s_champ, every match, ranked or not: a tournament's. The fight itself is the disc's; what changes is what a tournament says before
 * it: no Aura Burst, five bars, no capsules worn but the transformations (balance.c), not the World Tournament's stage (stagevote.c),
 * and Pikkon's three kicks in one press (below).
 *
 * s_comp, in no match now (the test build's IW_COMP=1 has it): what the Budokai 4 mod plays, with numbers of our own:
 *  - no Aura Burst (burst.h: BU_OFF);
 *  - every blow taken gives some ki back, to teleport or dodge out of an endless combo;
 *  - less fatigue from damage, gone sooner, and one who is worn out is let go after so many blows;
 *  - an ultimate once a match for each, and no more than ULT_MOST of damage;
 *  - the damage of the wall, of a fully charged blow and of a pursuit's (state 0x28, the teleport after who was thrown) is not made small by the combo;
 *  - dashes and side steps are faster. */
void F_002353b0(CPU *restrict c, uint8_t *restrict m);
void F_00221a20(CPU *restrict c, uint8_t *restrict m);
void F_00223f50(CPU *restrict c, uint8_t *restrict m);
void F_0022f7e0(CPU *restrict c, uint8_t *restrict m);
void F_0022df10(CPU *restrict c, uint8_t *restrict m);
void F_00212530(CPU *restrict c, uint8_t *restrict m);
void F_00212160(CPU *restrict c, uint8_t *restrict m);
void F_002118f0(CPU *restrict c, uint8_t *restrict m);
void F_00211cc0(CPU *restrict c, uint8_t *restrict m);
void F_0021d9c0(CPU *restrict c, uint8_t *restrict m);
void F_0021ce60(CPU *restrict c, uint8_t *restrict m);
void F_0022e9a0(CPU *restrict c, uint8_t *restrict m);
void F_0022b270(CPU *restrict c, uint8_t *restrict m);

#define KI_BLOW 75.f        /* ki to who takes a blow... */
#define KI_PER_DAMAGE .25f  /* ...and for each point of its damage */
#define FATIGUE_HIT .6f     /* of the fatigue that damage gives */
#define FATIGUE_REST 10.f   /* times as fast as it goes away alone */
#define WORN_BLOWS 10       /* so many taken while worn out, and no longer worn out */
#define ULT_MOST 1500       /* (a bar and a half) */
#define GLIDE 1.25f
#ifdef IW_PC_DEBUG                  /* (the test build may ask for smaller ones, to see them work) */
static int comp_try(const char *k, int no) { const char *e = getenv(k); return e ? atoi(e) : no; }
#undef WORN_BLOWS
#define WORN_BLOWS comp_try("IW_WORN", 10)
#undef ULT_MOST
#define ULT_MOST comp_try("IW_ULT", 1500)
#endif
static int s_chase[2], s_ult_live[2], s_ult_done[2], s_worn[2], s_full_blow, s_in_damage;

static void comp_begin(int kind) {
    s_comp = kind == 1, s_champ = kind == 2, s_full_blow = s_in_damage = 0;
    memset(s_ult_used, 0, sizeof s_ult_used), memset(s_ult_live, 0, sizeof s_ult_live);
    memset(s_chase, 0, sizeof s_chase), memset(s_ult_done, 0, sizeof s_ult_done), memset(s_worn, 0, sizeof s_worn);
    if (kind) rt_log("comp: %s rules in this fight", s_champ ? "a tournament's" : "the mod's");
}
/* a fighter's next step begins, if there is one */
void hle_step_go(CPU *restrict c, uint8_t *restrict m) {
    const uint32_t who = c->r[4].w[0], was = word(m, who + 0x1830u);
    F_00223f50(c, m);
    const uint32_t now = word(m, who + 0x1830u);
    if (!s_comp || !now || now == was) return;
    const int side = side_of(m, who), ult = ultimate(m, now);
    if (ult && !s_ult_live[side]) {
        s_ult_used[side] = 1, s_ult_done[side] = 0;
        rt_log("comp: player %d's ultimate, the only one", side + 1);
    }
    s_ult_live[side] = ult;
}
/* a fighter's blows, each frame (0xcbc its state); in it, 5 is the sound of a fully charged one, just before its damage */
void hle_blow(CPU *restrict c, uint8_t *restrict m) {
    const uint32_t who = c->r[4].w[0];
    { extern void trainhud_blow(const uint8_t *m, uint32_t who); trainhud_blow(m, who); }
    if (s_comp && m[at(who + 0xcbcu)] == 0x28u) s_chase[side_of(m, who)] = 1;
    s_full_blow = 0;
    F_00221a20(c, m);
    s_full_blow = 0;
}
void hle_fx_blow(CPU *restrict c, uint8_t *restrict m) {
    if (c->r[5].w[0] == 5u) s_full_blow = 1;
    F_0022f7e0(c, m);
}
/* one worn out (0x1876) and hit WORN_BLOWS times: as 0x22f710 ends it, a bar of ki and no fatigue */
static void let_go(CPU *restrict c, uint8_t *restrict m, uint32_t who) {
    const float ki = num(m, who + 0x185cu);
    if (ki < 1000.f) give(c, m, F_002351b0, who, ki - 1000.f, 0);
    give(c, m, F_00235010, who, -1000.f, 0);
    const CPU was = *c;
    c->r[4].sd[0] = (int32_t)who, c->r[5].sd[0] = 0, c->r[6].sd[0] = 0;
    F_0022df10(c, m);
    *c = was;
    rt_log("comp: player %d was worn out for %d blows: let go", side_of(m, who) + 1, WORN_BLOWS);
}
/* (the victim; the damage; its marks; 1 a beam's) */
#ifdef IW_PC_DEBUG
static void lab_hit(int side, float lost, uint32_t marks, int combo, int step);
#endif
static void damage(CPU *restrict c, uint8_t *restrict m);
/* Pikkon, in a tournament's rules. The third kick of his (K K K, and > K K) is three blows of 59 in one press, each with a whole
 * blow's damage, fatigue and ki: more than any other's; and his special takes 350 after any of them, as if it were alone. Here each of
 * the three is worth TRIPLE of a blow, in all of it, and the special that ends a combo CHAINED of itself; alone it is the disc's. */
#define PIKKON 48u
#define TRIPLE 40           /* in a hundred */
#define CHAINED 60
static int pikkon(CPU *restrict c, uint8_t *restrict m) {
    const uint32_t who = c->r[4].w[0], marks = c->r[6].w[0], foe = word(m, who + 0x1384u), step = foe ? word(m, foe + 0x1830u) : 0;
    const int32_t n = (int32_t)c->r[5].w[0];
    if (!s_champ || !step || n <= 0 || (marks & 0x80u) || word(m, foe + 0xb8cu) != PIKKON) return 0;
    const uint32_t act = word(m, step + 24u) & 0xffffu;
    const int triple = act == 0x210u || act == 0x225u;
    if (!triple && !(act == 0x264u && (int32_t)word(m, who + 0x1aacu) > 0)) return 0;
    const float had = num(m, foe + 0x185cu);
    c->r[5].sd[0] = (n * (triple ? TRIPLE : CHAINED) + 50) / 100;
    F_002353b0(c, m);
    const float got = num(m, foe + 0x185cu) - had;
    if (triple && got > 0.f) {
        const float ki = had + got * (TRIPLE / 100.f);
        memcpy(m + at(foe + 0x185cu), &ki, 4);
    }
    return 1;
}
void hle_damage(CPU *restrict c, uint8_t *restrict m) {
    if (c->r[6].w[0] & 0x1000u) {
        extern void trainhud_guard(int side);
        trainhud_guard(side_of(m, c->r[4].w[0]));
    }
#ifdef IW_PC_DEBUG
    const uint32_t who = c->r[4].w[0], marks = c->r[6].w[0], foe = word(m, who + 0x1384u), step = foe ? word(m, foe + 0x1830u) : 0;
    const float had = num(m, who + 0x1850u);
    if (!pikkon(c, m)) damage(c, m);
    lab_hit(side_of(m, who), had - num(m, who + 0x1850u), marks, (int)word(m, who + 0x1aacu), step ? (int)(word(m, step + 24u) & 0xffffu) : 0);
#else
    if (!pikkon(c, m)) damage(c, m);
#endif
}
static void damage(CPU *restrict c, uint8_t *restrict m) {
    const uint32_t who = c->r[4].w[0], marks = c->r[6].w[0];
    const int32_t n = (int32_t)c->r[5].w[0];
    if (!s_comp || s_in_damage || n <= 0 || (marks & 0x80u)) { F_002353b0(c, m); return; }
    const int side = side_of(m, who), foe = side ^ 1, ult = s_ult_live[foe], chase = s_chase[foe] && (marks & 8u), whole = marks == 0x6020u || s_full_blow || chase;
    const float had = num(m, who + 0x1850u);
    if (whole) c->r[6].sd[0] = (int32_t)(marks | 0x40u);                /* 0x40: the combo does not make it small */
    if (ult) {                                                          /* its own damage, with no attack nor combo in it */
        const int32_t left = ULT_MOST - s_ult_done[foe];
        c->r[5].sd[0] = left <= 0 ? 0 : n < left ? n : left;
        c->r[6].sd[0] = (int32_t)((marks & ~3u) | 0x840u);
    }
    s_in_damage = 1;
    F_002353b0(c, m);
    s_in_damage = 0;
    const float lost = had - num(m, who + 0x1850u);
    if (whole) rt_log("comp: %s's damage whole: %.0f to player %d, blow %d of the combo", s_full_blow ? "a charged blow" : chase ? "a pursuit" : "the wall", lost, side + 1, (int)word(m, who + 0x1aacu));
    s_full_blow = 0;
    if (chase) s_chase[foe] = 0;
    if (lost <= 0.f) return;
    if (ult) {
        s_ult_done[foe] += (int)(lost + .5f);
        rt_log("comp: the ultimate took %.0f from player %d, %d so far", lost, side + 1, s_ult_done[foe]);
    }
    if ((marks & 0x1000u) || num(m, who + 0x1850u) <= 0.f) return;      /* (guarded, or it was the last) */
    give(c, m, F_002351b0, who, -((marks & 8u ? KI_BLOW : 0.f) + lost * KI_PER_DAMAGE), 0);
    int16_t why;
    memcpy(&why, m + at(who + 0x1874u), 2);
    if (!m[at(who + 0x1876u)]) s_worn[side] = 0;
    else if ((marks & 8u) && why != 1 && ++s_worn[side] >= WORN_BLOWS) s_worn[side] = 0, let_go(c, m, who);
}
void hle_fatigue(CPU *restrict c, uint8_t *restrict m) {    /* (who, may it wear out, how much) */
    if (s_comp) {
        if (c->f[12] > 0.f && s_in_damage) c->f[12] *= FATIGUE_HIT;
        else if (c->f[12] < 0.f && c->f[12] > -.05f) c->f[12] *= FATIGUE_REST;     /* (each frame's, 0x22bc20) */
    }
    F_00235010(c, m);
}
/* the moves along the ground and the air: the fighter's own time, faster only while its place is worked out */
static void glide(CPU *restrict c, uint8_t *restrict m, void (*f)(CPU *restrict, uint8_t *restrict)) {
    const uint32_t a = at(c->r[4].w[0] + 0xcacu);
    float was, now;
    if (!s_comp) { f(c, m); return; }
    memcpy(&was, m + a, 4), now = was * GLIDE, memcpy(m + a, &now, 4);
    f(c, m);
    memcpy(m + a, &was, 4);
}
void hle_side_1(CPU *restrict c, uint8_t *restrict m) { glide(c, m, F_00212530); }
void hle_side_2(CPU *restrict c, uint8_t *restrict m) { glide(c, m, F_00212160); }
void hle_side_3(CPU *restrict c, uint8_t *restrict m) { glide(c, m, F_002118f0); }
void hle_side_4(CPU *restrict c, uint8_t *restrict m) { glide(c, m, F_00211cc0); }
void hle_dash_on(CPU *restrict c, uint8_t *restrict m) { glide(c, m, F_0021d9c0); }
void hle_dash_back(CPU *restrict c, uint8_t *restrict m) { glide(c, m, F_0021ce60); }
/* a scene asks a player for buttons (the fighter; how; which), and one kind of answer read */
void hle_ask(CPU *restrict c, uint8_t *restrict m) {
    if (s_comp) rt_log("comp: scene %d asks player %d: kind %d, %d", (int)word(m, word(m, c->r[28].w[0] - 0x7380u) + 0x8bf0u), side_of(m, c->r[4].w[0]) + 1, (int)c->r[5].w[0], (int)c->r[6].w[0]);
    F_0022e9a0(c, m);
}
void hle_answer(CPU *restrict c, uint8_t *restrict m) { F_0022b270(c, m); }
