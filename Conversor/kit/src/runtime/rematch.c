/*
 * The menu after a fight of a match online: one for both players, with an arrow for each.
 *
 * The game has a menu there ("Continue": Battle Again, Select Character, Main Menu), one cursor that either pad moves.
 * It still opens, tiny and with no rows; the screen over it is the port's (thor/ui_again.h), with a mark for each player.
 *
 *  - 0x20ae70 begins it (the fight's state 6), opening the window 0x250950 makes;
 *  - 0x24f890 is the window's step (its object + 0x30: + 4 opening, open, closing, + 0x1c the time, + 8 the row). The
 *    pads both games share are empty there (netplay.c), so nothing in it is chosen by the game's cursor. Once the judge
 *    has decided, both games write the choice where the game keeps it (the fight's menus + 0x10c4: 1 battle again, 2 the
 *    characters, 3 the main menu) and how the fight ended (gp-0x737c: 2 the main menu, anything else the characters),
 *    at the same step, and close the window: from there on it is the game's own way. The two words must agree: one
 *    screen behind the other never ends the next loading;
 *  - 0x24cf10 draws its rows, once it is open: nothing here.
 *
 * What each player does with their arrow goes to the judge (np_vote_set) and comes back as the board both see. Only a
 * player's own arrow is shown before the judge has it, so that it answers at once.
 */
#include "online_gfx.h"
#ifdef IW_ONLINE_MENU
#include <stdio.h>
#include <pthread.h>
#include "rematch.h"
void select_fought(void);                                 /* select.c */
int np_results(void), np_winner(void);
const char *np_mid(void);
#include "lang.h"
#include "ui.h"

FN(__real_F_0020ae70);
FN(__real_F_00208b20);
FN(__real_F_0020aee0);
FN(__real_F_0024f890);
FN(__real_F_0024cf10);
int om_stake(void);
int om_in_room(void);                                     /* online_menu.c: this match is of a room */
void om_after(int flow, int mine, const char *text);     /* online_menu.c */

#define MENUS rd(GPA(0x7e30))           /* the fight's menus */
enum { CLOSED, OPEN, DONE };
#define GUARD 30u                       /* steps before a press counts: it may have been for the winner's scene */

static struct {
    int state, row, ok, released;       /* row, ok: this player's arrow as they have it */
    uint32_t steps, gone, held, last;   /* gone: steps since the other player was */
    int was_ok[2], flow;
    char text[96];                      /* what was decided, in words */
    int chest;                          /* the winner's chest has been opened, and its sound made */
} s_rm;
static struct { char mid[40]; int won[2], fights; } s_met;      /* the fights each has won since the two met */
static pthread_mutex_t s_mx = PTHREAD_MUTEX_INITIALIZER;
static Rematch s_seen;                  /* what the screen shows; .since 0: nothing */
enum { NOWHERE = -2 };
static volatile int s_point = NOWHERE, s_hit;

/* ---- the picture is the port's own (thor/ui_again.h) ---- */
static uint32_t ms(void) { return (uint32_t)(plat_time_us() / 1000u) | 1u; }
static void share(void) {                                 /* once a step, for who draws it */
    Rematch r = {0};
    np_vote(&r.v);
    if (r.v.side >= 0) r.v.row[r.v.side] = s_rm.row, r.v.ok[r.v.side] = s_rm.ok;
    r.gone = s_rm.gone, r.winner = np_winner(), r.ranked = np_is_ranked(), r.room = om_in_room(), r.stake = om_stake();
    r.need = np_score(r.won), r.counted = np_points(r.points);
    if (r.need < 2) r.won[0] = s_met.won[0], r.won[1] = s_met.won[1];
    memcpy(r.text, s_rm.text, sizeof r.text);
    pthread_mutex_lock(&s_mx);
    r.since = s_seen.since ? s_seen.since : ms(), r.closed = 0;
    s_seen = r;
    pthread_mutex_unlock(&s_mx);
}
int rematch_view(Rematch *out) {
    const uint32_t t = ms();
    pthread_mutex_lock(&s_mx);
    if (s_seen.closed && t - s_seen.closed > 1050) s_seen.since = 0;
    *out = s_seen;
    pthread_mutex_unlock(&s_mx);
    return out->since != 0;
}
int rematch_on(void) { Rematch r; return rematch_view(&r); }
void rematch_point(int row, int hit) { if (hit) s_hit = 1; s_point = row; }

int rematch_up(void) { return s_rm.state == OPEN && np_votes(); }
/* the window the game has open is this one (not the pause's, nor a fighter's) */
int pause_hushed(void);                                  /* trainhud.c: the pause is the port's */
static int mine(void) { uint32_t w = MENUS; return s_rm.state != CLOSED && np_votes() && w && (int16_t)rd16(w + 0x10c2u) == -1 && rd16(w + 0x10c6u) == 1; }

/* ---- the entrances. The game asks at each step of them whether START was pressed (0x208b20); online that never comes, and
   here it is both players' word, from the buttons the two games share: so they leave them at the same step */
int np_can_skip(void), np_fight_state(void), np_fight_end(int chr[2]);
static struct { int fight, asked[2]; uint32_t step, was[2]; } s_skip;
static volatile uint32_t s_skip_at, s_win_at;
static volatile int s_skip_asked, s_win, s_win_chr;
void __wrap_F_00208b20(CPU *restrict c, uint8_t *restrict m) {
    const int st = np_fight_state();
    if (!netplay_active() || st >= 4 || !np_can_skip()) { __real_F_00208b20(c, m); return; }
    enum { PRESS = 0x40 };                                /* (CROSS; START comes as it: netplay.c) */
    const uint32_t step = np_step();
    if (s_skip.fight != np_results() || step - s_skip.step > 240u) memset(&s_skip, 0, sizeof s_skip), s_skip.fight = np_results(), s_skip.was[0] = s_skip.was[1] = PRESS;
    if (step != s_skip.step) for (int i = 0; i < 2; i++) {
        const uint32_t b = netplay_buttons(i) & PRESS;
        if (b & ~s_skip.was[i]) s_skip.asked[i] = 1;
        s_skip.was[i] = b;
    }
    s_skip.step = step;
    s_skip_asked = s_skip.asked[0] | s_skip.asked[1] << 1, s_skip_at = ms();
    c->r[2].d[0] = (uint64_t)(s_skip.asked[0] && s_skip.asked[1]);
}
int skip_view(int asked[2], int *side) {
    if (!s_skip_at || ms() - s_skip_at > 180u) return 0;
    const int a = s_skip_asked;
    asked[0] = a & 1, asked[1] = a >> 1, *side = np_watching() ? -1 : !np_is_host();
    return a == 3 ? 2 : 1;
}
/* the winner's scene, step by step: the port says who it is over the game's own WINNER! (thor/ui_again.h) */
void __wrap_F_0020aee0(CPU *restrict c, uint8_t *restrict m) {
    int chr[2];
    const int who = netplay_active() ? np_fight_end(chr) : -1;
    __real_F_0020aee0(c, m);
    if (who < 0) return;
    s_win = who, s_win_chr = chr[who], s_win_at = ms();
}
int winner_view(int *chr) { if (!s_win_at || ms() - s_win_at > 180u) return -1; *chr = s_win_chr; return s_win; }

static float s_was[2];                                    /* the window's size, as the game has it */
extern int (*pause_window_not)(void);                     /* trainhud.c */
static uint32_t s_place;
static void put_back(void) { if (s_place) memcpy(og_m + s_place, s_was, sizeof s_was), s_place = 0; }
void __wrap_F_0020ae70(CPU *restrict c, uint8_t *restrict m) {
    og_m = m;
    uint32_t w = MENUS, kind = w ? rd16(w + 0x1070u) : 6;
    s_rm.state = CLOSED;
    put_back();
    __real_F_0020ae70(c, m);
    if (!np_votes() || kind > 5) return;
    /* (it grows to its size, worked out from its rows each time: too small, it never ends. It is not drawn: ours
       may come a moment later, after the winner's chest) */
    static const float big[2] = {452, 284};
    s_place = adr(rd(GPA(0x7e18) + 4u) + 16u * kind + 8u), memcpy(s_was, og_m + s_place, sizeof s_was);
    memcpy(og_m + s_place, big, sizeof big);
    pause_window_not = mine;
    memset(&s_rm, 0, sizeof s_rm);
    s_rm.state = OPEN, s_rm.flow = -1, s_rm.row = om_stake() ? NV_LOBBY : NV_REMATCH;
    select_fought();
    s_point = NOWHERE, s_hit = 0;
    if (strcmp(s_met.mid, np_mid()) || np_results() <= s_met.fights) memset(&s_met, 0, sizeof s_met), snprintf(s_met.mid, sizeof s_met.mid, "%s", np_mid());
    s_met.fights = np_results();
    if (np_winner() == 0 || np_winner() == 1) s_met.won[np_winner()]++;
    rt_log("online: the menu after the fight is open (step %u, side %d)", np_step(), np_watching() ? -1 : !np_is_host());
}

/* this player's pad, not the one the two games share; the sound to make */
static int arrow_step(const NpVote *v) {
    uint32_t b = plat_pad_buttons(), all;
    uint8_t st[4];
    int snd = 0;
    plat_pad_sticks(st);                /* (right x, y, left x, y) */
    if (st[3] < 0x40) b |= 0x1000u;
    if (st[3] > 0xc0) b |= 0x4000u;
    all = b & (0x1000u | 0x4000u | 0x40u | 0x20u | 0x10u);
    if (!all) s_rm.released = 1;
    uint32_t press = b & ~s_rm.last;
    s_rm.last = b;
    if (s_point != NOWHERE) {           /* (the mouse, or a finger) */
        const int at = s_point, hit = s_hit;
        s_point = NOWHERE, s_hit = 0;
        if (at < 0) press |= 0x20u;
        else if (!s_rm.ok && s_rm.steps >= GUARD) {
            if (!(v->allowed >> at & 1)) { if (hit) return SND_NO; return snd; }
            if (at != s_rm.row) s_rm.row = at, snd = SND_MOVE;
            if (hit) press |= 0x40u, s_rm.released = 1;
        }
    }
    s_rm.held = b & 0x5000u ? s_rm.held + 1 : 0;
    if (!v->known || v->flow >= 0 || s_rm.steps < GUARD || !s_rm.released) return snd;
    if (s_rm.steps == GUARD && !(v->allowed >> s_rm.row & 1)) s_rm.row = NV_LOBBY;
    int by = press & 0x1000u ? -1 : press & 0x4000u ? 1 : s_rm.held > 22 && s_rm.held % 7 == 0 ? (b & 0x1000u ? -1 : 1) : 0;
    if (s_rm.ok) {                      /* (confirmed: only undone, for as long as the other has not) */
        if (press & 0x30u) s_rm.ok = 0, snd = SND_BACK;
    } else if (press & 0x40u) {
        if (v->allowed >> s_rm.row & 1) s_rm.ok = 1, snd = SND_OK;
        else snd = SND_NO;
    } else if (by) { do s_rm.row = (s_rm.row + by + 4) & 3; while (!(v->allowed >> s_rm.row & 1)); snd = SND_MOVE; }      /* (the way out is always allowed) */
    return snd;
}

static void say_outcome(const NpVote *v) {
    const char *a = np_side_name(0), *b = np_side_name(1);
    int x = v->choice[0], y = v->choice[1];
    char *t = s_rm.text;
    size_t n = sizeof s_rm.text;
    switch (v->flow) {
    case NV_REMATCH: snprintf(t, n, tr("REMATCH!")); break;
    case NV_CHANGE:
        if (x == y) snprintf(t, n, tr("CHOOSE YOUR FIGHTERS!"));
        else snprintf(t, n, tr("%s WANTS ANOTHER FIGHTER"), x == NV_CHANGE ? a : b);
        break;
    case NV_LOBBY:
        if (x == y && x == NV_LOBBY) snprintf(t, n, tr("THE MATCH IS OVER"));
        else if (x == NV_LOBBY || y == NV_LOBBY) snprintf(t, n, tr("%s LEFT THE REMATCH"), x == NV_LOBBY ? a : b);
        else snprintf(t, n, tr("TIME IS UP: THE MATCH IS OVER"));
        break;
    default:
        if (x == y) snprintf(t, n, tr("TO THE MAIN MENU"));
        else snprintf(t, n, tr("%s WENT TO THE MAIN MENU"), x == NV_MAIN ? a : b);
    }
}

static void carry_out(uint32_t win, int flow, int mine) {
    static const uint8_t to[4] = {1, 2, 3, 3};
    s_rm.state = DONE;
    pthread_mutex_lock(&s_mx), s_seen.closed = ms(), pthread_mutex_unlock(&s_mx);
    wr16(MENUS + 0x10c4u, to[flow]);
    /* gp-0x737c is what the winner's scene left. 2 sends the game to the main menu, anything else to the characters
       (0x2acb30). The menu choice and this word have to name the same way out: with 2 still here, CHANGE CHARACTER
       opens the characters and the load after that selection stays on the loading picture. Leaving writes 2.
       Battle again and the characters keep the scene's value when it is already not 2. */
    {
        uint32_t how = rd(GPA(0x737c));
        if (flow >= NV_LOBBY) how = 2;
        else if (how == 2) how = 0;
        wr(GPA(0x737c), how);
    }
    wr(win + 4u, 2), wr(win + 0x1cu, 0);
    rt_log("online: the menu after the fight closes at step %u: %d", np_step(), flow);
    np_vote_done(flow);
    if (flow >= NV_LOBBY) om_after(flow, mine, mine == flow ? "" : s_rm.text);
}

void __wrap_F_0024f890(CPU *restrict c, uint8_t *restrict m) {
    og_m = m;
    uint32_t win = gpr(c, 4) + 0x30u;
    if (mine() && s_rm.state == OPEN && !rd(win + 4u) && !ui_win_hold()) share();      /* (from the first step: the window is not seen) */
    if (mine() && s_rm.state == OPEN && rd(win + 4u) == 1) {
        NpVote v;
        np_vote(&v);
        int snd = 0;
        s_rm.steps++;
        if (np_left()) {                /* (nobody is asked anything any more, and nothing begins again) */
            if (!s_rm.gone) snprintf(s_rm.text, sizeof s_rm.text, "%s", np_error()), snd = SND_NO;
            share();
            if (++s_rm.gone > 150u) carry_out(win, NV_LOBBY, s_rm.ok ? s_rm.row : NV_NONE);
        } else {
            if (v.side >= 0) {
                if (!ui_win_hold()) snd = arrow_step(&v);
                else {                  /* (the winner's chest first) */
                    s_rm.steps = GUARD / 2, s_rm.released = 0;
                    if (ui_win_opened() && !s_rm.chest) s_rm.chest = 1, snd = SND_OK;
                }
                np_vote_set(s_rm.row, s_rm.ok);
            }
            int other = v.side == 0;
            if (v.known && v.ok[other] && !s_rm.was_ok[other] && !snd) snd = SND_OK;
            for (int i = 0; i < 2; i++) {
                int ok = i == v.side ? s_rm.ok : v.ok[i];
                s_rm.was_ok[i] = ok;
            }
            if (v.flow >= 0 && s_rm.flow < 0) {
                s_rm.flow = v.flow;
                say_outcome(&v);
                if (v.side >= 0) s_rm.row = v.choice[v.side] < 4 ? v.choice[v.side] : s_rm.row, s_rm.ok = v.choice[v.side] < 4;
            }
            if (!ui_win_hold()) share();
            if (v.now) carry_out(win, v.flow, v.side >= 0 ? v.choice[v.side] : NV_NONE);
        }
        uint64_t r4 = c->r[4].d[0];
        if (snd) og_sound(c, m, snd);
        c->r[4].d[0] = r4;
    }
    __real_F_0024f890(c, m);
}

void __wrap_F_0024cf10(CPU *restrict c, uint8_t *restrict m) {
    og_m = m;
    if (!mine() && !pause_hushed()) __real_F_0024cf10(c, m);
}
#endif
