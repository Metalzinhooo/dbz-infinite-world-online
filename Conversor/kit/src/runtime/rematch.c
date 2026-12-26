/*
 * The menu after a fight of a match online: one for both players, with an arrow for each.
 *
 * The game has a menu there ("Continue": Battle Again, Select Character, Main Menu), one cursor that either pad moves.
 * Its window stays, its three rows and its cursor do not: this draws four rows of ours in it, the first player's arrow
 * (blue, on the left) and the second's (red, on the right), by the game's own sprites.
 *
 *  - 0x20ae70 begins it (the fight's state 6), opening the window 0x250950 makes: ours is larger;
 *  - 0x24f890 is the window's step (its object + 0x30: + 4 opening, open, closing, + 0x1c the time, + 8 the row). The
 *    pads both games share are empty there (netplay.c), so nothing in it is chosen by the game's cursor. Once the judge
 *    has decided, both games write the choice where the game keeps it (the fight's menus + 0x10c4: 1 battle again, 2 the
 *    characters, 3 the main menu) and how the fight ended (gp-0x737c: 2 the main menu, anything else the characters),
 *    at the same step, and close the window: from there on it is the game's own way. The two words must agree: one
 *    screen behind the other never ends the next loading;
 *  - 0x24cf10 draws its rows, once it is open.
 *
 * What each player does with their arrow goes to the judge (np_vote_set) and comes back as the board both see. Only a
 * player's own arrow is shown before the judge has it, so that it answers at once.
 */
#include "online_gfx.h"
#ifdef IW_ONLINE_MENU
#include <math.h>
#include <stdio.h>
#include "netplay.h"
#include "lang.h"
#include "ui.h"

FN(__real_F_0020ae70);
FN(__real_F_0024f890);
FN(__real_F_0024cf10);
FN(F_00134e50);          /* the game's heap (online_menu.c) */
FN(F_00141390);          /* the texture pack in use: (pack, the key its pictures have in the cache) */
FN(F_001b44d0);          /* a sprite as an animation of the fight's menus has it: between these two, */
FN(F_001b44b0);
FN(F_001b7520);          /* (animation, where to, f12 its time) */
FN(F_001b81c0);          /* draws one */
void om_after(int flow, int mine, const char *text);     /* online_menu.c */

#define MENUS rd(GPA(0x7e30))           /* the fight's menus */
#define KEY 0x40f0000u
enum { CLOSED, OPEN, DONE };
#define WIN_W 452.0f
#define WIN_H 284.0f
#define ROW_Y0 -32.0f
#define ROW_DY 33.0f
#define GUARD 30u                       /* steps before a press counts: it may have been for the winner's scene */

static const char *const k_rows[4] = {"REMATCH", "CHANGE CHARACTER", "RETURN TO LOBBY", "MAIN MENU"};
static struct {
    int state, row, ok, released;       /* row, ok: this player's arrow as they have it */
    uint32_t steps, gone, held, last;   /* gone: steps since the other player was */
    float y[2], flash[2];
    int was_ok[2], flow;
    char text[96];                      /* what was decided, in words */
    int chest;                          /* the winner's chest has been opened, and its sound made */
} s_rm;

int rematch_up(void) { return s_rm.state == OPEN && np_votes(); }
/* the window the game has open is this one (not the pause's, nor a fighter's) */
static int mine(void) { uint32_t w = MENUS; return s_rm.state != CLOSED && np_votes() && w && (int16_t)rd16(w + 0x10c2u) == -1 && rd16(w + 0x10c6u) == 1; }

void __wrap_F_0020ae70(CPU *restrict c, uint8_t *restrict m) {
    og_m = m;
    uint32_t w = MENUS, kind = w ? rd16(w + 0x1070u) : 6;
    s_rm.state = CLOSED;
    __real_F_0020ae70(c, m);
    if (!np_votes() || kind > 5) return;
    float big[2] = {WIN_W, WIN_H};      /* (the game works its size out each time it opens, from its rows) */
    memcpy(og_m + adr(rd(GPA(0x7e18) + 4u) + 16u * kind + 8u), big, sizeof big);
    memset(&s_rm, 0, sizeof s_rm);
    s_rm.state = OPEN, s_rm.flow = -1;
    c->r[4].d[0] = BLOCK_SIZE;          /* (given back with the fight's screen) */
    c->r[5].d[0] = c->r[6].d[0] = c->r[7].d[0] = 0;
    F_00134e50(c, m);
    og_block = gpr(c, 2);
    if (og_block) og_pack();
    else rt_log("online: no room in the game's heap for the pictures of the menu after the fight");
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
    float mx, my;
    int moved, hit;
    if (ui_game_mouse(&mx, &my, &moved, &hit) && (moved || hit) && !s_rm.ok && s_rm.steps >= GUARD) {   /* (the window is in the middle of 640 x 448) */
        int at = (int)floorf((my * 448 - 224 - ROW_Y0 + ROW_DY / 2) / ROW_DY);
        if (at >= 0 && at < 4 && fabsf(mx - .5f) < .3f) {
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
    } else if (by) s_rm.row = (s_rm.row + by + 4) & 3, snd = SND_MOVE;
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
    og_block = 0;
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
    if (mine() && s_rm.state == OPEN && rd(win + 4u) == 1) {
        NpVote v;
        np_vote(&v);
        int snd = 0;
        s_rm.steps++;
        if (np_left()) {                /* (nobody is asked anything any more, and nothing begins again) */
            if (!s_rm.gone) snprintf(s_rm.text, sizeof s_rm.text, "%s", np_error()), snd = SND_NO;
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
                if (ok && !s_rm.was_ok[i]) s_rm.flash[i] = 1;
                s_rm.was_ok[i] = ok;
            }
            if (v.flow >= 0 && s_rm.flow < 0) {
                s_rm.flow = v.flow;
                say_outcome(&v);
                if (v.side >= 0) s_rm.row = v.choice[v.side] < 4 ? v.choice[v.side] : s_rm.row, s_rm.ok = v.choice[v.side] < 4;
            }
            if (v.now) carry_out(win, v.flow, v.side >= 0 ? v.choice[v.side] : NV_NONE);
        }
        uint64_t r4 = c->r[4].d[0];
        if (snd) og_sound(c, m, snd);
        c->r[4].d[0] = r4;
    }
    __real_F_0024f890(c, m);
}

/* ---- the picture: the window's middle is 0, 0 ---- */
static Spr s_model;
enum { WHITE, GOLD, GREY, GREEN, RED, BLUE, DARK };
static void put(CPU *restrict c, uint8_t *restrict m, int slot, float x, float y, float k, int tint, float alpha, int flip) {
    static const float t[7][3] = {{1, 1, 1}, {1, .84f, .25f}, {.72f, .76f, .84f}, {.5f, 1, .5f}, {1, .45f, .4f}, {.45f, .78f, 1}, {.4f, .4f, .45f}};
    if (slot < 0) return;
    uint32_t at = og_block + OFF_SPR;
    Spr *s = (Spr *)(og_m + adr(at));
    *s = s_model;
    s->pack = og_block, s->tex = (int16_t)slot, s->sub = 0, s->x += x, s->y += y;
    s->l = 0, s->t = 0, s->r = og_slot[slot].w * k, s->b = og_slot[slot].h * k;
    s->u0 = .5f, s->v0 = .5f, s->u1 = og_slot[slot].w - .5f, s->v1 = og_slot[slot].h - .5f;
    if (flip) { float u = s->u0; s->u0 = s->u1, s->u1 = u; }
    for (int i = 0; i < 3; i++) s->col[i] = t[tint][i];
    s->col[3] = alpha;
    c->r[4].d[0] = (uint64_t)(int64_t)(int32_t)at;
    F_001b81c0(c, m);
}
/* at: 0 x is its left end, 1 its middle, 2 its right end */
static void words(CPU *restrict c, uint8_t *restrict m, const char *s, int style, int at, float x, float y, int tint, float alpha) {
    int slot = *s ? og_text(s, style, 400) : -1;
    if (slot >= 0) put(c, m, slot, x - og_slot[slot].w * .5f * at, y, 1, tint, alpha, 0);
}

static void draw(CPU *restrict c, uint8_t *restrict m) {
    char t[112];
    NpVote v;
    np_vote(&v);
    og_draws++;
    if (ui_win_hold() && !ui_win_up()) return;      /* (behind the chest it is drawn, and so ready when it goes) */
    uint32_t at = og_block + OFF_SPR;
    c->r[4].d[0] = 0;
    F_001b44d0(c, m);
    c->r[4].d[0] = (uint64_t)(int64_t)(int32_t)rd(rd(rd(MENUS + 0x1174u) + 0x1cu) + 0x1cu);      /* (the title of the game's: it is at the window's middle) */
    c->r[5].d[0] = (uint64_t)(int64_t)(int32_t)at;
    c->f[12] = 0;
    F_001b7520(c, m);
    F_001b44b0(c, m);
    memcpy(&s_model, og_m + adr(at), sizeof s_model);
    s_model.flags |= 1u, s_model.rot = 0, s_model.rgb = 0, s_model.base = KEY;
    static int told;
    if (!told++) rt_log("online: the model sprite: at %.1f %.1f flags %x blend %x clamp %x base %x rgb %x z %.2f one %.2f col %.2f %.2f %.2f %.2f", s_model.x, s_model.y, s_model.flags, s_model.blend, s_model.clamp,
                        s_model.base, s_model.rgb, s_model.z, s_model.one, s_model.col[0], s_model.col[1], s_model.col[2], s_model.col[3]);
    wr(GPA(0x73e0), og_block), wr(GPA(0x73dc), 0), wr(GPA(0x73d8), KEY);
    c->r[4].d[0] = (uint64_t)(int64_t)(int32_t)og_block;
    c->r[5].d[0] = KEY;
    F_00141390(c, m);
    wr(GPA(0x77b8), 0);

    int row[2], ok[2];
    for (int i = 0; i < 2; i++) row[i] = i == v.side ? s_rm.row : v.row[i], ok[i] = i == v.side ? s_rm.ok : v.ok[i];
    float beat = .5f + .5f * sinf(og_draws * .13f);
    words(c, m, tr(np_is_ranked() ? "RANKED MATCH" : "NEXT FIGHT"), OT_SMALL, 1, 0, -WIN_H / 2 + 4, WHITE, 1);
    if (v.known && v.flow < 0 && !s_rm.gone) {
        snprintf(t, sizeof t, "0:%02d", v.secs > 59 ? 59 : v.secs);
        words(c, m, t, OT_TINY, 2, WIN_W / 2 - 18, -WIN_H / 2 + 12, v.secs <= 10 ? RED : GREY, v.secs <= 10 ? .6f + .4f * beat : 1);
    }
    for (int i = 0; i < 2; i++) {       /* who is who, and how far they are */
        float x = i ? WIN_W / 2 - 18 : -WIN_W / 2 + 18;
        snprintf(t, sizeof t, "%dP %s", i + 1, np_side_name(i));
        words(c, m, t, OT_TINY, 2 * i, x, -102, i ? RED : BLUE, 1);
        words(c, m, tr(ok[i] ? "CONFIRMED" : v.open[i] || i == v.side ? "SELECTING" : "WAITING"), OT_TINY, 2 * i, x, -82, ok[i] ? GREEN : GREY, ok[i] ? 1 : .6f + .4f * beat);
    }
    for (int r = 0; r < 4; r++) {
        float y = ROW_Y0 + ROW_DY * r;
        int on = (row[0] == r) + (row[1] == r), sure = (row[0] == r && ok[0]) || (row[1] == r && ok[1]), can = v.allowed >> r & 1;
        if (on) put(c, m, og_text("0", PIC_GLOW, 0), -128, y - 32, 2, sure ? GOLD : row[0] == row[1] ? WHITE : row[0] == r ? BLUE : RED, sure ? .55f : .25f + .1f * beat, 0);
        words(c, m, tr(k_rows[r]), OT_MENU, 1, 0, y - 20, !can ? DARK : sure ? GOLD : WHITE, can ? 1 : .7f);
    }
    for (int i = 0; i < 2; i++) {       /* the arrows: outside of the words, each on its side */
        float want = ROW_Y0 + ROW_DY * row[i];
        if (!s_rm.y[i]) s_rm.y[i] = want;
        s_rm.y[i] += (want - s_rm.y[i]) * .38f;
        s_rm.flash[i] *= .9f;
        float k = 1 + .5f * s_rm.flash[i], bob = ok[i] ? 0 : 5 * beat, x = 150 + bob;
        int slot = og_text(i ? "1" : "0", PIC_ARROW, 0);
        if (s_rm.flash[i] > .04f) put(c, m, og_text("0", PIC_GLOW, 0), i ? x - 27 : -x - 75, s_rm.y[i] - 13, .8f, i ? RED : BLUE, s_rm.flash[i], 0);
        put(c, m, slot, i ? x : -x - ARROW_W * k, s_rm.y[i] - ARROW_H * k / 2, k, WHITE, v.known || s_rm.gone ? 1 : .5f, i);
    }
    /* what is going on, in words */
    int me = v.side, tint = GREY;
    t[0] = 0;
    if (s_rm.gone || s_rm.flow >= 0) snprintf(t, sizeof t, "%s", s_rm.text), tint = s_rm.gone || s_rm.flow >= NV_LOBBY ? RED : GREEN;
    else if (!v.known) snprintf(t, sizeof t, tr("WAITING FOR THE SERVER..."));
    else if (v.secs <= 10) snprintf(t, sizeof t, tr("THE MATCH ENDS IN %d"), v.secs), tint = RED;
    else if (me >= 0 && ok[me] && row[0] != row[1]) snprintf(t, sizeof t, tr("%s IS ON ANOTHER CHOICE"), np_side_name(1 - me)), tint = GOLD;
    else if (me >= 0 && ok[me]) snprintf(t, sizeof t, tr("WAITING FOR %s..."), np_side_name(1 - me));
    else if (np_is_ranked()) snprintf(t, sizeof t, tr(v.left ? "ONE REMATCH LEFT IN THIS MATCH" : "NO REMATCH LEFT IN THIS MATCH")), tint = v.left ? WHITE : GOLD;
    else if (v.left != NV_NONE) snprintf(t, sizeof t, tr("REMATCHES LEFT: %d"), v.left);
    else snprintf(t, sizeof t, tr("REMATCHES: NO LIMIT"));
    for (char *p = t; *p; p++) if (*p == '\n') *p = ' ';
    words(c, m, t, OT_TINY, 1, 0, 88, tint, 1);
    if (!s_rm.gone && s_rm.flow < 0)
        words(c, m, tr(me < 0 ? "YOU ARE WATCHING" : ok[me] ? "CIRCLE: CHANGE YOUR MIND" : "CROSS: CONFIRM"), OT_TINY, 1, 0, 110, GREY, .8f);
}

void __wrap_F_0024cf10(CPU *restrict c, uint8_t *restrict m) {
    og_m = m;
    if (mine() && og_block) draw(c, m);
    else __real_F_0024cf10(c, m);
}
#endif
