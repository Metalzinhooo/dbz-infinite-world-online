/*
 * Who plays, chosen in the game's own New Game / Load Game menu (Master Roshi's, task 0x2c2ac0) before it: LOG IN,
 * CREATE ACCOUNT, PLAY OFFLINE. Offline: this computer's memory card and no ONLINE in the main menu; an account: its
 * card kept by the server and every fighter and stage free (cloud.c).
 *
 * The menu is the game's: its rows (texture 29) are left out of the sprite queue and its highlight (texture 28) moved
 * to the row chosen (who_queue, from the queue's draw); the rows and what Roshi says are lettered in the game's style
 * over his bubble when the help line is drawn, the last of the screen (who_draw). Its pad (0x2c2ac0) waits meanwhile.
 */
#include "online_gfx.h"
#ifdef IW_ONLINE_MENU
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include "netplay.h"
#include "netses.h"
#include "lang.h"
#include "ui.h"

FN(__real_F_002c2ac0);
FN(F_00134e50);          /* the game's heap */
FN(F_0012c760);          /* the layer of the pictures that follow */
FN(F_00141390);          /* the texture pack in use */
FN(F_001b81c0);          /* draws a sprite */

#define KEY 0x40f0000u
#define PRESSED (rd16(0x4ad6ceu) | rd16(0x4ad78au))
#define REPEAT (rd16(0x4ad6d2u) | rd16(0x4ad732u) | rd16(0x4ad78eu) | rd16(0x4ad7eeu))
enum { B_START = 8, B_UP = 0x10, B_RIGHT = 0x20, B_DOWN = 0x40, B_LEFT = 0x80, B_BACK = 0x1000, B_OK = 0x4000 };
enum { ROW_X = 199, FIELD = 24 };
#define NAME_SET " ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-._!"
#define PASS_SET " abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-._!?,:;'\"/\\+()[]{}<>=%*#@$&^~`"

int pointer_has_task(uint32_t fn);
void online_settings(void);

static struct {
    uint32_t node, block;
    int form, make, row, edit, at, busy;
    char f[3][FIELD + 1];                /* the name, the password, the password again (padded with spaces while written) */
    char say[160];
} s;
static volatile int s_job;               /* 1 fetching the account's card, 2 done, -1 not (s_err) */
static volatile int s_auto;              /* after a log in: 1 the game's Load Game (or New Game) to be chosen, 2 its windows answered (pointer.c), 3 done */
static volatile uint32_t s_auto_at;
static char s_err[96];

static int off(void) { static int o = -1; if (o < 0) { const char *e = getenv("IW_WHO"); o = e && *e == '0'; } return o; }
/* the game is at the menu and who plays is still to be chosen */
static volatile int s_rows, s_roshi;     /* the game's rows, and Roshi, were in the queues drawn: his menu is up (its pictures loaded) */
static int active(void) { return !cloud_mode() && !off() && s_rows && s_roshi && pointer_has_task(0x2c2ac0); }

static int rows(void) { return s.form ? 4 + s.make : 3; }
static float row_y(int i) { return s.form ? 112.0f + 48.0f * (float)i : 140.0f + 60.0f * (float)i; }
/* (pointer.c) 1 while the game's windows after a log in are answered by itself; done: the main menu is up */
int who_auto(int done) {
    if (s_auto == 2 && (done || (uint32_t)(plat_time_us() / 1000u) - s_auto_at > 20000u)) s_auto = 3;
    return s_auto == 2;
}
/* (pointer.c) where the rows are, in the screen's 600 x 450, and the one the cursor is on; 0: not this menu */
int who_rows(float *y0, float *dy, int *n, int *cur) {
    if (!active() || s.busy || s_job == 1) return 0;
    *y0 = row_y(0), *dy = row_y(1) - row_y(0), *n = rows(), *cur = s.row;
    return 1;
}

static void *job(void *a) {
    (void)a;
    char e[96];
    int ok = cloud_enter(e, sizeof e);
    if (!ok) snprintf(s_err, sizeof s_err, "%s", e);
    s_job = ok ? 2 : -1;
    return NULL;
}
static void go(void) { pthread_t t; s_job = 1; if (!pthread_create(&t, NULL, job, NULL)) pthread_detach(t); else s_job = -1; }
static void trim(char *d, const char *v) {
    while (*v == ' ') v++;
    snprintf(d, FIELD + 1, "%s", v);
    for (size_t n = strlen(d); n && d[n - 1] == ' '; n--) d[n - 1] = 0;
}
static void field_begin(int i) {
    char v[FIELD + 1];
    trim(v, s.f[i]);
    s.at = (int)strlen(v);
    if (s.at >= (i ? 24 : 11)) s.at = (i ? 24 : 11) - 1;
    snprintf(s.f[i], sizeof s.f[i], "%-*s", i ? 24 : 11, v);
    s.edit = i + 1;
    while (ses_typed()) {}
    g_ses_typing = 1;
}
static void field_end(void) {
    char v[FIELD + 1];
    trim(v, s.f[s.edit - 1]);
    snprintf(s.f[s.edit - 1], sizeof s.f[0], "%s", v);
    s.edit = 0, g_ses_typing = 0;
    while (ses_typed()) {}
}
/* a step of a field being written: keys, or the pad (up / down the letter, left / right the place); what to sound */
static int field_step(uint32_t press, uint32_t rep) {
    int i = s.edit - 1, len = i ? 24 : 11, key, snd = 0;
    const char *set = i ? PASS_SET : NAME_SET;
    char *b = s.f[i];
    while ((key = ses_typed())) {
        if (key == '\n' || key == 27) { field_end(); if (key == '\n') s.row++; return key == '\n' ? SND_OK : SND_BACK; }
        if (key == '\b') { if (s.at > 0 && (s.at < len - 1 || b[s.at] == ' ')) s.at--; b[s.at] = ' '; snd = SND_MOVE; continue; }
        if (!i && key >= 'a' && key <= 'z') key -= 32;
        if (!strchr(set, key)) continue;
        b[s.at] = (char)key;
        if (s.at < len - 1) s.at++;
        snd = SND_MOVE;
    }
    if (press & (B_OK | B_START | B_BACK)) { field_end(); if (!(press & B_BACK)) s.row++; return press & B_BACK ? SND_BACK : SND_OK; }
    if (rep & (B_LEFT | B_RIGHT)) { s.at = (s.at + (rep & B_RIGHT ? 1 : len - 1)) % len; return SND_MOVE; }
    if (rep & (B_UP | B_DOWN)) {
        int n = (int)strlen(set);
        const char *p = strchr(set, b[s.at]);
        int k = p && *p ? (int)(p - set) : 0;
        b[s.at] = set[(k + (rep & B_UP ? 1 : n - 1)) % n];
        return SND_MOVE;
    }
    return snd;
}
static void wipe(void) { memset(s.f[1], 0, sizeof s.f[1]), memset(s.f[2], 0, sizeof s.f[2]); }
static void say(const char *t) { snprintf(s.say, sizeof s.say, "%s", t); for (char *p = s.say; *p; p++) if (*p == '\n') *p = ' '; }

/* the menu's pad: the game's, or ours while who plays is chosen */
void __wrap_F_002c2ac0(CPU *restrict c, uint8_t *restrict m) {
    og_m = m;
    static int was;
    if (s_job == 2) s_job = 0, s_auto = 1;                /* (cloud.c: the account's card is here) */
    if (s_auto == 1) {                                   /* (logged in: the account's save is loaded, or a new one made, and on to the main menu) */
        m[adr(rd(gpr(c, 4) + 0x34u) + 0x30u)] = cloud_has_save() ? 1 : 0;   /* (the game's cursor: Load Game, or New Game) */
        uint32_t was_ok = rd16(0x4ad6ceu);
        wr16(0x4ad6ceu, was_ok | B_OK);
        __real_F_002c2ac0(c, m);
        wr16(0x4ad6ceu, was_ok);
        s_auto = 2, s_auto_at = (uint32_t)(plat_time_us() / 1000u), was = 0;
        return;
    }
    if (!active()) {
        if (was) { was = 0; g_ses_typing = 0; return; }   /* (the press that chose is not the game's too) */
        __real_F_002c2ac0(c, m);
        return;
    }
    if (!was) {
        was = 1;
        online_settings();
        memset(&s, 0, sizeof s);
        if (!np_has_server()) { cloud_offline(); return; }
    }
    uint32_t press = PRESSED, rep = REPEAT;
    int snd = 0;
    {   /* (its own step goes on, its screen coming in, without the buttons: they are ours) */
        static const uint32_t pads[6] = {0x4ad6ceu, 0x4ad78au, 0x4ad6d2u, 0x4ad732u, 0x4ad78eu, 0x4ad7eeu};
        uint32_t kept[6];
        for (int i = 0; i < 6; i++) kept[i] = rd16(pads[i]), wr16(pads[i], 0);
        __real_F_002c2ac0(c, m);
        for (int i = 0; i < 6; i++) wr16(pads[i], kept[i]);
    }
    if (s_job < 0) { say(tr(s_err)), s_job = 0, snd = SND_NO; }
    if (s.busy) {
        char t[96];
        int r = ses_account(t, sizeof t);
        if (r == 2) s.busy = 0, wipe(), go();
        else if (r < 0) s.busy = 0, say(tr(t)), snd = SND_NO;
    }
    if (s.busy || s_job == 1) { if (snd) og_sound(c, m, snd); return; }
    static int lang;                                     /* (changed in the corner: what was said is in the other one) */
    if (lang != g_lang) lang = g_lang, s.say[0] = 0;
    ui_flags();
    const int key = s.edit ? 0 : rep & B_UP ? UK_UP : rep & B_DOWN ? UK_DOWN : press & B_RIGHT ? UK_RIGHT : press & B_LEFT ? UK_LEFT : press & (B_OK | B_START) ? UK_OK : press & B_BACK ? UK_BACK : 0;
    const int flags = key ? ui_flags_pad(key) : 0;
    if (flags) snd = flags == 1 ? SND_MOVE : flags == 2 ? SND_OK : SND_BACK;
    else if (s.edit) snd = field_step(press, rep);
    else if (rep & (B_UP | B_DOWN)) s.row = (s.row + (rep & B_DOWN ? 1 : rows() - 1)) % rows(), s.say[0] = 0, snd = SND_MOVE;
    else if (press & B_BACK && s.form) s.form = 0, s.row = s.make, s.say[0] = 0, wipe(), snd = SND_BACK;
    else if (press & (B_OK | B_START)) {
        snd = SND_OK;
        if (!s.form) {
            if (s.row == 2) cloud_offline();
            else if (s.row == 0 && np_has_account()) go();
            else s.form = 1, s.make = s.row == 1, s.row = 0, s.say[0] = 0;
        } else if (s.row < 2 + s.make) field_begin(s.row);
        else if (s.row == 3 + s.make) s.form = 0, s.row = s.make, s.say[0] = 0, wipe(), snd = SND_BACK;
        else if (!s.f[0][0]) say(tr("What's your name?")), s.row = 0, snd = SND_NO;
        else if (strlen(s.f[1]) < (s.make ? 8u : 1u)) say(tr("The password needs 8 characters or more.")), s.row = 1, snd = SND_NO;
        else if (s.make && strcmp(s.f[1], s.f[2])) say(tr("The two passwords are not the same.")), s.f[2][0] = 0, s.row = 2, snd = SND_NO;
        else ses_enter(s.make, s.f[0], s.f[1]), s.busy = 1;
    }
    if (snd) og_sound(c, m, snd);
}

/* (secret.c, the queue's draw) the game's rows hidden and its highlight on our row, for this one draw; who_shown puts them back */
static struct { uint32_t at, flags; float y; } s_mod[8];
static int s_mods;
int who_queue(CPU *restrict c, uint8_t *restrict m) {
    (void)c;
    og_m = m;
    s_mods = 0;
    if ((cloud_mode() && !s_auto) || off()) return s_rows = s_roshi = 0;
    if (!pointer_has_task(0x2c2ac0) && !s_auto) return s_rows = s_roshi = 0;
    uint32_t list = rd(GPA(0x7424u)), n = rd(GPA(0x7428u));
    for (uint32_t i = 0; i < n && i < LIST_MAX; i++) {
        uint32_t at = rd(list + 8u * i);
        Spr *p = (Spr *)(og_m + adr(at));
        if ((p->flags & 1u) && p->tex == 0 && p->r == 110.0f && p->b == 156.0f) s_roshi = 1;   /* (Roshi in his chair, 220 x 312) */
        int row = p->tex == 29 && p->r == 108.0f && p->b == 20.0f, lit = p->tex == 28 && p->r == 124.0f && p->b == 24.0f;   /* (the rows, 216 x 40; the highlight) */
        if (!(p->flags & 1u) || p->x < 190 || p->x > 210 || !(row || lit) || s_mods == 8) continue;
        s_rows = 1;
        s_mod[s_mods].at = at, s_mod[s_mods].flags = p->flags, s_mod[s_mods++].y = p->y;
        if (row || s.busy || s_job == 1 || s_auto || ui_flags_lit()) p->flags &= ~1u;
        else p->y = row_y(s.row);
    }
    return s_mods;
}
void who_shown(void) {
    for (int i = 0; i < s_mods; i++) { Spr *p = (Spr *)(og_m + adr(s_mod[i].at)); p->flags = s_mod[i].flags, p->y = s_mod[i].y; }
    s_mods = 0;
}

static void put(CPU *restrict c, uint8_t *restrict m, int slot, float x, float y, float kx, float ky) {
    if (slot < 0) return;
    uint32_t at = s.block + OFF_SPR;
    Spr p = {.flags = 1, .blend = 1, .clamp = 3, .pack = s.block, .base = KEY, .tex = (int16_t)slot, .x = x, .y = y, .one = 1, .col = {1, 1, 1, 1}};
    p.r = og_slot[slot].w * kx, p.b = og_slot[slot].h * ky;
    p.u0 = .5f, p.v0 = .5f, p.u1 = og_slot[slot].w - .5f, p.v1 = og_slot[slot].h - .5f;
    memcpy(og_m + adr(at), &p, sizeof p);
    c->r[4].d[0] = (uint64_t)(int64_t)(int32_t)at;
    F_001b81c0(c, m);
}
static void line(CPU *restrict c, uint8_t *restrict m, int i, const char *t) {
    int slot = og_text(t, OT_KAME, 300);
    if (slot >= 0) put(c, m, slot, ROW_X - og_slot[slot].w * .45f, row_y(i) - og_slot[slot].h * .45f, .9f, .9f);
}
/* (secret.c, the help line's draw: over everything) the rows, and what Roshi says over his bubble */
void who_draw(CPU *restrict c, uint8_t *restrict m) {
    og_m = m;
    int alive = 0;                                       /* (Roshi's screen's task, whatever step it is at: its pictures are still ours) */
    uint32_t node = 0, n = rd(0x4acd58u);
    for (int i = 0; i < 96 && n && (n & 0x1FFFFFFu) != 0x4acd70u; n = rd(n + 0x28u), i++) {
        if (rd(n + 0x1cu) == 0x2c2ac0u) node = n;
        alive |= n == s.node && s.node;
    }
    if (!active() && !(s_auto && s_auto < 3 && s.block && s_roshi && alive)) return;
    if (!active()) node = s.node;
    if (node != s.node) {                                /* (a new screen: its own pictures, given back with it) */
        s.node = node;
        c->r[4].d[0] = BLOCK_SIZE;
        c->r[5].d[0] = c->r[6].d[0] = c->r[7].d[0] = 0;
        F_00134e50(c, m);
        s.block = gpr(c, 2);
        og_block = s.block;
        if (s.block) og_pack();
        rt_log("who: Roshi's menu, pictures at %x", s.block);
    }
    if (!s.block) return;
    og_block = s.block;
    og_draws++;
    c->r[4].d[0] = c->r[5].d[0] = 0;
    F_0012c760(c, m);
    wr(GPA(0x73e0), s.block), wr(GPA(0x73dc), 0), wr(GPA(0x73d8), KEY);
    c->r[4].d[0] = (uint64_t)(int64_t)(int32_t)s.block;
    c->r[5].d[0] = KEY;
    F_00141390(c, m);
    wr(GPA(0x77b8), 0);
    int fill = og_text("15066596", PIC_FILL, 0);           /* (0xe5e6e4: the bubble's) */
    if (fill >= 0) put(c, m, fill, 24, 330, 336.0f / og_slot[fill].w, 100.0f / og_slot[fill].h);   /* (inside its edge) */
    char t[64];
    const char *talk;
    if (s_job == 1 || s_auto) talk = "Fetching your save...";
    else if (s.busy) talk = "Wait...";
    else if (s.say[0]) talk = s.say;
    else if (!s.form) {
        static const char *const k[3] = {"Your save is kept by the server, and every fighter and stage is yours.",
                                         "New around here? Pick a name and a password!", "This computer's save. No online fights."};
        talk = s.row == 0 && np_has_account() ? "This computer already knows your account: straight in!" : k[s.row];
    } else talk = s.edit ? "Type it, or Up / Down for the letters. Cross: done." : s.make && s.row == 1 ? "There is no e-mail to get the password back: keep it safe." : "";
    {   /* (in lines that fit the bubble) */
        char w[160], *p = w;
        snprintf(w, sizeof w, "%s", tr(talk));
        for (int y = 334; *p && y < 420; y += 28) {
            char l[48];
            int n = (int)strlen(p), k = n;
            if (n > 34) { k = 34; while (k > 0 && p[k] != ' ') k--; if (!k) k = 34; }
            snprintf(l, sizeof l, "%.*s", k, p);
            int slot = og_text(l, OT_HELP, 340);
            if (slot >= 0) put(c, m, slot, 30, (float)y, 1, 1);
            p += k;
            while (*p == ' ') p++;
        }
    }
    if (s_job == 1 || s.busy || s_auto) return;
    if (!s.form) {
        static const char *const k[3] = {"Log In", "Create Account", "Play Offline"};
        for (int i = 0; i < 3; i++) line(c, m, i, tr(k[i]));
        return;
    }
    for (int i = 0; i < 2 + s.make; i++) {
        char v[FIELD + 2];
        const char *f = s.f[i];
        int on = s.edit == i + 1, len = (int)strlen(f);
        if (i) { int k = 0; for (int j = 0; j < len; j++) if (f[j] != ' ' || on) v[k++] = f[j] == ' ' ? ' ' : '*'; v[k] = 0; }
        else snprintf(v, sizeof v, "%s", f);
        if (on && og_draws / 20 % 2) v[s.at] = '_';
        snprintf(t, sizeof t, "%s %s", tr(i == 0 ? "Name" : i == 1 ? "Password" : "Again"), v);
        line(c, m, i, t);
    }
    line(c, m, 2 + s.make, tr(s.make ? "Create" : "Enter"));
    line(c, m, 3 + s.make, tr("Back"));
}
#endif
