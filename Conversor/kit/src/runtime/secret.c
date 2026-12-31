/*
 * The characters' screen in a match online: neither player sees what the other one is choosing.
 *
 * Both games run the same screen, with both sides in it: only the picture is another. As the help line is drawn
 * (0x2c3fa0: the last of that screen, over everything else), the other player's side is covered, until both are done;
 * then the covers go and both fighters are there to be seen. Who watches a match sees both sides.
 *
 * A side's work (tasks 0x2b9c60 and 0x2b9fd0): + 0 what it is at, + 2 is 1 once it is done, + 4 the fighter, + 5 the
 * colours, + 7 which side, + 0x3c its window (normal, custom, skill edit, health bars, time limit), 0: closed.
 */
#include "online_gfx.h"
#ifdef IW_ONLINE_MENU
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include "netplay.h"
#include "lang.h"

FN(__real_F_002c3fa0);
FN(F_00134e50);          /* the game's heap (online_menu.c) */
FN(F_0012c760);          /* the layer of the pictures that follow */
FN(F_00141390);          /* the texture pack in use */
FN(F_001b81c0);          /* draws a sprite */

#define KEY 0x40f0000u
static struct { uint32_t work, step, block; float open; } s_cs;
static uint32_t s_work[2], s_step[2];

/* (0x5d7f94: each side's health bars as the fight takes them, 3 at first; its window's work + 6: as it shows them)
   A match online has five for everybody (balance.c). */
void secret_side(int side, uint32_t work, uint32_t step) {
    s_work[side] = work, s_step[side] = step;
    if (!netplay_active()) return;
    uint32_t win = rd(work + 0x3cu), w = win ? rd(win + 0x30u) : 0;
    og_m[0x5d7f94u + (uint32_t)side] = ONLINE_BARS;
    if (w) og_m[adr(w + 6u)] = ONLINE_BARS;
}

/* Nor has that window, online, its row of health bars (3): 0x2bf040 says where the cursor, moved to a row, goes on to
   (its work, 1 up); 0x2bf410 draws the window, leaving out the sprites that are not there. (config/hle.txt) */
#define BARS_ROW 3
FN(F_002bf040);
FN(F_002bf410);
void hle_options_row(CPU *restrict c, uint8_t *restrict m) {
    uint32_t w = adr(gpr(c, 4));
    if (netplay_active() && m[w] == BARS_ROW) m[w] = gpr(c, 5) ? BARS_ROW - 1 : BARS_ROW + 1;
    F_002bf040(c, m);
}
void hle_options_draw(CPU *restrict c, uint8_t *restrict m) {
    static const uint8_t k_bars[] = {0x1c, 0x20, 0x24, 0x34, 0x38, 0x40, 0x44, 0x48, 0x4c, 0x50, 0x54, 0x58, 0x5c};   /* the row and its name, the arrows, the bars */
    uint32_t w = gpr(c, 4), was[sizeof k_bars];
    og_m = m;
    if (!netplay_active()) { F_002bf410(c, m); return; }
    for (unsigned i = 0; i < sizeof k_bars; i++) was[i] = rd(w + k_bars[i]), wr(w + k_bars[i], 0);
    F_002bf410(c, m);
    for (unsigned i = 0; i < sizeof k_bars; i++) wr(w + k_bars[i], was[i]);
}

/* a side's fighter is not drawn at all while it is covered: some are larger than any cover */
int secret_hides(int side, uint32_t step) {
    if (!netplay_active() || np_left() || np_watching() || side != np_is_host()) return 0;
    return step - s_cs.step > 2 || s_cs.open <= 0;
}

/* nor its window of capsules ("SEDIT 0P MAIN", "SEDIT 0P DRAW": + 0x30 whose), which is wider than the cover. Its work goes
   on as in the other game; only its sprites are taken off the queue. Either side's drawing task (0x2e0700) queues the two
   sides' animations, a group (0x1b1a00's r5) at a time: the window and the list, 1P's and 2P's. */
extern volatile uint32_t g_task_cur;
extern uint32_t g_task_node;
static int tray(uint32_t node) { return node && !memcmp(og_m + adr(node), "SEDIT ", 6); }
FN(F_001b1a00);
void hle_spr_group(CPU *restrict c, uint8_t *restrict m) {   /* (config/hle.txt) every call of 0x1b1a00 */
    const uint32_t group = gpr(c, 5), queued = GPA(0x7428u);
    og_m = m;
    uint32_t was = rd(queued);
    F_001b1a00(c, m);
    if (g_task_cur != 0x2e0700u || !netplay_active()) return;
    int o = np_is_host();
    if (group & (o ? 0x50000000u : 0x28000000u) && secret_hides(o, s_step[o]) && rd(queued) > was) wr(queued, was);
}

/* What each player has to choose from (0x2b81f0, for a wheel's record r4): the game takes it from the save in that
   player's memory card, or leaves it empty with none. In a match it is the progress both games began with
   (online_menu.c's match_begin), every skill in it: the same in the two games, whoever has a save loaded and whatever
   is in it. */
#define OWN_SETS 0x48u      /* the record's: the skill sets kept (the progress's 0x644), the capsules (its 0xc4) */
#define OWN_CAPS 0x314u
FN(__real_F_002b81f0);
void __wrap_F_002b81f0(CPU *restrict c, uint8_t *restrict m) {
    uint32_t rec = gpr(c, 4) & (IW_RAM_SIZE - 1u);
    og_m = m;
    __real_F_002b81f0(c, m);
    if (!np_full()) return;             /* (a rival's game of before 1.4 has not this) */
    const uint8_t *p = m + 0x5c0c90u;
    memcpy(m + rec + 0x38u, p + 8, 16);             /* (the fighters and costumes: from the capsules, further on) */
    memcpy(m + rec + OWN_SETS, p + 0x644u, 0x2a2u);
    memset(m + rec + OWN_SETS, 0, 2);
    memcpy(m + rec + OWN_CAPS, p + 0xc4u, 0x580u);
}

/* nor is what that side does heard: how many times its cursor moved would tell where it is. The sound effects (0x13f2b0
   their volume, 0x13f0f0 plays one) asked for by its tasks are left out: they leave nothing behind in the game. */
static int muted(void) {
    if (!netplay_active()) return 0;
    int o = np_is_host();
    uint32_t t = g_task_cur, node = g_task_node, w = s_work[o];
    if (!w || !secret_hides(o, s_step[o])) return 0;
    if (t == 0x2b9fd0u || t == 0x2b9c60u) return rd(node + 0x30u) == w;
    if (tray(node)) return (int)rd(node + 0x30u) == o;
    return rd(w + 0x3cu) == node;       /* (its window, whatever it is at) */
}
#include "select.h"
FN(__real_F_0013f0f0);
FN(__real_F_0013f2b0);
void __wrap_F_0013f0f0(CPU *restrict c, uint8_t *restrict m) {
    og_m = m;
    int q = muted();
    static int log = -1;
    if (log < 0) log = getenv("IW_SPR_DUMP") != NULL;
    if (log && netplay_active()) rt_log("sound %d %d %d: step %u, task %x block %x, from %x%s", (int)gpr(c, 4), (int)gpr(c, 5), (int)gpr(c, 6), np_step(), g_task_cur, g_task_node, gpr(c, 31), q ? ": left out" : "");
    if (q || !select_sound()) c->r[2].d[0] = 0;
    else __real_F_0013f0f0(c, m);
}
void __wrap_F_0013f2b0(CPU *restrict c, uint8_t *restrict m) {
    og_m = m;
    if (muted()) c->r[2].d[0] = 0;
    else __real_F_0013f2b0(c, m);
}

static void put(CPU *restrict c, uint8_t *restrict m, int slot, float x, float y, float kx, float ky, const float col[4], int flip) {
    if (slot < 0) return;
    uint32_t at = og_block + OFF_SPR;
    Spr s = {.flags = 1, .blend = 1, .clamp = 3, .pack = og_block, .base = KEY, .tex = (int16_t)slot, .x = x, .y = y, .one = 1};
    s.r = og_slot[slot].w * kx, s.b = og_slot[slot].h * ky;
    s.u0 = .5f, s.v0 = .5f, s.u1 = og_slot[slot].w - .5f, s.v1 = og_slot[slot].h - .5f;
    if (flip) { float u = s.u0; s.u0 = s.u1, s.u1 = u; }
    memcpy(s.col, col, sizeof s.col);
    memcpy(og_m + adr(at), &s, sizeof s);
    c->r[4].d[0] = (uint64_t)(int64_t)(int32_t)at;
    F_001b81c0(c, m);
}

static void cover(CPU *restrict c, uint8_t *restrict m, int side, int done, float open) {
    float off = -open * 270, mid = 108 + off, beat = .5f + .5f * sinf(og_draws * .07f), lit = .9f + .16f * beat;
    float aura[4] = {lit, lit, lit, 1}, white[4] = {1, 1, 1, 1}, green[4] = {.5f, 1, .5f, 1};
    char t[8];
#define AT(x, w) (side ? 600 - (x) - (w) : (x))
    for (int k = 0, y = 0; y < 448; k++) {
        snprintf(t, sizeof t, "%d", side * 10 + k);
        int i = og_text(t, PIC_COVER, 0);
        if (i < 0) break;
        put(c, m, i, AT(off, og_slot[i].w), (float)y, 1, 1, aura, side);
        y += og_slot[i].h;
    }
    int i = og_text("0", PIC_QUESTION, 0);
    if (i >= 0) put(c, m, i, AT(mid - og_slot[i].w / 2.f, og_slot[i].w), 130 + 4 * sinf(og_draws * .05f), 1, 1, white, 0);
    i = og_text(np_side_name(side), OT_SMALL, 190);
    if (i >= 0) put(c, m, i, AT(mid - og_slot[i].w / 2.f, og_slot[i].w), 326, 1, 1, white, 0);
    i = og_text(tr(done ? "READY!" : "CHOOSING..."), OT_TINY, 190);
    white[3] = .6f + .4f * beat;
    if (i >= 0) put(c, m, i, AT(mid - og_slot[i].w / 2.f, og_slot[i].w), 358, 1, 1, done ? green : white, 0);
}

FN(__real_F_001b8210);
int who_queue(CPU *restrict c, uint8_t *restrict m);
void who_shown(void);
void who_draw(CPU *restrict c, uint8_t *restrict m);
void sv_draw(CPU *restrict c, uint8_t *restrict m);
/* the sprite queue drawn: who.c leaves out the rows of the New Game / Load Game menu while who plays is chosen */
void __wrap_F_001b8210(CPU *restrict c, uint8_t *restrict m) {
    og_m = m;
    int mine = who_queue(c, m);
    __real_F_001b8210(c, m);
    if (mine) who_shown();
}
void __wrap_F_002c3fa0(CPU *restrict c, uint8_t *restrict m) {
    og_m = m;
    uint32_t now = s_step[0];
    if (netplay_active() && !np_left() && s_work[0] && now == s_step[1] && now != s_cs.step) {
        if (now - s_cs.step > 2 || s_cs.work != s_work[0]) {     /* (the screen has just begun: the block before went with the one before) */
            s_cs.work = s_work[0], s_cs.open = 0;
            c->r[4].d[0] = BLOCK_SIZE;
            c->r[5].d[0] = c->r[6].d[0] = c->r[7].d[0] = 0;
            F_00134e50(c, m);
            s_cs.block = gpr(c, 2);
            og_block = s_cs.block;
            if (og_block) og_pack();
            rt_log("online: the characters' screen (step %u): the other side is covered, pictures at %x", np_step(), og_block);
        }
        s_cs.step = now;
        og_block = s_cs.block;
        int done[2];
        for (int i = 0; i < 2; i++) done[i] = m[s_work[i] + 2u] == 1 && !rd(s_work[i] + 0x3cu);
        if (getenv("IW_SPR_DUMP")) {
        static uint8_t was[2][16], opt[8];
        for (int i = 0; i < 2; i++)
            if (memcmp(was[i], m + s_work[i], 16)) {
                memcpy(was[i], m + s_work[i], 16);
                if (rd(s_work[i] + 0x3cu)) rt_log("window %u", og_m[adr(rd(rd(s_work[i] + 0x3cu) + 0x30u) + 6u)]);
                rt_log("side %d (step %u): %02x %02x %02x %02x char %02x %02x %02x %02x %02x %02x %02x %02x | %02x %02x %02x %02x win %x", i, np_step(), was[i][0], was[i][1], was[i][2], was[i][3], was[i][4], was[i][5], was[i][6],
                       was[i][7], was[i][8], was[i][9], was[i][10], was[i][11], was[i][12], was[i][13], was[i][14], was[i][15], rd(s_work[i] + 0x3cu));
            }
        if (memcmp(opt, m + 0x5d7f90u, 8)) memcpy(opt, m + 0x5d7f90u, 8), rt_log("options: %02x %02x %02x %02x %02x %02x %02x %02x", opt[0], opt[1], opt[2], opt[3], opt[4], opt[5], opt[6], opt[7]);
        }
        if (og_block && !np_watching() && s_cs.open < 1) {
            int other = np_is_host();          /* (the host is the first player) */
            og_draws++;
            if (done[0] && done[1]) s_cs.open += .04f;
            c->r[4].d[0] = c->r[5].d[0] = 0;
            F_0012c760(c, m);
            wr(GPA(0x73e0), og_block), wr(GPA(0x73dc), 0), wr(GPA(0x73d8), KEY);
            c->r[4].d[0] = (uint64_t)(int64_t)(int32_t)og_block;
            c->r[5].d[0] = KEY;
            F_00141390(c, m);
            wr(GPA(0x77b8), 0);
            cover(c, m, other, done[other], s_cs.open * s_cs.open);
        }
    }
    if (!netplay_active()) __real_F_002c3fa0(c, m);          /* ("SELECT Guide": there is none in a match, netplay.c) */
    sv_draw(c, m);                                           /* (stagevote.c: the vote for the stage) */
    who_draw(c, m);                                          /* (who.c: who plays, at Roshi's menu) */
}
#endif
