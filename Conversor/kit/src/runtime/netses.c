/*
 * The menus' conversation with the server: thor/netses.h. A thread of its own dials, says what was asked and keeps what
 * comes; the game's thread only copies it. If the connection falls it is made again: the server keeps the player's place
 * in a lobby for a while, and the page asks again for what it shows (ses_links).
 */
#include <pthread.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "rt.h"
#include "netplay.h"
#include "netses.h"
#include "ui.h"
#include "lang.h"

int np_turned_away(const char *line);            /* netplay.c */

enum { ASKS = 24, SAIDS = 16, CHATS = 60 };
static pthread_mutex_t s_mx = PTHREAD_MUTEX_INITIALIZER;
#define LOCK pthread_mutex_lock(&s_mx)
#define UNLOCK pthread_mutex_unlock(&s_mx)
static volatile int s_want, s_state, s_started;
static uint32_t s_links, s_chats;
static char s_error[96];
static char s_ask[ASKS][160], s_said[SAIDS][64], s_chat[CHATS][128];
static uint32_t s_ask_in, s_ask_out, s_said_in, s_said_out;
static SesBlock s_have[SES_N], s_new, s_mine[SES_N];
static char s_mid[12], s_token[20], s_inv[4][160];
static uint32_t s_inv_in, s_inv_out;
static volatile int s_yield;                 /* the account went to another game while this one only listened */
static const struct { const char *word; int block; } k_heads[] = {
    {"PROF ", SES_PROF}, {"TOP ", SES_TOP}, {"SEASON ", SES_SEASON}, {"FRIENDS", SES_FRIENDS}, {"ROOMS", SES_ROOMS},
    {"MATCHES", SES_MATCHES}, {"LOBBIES", SES_LOBBIES}, {"THRONES ", SES_THRONES}, {"LB ", SES_LOBBY},
    {"CARD ", SES_CARD}, {"FOUND", SES_FOUND}, {"SHOP ", SES_SHOP}, {"GOALS ", SES_GOALS}, {"CHESTS ", SES_CHESTS}, {"BOX", SES_BOX}, {"LSEE", SES_LSEE}, {"BALLS ", SES_BALLS}};

static uint64_t now_ms(void) { return plat_time_us() / 1000u; }
int ses_field(const char *l, int i, char *out, int max) {
    while (i-- > 0) { l = strchr(l, '|'); if (!l) { out[0] = 0; return 0; } l++; }
    snprintf(out, (size_t)max, "%.*s", (int)strcspn(l, "|"), l);
    return 1;
}
int ses_int(const char *l, int i) { char t[24]; return ses_field(l, i, t, sizeof t) ? atoi(t) : 0; }

static void keep(int which) {               /* (s_mx held) s_new is whole */
    uint32_t serial = s_have[which].serial + 1;
    s_have[which] = s_new;
    s_have[which].serial = serial ? serial : 1;
}
static char s_said_ui[SAIDS][64];
static uint32_t s_ui_in, s_ui_out;
static void said(const char *l) {
    if (ui_up() && strncmp(l, "LX", 2)) { snprintf(s_said_ui[s_ui_in++ % SAIDS], sizeof s_said_ui[0], "%.63s", l); return; }
    snprintf(s_said[s_said_in++ % SAIDS], sizeof s_said[0], "%.63s", l); }

/* (s_mx held) a line of the server's; in: the block it is in the middle of, -1: none */
static int heard(const char *l, int in) {
    if (!strncmp(l, "CH ", 3)) { snprintf(s_chat[s_chats++ % CHATS], sizeof s_chat[0], "%.127s", l + 3); return in; }
    if (!strncmp(l, "INV", 3)) { if (s_inv_in - s_inv_out < 4) snprintf(s_inv[s_inv_in++ & 3], sizeof s_inv[0], "%.159s", l); return in; }
    if (!strncmp(l, "MATCH ", 6)) { if (sscanf(l + 6, "%11s %19s", s_mid, s_token) != 2) s_mid[0] = 0; return in; }
    if (in >= 0) {
        if (!strcmp(l, in == SES_LOBBY ? "LE" : "END")) { keep(in); return -1; }
        if (s_new.n < (int)(sizeof s_new.line / sizeof *s_new.line)) snprintf(s_new.line[s_new.n++], sizeof s_new.line[0], "%.127s", l);
        return in;
    }
    memset(&s_new, 0, sizeof s_new);
    if (!strncmp(l, "LAST ", 5)) { snprintf(s_new.head, sizeof s_new.head, "%.200s", l + 5); keep(SES_LAST); return -1; }
    if (!strncmp(l, "LX", 2)) keep(SES_LOBBY);    /* (no lobby any more) */
    if (!strncmp(l, "LX", 2) || !strncmp(l, "OK ", 3) || !strncmp(l, "NO ", 3)) { said(l); return -1; }
    for (unsigned i = 0; i < sizeof k_heads / sizeof *k_heads; i++)
        if (!strncmp(l, k_heads[i].word, strlen(k_heads[i].word))) {
            snprintf(s_new.head, sizeof s_new.head, "%.300s", l + strlen(k_heads[i].word));
            return k_heads[i].block;
        }
    return -1;
}

static volatile int s_acc, s_acc_make;       /* 1 asked for, 2 done, -1 refused */
static char s_acc_name[NP_NAME], s_acc_pass[32], s_acc_err[96];
static void account_job(void) {
    char name[NP_NAME], pass[32], err[96];
    LOCK;
    memcpy(name, s_acc_name, sizeof name), memcpy(pass, s_acc_pass, sizeof pass);
    memset(s_acc_pass, 0, sizeof s_acc_pass);
    UNLOCK;
    int ok = np_account(s_acc_make, name, pass, err, sizeof err);
    memset(pass, 0, sizeof pass);
    LOCK;
    snprintf(s_acc_err, sizeof s_acc_err, "%s", ok ? name : err);
    s_acc = ok ? 2 : -1;
    UNLOCK;
}

static void *ses_thread(void *arg) {
    (void)arg;
    plat_thread_pin("session");
    char l[400], err[96];
    for (;;) {
        if (s_acc == 1) account_job();
        if (!s_want) { s_state = 0; plat_sleep_us(50000); continue; }
        if (s_state != -1) s_state = 1;
        int64_t c = np_login(err, sizeof err);
        if (c < 0) {
            LOCK;
            snprintf(s_error, sizeof s_error, "%s", err);
            s_state = -1;
            UNLOCK;
            for (int i = 0; i < 50 && s_want && s_acc != 1; i++) plat_sleep_us(100000);
            continue;
        }
        uint64_t spoke = now_ms(), heard_at = spoke;
        uint64_t timed = 0, timed_next = 0;    /* this game's ping to the server, by a P and its answer: told to it for the lobby */
        int ms_told = -100, knows = 0;
        int in = -1, elsewhere = 0, ok = np_say(c, "P\n");   /* (the first line makes this connection the session) */
        LOCK;
        s_ask_out = s_ask_in;                /* (asked of a connection that is gone) */
        memset(&s_have[SES_LOBBY].head, 0, sizeof s_have[SES_LOBBY].head);
        s_have[SES_LOBBY].n = 0, s_have[SES_LOBBY].serial++;
        s_state = 2, s_links++;
        UNLOCK;
        while (ok && s_want && s_acc != 1) {
            LOCK;
            if (s_ask_out != s_ask_in) { snprintf(l, sizeof l, "%.158s\n", s_ask[s_ask_out++ % ASKS]); ok = -1; }
            UNLOCK;
            if (ok < 0) { ok = np_say(c, l); spoke = now_ms(); }
            else {
                LOCK;
                char on[4], ru[12];    /* (and one that has rooms with rules of their own, by a ninth: it is told that this game knows them)
                                   (a server that shows the pings says so: the eighth word of its lobby's head) */
                ses_field(s_have[SES_LOBBY].head, 7, on, sizeof on), ses_field(s_have[SES_LOBBY].head, 8, ru, sizeof ru);
                UNLOCK;
                if (ru[0] && !knows) knows = 1, ok = np_say(c, "KNOWS 1\n");
                const uint64_t t = now_ms();
                if (on[0] == '1' && t >= timed_next && !timed) { ok = np_say(c, "P\n"); spoke = timed = t; timed_next = t + 5000; }
                else if (t - spoke > 10000) { ok = np_say(c, "P\n"); spoke = t; }
                if (on[0] != '1') ms_told = -100;
            }
            int k = np_line(c, l, sizeof l, 40);
            if (k < 0 || now_ms() - heard_at > 30000) break;
            if (!k) continue;
            heard_at = now_ms();
            if (!strcmp(l, "ERR ELSEWHERE")) { elsewhere = 1; break; }
            if (np_turned_away(l)) { elsewhere = 2; break; }
            if (timed && !strcmp(l, "P")) {
                const int ms = (int)(now_ms() - timed);
                timed = 0;
                if (ms > ms_told + 8 || ms < ms_told - 8) {
                    char say[16];
                    snprintf(say, sizeof say, "MS %d\n", ms < 1 ? 1 : ms > 9999 ? 9999 : ms);
                    ok = np_say(c, say), ms_told = ms, spoke = now_ms();
                }
            }
            LOCK;
            in = heard(l, in);
            UNLOCK;
        }
        np_hang_up(c);
        if (elsewhere == 1 && s_want == 2) { s_yield = 1, s_want = 0; rt_log("online: the account is in use in another game: this one only listened"); }
        if (!s_want || s_acc == 1) continue;
        rt_log("online: the menus' connection fell%s", elsewhere == 2 ? ": this version is not the newest" : elsewhere ? ": the account is in use in another game" : "");
        LOCK;
        snprintf(s_error, sizeof s_error, elsewhere == 2 ? "Your game is out of date.\nUpdate it in the launcher." : elsewhere ? "Your account is open\nin another game." : "The connection was lost.");
        s_state = -1;
        UNLOCK;
        for (int i = 0; i < (elsewhere ? 300 : 20) && s_want && s_acc != 1; i++) plat_sleep_us(100000);
    }
    return NULL;
}

static void ses_start(void);
void ses_on(int on) {
    if (on == 1) s_yield = 0;
    if (on == 2 && s_yield) on = 0;
    s_want = on;
    if (on) ses_start();
}
void ses_enter(int make, const char *name, const char *password) {
    LOCK;
    snprintf(s_acc_name, sizeof s_acc_name, "%s", name), snprintf(s_acc_pass, sizeof s_acc_pass, "%s", password);
    s_acc_make = make, s_acc = 1;
    UNLOCK;
    ses_start();
}
int ses_account(char *text, int max) {
    LOCK;
    int was = s_acc;
    if (was == 2 || was < 0) { snprintf(text, (size_t)max, "%s", s_acc_err); s_acc = 0; }
    UNLOCK;
    return was;
}
static void ses_start(void) {
    if (s_started) return;
    s_started = 1;
    np_local_addr();                         /* (the network started) */
    pthread_t t;
    pthread_create(&t, NULL, ses_thread, NULL);
    pthread_detach(t);
}
int ses_state(void) { return s_want ? s_state : 0; }
const char *ses_error(void) { return s_error; }
uint32_t ses_links(void) { return s_links; }
void ses_ask(const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    LOCK;
    if (s_ask_in - s_ask_out < ASKS) vsnprintf(s_ask[s_ask_in++ % ASKS], sizeof s_ask[0], fmt, ap);
    UNLOCK;
    va_end(ap);
}
const SesBlock *ses_block(int which) {
    LOCK;
    if (s_mine[which].serial != s_have[which].serial) s_mine[which] = s_have[which];
    UNLOCK;
    return &s_mine[which];
}
uint32_t ses_copy(int which, SesBlock *to) {
    LOCK;
    if (to->serial != s_have[which].serial) *to = s_have[which];
    UNLOCK;
    return to->serial;
}
int ses_said_ui(char *out, int max) {
    LOCK;
    if (s_ui_in - s_ui_out > SAIDS) s_ui_out = s_ui_in - SAIDS;
    int ok = s_ui_out != s_ui_in;
    if (ok) snprintf(out, (size_t)max, "%s", s_said_ui[s_ui_out++ % SAIDS]);
    UNLOCK;
    return ok;
}
void ses_forget(int which) {
    LOCK;
    memset(&s_have[which], 0, sizeof s_have[which]);
    memset(&s_mine[which], 0, sizeof s_mine[which]);
    UNLOCK;
}
int ses_said(char *out, int max) {
    LOCK;
    if (s_said_in - s_said_out > SAIDS) s_said_out = s_said_in - SAIDS;
    int ok = s_said_out != s_said_in;
    if (ok) snprintf(out, (size_t)max, "%s", s_said[s_said_out++ % SAIDS]);
    UNLOCK;
    return ok;
}
int ses_match(char mid[12], char token[20]) {
    LOCK;
    int ok = s_mid[0] != 0;
    strcpy(mid, s_mid), strcpy(token, s_token);
    s_mid[0] = 0;
    UNLOCK;
    return ok;
}
int ses_call(char *out, int max) {
    LOCK;
    int ok = s_inv_in != s_inv_out;
    if (ok) snprintf(out, (size_t)max, "%s", s_inv[s_inv_out++ & 3]);
    UNLOCK;
    return ok;
}
int ses_chat(int back, char *out, int max) {
    LOCK;
    int ok = back >= 0 && back < CHATS && (uint32_t)back < s_chats;
    if (ok) snprintf(out, (size_t)max, "%s", s_chat[(s_chats - 1u - (uint32_t)back) % CHATS]);
    UNLOCK;
    return ok;
}
uint32_t ses_chats(void) { return s_chats; }

/* ---- typing ---- */
volatile int g_ses_typing, g_ses_show_ping;
static char s_typed[64];
static volatile uint32_t s_typed_in, s_typed_out;
void ses_type(const char *p) {
    static const char base[] = "AAAAAAACEEEEIIIIDNOOOOOxOUUUUYTsaaaaaaaceeeeiiiidnooooo/ouuuuyty";   /* (U+00C0 on, without accents) */
    for (; *p; p++) {
        uint8_t ch = (uint8_t)*p;
        if (ch == 0xc3 && p[1]) ch = (uint8_t)base[(uint8_t)*++p & 63];
        else if (ch >= 128) continue;
        if (s_typed_in - s_typed_out < sizeof s_typed) { s_typed[s_typed_in % sizeof s_typed] = (char)ch; s_typed_in++; }
    }
}
int ses_typed(void) { return s_typed_out == s_typed_in ? 0 : s_typed[s_typed_out++ % sizeof s_typed]; }

int ses_hud(char *out, int max) {
    if (!netplay_active()) return 0;
    int away = np_away(), n = np_watchers(), at = 0;
    static uint32_t from;
    out[0] = 0;
    if (away < 0) snprintf(out, (size_t)max, tr("RECONNECTING...  %d"), -away);
    else if (away > 0) snprintf(out, (size_t)max, tr("%s LOST THE CONNECTION.  WAITING  %d"), np_peer(), away);
    else if (np_watching()) {
        if (!np_in_fight()) from = np_step();
        uint32_t s = (np_step() - from) / 60u;
        if (np_replaying()) snprintf(out, (size_t)max, tr("%s   %s VS %s   %u:%02u   R1: FASTER   HOLD START TO LEAVE"), np_replay_fast() ? "REPLAY >>" : "REPLAY", np_player(0), np_player(1), s / 60u, s % 60u), at = (int)strlen(out), snprintf(out + at, (size_t)(max - at), "   %s", tr("L1: COMMANDS"));
        else snprintf(out, (size_t)max, tr("%s VS %s   %u:%02u   %d WATCHING   HOLD START TO LEAVE"), np_player(0), np_player(1), s / 60u, s % 60u, n);
    } else if (np_giving_up()) snprintf(out, (size_t)max, tr("KEEP HOLDING TO LEAVE THE FIGHT: YOU LOSE IT  %d"), np_giving_up());
    else {
        if (g_ses_show_ping && np_ping_ms() >= 0) at = snprintf(out, (size_t)max, "%d MS", np_ping_ms());
        if (np_slow_rival()) at += snprintf(out + at, (size_t)(max - at), "%s%s", at ? "   " : "", tr("YOUR RIVAL'S GAME IS RUNNING SLOW"));
        int won[2]; const int need = np_score(won);
        if (need > 1) at += snprintf(out + at, (size_t)(max - at), "%s%d X %d", at ? "   " : "", won[0], won[1]);
        if (n > 0) snprintf(out + at, (size_t)(max - at), tr(("%s%d WATCHING")), at ? "   " : "", n);
    }
    return out[0] != 0;
}
