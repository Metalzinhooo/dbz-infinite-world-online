/* The rules of a match online, part of balance.c (the config/hle.txt functions there each take the place of a function of
 * the game's), only when both games know them (np_comp). There are two sets:
 *
 * s_champ, every match, ranked or not: a tournament's. The fight itself is the disc's; what changes is what a tournament says before
 * it: no Aura Burst, five bars, no capsules worn but the transformations (balance.c), not the World Tournament's stage (stagevote.c),
 * and what is below: Pikkon's three kicks in one press, and what the specials and the ultimates take, three resets a combo,
 * and the plain blows (string_damage, hle_struck) and the guard against an ultimate (hle_blow).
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
void F_00231740(CPU *restrict c, uint8_t *restrict m);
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

static int16_t s_tv[T_N] = TUNE_DEFAULTS;
#define KI_BLOW ((float)s_tv[T_KIBLOW])        /* ki to who takes a blow... */
#define KI_PER_DAMAGE (s_tv[T_KIDMG] / 100.f)  /* ...and for each point of its damage */
#define FATIGUE_HIT (s_tv[T_FATHIT] / 100.f)     /* of the fatigue that damage gives */
#define FATIGUE_REST 10.f   /* times as fast as it goes away alone */
#define WORN_BLOWS s_tv[T_WORN]       /* so many taken while worn out, and no longer worn out */
#define ULT_MOST s_tv[T_CAP]       /* (a bar and a half) */
#define GLIDE 1.25f
#ifdef IW_PC_DEBUG                  /* (the test build may ask for smaller ones, to see them work) */
static int comp_try(const char *k, int no) { const char *e = getenv(k); return e ? atoi(e) : no; }
#undef WORN_BLOWS
#define WORN_BLOWS comp_try("IW_WORN", s_tv[T_WORN])
#undef ULT_MOST
#define ULT_MOST comp_try("IW_ULT", s_tv[T_CAP])
#endif
/* The specials and the ultimates, in a tournament's rules. In the disc one ultimate takes 1100 and another 2300, a special of one bar as
 * much as one of two, and each tires who takes it with half of its damage, up to all that there is to tire. Here an ultimate or a
 * special takes by the bars it uses, whoever does it and in whatever form, shared among its blows; they tire half as much, and all
 * fatigue goes away slowly. A step of the game's (0x40 bytes): + 8 its marks, + 0x12 its ki, + 0x16 its capsule, the level 1's. */
/* the numbers of the fight: a tournament's, or the server's (tune.h), taken anew as each fight begins */
#define ULT_TAKES s_tv[T_ULT]
#define ULT_FIVE s_tv[T_ULT5]                 /* the ones of five bars */
#define TWO_BARS s_tv[T_TWO]
#define ONE_BAR s_tv[T_ONE]
#define TEN_TIMES s_tv[T_TEN]                 /* the 10x Kamehameha and its like (ten_times), for two bars and a half */
#define SPECIAL_TIRES (s_tv[T_TIRES] / 100.f)
#define TIRED_REST ((float)s_tv[T_REST])      /* times as fast as the disc's .6 a second */
#define STRING_MOST s_tv[T_STRING]
#define STRING_REST s_tv[T_STRING_REST]       /* in a hundred */
#define RESETS s_tv[T_RESETS]
#define TRIPLE s_tv[T_TRIPLE]                 /* in a hundred */
#define CHAINED s_tv[T_CHAINED]
static struct { int cap, takes, blows, done, least, pct; } s_sp[2];
/* A combo's scaling, after Street Fighter 6's but gentler (it left long combos with next to nothing): the first two hits are whole, then
 * each takes DROP less in a hundred, down to FLOOR (the server's, tune.h). A super is scaled
 * once, as a whole, by the hits before it, and never under 30 (one bar), 40 (two) or 50 (more) in a hundred. */
static int combo_pct(int hit) {
    const int p = 100 - s_tv[T_DROP] * (hit - 1);
    return hit <= s_tv[T_WHOLE] ? 100 : p > s_tv[T_FLOOR] ? p : s_tv[T_FLOOR];
}
#define WALL_TAKES s_tv[T_WALL]                /* a throw out of the arena (the boundary, 0x6020; the disc's 100): always this, with no attack nor combo in it */
static int s_in_special;
static int s_blow[2];                          /* the blows of the attacker's step that reached the other */
static TuneHit s_hits[TUNE_HITS];
static int s_nhits;
static int16_t half(const uint8_t *m, uint32_t a) { int16_t n; memcpy(&n, m + at(a), 2); return n; }
/* the Kamehameha of either Goku and Vegeta's Galick Gun as a Super Saiyan 4: the same capsule's, another step */
static int ten_times(const uint8_t *m, uint32_t step) {
    const int cap = half(m, step + 0x16u), act = half(m, step + 0x18u);
    return ((cap == 512 || cap == 524) && act == 0x24d) || (cap == 578 && act == 0x24c);
}
/* the capsules whose damage comes in more than one blow, and how many */
static int blows_of(int cap) {
    static const struct { short cap, n; } k[] = {
        {518, 2}, {530, 2}, {551, 2}, {560, 4}, {563, 3}, {569, 3}, {593, 3}, {614, 6}, {650, 3}, {653, 4}, {656, 3}, {662, 3}, {683, 3},
        {737, 10}, {749, 2}, {770, 4}, {773, 6}, {779, 4}, {797, 8}, {809, 2}, {812, 3}, {836, 4}, {872, 4}, {890, 4}, {929, 8}, {1058, 8},
        {1067, 2}, {1091, 2}, {1097, 5}, {1144, 8}, {1147, 8}};
    for (size_t i = 0; i < sizeof k / sizeof *k; i++) if (k[i].cap == cap) return k[i].n;
    return 1;
}
/* four bars in the disc, five here, in any fight: Teen Gohan's Super Kamehameha, Goten's ultimate, Broly's Gigantic Slam and Piccolo's two; and the 10x Kamehameha, of one,
 * only where it takes TEN_TIMES */
static void dearer(uint8_t *m, uint32_t step) {
#ifdef IW_ONLINE_MENU
    const int disc = netplay_active() && !np_comp();                       /* (with a game of other rules) */
#else
    const int disc = 0;
#endif
    const int cap = half(m, step + 0x16u);
    const int ten = ten_times(m, step);
    if (!ten && cap != 935 && cap != 1067 && cap != 1144 && cap != 977 && cap != 980) return;
    const int16_t ki = half(m, step + 0x12u), was = ten ? 1000 : 4000, more = ten ? 2500 : 5000, now = (ten ? !s_champ : disc) ? was : more;
    if ((ki == was || ki == more) && ki != now) memcpy(m + at(step + 0x12u), &now, 2);
}
static void special_begin(const uint8_t *m, int side, uint32_t who, uint32_t step) {
    const int cap = half(m, step + 0x16u), ki = half(m, step + 0x12u), ult = ultimate(m, step);
    if ((cap < 512 && !ult) || (!ki && cap == s_sp[side].cap)) return;      /* (a plain step, or the same special's next) */
#ifdef IW_PC_DEBUG
    rt_log("BAL begins: cap %d ki %d act %x, has %.0f", cap, ki, half(m, step + 0x18u), num(m, who + 0x185cu));
#endif
    s_sp[side].cap = cap, s_sp[side].done = 0, s_sp[side].pct = 0, s_sp[side].blows = blows_of(cap);
    s_sp[side].least = ki > 2000 ? s_tv[T_MIN3] : ki >= 2000 ? s_tv[T_MIN2] : s_tv[T_MIN1];
    s_sp[side].takes = ult ? ki >= 5000 ? ULT_FIVE : ULT_TAKES : ten_times(m, step) ? TEN_TIMES : ki >= 2000 ? TWO_BARS : ki > 0 ? ONE_BAR : 0;
}
static int s_chase[2], s_ult_live[2], s_ult_done[2], s_worn[2], s_full_blow, s_in_damage;

static uint32_t s_str_step[2];
static int s_str_done[2];
static int s_str[2], s_str_hit[2], s_resets[2];

static void comp_begin(int kind) {
    s_comp = kind == 1, s_champ = kind == 2, s_full_blow = s_in_damage = 0;
    static const int16_t plain[T_N] = TUNE_DEFAULTS;
    const Tune *tune = NULL;
#ifdef IW_ONLINE_MENU
    if (netplay_active()) tune = np_tune();
#endif
    memcpy(s_tv, tune ? tune->v : plain, sizeof s_tv);
    s_nhits = tune && kind == 2 ? tune->nh : 0;
    if (s_nhits) memcpy(s_hits, tune->h, sizeof s_hits);
    memset(s_blow, 0, sizeof s_blow);
#ifdef IW_PC_DEBUG                  /* (the lab: one of the owner's numbers, "who:act:blow:damage") */
    { const char *e = getenv("IW_HIT"); int w_, a_, b_, v_; if (kind == 2 && e && sscanf(e, "%d:%x:%d:%d", &w_, &a_, &b_, &v_) == 4) s_hits[0] = (TuneHit){(uint8_t)w_, (uint8_t)b_, (uint16_t)a_, (int16_t)v_}, s_nhits = 1; }
#endif
    memset(s_ult_used, 0, sizeof s_ult_used), memset(s_ult_live, 0, sizeof s_ult_live);
    memset(s_str, 0, sizeof s_str), memset(s_str_done, 0, sizeof s_str_done), memset(s_str_hit, 0, sizeof s_str_hit), memset(s_resets, 0, sizeof s_resets), memset(s_str_step, 0, sizeof s_str_step);
    memset(s_sp, 0, sizeof s_sp), s_in_special = 0;
    memset(s_chase, 0, sizeof s_chase), memset(s_ult_done, 0, sizeof s_ult_done), memset(s_worn, 0, sizeof s_worn);
    if (kind) rt_log("comp: %s rules in this fight", s_champ ? "a tournament's" : "the mod's");
}
/* Resets, in a tournament's rules: a combo goes on while its first string is left and another begins from its first blow. Of these a combo
 * has RESETS; the first blow of the next one throws who takes it far away, as the last of Goku's four punches does. A step has its followers
 * at + 0x40, + 0xe of them: a step that is not one of the last's begins a string. */
static void string_begin(const uint8_t *m, int side, uint32_t who, uint32_t step) {
    const uint32_t was = s_str_step[side];
    int next = 0;
    if (was) for (int i = 0, n = half(m, was + 0xeu); i < n && i < 16; i++) next |= at(word(m, was + 0x40u + 4u * (uint32_t)i)) == at(step);
    s_str_step[side] = step;
    if (!next) s_str[side]++, s_str_done[side] = 0;
#ifdef IW_PC_DEBUG
    rt_log("BAL string %d of player %d: step %x act %x, after %x with %d (%x)", s_str[side], side + 1, step, half(m, step + 0x18u), was, was ? half(m, was + 0xeu) : 0, was ? word(m, was + 0x40u) : 0);
#endif
}
/* Plain blows, in a tournament's rules. The best string of most fighters takes about 300 in all, but the Buus' and Super 17's from 480 to 740:
 * past STRING_MOST a string's blows take STRING_REST of their own. Those whose best takes some 200 have a little more in each. Before the
 * form's attack and the combo's own loss. */
static int string_damage(const uint8_t *m, uint32_t foe, int side, int n) {
    static const struct { uint8_t who, times; } k[] = {{11, 125}, {15, 130}, {32, 130}, {54, 118}};     /* Piccolo, Videl, Dr. Gero, Vegeta GT */
    for (size_t i = 0; i < sizeof k / sizeof *k; i++) if (k[i].who == word(m, foe + 0xb8cu)) n = (n * k[i].times + 50) / 100;
    const int left = STRING_MOST - s_str_done[side], whole = left < 0 ? 0 : n < left ? n : left;
    s_str_done[side] += n;
    n = whole + (n - whole) * STRING_REST / 100;
    return n > 0 ? n : 1;
}
/* a punch or a kick that others follow in its string */
static int goes_on(const uint8_t *m, uint32_t step) {
    const int b = step ? half(m, step + 2u) : 0;
    if ((b != 1 && b != 2) || half(m, step + 0x16u) > 0) return 0;
    for (int i = 0, n = half(m, step + 0xeu); i < n && i < 16; i++) {
        const uint32_t k = word(m, step + 0x40u + 4u * (uint32_t)i);
        if (k >= 0x100000u && (half(m, k + 2u) == 1 || half(m, k + 2u) == 2) && half(m, k + 0x16u) <= 0) return 1;
    }
    return 0;
}
/* does a blow reach this fighter? Some moves swallow one that comes from the front (0xaba: how many such are on). Yamcha's and Pikkon's do from
 * their first punch on; here only a string's last blow does, and punch with kick, as everybody's. */
void hle_struck(CPU *restrict c, uint8_t *restrict m) {
    const uint32_t who = c->r[4].w[0], a = at(who + 0xabau);
    const uint8_t had = m[a];
    if (!s_champ || !had || !goes_on(m, word(m, who + 0x1830u))) { F_00231740(c, m); return; }
    m[a] = 0;
    F_00231740(c, m);
    m[a] = (uint8_t)(m[a] + had);
#ifdef IW_PC_DEBUG
    if (c->r[2].w[0]) rt_log("BAL player %d's armour did not hold", side_of(m, who) + 1);
#endif
}
/* the guard holds against an ultimate that catches and the specials like it: their mark 0x20 has the game take a guard for none. 1 with the
 * guard's own answer, the 5th, to be given: Broly's, Recoome's and one of Great Saiyaman's break it instead */
static int guard_holds(uint8_t *m, uint32_t who) {
    const uint32_t foe = word(m, who + 0x187cu), step = foe ? word(m, foe + 0x1830u) : 0, state = (uint32_t)half(m, who + 0xcbcu), marks = at(who + 0x1888u);
    if (!s_champ || !step || !(ultimate(m, step) || half(m, step + 0x16u) >= 512) || !word(m, who + 0x1880u)) return 0;
    const int breaks = half(m, word(m, who + 0x1880u) + 0x54u) != 4;
    if (!breaks && !(m[marks] & 0x20u)) return 0;
    if (!m[at(who + 0x206du)] || state >= 64u || m[at(0x494710u + state)] != 5u) return 0;
    m[marks] &= (uint8_t)~0x20u;
    rt_log("comp: player %d guards %s", side_of(m, who) + 1, ultimate(m, step) ? "the ultimate" : "a special");
    return breaks;
}
/* a blow about to be taken (the victim): 1 the one that throws */
static int one_too_many(const uint8_t *m, uint32_t who) {
    const uint32_t foe = word(m, who + 0x187cu), step = foe ? word(m, foe + 0x1830u) : 0;
    if (!s_champ || !step || !word(m, who + 0x1880u)) return 0;
    const int side = side_of(m, foe);
    if ((int32_t)word(m, who + 0x1aacu) <= 0) s_resets[side] = 0, s_str_hit[side] = s_str[side];
    if (half(m, step + 0x16u) >= 512 || s_str_hit[side] == s_str[side]) return 0;      /* (a special ends a combo, it is no string) */
    s_str_hit[side] = s_str[side], s_resets[side]++;
    if (s_resets[side] > RESETS) rt_log("comp: player %d's reset %d in one combo: thrown", side + 1, s_resets[side]);
#ifdef IW_PC_DEBUG
    else rt_log("BAL reset %d of player %d, combo %d", s_resets[side], side + 1, (int)word(m, who + 0x1aacu));
#endif
    return s_resets[side] > RESETS;
}
/* a fighter's next step begins, if there is one */
void hle_step_go(CPU *restrict c, uint8_t *restrict m) {
    const uint32_t who = c->r[4].w[0], was = word(m, who + 0x1830u), turn = word(m, who + 0x179cu);
    F_00223f50(c, m);
    const uint32_t now = word(m, who + 0x1830u);
    if (now != was || word(m, who + 0x179cu) != turn) s_blow[side_of(m, who)] = 0;
    if (s_champ && now && (now != was || word(m, who + 0x179cu) != turn)) special_begin(m, side_of(m, who), who, now), string_begin(m, side_of(m, who), who, now);
    if (!s_comp || !now || now == was) return;
    const int side = side_of(m, who), ult = ultimate(m, now);
    if (ult && !s_ult_live[side]) {
        s_ult_used[side] = 1, s_ult_done[side] = 0;
        rt_log("comp: player %d's ultimate, the only one", side + 1);
    }
    s_ult_live[side] = ult;
}
/* the blows a fighter takes, each frame (0xcbc its state); in it, 5 is the sound of a fully charged one, just before its damage */
void hle_blow(CPU *restrict c, uint8_t *restrict m) {
    const uint32_t who = c->r[4].w[0];
    if (s_comp && m[at(who + 0xcbcu)] == 0x28u) s_chase[side_of(m, who)] = 1;
    s_full_blow = 0;
    if (guard_holds(m, who)) {
        static const int16_t held[2] = {4, 6};
        int16_t was[2];
        const uint32_t a = at(word(m, who + 0x1880u)) + 0x54u;
        memcpy(was, m + a, 4), memcpy(m + a, held, 4);
        F_00221a20(c, m);
        memcpy(m + a, was, 4);
    } else if (one_too_many(m, who)) {             /* its eight answers (16 bytes: damage, -, what it does, how; how far), but the guard's, the 5th */
        uint8_t was[128];
        const uint32_t a = at(word(m, who + 0x1880u));
        static const struct { int16_t does, how; float far_, up; } thrown = {2, 3, 40.f, 0.f};
        memcpy(was, m + a, 128);
        for (uint32_t k = 0; k < 8; k++) if (k != 5) memcpy(m + a + 16 * k + 4, &thrown, 12);
        F_00221a20(c, m);
        memcpy(m + a, was, 128);
    } else F_00221a20(c, m);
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
 * blow's damage, fatigue and ki: more than any other's; and his special takes all of its own after any of them. Here each of
 * the three is worth TRIPLE of a blow, in all of it, and the special that ends a combo CHAINED of itself (special, below). */
#define PIKKON 48u
static int pikkon(CPU *restrict c, uint8_t *restrict m) {
    const uint32_t who = c->r[4].w[0], marks = c->r[6].w[0], foe = word(m, who + 0x1384u), step = foe ? word(m, foe + 0x1830u) : 0;
    const int32_t n = (int32_t)c->r[5].w[0];
    if (!s_champ || !step || n <= 0 || (marks & 0x80u) || word(m, foe + 0xb8cu) != PIKKON) return 0;
    const uint32_t act = word(m, step + 24u) & 0xffffu;
    if (act != 0x210u && act != 0x225u) return 0;
    const float had = num(m, foe + 0x185cu);
    c->r[5].sd[0] = (n * TRIPLE + 50) / 100;
    F_002353b0(c, m);
    const float got = num(m, foe + 0x185cu) - had;
    if (got > 0.f) {
        const float ki = had + got * (TRIPLE / 100.f);
        memcpy(m + at(foe + 0x185cu), &ki, 4);
    }
    return 1;
}
/* a blow of a special or an ultimate: marked as such (0x8000, 0x10000), or while its step is still the fighter's */
static int special(CPU *restrict c, uint8_t *restrict m) {
    const uint32_t who = c->r[4].w[0], marks = c->r[6].w[0], foe = word(m, who + 0x1384u), step = foe ? word(m, foe + 0x1830u) : 0;
    const int32_t n = (int32_t)c->r[5].w[0];
    if (!s_champ || !foe || n <= 0 || (marks & 0x80u)) return 0;
    const int side = side_of(m, foe), cap = s_sp[side].cap;
    if (!s_sp[side].takes || !((marks & 0x18000u) || (step && half(m, step + 0x16u) == cap))) return 0;
    int32_t each = s_sp[side].takes / s_sp[side].blows;
    if (marks & 0x1000u) { if (n > each / 3) c->r[5].sd[0] = each / 3; }     /* (guarded: the disc's, but no more than that) */
    else {
        if (s_sp[side].done++ >= s_sp[side].blows) each = 1;
        else if (word(m, foe + 0xb8cu) == PIKKON && cap == 893 && (int32_t)word(m, who + 0x1aacu) > 0) each = each * CHAINED / 100;
        if (!s_sp[side].pct) {
            const int p = combo_pct((int32_t)word(m, who + 0x1aacu) + 1);
            s_sp[side].pct = p > s_sp[side].least ? p : s_sp[side].least;
        }
        c->r[5].sd[0] = each > 1 ? each * s_sp[side].pct / 100 : each;
        c->r[6].sd[0] = (int32_t)((marks & ~3u) | 0x840u);                  /* (its own damage, with no attack nor combo in it) */
    }
#ifdef IW_PC_DEBUG
    rt_log("BAL cap %d raw %d marks %x to %d, blow %d of %d", cap, (int)n, marks, (int)c->r[5].w[0], s_sp[side].done, s_sp[side].blows);
#endif
    s_in_special = 1;
    F_002353b0(c, m);
    s_in_special = 0;
    return 1;
}
/* the owner's own number for this blow of this attack, in place of the disc's: combo scaling still applies (a special's never under its least) */
static int own_damage(CPU *restrict c, uint8_t *restrict m, int v) {
    const uint32_t marks = c->r[6].w[0], who = c->r[4].w[0], foe = word(m, who + 0x1384u);
    int pct = combo_pct((int32_t)word(m, who + 0x1aacu) + 1);
    if (marks & 0x18000u) { const int least = s_sp[side_of(m, foe)].least; if (pct < least) pct = least; }
    c->r[5].sd[0] = (v * pct + 50) / 100, c->r[6].sd[0] = (int32_t)((marks & ~3u) | 0x840u);
    s_in_special = (marks & 0x18000u) != 0;
    F_002353b0(c, m);
    s_in_special = 0;
    return 1;
}
void hle_damage(CPU *restrict c, uint8_t *restrict m) {
    if (c->r[6].w[0] & 0x1000u) {
        extern void trainhud_guard(int side);
        trainhud_guard(side_of(m, c->r[4].w[0]));
    }
    extern void sfhud_hurt(int side, float lost);
    const uint32_t who = c->r[4].w[0];
    const float had = num(m, who + 0x1850u);
#ifdef IW_PC_DEBUG                  /* (the combos' list: the memory at the first blow, and where the attacker is in it) */
    { static int done; const char *e = getenv("IW_DUMP"); const uint32_t f_ = word(m, who + 0x1384u);
      if (e && !done && f_ && word(m, f_ + 0x1830u)) { done = 1; FILE *o = fopen(e, "wb"); if (o) { fwrite(m, 1, IW_RAM_SIZE, o); fclose(o); }
        rt_log("DUMP id %d fighter %x step %x", (int)word(m, f_ + 0xb8cu), f_, word(m, f_ + 0x1830u)); } }
#endif
    const uint32_t marks = c->r[6].w[0], foe = word(m, who + 0x1384u), step = foe ? word(m, foe + 0x1830u) : 0;
    const int side = foe ? side_of(m, foe) : 0, by = foe ? (int)word(m, foe + 0xb8cu) : 0, act = step ? (int)(word(m, step + 24u) & 0xffffu) : 0;
    int blow = 0, set = -1;
    if (step && (int32_t)c->r[5].w[0] > 0 && !(marks & 0x1080u) && marks != 0x6020u) blow = ++s_blow[side];   /* (not guarded, not the wall) */
    for (int i = 0; blow && i < s_nhits; i++) if (s_hits[i].who == by && s_hits[i].act == act && s_hits[i].blow == blow) set = s_hits[i].v;
    if (set >= 0) own_damage(c, m, set);
    else if (!pikkon(c, m) && !special(c, m)) damage(c, m);
    if (blow) { extern void trainhud_blow(int side, int by, int act, int blow, int lost); trainhud_blow(side, by, act, blow, (int)(had - num(m, who + 0x1850u) + .5f)); }
#ifdef IW_PC_DEBUG
    lab_hit(side_of(m, who), had - num(m, who + 0x1850u), marks, (int)word(m, who + 0x1aacu), step ? (int)(word(m, step + 24u) & 0xffffu) : 0);
#endif
    sfhud_hurt(side_of(m, who), had - num(m, who + 0x1850u));
}
/* In a tournament's rules a form gives half of its attack: the disc's go from none (Yamcha) to 40 in a hundred (a Super Saiyan 4). At 0x1a8c a
 * fighter's for blows, at 0x1a90 for beams, whole numbers; the specials have a damage of their own (special). */
static void plain_damage(CPU *restrict c, uint8_t *restrict m);
static void damage(CPU *restrict c, uint8_t *restrict m) {
    const uint32_t foe = word(m, c->r[4].w[0] + 0x1384u);
    int32_t had[2], now[2];
    if (!s_champ || !foe) { plain_damage(c, m); return; }
    memcpy(had, m + at(foe + 0x1a8cu), 8);
    for (int i = 0; i < 2; i++) now[i] = had[i] > 0 ? had[i] * s_tv[T_FORM] / 100 : had[i];
    memcpy(m + at(foe + 0x1a8cu), now, 8);
    plain_damage(c, m);
    memcpy(m + at(foe + 0x1a8cu), had, 8);
}
static void plain_damage(CPU *restrict c, uint8_t *restrict m) {
    const uint32_t who = c->r[4].w[0], marks = c->r[6].w[0];
    const int32_t n = (int32_t)c->r[5].w[0];
    if (s_champ && n > 0 && (marks & 8u) && !(marks & 0x19080u)) {        /* (a blow, not guarded, no special's) */
        const uint32_t foe = word(m, who + 0x1384u);
        if (foe) c->r[5].sd[0] = string_damage(m, foe, side_of(m, foe), n);
    }
    if (s_champ && n > 0 && !(marks & 0x19080u)) {                       /* (not guarded, no special's) */
        const int32_t had_n = (int32_t)c->r[5].w[0];
        if (marks == 0x6020u) c->r[5].sd[0] = WALL_TAKES;                  /* the wall */
        else {
            c->r[5].sd[0] = (had_n * combo_pct((int32_t)word(m, who + 0x1aacu) + 1) + 50) / 100;
            c->r[6].sd[0] = (int32_t)(marks | 0x40u);                    /* (the game's own loss with the combo: none) */
        }
    }
    if (!s_comp || s_in_damage || n <= 0 || (marks & 0x80u)) { F_002353b0(c, m); return; }
    const int side = side_of(m, who), foe = side ^ 1, ult = s_ult_live[foe], chase = s_chase[foe] && (marks & 8u), whole = marks == 0x6020u || s_full_blow || chase;
    const float had = num(m, who + 0x1850u);
    if (whole) c->r[6].sd[0] = (int32_t)(marks | 0x40u);                /* 0x40: the combo does not make it small */
    if (s_champ && marks == 0x6020u) c->r[6].sd[0] = (int32_t)((marks & ~3u) | 0x840u);      /* (the wall's own, nothing in it) */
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
    if (s_champ) {
        if (c->f[12] > 0.f && s_in_special) c->f[12] *= SPECIAL_TIRES;
        else if (c->f[12] < 0.f && c->f[12] > -.05f) c->f[12] *= TIRED_REST;
    }
#ifdef IW_PC_DEBUG
    { static int k; if (++k % 241 == 0) rt_log("BAL fatigue of player %d: %.1f, now %+.3f", side_of(m, c->r[4].w[0]) + 1, num(m, c->r[4].w[0] + 0x1868u), c->f[12]); }
    { const uint32_t me = c->r[4].w[0];
      if (getenv("IW_KEEP_COMBO") && side_of(m, me)) { const uint32_t n = word(m, me + 0x1aacu), on = n ? n : 1; memcpy(m + at(me + 0x1aacu), &on, 4); } }
#endif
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
