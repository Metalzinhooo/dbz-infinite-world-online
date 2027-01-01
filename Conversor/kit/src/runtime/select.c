/*
 * The new selection. The game's own screens go on behind the port's: they are given what brings them to what was chosen
 * here, a press at a time, as pointer.c does, and nothing is written in the game's memory.
 *
 * For a fight against the computer (the first of the duel's modes, 0x2de300's cursor at + 0x5b) and for a match online
 * (select_net). There both games run both sides' screens from the two pads: this one brings only its own side's to what was
 * chosen, by presses that are sent as any others, and what the other chose is read from its wheel. So the other game may be
 * of before this, and who watches sees the game's screens.
 *
 * The fighters' wheels: a task CHARASEL for each player, at 0x2b9fd0 while it waits for the pad (its work: + 1 is 1, + 4 the
 * fighter, 42 any of them, + 5 his outfit, + 7 whose it is, + 0x10 those the save has, + 0x74 a record with each one's outfit
 * at + 0x2ea); UP and DOWN turn it, LEFT and RIGHT change the outfit, CROSS opens a tray (0x2c0ef0; its work: + 0 the row:
 * 0 Normal, 1 Custom, 2 Skill Edit, 3 health, 4 time, 5 the computer's level, + 4 whose, + 6 health, + 8 time, + 9 level),
 * where CROSS on one of the first two goes on. TRIANGLE goes back, always.
 * Skill Edit opens a window of its own (SEDIT, 0x2e3580; its work: + 0x30 whose, + 0x38 the state: 3 the tray, 7 a list; what
 * is in it: gp - 0x7130): a preset is put together there, slot by slot (edit_want).
 * What was chosen here is kept in s.v; drive() brings the wheels there while the player goes on.
 *
 * The stage's wheel: a task that is at 0x2d9420 while it waits for the pad, 0x2d9280 as it turns, 0x2d9270 once a stage is
 * chosen, 0x2d9210 on the way back (stagevote.c). The fight's work (gp - 0x7380): + 0x8b8c is 0 while it loads.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "ways.h"
#include "rt.h"
#include "config.h"
#include "ui.h"
#include "select.h"
#include "sfx.h"
#include "skins.h"
#include "stagevote.h"
#include "presets.h"

enum { UP = 0x1000, RIGHT = 0x2000, DOWN = 0x4000, LEFT = 0x8000, CROSS = 0x40, CIRCLE = 0x20, TRIANGLE = 0x10, SQUARE = 0x80, START = 0x800 };
uint32_t kernel_main_gp(void);
int netplay_active(void);
int np_left(void), np_is_host(void), np_is_ranked(void), np_quick_match(void);
uint32_t np_step(void);
int wardrobe_in(int side, int chr, int own[SKINS], int *skin);      /* ux.c */
int np_look(int side);
int wardrobe_of(int chr, int own[SKINS], int *skin);      /* ux.c */
void wardrobe_wear(int chr, int skin);
static uint32_t ms(void) { return (uint32_t)(plat_time_us() / 1000u) | 1u; }
static uint32_t w(uint32_t a) { uint32_t v; memcpy(&v, g_ram + (a & 0x1FFFFFCu), 4); return v; }
static int b1(uint32_t a) { return g_ram[a & 0x1FFFFFFu]; }

static struct {
    SelView v;
    int mode;                       /* the duel's mode chosen last, -1 none */
    int ok, back, sure;             /* the stage's: chosen; on the way back; CROSS was pressed */
    uint32_t held, again, seen_at;  /* the player's buttons; when a way held counts again */
    int leave;                      /* back to the modes */
    int idle;                       /* the game's screens are where they should be: nothing to hurry for */
    int way, look_was, skin_to;     /* another outfit asked for, and the one he had; a skin to be worn once he has the first, -1 none */
    uint32_t way_at, gone_at;
    int want, time;                 /* online: the outfit asked for, by its place in the game's own round of them, -1 none; the time asked for, -1 none */
    int lent, after;                /* online: the game's own skills' window is open; steps since */
    int net_skill;                  /* the preset of the last match online, 0 none */
    uint32_t warn_at;
    int known, last[SEL_WHO];       /* the choices of before are read; the last ones used, 1 + who */
} s = {.v.hidden = -1, .mode = -1, .skin_to = -1, .want = -1, .time = -1};
static volatile int s_point = -1, s_hit;
int select_on(void) { return s.v.phase != SEL_NONE; }
/* the fight is there: its stage is being shown, the loading picture gone (the pad is not read then, so who draws asks) */
static volatile uint32_t s_loading;
int select_loading(void) { s_loading = ms(); return select_on(); }
static int fight_there(void) {
    uint32_t n = w(0x4acd58);
    const uint32_t base = w(kernel_main_gp() - 0x7380u);
    for (int i = 0; i < 128 && n && (n & 0x1FFFFFFu) != 0x4acd70u; n = w(n + 0x28), i++)
        if (!memcmp(g_ram + (n & 0x1FFFFFFu), "[BTL] MAIN", 10)) return ((int32_t)(s_loading - s.v.since) > 0 && ms() - s_loading > 120) || (base >= 0x100000u && base < IW_RAM_SIZE - 0x20000u && (int)w(base + 0x8b8c) >= 1);
    return 0;
}
void select_view(SelView *out) {
    if (s.v.phase == SEL_VS && !s.v.loaded && fight_there()) s.v.loaded = 1, rt_log("select: the fight is there after %u ms", ms() - s.v.since);
    *out = s.v;
}
void select_point(int at, int hit) { if (hit) s_hit = 1; s_point = at; }
int select_sound(void) {
    return !select_on();                                   /* (what goes on behind: the port's screens have their own, sfx.h) */
}
static int s_free;                          /* the next fight was picked on our screen, offline */
int select_free_fight(void) { return s_free; }
static void phase(int p) {
    if (p == SEL_VS && !s.v.online) s_free = 1;
    if (s.v.phase == p) return;
    rt_log("select: phase %d -> %d", s.v.phase, p);
    s.v.phase = p, s.v.since = ms(), s.v.serial++;
    s.ok = s.back = s.sure = 0, s.held = ~0u, s_point = -1, s_hit = 0, s.v.chosen = 0, s.v.loaded = 0;
}

void select_shown(void) { if (s.v.phase == SEL_VS) phase(SEL_NONE); }

/* one button at a time: down until the game has seen it, then up; again when its cursor has moved, or after a while (again:
   how many steps). Counted in the game's steps, that may come fast (s.fast) */
static uint32_t s_step, s_pick_at;
enum { PICK_STEPS = 180 * 60 };
static uint32_t press_in(uint32_t want, int cursor, uint32_t again) {
    static uint32_t bit, until, wait;
    static int last;
    if (bit && (int32_t)(until - s_step) > 0) return bit;
    if (bit && (int32_t)(until + 2 - s_step) > 0) return 0;
    bit = 0;
    if (!want || (cursor == last && (int32_t)(wait - s_step) > 0)) return 0;
    bit = want, until = s_step + 2, wait = s_step + again, last = cursor;
    return bit;
}
static uint32_t press(uint32_t want, int cursor) { return press_in(want, cursor, 27); }
/* what the player presses anew; a way held counts again after a while */
static uint32_t heard(uint32_t b, const uint8_t st[4]) {
    static Ways way;
    const uint32_t t = ms();
    b = (b & ~0xf000u) | ways_one(&way, b, st, t);
    const uint32_t ways = b & 0xf000u;
    uint32_t now = b & ~s.held;
    if (ways && ways == (s.held & 0xf000u)) { if ((int32_t)(t - s.again) >= 0) now |= ways, s.again = t + 110; }
    else if (ways) s.again = t + 380;
    s.held = b;
    return now;
}

/* ---- the stage */
static int by_number(const void *a, const void *b) { return *(const int *)a - *(const int *)b; }
static uint32_t stage_step(uint32_t fn, uint32_t work, uint32_t now) {
    const int n = b1(work + 239), at = b1(work + 238);
    if (n < 1 || n > SEL_STAGES) return 0;
    if (s.v.phase != SEL_MAP) {
        for (int i = 0; i < n; i++) s.v.stage[i] = b1(work + 44 + 12u * (uint32_t)i);
        qsort(s.v.stage, (size_t)n, sizeof *s.v.stage, by_number);
        s.v.stages = n, s.v.at = 0;                      /* (the old wheel's place is not this screen's) */
        for (int i = 0; i < 2; i++) s.v.chr[i] = b1(0x5d7f84u + 2u * (uint32_t)i) | b1(0x5d7f85u + 2u * (uint32_t)i) << 8, s.v.skin[i] = np_look(i) & 255, s.v.costume[i] = b1(0x5d7f8cu + (uint32_t)i) & 15;
        phase(SEL_MAP);
        return 0;
    }
    int was = s.v.at;
    if (!s.ok && !s.back) {
        if (s_point >= 0 && s_point < n) s.v.at = s_point;
        s_point = -1;
        if (s_hit) now |= CROSS, s_hit = 0;
        if (now & LEFT) s.v.at = (s.v.at + n - 1) % n;
        if (now & RIGHT) s.v.at = (s.v.at + 1) % n;
        if (now & (UP | DOWN)) s.v.at = (s.v.at + n / 2) % n;
        if (now & SQUARE || (now & (CROSS | START) && s.v.stage[s.v.at] == SEL_ANY)) {      /* any: drawn here, so that the VS screen can say which */
            int some = 0;
            for (int i = 0; i < n; i++) some += s.v.stage[i] != SEL_ANY;
            if (some) for (int k = (int)(plat_time_us() / 7u % (uint64_t)some), i = 0; i < n; i++) if (s.v.stage[i] != SEL_ANY && !k--) { s.v.at = i; break; }
        }
        if (now & (CROSS | START)) s.ok = 1, s.v.chosen = 1, s.v.serial++, sfx_play(SFX_OK);
        else if (now & (TRIANGLE | CIRCLE)) s.back = 1, sfx_play(SFX_BACK);
    }
    if (s.v.at != was) { s.v.serial++; if (!s.ok) sfx_play(SFX_STAGE); }
    s.idle = 0;
    if (s.back) return press(TRIANGLE, 0x100);
    if (fn != 0x2d9420) return press(0, at);
    int goal = at;
    for (int i = 0; i < n; i++) if (b1(work + 44 + 12u * (uint32_t)i) == s.v.stage[s.v.at]) goal = i;
    if (goal != at) return press((goal - at + n) % n <= n / 2 ? RIGHT : LEFT, at);
    if (!s.ok || ms() - s.v.since < 500) { s.idle = 1; return press(0, at); }
    s.v.stage_won = s.v.stage[s.v.at];
    return press(CROSS, 0x200);
}

/* ---- the fighters */
static uint32_t rnd_(uint32_t n) { static uint64_t x; x = (x ^ plat_time_us()) * 6364136223846793005ull + 1442695040888963407ull; return n ? (uint32_t)(x >> 33) % n : 0; }
/* what was chosen the last time, the favourites and the last ones used: selection.txt */
static void keep(int save) {
    char p[300];
    snprintf(p, sizeof p, "%s/selection.txt", plat_data_dir());
    static int net_skill;
    if (save && s.v.online) net_skill = s.v.skill;
    static int alone[7] = {0, 7, 3, 3, 4, 2, 0};          /* (what is chosen in a match online is not the next one's against the computer) */
    int *const to[7] = {&s.v.chr[0], &s.v.chr[1], &s.v.health[0], &s.v.health[1], &s.v.time, &s.v.level, &s.v.skill};
    if (save && !s.v.online) for (int i = 0; i < 7; i++) alone[i] = *to[i];
    if (!save) s.known = 1, s.v.chr[0] = 0, s.v.chr[1] = 7, s.v.health[0] = s.v.health[1] = 3, s.v.time = 4, s.v.level = 2, s.v.fav = 0, memset(s.last, 0, sizeof s.last);
    FILE *f = fopen(p, save ? "w" : "r");
    if (!f) return;
    if (save) {
        fprintf(f, "%d %d %d %d %d %d %d %llx\n", alone[0], alone[1], alone[2], alone[3], alone[4], alone[5], alone[6], (unsigned long long)s.v.fav);
        for (int i = 0; i < SEL_WHO; i++) fprintf(f, "%d ", s.last[i]);
        fprintf(f, "\n%d\n", net_skill);
    } else {
        int k[7], n = 0;
        unsigned long long fav;
        if (fscanf(f, "%d %d %d %d %d %d %d %llx", k, k + 1, k + 2, k + 3, k + 4, k + 5, k + 6, &fav) == 8) {
            static const int8_t lo[7] = {0, 0, 1, 1, 0, 0, 0}, hi[7] = {SEL_WHO - 1, SEL_WHO - 1, 7, 7, 4, 4, 1 + PRESETS};
            if (k[6] == 1) k[6] = 0;                    /* (the game's own window, of an older version) */
            for (int i = 0; i < 7; i++) if (k[i] >= lo[i] && k[i] <= hi[i]) *to[i] = alone[i] = k[i];
            s.v.fav = fav;
            for (int v, i = 0; i < SEL_WHO && fscanf(f, "%d", &v) == 1; i++) if (v > 0 && v <= SEL_WHO) s.last[n++] = v;
            if (fscanf(f, "%d", &n) == 1 && n >= 2 && n < 2 + PRESETS) net_skill = n;
        }
    }
    fclose(f);
    s.net_skill = net_skill;
}
static void used(int chr) {
    int n = 0, was[SEL_WHO];
    memcpy(was, s.last, sizeof was), memset(s.last, 0, sizeof s.last);
    s.last[n++] = chr + 1;
    for (int i = 0; i < SEL_WHO && n < SEL_WHO; i++) if (was[i] && was[i] != chr + 1) s.last[n++] = was[i];
}
static void roster(void) {
    int n = 0;
    if (s.v.list == 2) { for (int i = 0; i < SEL_WHO && s.last[i]; i++) if (s.v.may >> (s.last[i] - 1) & 1) s.v.who[n++] = s.last[i] - 1; }
    else for (int i = 0; i < SEL_WHO; i++) if (!s.v.list || (s.v.fav & s.v.may) >> i & 1) s.v.who[n++] = i;
    s.v.shown = n;
}
typedef struct { uint32_t wheel[2], fn[2], tray, tray_fn, edit; } Old;      /* the game's own screens: their work */
/* the preset chosen for him, if the player made it his: 1 */
static int preset_on(int i, int set[PRE_SLOTS]) {
    if (s.v.skill < 2 || !preset_get(s.v.skill - 2, s.v.chr[i], set)) return 0;
    for (int k = 0; s.v.online == 2 && k < PRE_SLOTS; k++) if (caps_again(set[k])) set[k] = 0;       /* (locked in a ranked match) */
    return 1;
}
/* the window of skills brought to a preset: the button it needs now. Its work (gp - 0x7130, + 0x5c, 0x338 for each side):
   + 0x20 the tray's row (0 the ultimate, 1 2 the powers, 3 the yellow one, 4 to 7 the greens, 8 OK), + 0x24 which list, + 0x108
   the tray: numbers of the shop, 0 none, -1 a row that is not to be had; a list, 32 bytes each from + 0x60: the first one seen,
   the cursor, nine numbers, + 0x1a how many. CROSS opens a slot's list and takes from it, CIRCLE empties the slot */
static struct { uint32_t t, at, open, there; unsigned tried; int end; } s_ed;
static uint32_t edit_want_(uint32_t t, int side, const int *set, int *here) {
    const uint32_t a = w(kernel_main_gp() - 0x7130u) + 0x5cu + 0x338u * (uint32_t)(side & 1);
    const int state = (int)w(t + 0x38), row = (int)w(a + 0x20);
    *here = state | row << 4 | 0x40000000;
    if (s_ed.t != t || state < 3) s_ed.t = t, s_ed.tried = 0, s_ed.open = 0, s_ed.at = ms();
    if (!set || (state != 3 && state != 7)) { if (state != 7) s_ed.open = 0; return !set && (state == 3 || state == 7) ? TRIANGLE : 0; }
    const int want[8] = {set[0], set[1], set[2], 0, set[3], set[4], 0, 0};
    const int late = ms() - s_ed.at > 25000u;
    if (state == 3) {
        int goal = 8;
        uint32_t what = CROSS;
        s_ed.open = 0;
        for (int k = 0; k < 8; k++) *here ^= (int)(w(a + 0x108 + 4u * (uint32_t)k) & 0xfff) * (k + 3) << 8;
        for (int k = 7; k >= 0; k--) {
            const uint32_t v = w(a + 0x108 + 4u * (uint32_t)k);
            if (v != ~0u && v && caps_first((int)v) != want[k]) goal = k, what = CIRCLE;
        }
        for (int k = 0; goal == 8 && k < 8; k++) if (want[k] && !w(a + 0x108 + 4u * (uint32_t)k) && !(s_ed.tried >> k & 1)) goal = k;
        if (late) goal = 8, what = CROSS;
        return row < goal ? DOWN : row > goal ? UP : what;
    }
    const uint32_t l = a + 0x60 + 32u * (w(a + 0x24) & 7u);
    const int from = (int)w(l), cur = (int)w(l + 4), n = (int16_t)(b1(l + 0x1a) | b1(l + 0x1b) << 8);
    int at = -1;
    *here ^= from << 8 | cur << 16;
    for (int i = 0; i < 9 && from + i < n; i++) if (row < 8 && want[row & 7] && caps_first(b1(l + 8u + 2u * (uint32_t)i) | b1(l + 9u + 2u * (uint32_t)i) << 8) == want[row & 7]) at = i;
    if (!s_ed.open) s_ed.open = ms(), s_ed.there = s_step, s_ed.end = 0;
    if (at < 0 || cur != at) s_ed.there = s_step;         /* (then it is pressed; if it is not taken, the game does not want it with the others) */
    if (at < 0 && from + 9 >= n) s_ed.end = 1;             /* (it opens where it was left: to its end, then back) */
    if (late || s_step - s_ed.there > 120u || ms() - s_ed.open > 8000u || (at < 0 && s_ed.end && !from)) { s_ed.tried |= 1u << (row & 7); return TRIANGLE; }      /* (not among his: the slot stays empty) */
    return at < 0 ? s_ed.end ? 4u : 8u : cur < at ? DOWN : cur > at ? UP : CROSS;                    /* (R1, L1: another nine) */
}
static uint32_t edit_want(uint32_t t, int side, const int *set, int *here) {      /* (tests) IW_SEL_LOG=1: each step of it */
    static int log = -1, was;
    const uint32_t b = edit_want_(t, side, set, here);
    if (log < 0) log = getenv("IW_SEL_LOG") != NULL;
    if (log && (*here ^ (int)b * 77) != was) {
        const uint32_t a = w(kernel_main_gp() - 0x7130u) + 0x5cu + 0x338u * (uint32_t)(side & 1), l = a + 0x60 + 32u * (w(a + 0x24) & 7u);
        was = *here ^ (int)b * 77;
        rt_log("select: skills' window %u ms, state %u row %u wants %x; list %u: %u %u of %d", ms() - s_ed.at, w(t + 0x38), w(a + 0x20), b, w(a + 0x24), w(l), w(l + 4), (int16_t)(b1(l + 0x1a) | b1(l + 0x1b) << 8));
    }
    return b;
}
static int at_wheel(const Old *o, int i) { return o->wheel[i] && o->fn[i] == 0x2b9fd0u && b1(o->wheel[i] + 1) == 1; }
/* the outfit he has, and the skin over it */
static void dressed(const Old *o) {
    const int i = s.v.side, chr = s.v.chr[i];
    for (int k = 0; k < 2; k++) {
        const int c = s.v.chr[k], there = (b1(0x5d7f84u + 2u * (uint32_t)k) | b1(0x5d7f85u + 2u * (uint32_t)k) << 8) == c;
        const uint32_t rec = o->wheel[k] ? w(o->wheel[k] + 0x74) : 0;
        int own[SKINS], skin = 0, look = there ? b1(0x5d7f8cu + (uint32_t)k) : rec ? b1(rec + 0x2eau + (uint32_t)c) : 0;
        const int n = k ? 0 : wardrobe_of(c, own, &skin);
        if (look > 15) look = 0;
        if (!k && s.skin_to >= 0) skin = s.skin_to, look = 0;
        if (look) skin = 0;
        int at = 0;
        for (int q = 0; q < n; q++) if (own[q] == skin) at = q + 1;
        if (!at) skin = 0;
        if (s.v.skin[k] != skin || s.v.costume[k] != look) s.v.skin[k] = skin, s.v.costume[k] = look, s.v.serial++;
        if (k == i) s.v.skins = n + 1, s.v.skin_at = at;
    }
    const int looks = (int8_t)b1(0x4975f0u + (uint32_t)chr);
    s.v.looks = looks < 1 ? 1 : looks;
}
static int fixed_time(void) { return np_is_ranked() || np_quick_match(); }
static int row_of(int k) { return s.v.online ? k == ROW_SKIN ? s.v.skins > 1 : k == ROW_LOOK ? s.v.looks > 1 : k == ROW_TIME ? !s.v.side && !fixed_time() : k == ROW_SKILL || k == ROW_GO : s.v.train && (k == ROW_HEALTH || k == ROW_TIME || k == ROW_LEVEL) ? 0 : k == ROW_SKIN ? s.v.side == 0 && s.v.skins > 1 : k == ROW_LOOK ? s.v.looks > 1 : k == ROW_SKILL || k == ROW_TIME ? s.v.side == 0 : k == ROW_LEVEL ? s.v.side == 1 : 1; }
static int step_in(int v, int by, int lo, int hi) { v += by; return v < lo ? hi : v > hi ? lo : v; }
static void change(int row, int by) {
    const int i = s.v.side, chr = s.v.chr[i];
    if (s.v.online && (row == ROW_SKIN || row == ROW_LOOK)) {      /* (the game's round: the first outfit, the skins over it, the others) */
        const int n = s.v.skins - 1;
        if (row == ROW_SKIN) s.want = step_in(s.v.skin_at, by, 0, n);
        else { const int look = step_in(s.v.costume[i], by, 0, s.v.looks - 1); s.want = look ? n + look : 0; }
        s.way_at = ms();
        return;
    }
    if (s.v.online && row == ROW_TIME) s.time = step_in(s.v.time, by, 0, 4);
    if (row == ROW_SKIN) {
        int own[SKINS], skin;
        const int n = wardrobe_of(chr, own, &skin), at = step_in(s.v.skin_at, by, 0, n);
        if (n) s.skin_to = at ? own[at - 1] : 0, s.way = 0;
    } else if (row == ROW_LOOK) s.way = by, s.way_at = ms(), s.look_was = -1, s.skin_to = -1;
    else if (row == ROW_SKILL) {                         /* (his own, the presets: the game's window, 1, is never shown) */
        static const uint8_t to[5] = {0, 2, 3, 4, 1};
        int at = 0;
        while (at < 4 && to[at] != s.v.skill) at++;
        s.v.skill = to[step_in(at, by, 0, 3)];
    }
    else if (row == ROW_HEALTH) s.v.health[i] = step_in(s.v.health[i], by, 1, 7);
    else if (row == ROW_TIME) s.v.time = step_in(s.v.time, by, 0, 4);
    else if (row == ROW_LEVEL) s.v.level = step_in(s.v.level, by, 0, 4);
}
/* the wheels brought to what was chosen, one button at a time */
static uint32_t drive(const Old *o) {
    s.idle = 0;
    static const uint8_t rows[2][5] = {{0, 1, 2, 3, 4}, {0, 1, 2, 3, 5}};
    int set[PRE_SLOTS];
    if (o->edit) {
        int here;
        const uint32_t want = edit_want(o->edit, 0, s.v.ready[0] && !s.leave && preset_on(0, set) ? set : NULL, &here);
        return press(want, here);
    }
    if (o->tray && o->tray_fn == 0x2c0ef0u) {
        const uint32_t a = o->tray;
        const int i = b1(a + 4) & 1, row = b1(a), here = b1(a + 6) | b1(a + 8) << 4 | b1(a + 9) << 8 | row << 12 | 0x10000;
        if (!s.v.ready[i] || s.leave) return press(TRIANGLE, here);
        const int off = s.v.train ? -1 : b1(a + 6) != s.v.health[i] ? 3 : !i && b1(a + 8) != s.v.time ? 4 : i && b1(a + 9) != s.v.level ? 5 : -1;
        const int goal = off >= 0 ? off : i ? 0 : s.v.skill == 1 ? 1 : preset_on(0, set) ? 2 : 0;
        if (row != goal) {
            int p = 0, q = 0;
            for (int k = 0; k < 5; k++) { if (rows[i][k] == row) p = k; if (rows[i][k] == goal) q = k; }
            return press(s.v.train ? (q - p + 3) % 3 == 1 ? DOWN : UP : (q - p + 5) % 5 <= 2 ? DOWN : UP, here);
        }
        if (off < 0) return press(CROSS, here);
        const int now = b1(a + (off == 3 ? 6u : off == 4 ? 8u : 9u)), want = off == 3 ? s.v.health[i] : off == 4 ? s.v.time : s.v.level;
        return press(now < want ? RIGHT : LEFT, here);
    }
    if (o->tray) return press(0, 0);
    for (int i = 0; i < 2; i++) {
        if (!at_wheel(o, i)) continue;
        const uint32_t a = o->wheel[i];
        const int at = b1(a + 4), look = b1(a + 5), here = at | look << 8 | i << 16 | 0x20000, n = SEL_WHO + 1;
        if (s.leave || (i && !s.v.ready[0])) return press(TRIANGLE, here);
        if (at != s.v.chr[i]) return press_in((s.v.chr[i] - at + n) % n <= n / 2 ? DOWN : UP, here, 4);      /* (not taken while it turns) */
        if (i == s.v.side || !i) {                       /* another outfit: the game's own, one press for each */
            if (!i && s.skin_to >= 0) {
                if (look) { wardrobe_wear(s.v.chr[0], 0); return press(LEFT, here); }
                wardrobe_wear(s.v.chr[0], s.skin_to), s.skin_to = -1;
            }
            if (s.way && i == s.v.side) {
                int own[SKINS], skin;
                const int m = i ? 0 : wardrobe_of(s.v.chr[0], own, &skin);
                if (s.look_was < 0) {                    /* (his skins come after the first outfit: past them at once) */
                    s.look_was = look, s.way_at = ms();
                    if (m && !look) wardrobe_wear(s.v.chr[0], s.way > 0 ? own[m - 1] : 0);
                }
                if (look != s.look_was || ms() - s.way_at > 900u) { s.way = 0; if (!i) wardrobe_wear(s.v.chr[0], 0); }
                else return press(s.way > 0 ? RIGHT : LEFT, here);
            }
        }
        if (s.v.ready[i] && !(i == 0 && (s.skin_to >= 0 || s.way))) return press(CROSS, here);
        s.idle = 1;
        return press(0, here);
    }
    return press(0, 0);
}
static int cell_of(int chr) { for (int i = 0; i < s.v.shown; i++) if (s.v.who[i] == chr) return i; return -1; }
static void enter(int back) {                            /* back: from the stage's screen, to the computer's fighter */
    if (s.known != 1) keep(0);
    s.leave = s.way = 0, s.skin_to = -1, s.gone_at = ms();
    s.v.side = back, s.v.menu = back, s.v.ready[0] = back, s.v.ready[1] = 0, s.v.list = 0, s.v.row = ROW_GO;
    roster(), phase(SEL_FIGHTER);
}
static void choose(uint32_t now);
static uint32_t fighter_step(const Old *o, uint32_t now) {
    if (s.v.phase != SEL_FIGHTER) enter(0);
    if (o->wheel[0]) {
        uint64_t may;
        memcpy(&may, g_ram + ((o->wheel[0] + 0x10) & 0x1FFFFF8u), 8), may &= (1ull << SEL_WHO) - 1;
        if (may && may != s.v.may) {
            s.v.may = may, s.v.serial++;
            for (int i = 0; i < 2; i++) for (int k = 0; !(may >> s.v.chr[i] & 1) && k < SEL_WHO; k++) s.v.chr[i] = (s.v.chr[i] + 1) % SEL_WHO;
        }
    }
    roster(), dressed(o);
    choose(now);
    roster(), dressed(o);
    return drive(o);
}
/* what the player does on the fighters' screen */
static void choose(uint32_t now) {
    const int i = s.v.side, was = s.v.chr[i], row0 = s.v.row, menu0 = s.v.menu, side0 = s.v.side, list0 = s.v.list;
    int over = s_point, hit = s_hit;
    s_point = -1, s_hit = 0;
    int sound = 0;
    if (s.leave || (s.v.ready[0] && s.v.ready[1])) return;
    static int editing;                                  /* the presets' page is over this one */
    if (editing) {
        int set[PRE_SLOTS];
        if (ui_up()) return;
        editing = 0;
        if (preset_get(ui_preset_at(), s.v.chr[i], set)) s.v.skill = 2 + ui_preset_at();
        s.v.serial++;
        return;
    }
    if (s.v.menu && !s.v.ready[i] && ((now & SQUARE && s.v.row == ROW_SKILL) || (hit && over == AT_EDIT)) && row_of(ROW_SKILL)) {
        editing = 1, s.v.row = ROW_SKILL, s.v.serial++, sfx_play(SFX_WINDOW);
        ui_preset_edit(s.v.chr[i], s.v.skill >= 2 ? s.v.skill - 2 : 0);
        return;
    }
    if (s.v.online && s.v.ready[i]) {                    /* (he may think again until the other is ready too) */
        if (now & (TRIANGLE | CIRCLE)) s.v.ready[i] = 0, s.v.menu = 1, s.v.serial++, sfx_play(SFX_BACK);
        return;
    }
    if (hit && over == AT_BACK) now |= TRIANGLE;
    if (!s.v.menu) {
        if (over >= AT_CELL && over < s.v.shown) { if (s.v.may >> s.v.who[over] & 1) { s.v.chr[i] = s.v.who[over]; if (hit) now |= CROSS; } }
        else if (hit && over >= AT_LIST && over < AT_LIST + 3) s.v.list = over - AT_LIST;
        if (now & 4u) s.v.list = (s.v.list + 2) % 3;     /* L1, R1 */
        if (now & 8u) s.v.list = (s.v.list + 1) % 3;
        if (now & 0x100u) s.v.fav ^= 1ull << s.v.chr[i], s.v.serial++, keep(1), sound = SFX_OK;      /* SELECT */
        roster();
        const int n = s.v.shown;
        int at = cell_of(s.v.chr[i]), by = now & LEFT ? -1 : now & RIGHT ? 1 : now & UP ? -SEL_COLS : now & DOWN ? SEL_COLS : 0;
        if (n && at < 0 && by) at = 0, by = 0, s.v.chr[i] = s.v.who[0];
        if (n && by) {
            const int rows = (n + SEL_COLS - 1) / SEL_COLS;
            for (int k = 0; k < SEL_WHO; k++) {
                int x = at % SEL_COLS, y = at / SEL_COLS;
                if (by == 1 || by == -1) { const int len = y == rows - 1 ? n - y * SEL_COLS : SEL_COLS; x = (x + by + len) % len; }
                else { y = (y + (by > 0 ? 1 : rows - 1)) % rows; if (y * SEL_COLS + x >= n) { if (by > 0) y = 0; else y--; } }
                at = y * SEL_COLS + x;
                if (s.v.may >> s.v.who[at] & 1) { s.v.chr[i] = s.v.who[at]; break; }
            }
        }
        if (now & SQUARE && n) for (int k = 0; k < 200; k++) { const int c = s.v.who[rnd_((uint32_t)n)]; if (s.v.may >> c & 1 && (c != was || n < 2)) { s.v.chr[i] = c; break; } }
        if (s.v.chr[i] != was) { s.want = -1; if (!i) s.way = 0, s.skin_to = -1; }
        if (hit && over >= AT_CELL && over < s.v.shown && !(s.v.may >> s.v.who[over] & 1)) sound = SFX_NO;      /* (he is not there yet) */
        if (now & (CROSS | START) && s.v.may >> s.v.chr[i] & 1) s.v.menu = 1, s.v.row = ROW_GO;
        else if (now & (TRIANGLE | CIRCLE) && s.v.online) {      /* (it is the match that ends: asked twice) */
            if (s.v.warn) s.leave = 1; else s.v.warn = 1, s.warn_at = ms(), s.v.serial++, sound = SFX_NO;
        } else if (now & (TRIANGLE | CIRCLE)) { if (i) s.v.side = 0, s.v.menu = 1, s.v.ready[0] = 0, s.v.row = ROW_GO; else s.leave = 1; }
    } else {
        int less = now & LEFT, more = now & RIGHT;
        if (over >= AT_ROW && over < AT_ROW + SEL_ROWS && row_of(over - AT_ROW)) { s.v.row = over - AT_ROW; if (hit && s.v.row == ROW_GO) now |= CROSS; else if (hit) more = 1; }
        else if (hit && over >= AT_LESS && over < AT_LESS + SEL_ROWS) s.v.row = over - AT_LESS, less = 1;
        else if (hit && over >= AT_MORE && over < AT_MORE + SEL_ROWS) s.v.row = over - AT_MORE, more = 1;
        if (now & (UP | DOWN)) do s.v.row = step_in(s.v.row, now & UP ? -1 : 1, 0, SEL_ROWS - 1); while (!row_of(s.v.row));
        if (!row_of(s.v.row)) s.v.row = ROW_GO;
        if ((less || more) && s.v.row != ROW_GO) change(s.v.row, more ? 1 : -1), s.v.serial++, sound = s.v.row == ROW_SKIN || s.v.row == ROW_LOOK ? SFX_PUT_ON : SFX_MOVE;
        if (now & START || (now & CROSS && s.v.row == ROW_GO)) {
            s.v.ready[i] = 1, s.v.serial++, used(s.v.chr[i]);
            if (s.v.online) keep(1); else if (!i) s.v.side = 1, s.v.menu = 0; else keep(1);
        } else if (now & CROSS) change(s.v.row, 1), s.v.serial++, sound = s.v.row == ROW_SKIN || s.v.row == ROW_LOOK ? SFX_PUT_ON : SFX_MOVE;
        else if (now & (TRIANGLE | CIRCLE) && s.v.online && s.v.locked) {      /* (there is no other to go back to: it is the match that ends) */
            if (s.v.warn) s.leave = 1; else s.v.warn = 1, s.warn_at = ms(), s.v.serial++, sound = SFX_NO;
        } else if (now & (TRIANGLE | CIRCLE)) s.v.menu = 0;
    }
    if (s.v.chr[i] != was || s.v.row != row0 || s.v.menu != menu0 || s.v.side != side0 || s.v.list != list0) s.v.serial++, sound = sound ? sound : s.v.ready[i] ? SFX_OK : s.leave || s.v.side < side0 ? SFX_BACK : !s.v.menu && menu0 ? SFX_WINDOW_SHUT : s.v.menu && !menu0 ? SFX_WINDOW : s.v.chr[i] != was ? SFX_WHO : SFX_MOVE;
    if (s.leave && !sound) sound = SFX_BACK;
    if (sound) sfx_play(sound);
}

/* (tests) IW_SEL_LOG=1: the old screens' work, each time it changes */
static void watch(uint32_t b) {
    static uint8_t was[6][32];
    static uint32_t fns[6], pad;
    uint32_t n = w(0x4acd58);
    int k = 0;
    if (b != pad) pad = b, rt_log("sel: pad %04x", b);
    for (int i = 0; i < 128 && n && (n & 0x1FFFFFFu) != 0x4acd70u && k < 4; n = w(n + 0x28), i++) {
        const uint32_t f = w(n + 0x1c), at = w(n + 0x30) & 0x1FFFFFFu;
        if (memcmp(g_ram + (n & 0x1FFFFFFu), "CHARASEL", 8) && f != 0x2c0ef0u && f != 0x2c0970u && f != 0x2c09d0u) continue;
        if (!at || at > IW_RAM_SIZE - 64) continue;
        if (memcmp(was[k], g_ram + at, 32) || fns[k] != f) {
            char t[100]; int o = 0;
            memcpy(was[k], g_ram + at, 32), fns[k] = f;
            for (int j = 0; j < 16; j++) o += snprintf(t + o, sizeof t - (size_t)o, "%02x ", was[k][j]);
            rt_log("sel: %u ms, task %d %.12s fn %x: %s", ms(), k, (const char *)g_ram + (n & 0x1FFFFFFu), f, t);
            if (k < 2) { o = 0; for (int j = 16; j < 48; j++) o += snprintf(t + o, sizeof t - (size_t)o, "%02x", g_ram[at + (uint32_t)j]); rt_log("sel: more %s", t); }
        }
        k++;
    }
    static uint8_t opt[80];
    if (memcmp(opt, g_ram + 0x5d7f50u, 80)) {
        char t[260]; int o = 0;
        memcpy(opt, g_ram + 0x5d7f50u, 80);
        for (int j = 0; j < 80; j++) o += snprintf(t + o, sizeof t - (size_t)o, j % 4 == 3 ? "%02x " : "%02x", opt[j]);
        rt_log("sel: chosen %s", t);
    }
}
/* what goes on behind the port's screens is not seen: it goes as fast as it can, not drawn (tasks.c's g_start_fast) */
extern volatile int g_start_fast;
static volatile int s_fast;
/* online the steps go at the match's own pace, but the game's selection is not drawn: only the port's is ever seen (gs.c, gs_gles.c) */
volatile int g_unseen;
int select_fast(void) { return s_fast; }
/* the game's own fighter or stage screens, still there after a match ends */
static int old_pick_up(void) {
    uint32_t n = w(0x4acd58);
    for (int i = 0; i < 128 && n && (n & 0x1FFFFFFu) != 0x4acd70u; n = w(n + 0x28), i++) {
        const uint32_t f = w(n + 0x1c);
        const char *name = (const char *)g_ram + (n & 0x1FFFFFFu);
        if (f == 0x2d9420 || f == 0x2d9280 || f == 0x2d9270 || f == 0x2d9210) return 1;
        if (f == 0x2c0ef0 || f == 0x2c0970 || f == 0x2c09d0 || f == 0x2e3580) return 1;
        if (!memcmp(name, "CHARASEL", 8) || !memcmp(name, "VS CHARASEL", 11)) return 1;
    }
    return 0;
}
static uint32_t leave_pick(uint8_t st[4]) {
    static uint32_t t;
    memset(st, 0x80, 4);
    return (++t % 16u) < 3u ? TRIANGLE : 0;               /* (TRIANGLE leaves the old wheels; a pulse, not a hold) */
}
static uint32_t pad_step(uint32_t b, uint8_t st[4]);
uint32_t select_pad(uint32_t b, uint8_t st[4]) {
    s_step++, s.idle = 1;
    const uint32_t out = pad_step(b, st);
    const int fast = !s.idle && (s.v.phase == SEL_FIGHTER || s.v.phase == SEL_MAP) && ms() - s.v.since > 400u;
    if (fast != s_fast) s_fast = fast, g_start_fast = fast ? 2 : 0;
    g_unseen = s.v.phase == SEL_FIGHTER || s.v.phase == SEL_MAP || ((netplay_active() || np_left()) && old_pick_up() && !fight_there());      /* (the old wheels: never, not even while they come in) */
    return out;
}
static uint32_t pad_step(uint32_t b, uint8_t st[4]) {
    static int off = -1;
    if (off < 0) off = getenv("IW_OLD_SELECT") != NULL;
    static int log = -1;
    if (log < 0) log = getenv("IW_SEL_LOG") != NULL;
    if (log) watch(b);
    if (off) return b;
    Old old = {{0}};
    uint32_t wheel = 0, wheel_fn = 0, duel = 0, chosen = 0, title = 0, back = 0, n = w(0x4acd58);
    for (int i = 0; i < 128 && n && (n & 0x1FFFFFFu) != 0x4acd70u; n = w(n + 0x28), i++) {
        const uint32_t f = w(n + 0x1c);
        if (f == 0x2d9420 || f == 0x2d9280) wheel = w(n + 0x30), wheel_fn = f;
        else if (f == 0x2d9270) chosen = 1;
        else if (f == 0x2d9210) back = 1;
        else if (f == 0x2de300) duel = w(n + 0x30);
        else if (f == 0x2c5800 || f == 0x2da2e0) title = 1;
        else if (f == 0x2c0ef0 || f == 0x2c0970 || f == 0x2c09d0) old.tray = w(n + 0x30), old.tray_fn = f;
        else if (f == 0x2e3580) old.edit = n & 0x1FFFFFFu;
        else if (!memcmp(g_ram + (n & 0x1FFFFFFu), "CHARASEL", 8) && w(n + 0x30) >= 0x100000u) { const uint32_t a = w(n + 0x30); const int i = b1(a + 7) & 1; old.wheel[i] = a, old.fn[i] = f; }
    }
    if (title) s_free = 0;
    if (np_left() && !fight_there() && (old_pick_up() || s.v.phase == SEL_FIGHTER || s.v.phase == SEL_MAP || s.v.phase == SEL_VS)) {
        if (s.v.phase == SEL_NONE) phase(wheel || chosen || back ? SEL_MAP : SEL_FIGHTER);
        s.mode = -1;
        return leave_pick(st);                             /* (the match ended: out, without showing the old screens) */
    }
    s.v.online = 0, s.v.hidden = -1;
    if (netplay_active() || np_left() || title) { s.mode = -1; phase(SEL_NONE); return b; }
    if (duel) { s.v.train = 0, s.mode = b1(duel + 0x5b); phase(SEL_NONE); return b; }
    if (b1(0x5c0c90u) == 8 && (old.wheel[0] || old.wheel[1])) s.v.train = 1, s.mode = 0;      /* (the training's fighters: the same wheels) */
    if (s.mode != 0) return b;
    const int was = s.v.phase;
    uint32_t out = b;
    const int fighters = (old.wheel[0] || old.wheel[1]) && !wheel;
    if (was != SEL_NONE || wheel || fighters) {
        const uint32_t now = heard(b, st);
        out = 0, memset(st, 0x80, 4);
        if (was == SEL_VS) {
            if (ms() - s.v.since > 60000u) phase(SEL_NONE);
        } else if (fighters && was != SEL_MAP) out = fighter_step(&old, now), s.gone_at = ms();
        else if (was == SEL_FIGHTER && !wheel) { s.idle = 0; }      /* (the map is coming: the old wheel stays unseen) */
        else if (wheel) out = stage_step(wheel_fn, wheel, now);
        else if (was == SEL_MAP && (chosen || (s.ok && !back))) phase(SEL_VS);
        else if (was == SEL_MAP && s.back) { if (!back) enter(1); }
    }
    return out;
}

/* ---- a match online */
/* one press, and no other until it has been heard: it takes delay steps to reach the game */
static uint32_t send_in(uint32_t want, int cursor, int delay) {
    static uint32_t bit, until, wait;
    static int last;
    if (bit && (int32_t)(until - s_step) > 0) return bit;
    bit = 0;
    if (!want || (cursor == last && (int32_t)(wait - s_step) > 0)) return 0;
    if (cursor != last) { last = cursor, wait = s_step + 3; return 0; }
    bit = want, until = s_step + 2, wait = s_step + (uint32_t)delay + 16;
    return bit;
}
static struct { uint32_t moved, sent, wait; int was, period, left; uint32_t way; } s_far;
/* a long way round the fighters' wheel: presses without end, let go of when those on their way are enough */
static int far_off(int at, int to, int delay, uint32_t *out) {
    const int n = SEL_WHO + 1, ahead = (to - at + n) % n, d = ahead <= n / 2 ? ahead : n - ahead;
    if (!s_far.period) s_far.period = 8;
    if (at != s_far.was) {
        const uint32_t gone = s_step - s_far.moved;
        if (s_far.sent && gone > 1 && gone < 40) s_far.period = (3 * s_far.period + (int)gone + 2) / 4;
        s_far.was = at, s_far.moved = s_step;
    }
    *out = 0;
    if (d > delay / s_far.period + 2) {
        s_far.sent = s_step;
        *out = s_step & 2 ? ahead <= n / 2 ? DOWN : UP : 0;
        return 1;
    }
    if (s_far.sent && s_step - s_far.sent <= (uint32_t)(delay + 4)) return 1;       /* (what was sent is still to come) */
    if (s_far.sent && s_step - s_far.moved <= (uint32_t)s_far.period + 4) return 1;
    s_far.sent = 0;
    return 0;
}
static int side_done(uint32_t wheel) { return wheel && b1(wheel + 2) == 1 && !w(wheel + 0x3c); }
/* the player's own side brought to what was chosen */
static uint32_t net_drive(const Old *o, int delay) {
    const int me = s.v.side;
    if (!s.v.ready[me]) s.v.fit = 0;
    const uint32_t a = o->wheel[me];
    int set[PRE_SLOTS];
    if (o->edit) {
        int here;
        const uint32_t want = edit_want(o->edit, me, s.v.ready[me] && !s.leave && preset_on(me, set) ? set : NULL, &here);
        s.after = delay + 24;
        if (w(o->edit + 0x38) == 3) {
            static const uint8_t at[PRE_SLOTS] = {0, 1, 2, 4, 5};
            const uint32_t tray = w(kernel_main_gp() - 0x7130u) + 0x164u + 0x338u * (uint32_t)me;
            const int had = s.v.fit;
            s.v.fit = 0;
            for (int i = 0; i < PRE_SLOTS; i++) if (w(tray + 4u * at[i]) && w(tray + 4u * at[i]) != ~0u) s.v.fit |= 1 << i;
            if (s.v.fit != had) s.v.serial++;
        }
        return send_in(want, here, delay);
    }
    if (s.after > 0 && !side_done(a)) { s.after--; return send_in(0, 0x30000, delay); }      /* (closed: what was sent is still to come) */
    s.after = 0;
    if (o->tray) {
        const uint32_t t = o->tray;
        const int row = b1(t), here = row | b1(t + 8) << 4 | 0x10000;
        if (o->tray_fn != 0x2c0ef0u) return send_in(0, here, delay);
        if (!s.v.ready[me] || s.leave) return send_in(TRIANGLE, here, delay);
        const int off = !me && s.time >= 0 && b1(t + 8) != s.time, goal = off ? 4 : s.v.skill == 1 || preset_on(me, set) ? 2 : 0;
        if (row != goal) return send_in(row < goal ? DOWN : UP, here, delay);
        return send_in(off ? b1(t + 8) < s.time ? RIGHT : LEFT : CROSS, here, delay);
    }
    if (!a) return send_in(0, 0, delay);
    const int at = b1(a + 4), look = b1(a + 5) & 15, done = side_done(a);
    int own[SKINS], skin = 0;
    const int n = wardrobe_in(me, at, own, &skin);
    int now = look ? n + look : 0;
    for (int i = 0; !look && i < n; i++) if (own[i] == skin) now = i + 1;
    const int here = at | now << 8 | done << 16 | 0x20000;
    if (s.leave || (done && !s.v.ready[me])) return send_in(TRIANGLE, here, delay);
    if (done) return send_in(0, here, delay);
    uint32_t out;
    if (far_off(at, s.v.chr[me], delay, &out)) return out;
    if (o->fn[me] != 0x2b9fd0u || b1(a + 1) != 1) return send_in(0, here, delay);
    if (at != s.v.chr[me]) return send_in((s.v.chr[me] - at + SEL_WHO + 1) % (SEL_WHO + 1) <= (SEL_WHO + 1) / 2 ? DOWN : UP, here, delay);
    if (s.want >= 0) {
        const int all = n + s.v.looks;
        if (now == s.want || s.want >= all || ms() - s.way_at > 6000u) s.want = -1;
        else return send_in((s.want - now + all) % all <= all / 2 ? RIGHT : LEFT, here, delay);
    }
    return send_in(s.v.ready[me] ? CROSS : 0, here, delay);
}
int np_results(void), np_winner(void);                    /* netplay.c */
static int s_fought[2] = {-1, -1};
void select_fought(void) { for (int i = 0; i < 2; i++) s_fought[i] = b1(0x5d7f84u + 2u * (uint32_t)i) | b1(0x5d7f85u + 2u * (uint32_t)i) << 8; }
/* a ranked match's rematch: who won keeps the fighter, only who lost may take another */
static int keeps(int side) { return np_is_ranked() && np_results() > 0 && np_winner() == side && s_fought[side] >= 0 && s_fought[side] < SEL_WHO; }
/* what each side is seen with */
static void net_sides(const Old *o) {
    const int me = s.v.side, him = !me;
    const int kept = keeps(him), far_ = kept ? s_fought[him] : o->wheel[him] ? b1(o->wheel[him] + 4) : SEL_WHO, done = side_done(o->wheel[him]);
    if (far_ < SEL_WHO && s.v.chr[him] != far_) s.v.chr[him] = far_, s.v.serial++;
    if (s.v.ready[him] != done) { s.v.ready[him] = done, s.v.serial++; if (done) sfx_play(SFX_OK); }
    const int both = s.v.ready[me] && done && side_done(o->wheel[me]);
    const int hide = !both && (far_ >= SEL_WHO || (np_is_ranked() && !kept)) ? him : -1;
    if (hide != s.v.hidden) s.v.hidden = hide, s.v.serial++;
    for (int k = 0; k < 2; k++) {
        const int c = s.v.chr[k], there = (b1(0x5d7f84u + 2u * (uint32_t)k) | b1(0x5d7f85u + 2u * (uint32_t)k) << 8) == c;
        int own[SKINS], skin = 0, look = there ? b1(0x5d7f8cu + (uint32_t)k) & 15 : 0, at = 0;
        const int n = wardrobe_in(k, c, own, &skin);
        if (k == me && s.want >= 0) look = s.want > n ? s.want - n : 0, skin = s.want && s.want <= n ? own[s.want - 1] : 0;      /* (seen at once) */
        if (look) skin = 0;
        for (int q = 0; q < n; q++) if (own[q] == skin) at = q + 1;
        if (!at) skin = 0;
        if (s.v.skin[k] != skin || s.v.costume[k] != look) s.v.skin[k] = skin, s.v.costume[k] = look, s.v.serial++;
        if (k == me) s.v.skins = n + 1, s.v.skin_at = at;
    }
    const int looks = (int8_t)b1(0x4975f0u + (uint32_t)s.v.chr[me]);
    s.v.looks = looks < 1 ? 1 : looks;
}
static uint32_t net_fighter(const Old *o, uint32_t now, int delay) {
    const int me = !np_is_host();
    if (s.v.phase != SEL_FIGHTER) {
        const int again = s.v.phase == SEL_MAP;          /* (one of them wanted another fighter) */
        if (!s.known) keep(0);
        const int kept = s.v.chr[me];
        s.v.side = me;
        if (!again && s.last[0]) s.v.chr[me] = s.last[0] - 1;
        else s.v.chr[me] = kept;
        if ((s.v.locked = keeps(me))) s.v.chr[me] = s_fought[me];
        s.known = 2;
        s.leave = s.way = s.v.warn = 0, s.skin_to = s.want = -1, s.gone_at = ms();
        s.v.menu = again || s.v.locked, s.v.ready[0] = s.v.ready[1] = 0, s.v.list = 0, s.v.row = ROW_GO;
        s.after = 0;
        if (!again) s.v.skill = s.net_skill, s.time = -1, s.v.time = 4;      /* (none, as the game has it) */
        roster(), phase(SEL_FIGHTER), s_pick_at = np_step();
    }
    {   /* (o tempo acabou: vale o lutador embaixo do cursor, e a partida segue) */
        const int left = (int)((PICK_STEPS - (np_step() - s_pick_at) + 59u) / 60u);
        if (s.v.left != (left > 0 ? left : 0)) s.v.left = left > 0 ? left : 0, s.v.serial++;
    }
    uint64_t may;
    memcpy(&may, g_ram + ((o->wheel[me] + 0x10) & 0x1FFFFF8u), 8), may &= (1ull << SEL_WHO) - 1;
    if (may && may != s.v.may) {
        s.v.may = may, s.v.serial++;
        for (int k = 0; !(may >> s.v.chr[me] & 1) && k < SEL_WHO; k++) s.v.chr[me] = (s.v.chr[me] + 1) % SEL_WHO;
    }
    if (s.v.warn && ms() - s.warn_at > 3000u) s.v.warn = 0, s.v.serial++;
    if (now & (UP | DOWN | LEFT | RIGHT | CROSS) && s.v.warn) s.v.warn = 0, s.v.serial++;
    const int t = s.time >= 0 ? s.time : o->tray ? b1(o->tray + 8) : s.v.time;
    if (t != s.v.time && t <= 4) s.v.time = t, s.v.serial++;
    roster(), net_sides(o);
    choose(now);
    if (np_step() - s_pick_at >= PICK_STEPS) s.v.menu = 1, s.v.row = ROW_GO, s.v.ready[me] = 1;      /* (o tempo acabou: vale o lutador do cursor) */
    roster(), net_sides(o);
    return net_drive(o, delay);
}
static uint32_t net_stage(const SvLook *l, uint32_t now, int delay) {
    static struct { int n; uint32_t way, wait; } run;
    const int me = !np_is_host(), was = s.v.at;
    if (s.v.phase != SEL_MAP) {
        int n = 0;
        for (int i = 0; i < l->n; i++) if (!(l->barred >> i & 1)) s.v.stage[n++] = l->stage[i];
        qsort(s.v.stage, (size_t)n, sizeof *s.v.stage, by_number);
        s.v.stages = n, s.v.at = 0, s.v.side = me, s.v.hidden = -1;      /* (the old wheel's place is not this screen's) */
        for (int i = 0; i < 2; i++) s.v.chr[i] = b1(0x5d7f84u + 2u * (uint32_t)i) | b1(0x5d7f85u + 2u * (uint32_t)i) << 8, s.v.skin[i] = np_look(i) & 255, s.v.costume[i] = b1(0x5d7f8cu + (uint32_t)i) & 15;
        run.n = 0, run.wait = s_step + 20;
        phase(SEL_MAP);
        return 0;
    }
    const int n = s.v.stages, ok0 = s.ok;
    int told = -1;
    for (int i = 0; i < n; i++) if (s.v.stage[i] == l->stage[l->pos[!me]]) told = i;
    const int lot = l->phase - 1;
    if (s.v.vote[!me] != told || s.v.voted[!me] != l->ok[!me] || s.v.left != l->left || s.v.lot != lot || s.v.by != l->by) {
        if (l->ok[!me] && !s.v.voted[!me]) sfx_play(SFX_OK);
        if (lot != s.v.lot && lot == 2) sfx_play(SFX_KEY);
        s.v.vote[!me] = told, s.v.voted[!me] = l->ok[!me], s.v.left = l->left, s.v.lot = lot, s.v.by = l->by, s.v.serial++;
    }
    if (l->phase == 3) {                                 /* decided: the fight may load behind the VS screen */
        s.v.stage_won = l->stage[l->won];
        for (int i = 0; i < n; i++) if (s.v.stage[i] == s.v.stage_won) s.v.at = i;
        s.v.chosen = 1, s.v.serial++, phase(SEL_VS);
        return 0;
    }
    if (l->phase == 2 && !l->same) {                     /* the lot: from one vote to the other, slower and slower */
        static const uint8_t k[] = {4, 8, 12, 17, 22, 28, 35, 43, 52};
        const int gone = ++s.after;
        for (unsigned i = 0; i < sizeof k; i++) if (gone == k[i]) {
            const int to = s.v.vote[(i + (unsigned)l->by + sizeof k + 1) & 1];
            if (to >= 0) s.v.at = to, s.v.serial++, sfx_play(SFX_TICK);
        }
    } else s.after = 0;
    if (l->phase != 1) return 0;
    if (!s.ok && !s.back) {
        if (s_point >= 0 && s_point < n) s.v.at = s_point;
        s_point = -1;
        if (s_hit) now |= CROSS, s_hit = 0;
        if (now & LEFT) s.v.at = (s.v.at + n - 1) % n;
        if (now & RIGHT) s.v.at = (s.v.at + 1) % n;
        if (now & (UP | DOWN)) s.v.at = (s.v.at + n / 2) % n;
        if (now & SQUARE || (now & (CROSS | START) && s.v.stage[s.v.at] == SEL_ANY)) {
            int some = 0;
            for (int i = 0; i < n; i++) some += s.v.stage[i] != SEL_ANY;
            if (some) for (int k = (int)rnd_((uint32_t)some), i = 0; i < n; i++) if (s.v.stage[i] != SEL_ANY && !k--) { s.v.at = i; break; }
        }
        if (now & (CROSS | START)) s.ok = 1, sfx_play(SFX_OK);
    } else if (s.ok && now & CIRCLE) s.ok = 0, sfx_play(SFX_BACK);
    if (now & TRIANGLE && !s.back) { if (s.ok) s.ok = 0; else s.back = 1; sfx_play(SFX_BACK); }
    if (s.v.at != was || s.ok != ok0) { s.v.serial++; if (s.v.at != was && !s.ok) sfx_play(SFX_STAGE); }
    s.v.vote[me] = s.v.at, s.v.voted[me] = s.ok;
    if (run.n > 0) {                                     /* so many presses, a step each */
        run.n--;
        if (!run.n) run.wait = s_step + (uint32_t)delay + 4;
        return run.n & 1 ? run.way : 0;
    }
    if ((int32_t)(run.wait - s_step) > 0) return 0;
    uint32_t one = 0;
    if (s.back) one = TRIANGLE;
    else if (l->ok[me] && (!s.ok || l->stage[l->pos[me]] != s.v.stage[s.v.at])) one = CIRCLE;
    else if (l->stage[l->pos[me]] != s.v.stage[s.v.at]) {
        int k[2] = {0, 0};
        for (int d = 0; d < 2; d++) for (int p = l->pos[me]; l->stage[p] != s.v.stage[s.v.at] && k[d] < l->n; k[d]++)
            do p = (p + (d ? 1 : l->n - 1)) % l->n; while (l->barred >> p & 1);
        run.way = k[1] <= k[0] ? RIGHT : LEFT, run.n = 2 * (k[1] <= k[0] ? k[1] : k[0]);
        return 0;
    } else if (s.ok && !l->ok[me]) one = CROSS;
    if (one) run.way = one, run.n = 2;
    return 0;
}
static int net_step(uint32_t *b, uint8_t st[4], int delay);
void select_net(uint32_t *b, uint8_t st[4], int delay) {
    const int in = net_step(b, st, delay);
    g_unseen = in || (((s.v.phase == SEL_FIGHTER || s.v.phase == SEL_MAP) && !s.lent) || (old_pick_up() && !fight_there() && s.v.phase != SEL_VS));
}
/* 1: the game's own screen is on its way in */
static int net_step(uint32_t *b, uint8_t st[4], int delay) {
    static int off = -1, log;
    if (off < 0) off = getenv("IW_OLD_SELECT") != NULL, log = getenv("IW_SEL_LOG") != NULL;
    s_step++;
    if (s_fast) s_fast = 0, g_start_fast = 0;
    if (off) return 0;
    if (log) watch(*b);
    s.mode = -1, s.v.train = 0, s.v.online = np_is_ranked() ? 2 : np_quick_match() ? 3 : 1;
    const int me = !np_is_host();
    Old o = {{0}};
    uint32_t wheel = 0, n = w(0x4acd58);
    int edit = 0;
    for (int i = 0; i < 256 && n && (n & 0x1FFFFFFu) != 0x4acd70u; n = w(n + 0x28), i++) {
        const uint32_t f = w(n + 0x1c), a = w(n + 0x30);
        const char *name = (const char *)g_ram + (n & 0x1FFFFFFu);
        if (f == 0x2d9420 || f == 0x2d9280 || f == 0x2d9270) wheel = f;
        else if (f == 0x2c0ef0 || f == 0x2c0970 || f == 0x2c09d0) { if ((b1(a + 4) & 1) == me) o.tray = a, o.tray_fn = f; }
        else if (!memcmp(name, "SEDIT ", 6)) { if ((int)a == me) { edit = 1; if (f == 0x2e3580) o.edit = n & 0x1FFFFFFu; } }
        else if (!memcmp(name, "CHARASEL", 8) && a >= 0x100000u) { const int k = b1(a + 7) & 1; o.wheel[k] = a, o.fn[k] = f; }
    }
    SvLook l;
    sv_look(&l);
    const uint32_t raw = *b;
    const int fighters = o.wheel[0] && o.wheel[1] && !wheel && !l.phase;
    if (fighters && s.v.phase == SEL_FIGHTER && np_step() - s_pick_at >= PICK_STEPS && (edit || s.lent)) {
        *b = TRIANGLE, memset(st, 0x80, 4);               /* (o tempo acabou: sai da janela e vale o lutador do cursor) */
        return 0;
    }
    if (fighters && ((edit && s.v.skill < 2) || s.lent)) {                  /* the game's own window of skills, as it is */
        if (edit) {
            if (!s.lent) rt_log("select: the game's skills' window");
            s.lent = 1, s.after = 0, phase(SEL_NONE);
            return 0;
        }
        *b = 0, memset(st, 0x80, 4);
        if (++s.after < delay + 24) return 1;            /* (closed: ready, or he thought again) */
        s.lent = 0, s.v.ready[me] = side_done(o.wheel[me]), s.v.menu = 1, s.held = ~0u;
        phase(SEL_FIGHTER);
        return 0;
    }
    uint32_t out = raw;
    if (fighters && s.v.phase != SEL_VS) { const uint32_t now = heard(raw, st); s.gone_at = ms(), out = net_fighter(&o, now, delay); }
    else if (l.phase && s.v.phase != SEL_VS) { const uint32_t now = heard(raw, st); s.gone_at = ms(), out = net_stage(&l, now, delay); }
    else if (s.v.phase == SEL_NONE) {                    /* (the game's own screen is on its way in: no press is for it) */
        if ((o.wheel[0] || o.wheel[1] || wheel) && !edit) { *b = 0, memset(st, 0x80, 4); return 1; }
        return 0;
    }
    else {
        out = 0;                                         /* (fighter to map, or the map wheel turning: the new screen stays) */
        if (s.v.phase == SEL_VS && ms() - s.v.since > 60000u) phase(SEL_NONE);
    }
    if (s.v.phase != SEL_NONE) *b = out, memset(st, 0x80, 4);
    return 0;
}
/* the last fight's two, as the game has them (rematch.c's screen) */
void select_fight(SelView *out) {
    memset(out, 0, sizeof *out);
    for (int i = 0; i < 2; i++) out->chr[i] = b1(0x5d7f84u + 2u * (uint32_t)i) | b1(0x5d7f85u + 2u * (uint32_t)i) << 8, out->skin[i] = np_look(i) & 255, out->costume[i] = b1(0x5d7f8cu + (uint32_t)i) & 15;
    out->online = 1, out->hidden = -1, out->stage_won = sv_last();
}
