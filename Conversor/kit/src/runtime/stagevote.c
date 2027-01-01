/*
 * The stages' screen in a match online: both players vote.
 *
 * Nothing is sent for it: both games have both players' pads at every step (netplay.c), so each works out both arrows,
 * both votes and what comes of them, and says the same at the same step. What a player presses does not reach the game's
 * wheel: it moves that player's vote, and each game turns its own wheel to where its own player is (who watches: to the
 * last vote that moved). So for a while the two wheels are in different places. Once both have voted, or the time is up,
 * both turn to the stage that won (one of the two votes, drawn by lot, if they differ), and a fixed number of steps later,
 * enough for the longest way round, CROSS is pressed in both.
 *
 * The wheel: a task that is at 0x2d9420 while it waits for the pad, 0x2d9280 as it turns, 0x2d9270 once a stage is chosen,
 * 0x2d9210 on the way back to the characters. Its work (+ 0x30 of the task): + 238 the place it is at, + 239 how many
 * places, + 44 + 12 * place the stage there (12: "?", any).
 *
 * Both games must know this: the guest says so in its hello, the host in a region of its own (netplay.c, SV_MARK), that
 * who watches and the replays have as well.
 */
#include "online_gfx.h"
#ifdef IW_ONLINE_MENU
#include <math.h>
#include <stdio.h>
#include "netplay.h"
#include "stagevote.h"
#include "lang.h"

FN(F_00134e50);          /* the game's heap (online_menu.c) */
FN(F_0012c760);          /* the layer of the pictures that follow */
FN(F_00141390);          /* the texture pack in use */
FN(F_001b81c0);          /* draws a sprite */

enum { IDLE = 0x2d9420, TURNING = 0x2d9280, PLACES = 13 };
enum { B_CIRCLE = 0x20, B_TRIANGLE = 0x10, B_CROSS = 0x40, B_RIGHT = 0x2000, B_LEFT = 0x8000 };
enum { OFF, VOTING, SHOWING, GOING_BACK, PRESSED };
#define VOTE_STEPS (30u * 60u)
#define GUARD 20u                       /* steps before a press counts: it may have been for the screen before */
#define LOT_STEPS 60u                   /* the lot is drawn, for all to see */
#define TURN_STEPS 130u                 /* the longest way round, and some more */
#define BACK_STEPS 40u
#define KEY 0x40f0000u

static struct {
    int phase, n, pos[2], ok[2], won, same, moved, by;     /* by: whose vote won, or who goes back */
    uint8_t stage[PLACES];
    uint32_t t, at, last[2], held[2], press, cool;
    uint32_t block;
    int asked, was_ok[2], was_phase;
} sv;

static int s_last = -1;                 /* the stage of the last vote */
int sv_last(void) { return s_last; }
void sv_reset(void) { sv.phase = OFF, s_last = -1; }

/* the wheel's task: its function, and its work */
/* with a tournament's rules, not the World Tournament's (0: one can fall out of its ring) */
static int barred(int place) { return np_comp() == 2 && sv.stage[place] == 0 && nr_get(np_rules(), NR_STAGE) != 2; }
static uint32_t word(uint32_t a) { uint32_t v; memcpy(&v, g_ram + (a & (IW_RAM_SIZE - 1u) & ~3u), 4); return v; }
static uint32_t wheel(uint32_t *work) {
    uint32_t n = word(0x4acd58u);
    for (int k = 0; k < 256 && n && (n & 0x1FFFFFFu) != 0x4acd70u; k++, n = word(n + 0x28u)) {
        uint32_t f = word(n + 0x1cu);
        if (f == IDLE || f == TURNING) { *work = word(n + 0x30u) & (IW_RAM_SIZE - 1u); return *work && *work < IW_RAM_SIZE - 0x200u ? f : 0; }
    }
    return 0;
}

static void begin(uint32_t work) {
    memset(&sv, 0, sizeof sv);
    sv.n = g_ram[work + 239u];
    if (sv.n < 1 || sv.n > PLACES) return;
    for (int i = 0; i < sv.n; i++) sv.stage[i] = g_ram[work + 44u + 12u * (uint32_t)i];
    int at = g_ram[work + 238u] % sv.n;
    for (int i = 0; i < sv.n && barred(at); i++) at = (at + 1) % sv.n;
    sv.pos[0] = sv.pos[1] = at;
    sv.last[0] = sv.last[1] = ~0u;       /* (what is held already is no press) */
    sv.phase = VOTING;
    const int rule = nr_get(np_rules(), NR_STAGE);
    if (rule) {                          /* (a room's rule: no vote; 1 drawn by lot, else always the stage rule - 2) */
        int can[PLACES], n = 0;
        for (int i = 0; i < sv.n; i++) if (sv.stage[i] != PLACES - 1 && (rule == 1 ? !barred(i) : sv.stage[i] == rule - 2)) can[n++] = i;
        if (n) {
            sv.won = can[(np_step() * 2654435761u >> 8 & 0x7FFFu) % (uint32_t)n];
            sv.pos[0] = sv.pos[1] = sv.won, sv.ok[0] = sv.ok[1] = sv.same = 1, sv.phase = SHOWING;
            s_last = sv.stage[sv.won];
            rt_log("online: the room's rule: stage %d", sv.stage[sv.won]);
            return;
        }
    }
    rt_log("online: the vote for the stage begins (step %u)", np_step());
}

/* one player's step */
static void hear(int i, uint32_t b, const uint8_t st[4]) {
    if (st[2] < 0x40) b |= B_LEFT;
    if (st[2] > 0xc0) b |= B_RIGHT;
    const uint32_t press = b & ~sv.last[i], way = b & (B_LEFT | B_RIGHT);
    sv.last[i] = b;
    sv.held[i] = way && way != (B_LEFT | B_RIGHT) ? sv.held[i] + 1 : 0;
    if (sv.t < GUARD) return;
    if (sv.ok[i]) {
        if (press & (B_CIRCLE | B_TRIANGLE)) sv.ok[i] = 0;
        return;
    }
    if (press & B_CROSS) { sv.ok[i] = 1; return; }
    if (press & B_TRIANGLE) { sv.phase = GOING_BACK, sv.at = sv.t, sv.by = i; return; }
    if (sv.held[i] == 1 || (sv.held[i] > 24 && sv.held[i] % 16u == 0)) {
        for (int k = 0; !k || (k < sv.n && barred(sv.pos[i])); k++) sv.pos[i] = (sv.pos[i] + (way == B_RIGHT ? 1 : sv.n - 1)) % sv.n;
        sv.moved = i;
    }
}

/* (netplay.c) a step's pads, both games' the same: b the buttons, s the sticks (right x, y, left x, y); side: this game's
   player, -1 who watches. What the game is to see of them is written back. */
void sv_step(uint32_t *b0, uint8_t *s0, uint32_t *b1, uint8_t *s1, int side, uint32_t step) {
    uint32_t work = 0, at = wheel(&work);
    if (!at) { sv.phase = OFF; return; }
    if (sv.phase == OFF) {
        if (at != IDLE) return;
        begin(work);
        if (sv.phase == OFF) return;
    }
    const uint32_t pad[2] = {*b0, *b1};
    uint8_t st[2][4];
    memcpy(st[0], s0, 4), memcpy(st[1], s1, 4);
    *b0 = *b1 = 0;
    memset(s0, 0x80, 4), memset(s1, 0x80, 4);
    sv.t++;
    if (sv.phase == VOTING) {
        for (int i = 0; i < 2 && sv.phase == VOTING; i++) hear(i, pad[i], st[i]);
        if (sv.phase == VOTING && ((sv.ok[0] && sv.ok[1]) || sv.t >= VOTE_STEPS)) {
            const uint32_t lot = (step ^ sv.t << 7 ^ (uint32_t)sv.pos[0] << 3 ^ (uint32_t)sv.pos[1]) * 2654435761u;
            sv.same = sv.pos[0] == sv.pos[1];
            sv.by = sv.same ? 0 : (int)(lot >> 23 & 1);
            sv.won = sv.pos[sv.by];
            if (np_comp() == 2 && sv.stage[sv.won] == PLACES - 1) {      /* ("any": drawn here, as the game could draw the barred one) */
                int can[PLACES], n = 0;
                for (int i = 0; i < sv.n; i++) if (sv.stage[i] != PLACES - 1 && !barred(i)) can[n++] = i;
                if (n) sv.won = can[(lot >> 8 & 0x7FFFu) % (uint32_t)n];
            }
            sv.ok[0] = sv.ok[1] = 1, s_last = sv.stage[sv.won];
            sv.phase = SHOWING, sv.at = sv.t;
            rt_log("online: the votes for the stage: %d and %d: %d (step %u)", sv.stage[sv.pos[0]], sv.stage[sv.pos[1]], sv.stage[sv.won], step);
        }
    }
    const uint32_t gone = sv.t - sv.at, lot = sv.same ? 0 : LOT_STEPS;
    uint32_t out = 0;
    if (sv.phase == SHOWING && gone >= lot + TURN_STEPS) {
        if (at != IDLE || g_ram[work + 238u] != sv.won) rt_log("online: the stages' wheel is at %d, not at %d", g_ram[work + 238u], sv.won);
        sv.phase = PRESSED, sv.at = sv.t, sv.press = B_CROSS;
    } else if (sv.phase == GOING_BACK && gone >= BACK_STEPS) sv.phase = PRESSED, sv.at = sv.t, sv.press = B_TRIANGLE;
    if (sv.phase == PRESSED) {
        if (sv.t - sv.at < 3u) out = sv.press;
        else if (sv.t - sv.at > 60u) sv.phase = OFF;                    /* (not taken: from the start) */
    } else if (sv.phase != GOING_BACK) {                                /* the wheel, after the vote */
        const int to = sv.phase == SHOWING && gone >= lot ? sv.won : sv.pos[side < 0 ? sv.moved : side];
        const int d = (to - g_ram[work + 238u] + 2 * sv.n) % sv.n;
        if (sv.cool) sv.cool--;
        if (!sv.cool && at == IDLE && d) sv.cool = 6, sv.press = d <= sv.n / 2 ? B_RIGHT : B_LEFT;
        if (sv.cool > 4) out = sv.press;
    }
    *b0 = *b1 = out;
}

void sv_look(SvLook *o) {
    memset(o, 0, sizeof *o);
    if (sv.phase == OFF) return;
    const int back = sv.phase == GOING_BACK || (sv.phase == PRESSED && sv.press == B_TRIANGLE);
    o->phase = back ? 4 : sv.phase == VOTING ? 1 : sv.phase == SHOWING && sv.t - sv.at < (sv.same ? 20u : LOT_STEPS) ? 2 : 3;
    o->n = sv.n, o->won = sv.won, o->by = sv.by, o->same = sv.same, o->left = sv.t < VOTE_STEPS ? (int)((VOTE_STEPS - sv.t + 59u) / 60u) : 0;
    for (int i = 0; i < 2; i++) o->pos[i] = sv.pos[i], o->ok[i] = sv.ok[i];
    for (int i = 0; i < sv.n; i++) o->stage[i] = sv.stage[i], o->barred |= (uint32_t)barred(i) << i;
}

/* ---- the picture (600 x 448) ---- */
enum { WHITE, GOLD, GREY, GREEN, RED, BLUE };
static const float k_tint[6][3] = {{1, 1, 1}, {1, .84f, .25f}, {.72f, .76f, .84f}, {.5f, 1, .5f}, {1, .45f, .4f}, {.45f, .78f, 1}};
static const char *const k_stage[PLACES] = {"World Tournament", "Time Chamber", "Archipelago", "Urban Area", "Mountains", "Plains", "Gohan's House", "Planet Namek",
                                            "Cell Ring", "World of the Kais", "Inside Buu", "Red Ribbon Base", "Any stage"};

static void put(CPU *restrict c, uint8_t *restrict m, int slot, float x, float y, float w, float h, int tint, float alpha) {
    if (slot < 0) return;
    const uint32_t at = og_block + OFF_SPR;
    Spr s = {.flags = 1, .blend = 1, .clamp = 3, .pack = og_block, .base = KEY, .tex = (int16_t)slot, .x = x, .y = y, .one = 1};
    s.r = w, s.b = h;
    s.u0 = .5f, s.v0 = .5f, s.u1 = og_slot[slot].w - .5f, s.v1 = og_slot[slot].h - .5f;
    memcpy(s.col, k_tint[tint], sizeof k_tint[0]), s.col[3] = alpha;
    memcpy(og_m + adr(at), &s, sizeof s);
    c->r[4].d[0] = (uint64_t)(int64_t)(int32_t)at;
    F_001b81c0(c, m);
}
/* at: 0 x is its left end, 1 its middle, 2 its right end */
static void words(CPU *restrict c, uint8_t *restrict m, const char *s, int style, int at, float x, float y, int max, int tint, float alpha) {
    const int i = *s ? og_text(s, style, max) : -1;
    if (i >= 0) put(c, m, i, x - og_slot[i].w * .5f * at, y, og_slot[i].w, og_slot[i].h, tint, alpha);
}
static void box(CPU *restrict c, uint8_t *restrict m, float x, float y, float w, float h, unsigned rgb, float alpha) {
    char t[12];
    snprintf(t, sizeof t, "%u", rgb);
    put(c, m, og_text(t, PIC_FILL, 0), x, y, w, h, WHITE, alpha);
}

#define CARD_W 178.f
#define CARD_H 80.f
static void card(CPU *restrict c, uint8_t *restrict m, int i, float beat) {
    const float x = i ? 600 - 16 - CARD_W : 16, y = 358, mid = x + CARD_W / 2;
    const uint32_t gone = sv.t - sv.at;
    const int drawn = sv.phase == SHOWING || sv.phase == PRESSED, lot = drawn && !sv.same && gone < LOT_STEPS;
    const int lit = drawn && sv.press != B_TRIANGLE && (sv.same || (lot ? (int)(gone / 6u & 1u) == i : sv.by == i));
    const float a = drawn && !lit ? .45f : 1;
    char t[48];
    box(c, m, x - 2, y - 2, CARD_W + 4, CARD_H + 4, lit ? 0xffd640 : i ? 0xd83028 : 0x2878e8, lit ? .7f + .3f * beat : .9f * a);
    box(c, m, x, y, CARD_W, CARD_H, 0x0a1030, .92f);
    snprintf(t, sizeof t, "%dP %s", i + 1, np_side_name(i));
    words(c, m, t, OT_TINY, 1, mid, y + 3, 172, i ? RED : BLUE, a);
    words(c, m, tr(k_stage[sv.stage[sv.pos[i]] % PLACES]), OT_SMALL, 1, mid, y + 20, 172, lit || (sv.ok[i] && !drawn) ? GOLD : WHITE, a);
    const char *w = drawn ? lit && !lot && !sv.same ? "CHOSEN!" : "" : sv.ok[i] ? "VOTED" : "SELECTING";
    words(c, m, tr(w), OT_TINY, 1, mid, y + 58, 172, sv.ok[i] ? GREEN : GREY, sv.ok[i] ? 1 : .6f + .4f * beat);
}

/* (secret.c) as the help line is drawn, the last of that screen */
int select_on(void);
void sv_draw(CPU *restrict c, uint8_t *restrict m) {
    if (sv.phase == OFF || !netplay_active() || np_left() || select_on()) return;      /* (the new map screen is the one shown) */
    og_m = m;
    if (!sv.asked) {                     /* (in both games, and at the same step; given back with the screen) */
        sv.asked = 1;
        c->r[4].d[0] = BLOCK_SIZE;
        c->r[5].d[0] = c->r[6].d[0] = c->r[7].d[0] = 0;
        F_00134e50(c, m);
        sv.block = og_block = gpr(c, 2);
        if (og_block) og_pack();
        else rt_log("online: no room in the game's heap for the pictures of the vote for the stage");
    }
    if (!sv.block) return;
    og_block = sv.block;
    og_draws++;
    const int side = np_watching() ? -1 : !np_is_host();
    const float beat = .5f + .5f * sinf(og_draws * .13f);
    int snd = 0;
    for (int i = 0; i < 2; i++) {
        if (sv.ok[i] != sv.was_ok[i]) snd = sv.ok[i] ? SND_OK : SND_BACK;
        sv.was_ok[i] = sv.ok[i];
    }
    if (sv.phase != sv.was_phase && sv.phase == GOING_BACK) snd = SND_BACK;
    sv.was_phase = sv.phase;
    if (snd) og_sound(c, m, snd);
    c->r[4].d[0] = c->r[5].d[0] = 0;
    F_0012c760(c, m);
    wr(GPA(0x73e0), og_block), wr(GPA(0x73dc), 0), wr(GPA(0x73d8), KEY);
    c->r[4].d[0] = (uint64_t)(int64_t)(int32_t)og_block;
    c->r[5].d[0] = KEY;
    F_00141390(c, m);
    wr(GPA(0x77b8), 0);
    for (int i = 0; i < 2; i++) card(c, m, i, beat);
    /* what is going on, in words */
    char t[96];
    const char *help = "";
    int tint = WHITE;
    const uint32_t gone = sv.t - sv.at;
    if (sv.phase == GOING_BACK || (sv.phase == PRESSED && sv.press == B_TRIANGLE)) snprintf(t, sizeof t, tr("%s WANTS ANOTHER FIGHTER"), np_side_name(sv.by)), tint = RED;
    else if (sv.phase != VOTING) {
        snprintf(t, sizeof t, "%s", tr(sv.same ? "SAME VOTE!" : gone < LOT_STEPS && sv.phase == SHOWING ? "DRAWING LOTS..." : ""));
        if (!*t) snprintf(t, sizeof t, tr("%s'S VOTE WINS!"), np_side_name(sv.by));
        tint = GOLD;
    } else {
        const int left = (int)((VOTE_STEPS - sv.t + 59u) / 60u);
        snprintf(t, sizeof t, "%s  0:%02d", tr("VOTE FOR THE STAGE"), left);
        if (left <= 10) tint = RED;
        help = side < 0 ? "YOU ARE WATCHING" : sv.ok[side] ? "CIRCLE: CHANGE YOUR MIND" : "CROSS: VOTE   TRIANGLE: GO BACK";
    }
    box(c, m, 312, 4, 272, *help ? 52 : 34, 0x0a1030, .8f);
    words(c, m, t, OT_SMALL, 1, 448, 4, 264, tint, 1);
    words(c, m, tr(help), OT_TINY, 1, 448, 36, 264, GREY, 1);
}
#endif
