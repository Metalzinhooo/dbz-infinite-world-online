/*
 * ONLINE in the game's own main menu.
 *
 * The main menu (its context: the word at gp-0x7170) is three tasks: 0x2c58a0 reads the pads and moves the cursor,
 * 0x2c5800 advances the menu's 2D scene (0x1b1a00: every sprite queued with its depth) and draws the queue, sorted
 * (0x1b8210). Both are wrapped here (thor/prepare_game.py ONLINE_WRAPPED), as is 0x2c64f0, which makes the context:
 *
 *  - between the queueing and the drawing, the scene's sprites are laid out again: the six rows closer together, the
 *    panel longer, and one more row under the last, with a picture of our own (online_text.c) in a texture pack of the
 *    game's format. The game sorts, uploads and draws them all: no second renderer, nothing on top of the picture;
 *  - the cursor goes to the seventh row too, and there Cross opens the ONLINE pages, drawn by the same sprites: the
 *    same panel, highlight, title, robot and sounds. The six rows of the game do what they did.
 *
 * The scene's pictures (the pack at context+0x18): 0 the rows' words, 1 the title, 3 the panel's frame, 6 its fill,
 * 12 the highlight, 20 "? ? ? ? ?"; the help line is in the pack at context+0x20.
 */
#include "game.h"
#ifdef IW_ONLINE_MENU
#include <stdarg.h>
#include <stdio.h>
#include <time.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "rt.h"
#include "target.h"
#include "netplay.h"
#include "replay.h"
#include "netses.h"
#include "online_text.h"
#include "online_gfx.h"
#include "lang.h"
#include "ui.h"

void __real_F_002debd0(CPU *restrict c, uint8_t *restrict m);
void F_002ad920(CPU *restrict c, uint8_t *restrict m);   /* the next screen (its number, its argument) */
void F_002ad840(CPU *restrict c, uint8_t *restrict m);      /* the fade out to it */

FN(__real_F_002c58a0);   /* the menu's pads */
FN(__real_F_002c64f0);   /* makes the menu's context */
FN(F_001b1a00);          /* the 2D scene goes on a step, its sprites queued */
FN(F_001b8210);          /* the sprite queue sorted and drawn */
FN(F_00134e50);          /* the game's heap: (size, 0, 0, 0); what a screen takes is given back with the screen */

#define CTX GPA(0x7170u)
#define C_PACK 0x18u
#define C_HELP 0x20u
#define C_ROW 0x24u
#define QUEUE GPA(0x7424u)
#define QUEUED GPA(0x7428u)
/* the pads, as the menu reads them: pressed now, and pressed with the repeat of a held direction */
#define PRESSED (rd16(0x4ad6ceu) | rd16(0x4ad78au))
#define REPEAT (rd16(0x4ad6d2u) | rd16(0x4ad732u) | rd16(0x4ad78eu) | rd16(0x4ad7eeu))
enum { B_HELP = 1, B_START = 8, B_UP = 0x10, B_RIGHT = 0x20, B_DOWN = 0x40, B_LEFT = 0x80, B_BACK = 0x1000, B_OK = 0x4000 };

/* ---- what the player set: online.txt in the data folder ---- */
static struct { char name[NP_NAME]; char addr[16], server[64], title[16], region[4]; int port, delay, visible, matches, near_only, ping, direct, loaded; } s_set =
    {"PLAYER", "192.168.0.2", NP_SERVER, "", "", NP_PORT, 3, 1, 0, 0, 1, 1, 0};

static void set_path(char *p, size_t n) { snprintf(p, n, "%s/online.txt", plat_data_dir()); }
static void set_use(void) {
    np_name(s_set.name);
    np_delay(s_set.delay);
    np_server(s_set.server);
    np_near(s_set.near_only);
    np_direct(s_set.direct);
    g_ses_show_ping = s_set.ping;
}
static void set_load(void) {
    if (s_set.loaded) return;
    s_set.loaded = 1;
    char p[300], k[16], v[64], line[96];
    set_path(p, sizeof p);
    FILE *f = fopen(p, "r");
    while (f && fgets(line, sizeof line, f)) {
        if (!strncmp(line, "server=", 7)) s_set.server[0] = 0;        /* (empty: none) */
        if (sscanf(line, "%15[^=]=%63[^\r\n]", k, v) != 2) continue;
        if (!strcmp(k, "name")) snprintf(s_set.name, sizeof s_set.name, "%.11s", v);
        else if (!strcmp(k, "address")) snprintf(s_set.addr, sizeof s_set.addr, "%.15s", v);
        else if (!strcmp(k, "server")) snprintf(s_set.server, sizeof s_set.server, "%s", v);
        else if (!strcmp(k, "room")) snprintf(s_set.title, sizeof s_set.title, "%.15s", v);
        else if (!strcmp(k, "region")) snprintf(s_set.region, sizeof s_set.region, "%.2s", v);
        else if (!strcmp(k, "port")) s_set.port = atoi(v);
        else if (!strcmp(k, "delay")) s_set.delay = atoi(v);
        else if (!strcmp(k, "visible")) s_set.visible = atoi(v) != 0;
        else if (!strcmp(k, "matches")) s_set.matches = atoi(v);
        else if (!strcmp(k, "near")) s_set.near_only = atoi(v) != 0;
        else if (!strcmp(k, "ping")) s_set.ping = atoi(v) != 0;
        else if (!strcmp(k, "direct")) s_set.direct = atoi(v) != 0;
    }
    if (f) fclose(f);
    if (s_set.port < 1024 || s_set.port > 65535) s_set.port = NP_PORT;
    if (s_set.delay < 1 || s_set.delay > 8) s_set.delay = 3;
    if (!s_set.title[0]) snprintf(s_set.title, sizeof s_set.title, "%.10s ROOM", s_set.name);
    set_use();
}
void online_settings(void) { set_load(); }      /* (ux.c) online.txt read, before the main menu: who plays */
static void set_save(void) {
    char p[300];
    set_path(p, sizeof p);
    FILE *f = fopen(p, "w");
    if (!f) { rt_log("online: %s could not be written", p); return; }
    fprintf(f, "name=%s\naddress=%s\nport=%d\ndelay=%d\nvisible=%d\nmatches=%d\nroom=%s\nnear=%d\nping=%d\ndirect=%d\nregion=%s\nserver=%s\n", s_set.name, s_set.addr, s_set.port,
            s_set.delay, s_set.visible, s_set.matches, s_set.title, s_set.near_only, s_set.ping, s_set.direct, s_set.region, s_set.server);
    fclose(f);
    set_use();
}

/* ---- names ---- */
static const char *const k_rank[13] = {
    "RECRUTA DA TERRA", "DISC\xCD" "PULO DO MESTRE KAME", "GUERREIRO Z", "ELITE SAIYAJIN", "SUPER SAIYAJIN", "SUPER SAIYAJIN 2", "SUPER SAIYAJIN 3",
    "SUPER SAIYAJIN GOD", "SUPER SAIYAJIN BLUE", "INSTINTO SUPERIOR", "DEUS DA DESTRUI\xC7\xC3O", "ANJO", "LEND\xC1RIO GUERREIRO"};
static const char *rank_name(int k) { return k >= 0 && k < 13 ? k_rank[k] : tr("UNRANKED"); }
/* III, II, I; from GOD on, stars */
static const char *rank_level(int k, int l) {
    static const char *const roman[3] = {"III", "II", "I"}, *const stars[3] = {"\x01", "\x01 \x01", "\x01 \x01 \x01"};
    return k < 0 || l < 0 || l > 2 ? "" : k >= 7 ? stars[l] : roman[l];
}
static const char *const k_region[7] = {"--", "SA", "NA", "EU", "AF", "AS", "OC"};
static const char *const k_region_name[7] = {"WORLD", "S. AMERICA", "N. AMERICA", "EUROPE", "AFRICA", "ASIA", "OCEANIA"};
static int region_of(const char *r) { for (int i = 1; i < 7; i++) if (!strcmp(r, k_region[i])) return i; return 0; }
/* the fighters, in the order of the game's faces (thor/panel.h) */
static const char *const k_fighter[] = {"GOKU", "GOKU (GT)", "KID GOHAN", "TEEN GOHAN", "GOHAN", "GT. SAIYAMAN", "GOTEN", "VEGETA", "VEGETA (GT)", "TRUNKS",
    "KID TRUNKS", "KRILLIN", "PICCOLO", "TIEN", "YAMCHA", "HERCULE", "VIDEL", "GT. SAIYAMAN 2", "PAN", "RADITZ",
    "NAPPA", "CAPTAIN GINYU", "RECOOME", "FRIEZA", "ANDROID 16", "ANDROID 17", "ANDROID 18", "DR. GERO", "CELL", "MAJIN BUU",
    "SUPER BUU", "KID BUU", "DABURA", "COOLER", "BARDOCK", "BROLY", "SYN SHENRON", "SAIBAMEN", "SUPER BABY 2", "SUPER 17",
    "JANEMBA", "PIKKON"};
static const char *fighter(int id) { return id >= 0 && id < (int)(sizeof k_fighter / sizeof *k_fighter) ? k_fighter[id] : "-"; }
/* what the port's own screens (ui.c) take from here */
const char *om_fighter(int id) { return fighter(id); }
const char *om_region(int i) { return i > 0 && i < 7 ? k_region_name[i] : "Not set"; }
const char *om_rank(int k, int level) {
    static char t[4][48];
    static int at;
    char *o = t[at = (at + 1) & 3];
    if (k >= 7) snprintf(o, sizeof t[0], "%s %d", rank_name(k), level + 1);       /* (its stars, in a font that has none) */
    else snprintf(o, sizeof t[0], "%s %s", rank_name(k), rank_level(k, level));
    return o;
}
static int cycle(int v, int by, int from, int to) { v += by; return v < from ? to : v > to ? from : v; }
static void again(int which);
int om_setting(int which, int by) {
    set_load();
    int *v = which == 0 ? &s_set.near_only : which == 1 ? &s_set.ping : which == 2 ? &s_set.direct : which == 3 ? &s_set.delay : &s_set.port;
    if (which == 5) {
        if (by) { snprintf(s_set.region, sizeof s_set.region, "%s", k_region[cycle(region_of(s_set.region), by, 1, 6)]); set_save(); ses_ask("REGION %s", s_set.region); again(SES_PROF); }
        return region_of(s_set.region);
    }
    if (by) { *v = which < 3 ? !*v : which == 3 ? cycle(*v, by, 1, 8) : cycle(*v, by, 1024, 65535); set_save(); }
    return *v;
}
static const char *span(int s) {        /* a time, short */
    static char t[4][16];
    static int k;
    char *o = t[k = (k + 1) & 3];
    if (s >= 172800) snprintf(o, 16, tr("%d DAYS"), s / 86400);
    else if (s >= 7200) snprintf(o, 16, tr("%d HOURS"), s / 3600);
    else if (s >= 600) snprintf(o, 16, "%d MIN", s / 60);
    else snprintf(o, 16, "%d:%02d", s / 60, s % 60);
    return o;
}

/* ---- the pages ---- */
enum { ROWS = 7, ONLINE_ROW = 6, OPTIONS_ROW = 4, ALL_ROWS = 110, SIDE = 12 };
enum { PG_NONE, PG_ONLINE, PG_FIND, PG_ROOM, PG_WAIT, PG_JOIN, PG_ADDR, PG_PASS, PG_PROFILE, PG_HISTORY, PG_SEASONS, PG_FRIENDS, PG_PLAYER,
       PG_RESULT, PG_LOBBIES, PG_LMAKE, PG_LOBBY, PG_STATION, PG_PEOPLE, PG_CHALS, PG_CHAL, PG_CHAT, PG_WATCH,
       PG_LOGIN, PG_SIGN, PG_NEWPASS, PG_REPLAYS, PG_REPLAY, PG_REPORT };
/* what a row does */
enum { A_NO, A_BACK, A_PAGE, A_RANKED, A_QUICK, A_HOST, A_NET, A_LAN, A_EDIT, A_PUBLIC, A_DELAY, A_PORT, A_REGION, A_CODE, A_ADDR, A_PASS,
       A_CANCEL, A_PLAYER, A_TITLE, A_SHOP, A_CARD, A_LOBBY, A_INVITED, A_LPRIVATE, A_LSIZE, A_LMAKE, A_LLEAVE, A_STATION,
       A_MODE, A_SPRIVATE, A_WINS, A_SIT, A_STAND, A_WATCH, A_CHALLENGE, A_PRIVATE, A_PENDING, A_ACCEPT, A_REFUSE, A_WITHDRAW, A_INVITE, A_FRIEND, A_BLOCK,
       A_SILENCE, A_KICK, A_SAY, A_SIGN, A_ENTER, A_OFFLINE, A_NEWPASS, A_LOGOUT, A_REPLAY, A_RSEE, A_RDEL, A_REPORT };
/* what can be written */
enum { E_NAME, E_ROOM, E_PASS, E_CODE, E_ADDRESS, E_LOBBY, E_CHAT, E_USER, E_PW, E_PW2, E_OLD, E_N };
typedef struct { char text[64]; int style, dim, act, arg; const char *help; } Row;
typedef struct { char l[48], r[32]; int tint, emblem; } SideLine;
static struct {
    int page, row, n, top, edit, at;       /* edit: the cursor is inside the row's value, on character at */
    uint32_t since, met, note_until, left;
    char buf[84], note[96], title[24], help[96];
    Row r[ALL_ROWS];
    NpRoom room[NP_ROOMS];
    int rooms;
    SideLine side[SIDE];
    int sides, emblem, level;              /* the side panel's lines; the emblem above them, -1 none */
    float pulse;                           /* the emblem's size over its own */
    int bar;                               /* 0 to 40, -1 none */
} s_ui;
/* these outlive the menu's screen (a match comes between) */
static struct { int page, row, top; } s_stack[12];
static int s_depth, s_after;
static char s_after_note[96];
static char s_pass[12], s_code[12], s_room_pass[12], s_lname[16] = "MY LOBBY", s_player[8], s_room_id[12], s_inv_code[8], s_inv_from[12], s_inv_lobby[16];
static char s_ids[ALL_ROWS][12];           /* (the list on the page: each row's id at the server) */
static int s_lprivate, s_lsize = 16, s_station = 1, s_mode, s_sprivate, s_wins = 5, s_cprivate, s_asked_lobby, s_renamed;
static uint32_t s_links_seen;
/* the account's pages: what is written there (the passwords only until they are sent) */
static char s_user[12], s_pw[28], s_pw2[28], s_old[28];
static int s_gone = -1;                  /* there is no account here: 1, to be looked at again: -1 */
static int s_make, s_entering, s_local, s_sure, s_booted;   /* s_local: playing without an account, on the local network */
static void secrets_wipe(void) { memset(s_pw, 0, sizeof s_pw), memset(s_pw2, 0, sizeof s_pw2), memset(s_old, 0, sizeof s_old); }
static int account_page(int page) { return page == PG_LOGIN || page == PG_SIGN; }

static RpItem s_rep[RP_LIST];
static int s_reps, s_rep_at;
static void note(const char *s) { snprintf(s_ui.note, sizeof s_ui.note, "%s", tr(s)); s_ui.note_until = og_draws + 260u; }
static void show(int page, int row, int top) {
    if ((s_ui.page == PG_FIND) != (page == PG_FIND)) np_browse(page == PG_FIND);
    s_ui.page = page, s_ui.row = row, s_ui.top = top, s_ui.edit = 0, s_ui.since = og_draws, s_ui.left = 0;
    g_ses_typing = 0;
}
static void go(int page) {                 /* (Back comes back to this one) */
    if (s_depth < 12) s_stack[s_depth].page = s_ui.page, s_stack[s_depth].row = s_ui.row, s_stack[s_depth++].top = s_ui.top;
    show(page, 0, 0);
}
static void back(void) {
    if (s_depth) { s_depth--; show(s_stack[s_depth].page, s_stack[s_depth].row, s_stack[s_depth].top); }
    else show(PG_NONE, 0, 0);
}
static int in_stack(int page) { for (int i = 0; i < s_depth; i++) if (s_stack[i].page == page) return 1; return s_ui.page == page; }
static void back_to(int page) { while (s_ui.page != page && s_depth) back(); if (s_ui.page != page) show(page, 0, 0); }

/* asks the server for a block: when the page first wants it, every so many pictures, and after a new connection */
static struct { char cmd[64]; uint32_t at, links; } s_want[SES_N];
static const SesBlock *want(int which, uint32_t every, const char *fmt, ...) {
    char cmd[64];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(cmd, sizeof cmd, fmt, ap);
    va_end(ap);
    if (ses_state() == 2) {
        int other = strcmp(cmd, s_want[which].cmd) != 0;
        if (other) ses_forget(which);
        if (other || s_want[which].links != ses_links() || (every && og_draws - s_want[which].at > every)) {
            ses_ask("%s", cmd);
            snprintf(s_want[which].cmd, sizeof s_want[which].cmd, "%s", cmd);
            s_want[which].at = og_draws, s_want[which].links = ses_links();
        }
    }
    return ses_block(which);
}
static void again(int which) { s_want[which].links = 0; }

/* the lobby, as the server last told it */
static const SesBlock *lobby(void) { return ses_block(SES_LOBBY); }
static int in_lobby(void) { return lobby()->head[0] != 0; }
static const char *lobby_line(char kind, int i) {
    const SesBlock *b = lobby();
    for (int k = 0; k < b->n; k++) if (b->line[k][0] == kind && b->line[k][1] == ' ' && i-- == 0) return b->line[k] + 2;
    return NULL;
}
static const char *lobby_player(const char *id) {
    const char *l;
    for (int i = 0; (l = lobby_line('U', i)); i++) if (!strncmp(l, id, strlen(id)) && l[strlen(id)] == '|') return l;
    return NULL;
}
static int lobby_count(char kind) { int n = 0; while (lobby_line(kind, n)) n++; return n; }
static const char *my_id(void) { static char id[8]; const SesBlock *b = ses_block(SES_PROF); if (!id[0] && !strcmp(s_want[SES_PROF].cmd, "PROF")) ses_field(b->head, 0, id, sizeof id); return id; }

/* the address as it is edited: four groups of three digits */
static void addr_wide(const char *a, char out[20]) {
    unsigned b[4] = {0};
    sscanf(a, "%u.%u.%u.%u", &b[0], &b[1], &b[2], &b[3]);
    snprintf(out, 20, "%03u.%03u.%03u.%03u", b[0] & 255, b[1] & 255, b[2] & 255, b[3] & 255);
}
static void addr_narrow(const char *w, char out[16]) {
    unsigned b[4] = {0};
    sscanf(w, "%u.%u.%u.%u", &b[0], &b[1], &b[2], &b[3]);
    for (int i = 0; i < 4; i++) if (b[i] > 255) b[i] = 255;
    snprintf(out, 16, "%u.%u.%u.%u", b[0], b[1], b[2], b[3]);
}

/* ---- what a page shows ---- */
static Row *row(int style, int act, int arg, const char *help, const char *fmt, ...) {
    Row *r = &s_ui.r[s_ui.n < ALL_ROWS ? s_ui.n++ : ALL_ROWS - 1];
    va_list ap;
    fmt = tr(fmt);
    va_start(ap, fmt);
    vsnprintf(r->text, sizeof r->text, fmt, ap);
    va_end(ap);
    r->style = style, r->dim = act == A_NO, r->act = act, r->arg = arg, r->help = help;
    return r;
}
enum { T_WHITE, T_GOLD, T_GREY, T_GREEN, T_RED, T_BLUE };
static SideLine *side(int tint, const char *right, const char *fmt, ...) {
    SideLine *l = &s_ui.side[s_ui.sides < SIDE ? s_ui.sides++ : SIDE - 1];
    va_list ap;
    fmt = tr(fmt);
    va_start(ap, fmt);
    vsnprintf(l->l, sizeof l->l, fmt, ap);
    va_end(ap);
    snprintf(l->r, sizeof l->r, "%s", right ? right : "");
    l->tint = tint, l->emblem = -1;
    return l;
}
static const char *num(const char *fmt, ...) {
    static char t[8][32];
    static int k;
    char *o = t[k = (k + 1) & 7];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(o, 32, tr(fmt), ap);
    va_end(ap);
    return o;
}
#define HELP(f, ...) snprintf(s_ui.help, sizeof s_ui.help, tr(f), ##__VA_ARGS__)
#define TITLE(f, ...) snprintf(s_ui.title, sizeof s_ui.title, tr(f), ##__VA_ARGS__)
#define BACK_ROW row(OT_MENU, A_BACK, 0, "Let's go back.", "BACK")
#define DOTS (int)(og_draws / 20u % 4u), "..."

#define K_PASS " abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-._!?,:;'\"/\\+()[]{}<>=%*#@$&^~`"
static const struct { int max; const char *set; } k_edit[E_N] = {
    [E_NAME] = {11, " ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-._!"}, [E_ROOM] = {15, " ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-._!"},
    [E_PASS] = {8, " ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789"}, [E_CODE] = {8, " ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789"}, [E_ADDRESS] = {15, "0123456789"},
    [E_LOBBY] = {15, " ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-._!"},
    [E_CHAT] = {80, " ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-._!?,:'/+()=%*#"}, [E_USER] = {11, " ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-._!"},
    [E_PW] = {24, K_PASS}, [E_PW2] = {24, K_PASS}, [E_OLD] = {24, K_PASS}};
static int secret(int e) { return e == E_PW || e == E_PW2 || e == E_OLD; }
static char *edit_value(int e) {
    return e == E_NAME ? s_set.name : e == E_ROOM ? s_set.title : e == E_PASS ? (s_ui.page == PG_PASS ? s_room_pass : s_pass) : e == E_CODE ? s_code : e == E_LOBBY ? s_lname : e == E_USER ? s_user : e == E_PW ? s_pw : e == E_PW2 ? s_pw2 : e == E_OLD ? s_old : e == E_ADDRESS ? s_set.addr : "";
}
/* a row whose value can be written; the character under the cursor blinks */
static void edit_row(int e, const char *label, const char *none, const char *help) {
    char t[84], a[20];
    const char *v = edit_value(e);
    if (e == E_ADDRESS) { addr_wide(v, a); v = a; }
    int here = s_ui.edit && s_ui.row == s_ui.n;
    if (here) {
        int fits = secret(e) ? 10 : 22, from = s_ui.at > fits - 4 ? s_ui.at - (fits - 4) : 0;         /* (a long one: the part being written) */
        snprintf(t, sizeof t, "%s", s_ui.buf);
        if (secret(e)) {                     /* (only the character being chosen is seen) */
            static const char *say;
            char ch = t[s_ui.at];
            for (int i = 0; t[i]; i++) if (i != s_ui.at && t[i] != ' ') t[i] = '*';
            say = (ch >= 'a' && ch <= 'z' ? "A small letter.\nCapitals are others!" : ch >= 'A' && ch <= 'Z' ? "A CAPITAL letter." : "Write it on the keyboard,\nor use the arrows.");
            help = say;
        }
        if ((og_draws / 12u) & 1) t[s_ui.at] = '_';
        memmove(t, t + from, strlen(t + from) + 1);
        t[fits] = 0;
        for (int n = (int)strlen(t); n > 0 && t[n - 1] == ' ';) t[--n] = 0;
        v = t;
    } else if (!*v) v = tr(none);
    else if (secret(e)) { snprintf(t, sizeof t, "%.*s", (int)strlen(v), "**********"); v = t; }
    row(OT_SMALL, A_EDIT, e, here && !secret(e) ? "Write it on the keyboard,\nor use the arrows." : help, "%s%s%s", tr(label), *label ? "  " : "", v);
}

/* a player's card in the side panel, from PROF */
static void card(const SesBlock *b, int full) {
    char name[16], title[24], reg[4];
    if (s_local) {
        side(T_GOLD, NULL, "NO ACCOUNT");
        side(T_WHITE, NULL, "ROOMS OF YOUR OWN NETWORK");
        side(T_WHITE, NULL, "ONLY.");
        return;
    }
    if (!b->head[0]) {
        side(T_GREY, NULL, ses_state() < 0 ? "OFFLINE" : "LOADING%.*s", DOTS);
        if (ses_state() < 0) {
            char e[96];
            snprintf(e, sizeof e, "%s", tr(ses_error()));
            char *two = strchr(e, '\n');
            if (two) *two++ = 0;
            side(T_RED, NULL, "%s", e);
            if (two) side(T_RED, NULL, "%s", two);
        }
        return;
    }
    const char *h = b->head;
    ses_field(h, 1, name, sizeof name), ses_field(h, 2, title, sizeof title), ses_field(h, 3, reg, sizeof reg);
    int k = ses_int(h, 4), l = ses_int(h, 5), rp = ses_int(h, 6), w = ses_int(h, 13), lo = ses_int(h, 14), d = ses_int(h, 15), games = ses_int(h, 18), need = ses_int(h, 19);
    side(T_GOLD, k_region[region_of(reg)], "%s", name);
    if (title[0]) side(T_BLUE, NULL, "%s", title);
    s_ui.emblem = k;
    if (k >= 0) {
        int lo_rp = ses_int(h, 7), nx = ses_int(h, 8);
        side(T_WHITE, rank_level(k, l), "%s", rank_name(k));
        side(T_WHITE, nx > 0 ? num("%d RP", nx) : tr("TOP"), "%d RP", rp);
        s_ui.bar = nx > lo_rp ? (rp - lo_rp) * 40 / (nx - lo_rp) : 40;
    } else side(T_GREY, num("%d/%d", games, need), "PLACEMENT FIGHTS");
    side(T_WHITE, num("%d W  %d L", w, lo), "SEASON %d", ses_int(h, 26));
    if (ses_int(h, 28) > 0) side(T_GOLD, num("%d", ses_int(h, 28)), "ZENI");
    if (!full) return;
    side(T_WHITE, w + lo + d ? num("%d%%", w * 100 / (w + lo + d)) : "-", "WIN RATE");
    if (ses_int(h, 11) > 0) side(T_WHITE, num("%d", ses_int(h, 11)), "WORLD POSITION");
    if (ses_int(h, 9) >= 0) side(T_WHITE, NULL, "BEST  %s %s", rank_name(ses_int(h, 9)), rank_level(ses_int(h, 9), ses_int(h, 10)));
    side(T_WHITE, num("%d", ses_int(h, 17)), "BEST STREAK");
    side(T_GREY, num("%d W  %d L", ses_int(h, 20), ses_int(h, 21)), "CASUAL");
}

static void replay_side(const RpHead *h) {
    char t[32] = "";
    time_t w = (time_t)h->when;
    struct tm *l = localtime(&w);
    if (l) strftime(t, sizeof t, "%d/%m/%Y  %H:%M", l);
    side(T_GOLD, span((int)(h->steps / 60u)), h->flags & 2 ? "RANKED" : h->by_server ? "CASUAL" : "LOCAL NETWORK");
    for (int i = 0; i < 2; i++) side(h->wins[i] > h->wins[!i] ? T_GREEN : T_WHITE, fighter(h->chars[i]), "%s", h->names[i]);
    side(T_WHITE, num("%d - %d", h->wins[0], h->wins[1]), "RESULT");
    side(T_GREY, NULL, "%s", t);
    if (h->version != rp_version()) side(T_RED, NULL, "FROM ANOTHER VERSION");
}

static void station_side(const char *s) {
    static const char *const st[4] = {"FREE", "WAITING", "FIGHTING", "GET READY"};
    char a[12], b[12], last[64], mid[12];
    int mode, state = ses_int(s, 3), c0 = ses_int(s, 12), c1 = ses_int(s, 13);
    ses_field(s, 1, a, sizeof a), mode = a[0] == 'K';
    ses_field(s, 4, a, sizeof a), ses_field(s, 5, b, sizeof b), ses_field(s, 14, last, sizeof last), ses_field(s, 8, mid, sizeof mid);
    side(T_GOLD, state >= 0 && state < 4 ? tr(st[state]) : "", "STATION %d", ses_int(s, 0));
    side(T_WHITE, ses_int(s, 2) ? tr("PRIVATE") : "", "%s", tr(mode ? "KING OF THE HILL" : "DUEL"));
    if (a[0]) side(T_WHITE, c0 >= 0 && state == 2 ? fighter(c0) : "", "%s", a);
    if (b[0]) side(T_WHITE, c1 >= 0 && state == 2 ? fighter(c1) : "", "%s", b);
    if (state == 2) side(T_GREEN, num("%d WATCHING", ses_int(s, 6)), "TIME %s", span(ses_int(s, 7)));
    if (mode) side(T_WHITE, num("%d IN LINE", ses_int(s, 10)), "STREAK %d", ses_int(s, 9));
    if (last[0]) side(T_GREY, NULL, "%s", last);
}

/* the chat's last lines, cut to the panel, from the bottom up */
static void chat_side(int lines) {
    char l[128], name[12], text[100], cut[40][40];
    int n = 0, tint[40];
    if (lines > SIDE - s_ui.sides) lines = SIDE - s_ui.sides;
    for (int i = 0; n < lines && ses_chat(i, l, sizeof l); i++) {
        ses_field(l, 2, name, sizeof name), ses_field(l, 3, text, sizeof text);
        char whole[128];
        int len = snprintf(whole, sizeof whole, "%s: %s", name, text), parts = (len + 31) / 32;
        char id[8];
        ses_field(l, 1, id, sizeof id);
        for (int k = parts - 1; k >= 0 && n < 40; k--) { snprintf(cut[n], sizeof cut[n], "%.32s", whole + 32 * k); tint[n++] = !strcmp(id, my_id()) ? T_GOLD : T_WHITE; }
    }
    if (!n) side(T_GREY, NULL, "NOBODY SAID ANYTHING YET.");
    for (int i = (n < lines ? n : lines) - 1; i >= 0; i--) side(tint[i], NULL, "%s", cut[i]);
}

static void rooms_page(void) {
    const SesBlock *b = want(SES_ROOMS, 180, "ROOMS");
    char f[4][16];
    int had = s_ui.n;
    s_ui.rooms = np_rooms(s_ui.room, NP_ROOMS);
    for (int i = 0; i < s_ui.rooms; i++) row(OT_SMALL, A_LAN, i, "A room of your own network.", "%s  %s", s_ui.room[i].name, s_ui.room[i].addr);
    for (int i = 0; i < b->n; i++) {
        const char *l = b->line[i] + 2;
        ses_field(l, 0, s_ids[i], sizeof s_ids[i]), ses_field(l, 6, f[0], sizeof f[0]), ses_field(l, 7, f[1], sizeof f[1]);
        int n = ses_int(l, 2), pass = ses_int(l, 1);
        row(OT_SMALL, A_NET, i, pass ? "That one asks for\na password." : n > 1 ? "They are fighting already." : "Fight whoever is there!", "%s", f[1]);
        if (s_ui.row == s_ui.n - 1) {
            ses_field(l, 5, f[2], sizeof f[2]);
            side(T_GOLD, n > 1 ? tr("FULL") : tr("OPEN"), "%s", f[1]);
            side(T_WHITE, f[0], "HOST");
            side(T_WHITE, num("%d/%d", n, ses_int(l, 3)), "PLAYERS");
            if (s_set.ping) side(T_WHITE, num("%d MS", ses_int(l, 4)), "HOST'S PING");
            side(T_WHITE, tr(k_region_name[region_of(f[2])]), "REGION");
            side(T_WHITE, pass ? tr("YES") : tr("NO"), "PASSWORD");
        }
    }
    if (s_ui.n == had) row(OT_SMALL, A_NO, 0, "", "SEARCHING%.*s", DOTS);
}

/* the ranked fight that ended: what it changed */
static void result_page(void) {
    const SesBlock *b = ses_block(SES_LAST);
    char id[12], f[2][16];
    uint32_t t = og_draws - s_ui.since;
    ses_field(b->head, 0, id, sizeof id);
    TITLE("RANKED");
    row(OT_MENU, A_RANKED, 0, "One more!", "FIGHT AGAIN");
    row(OT_MENU, A_CARD, 0, "How is it going?", "PROFILE");
    BACK_ROW;
    if (strcmp(id, np_mid())) {               /* (the server may still be writing it) */
        if (t % 45u == 1 && t < 500u) { again(SES_LAST); want(SES_LAST, 0, "LAST"); }
        side(T_GREY, NULL, t < 500u ? "LOADING%.*s" : "THIS FIGHT DID NOT COUNT.", DOTS);
        if (t >= 500u) side(T_GREY, NULL, "YOUR RP IS THE SAME.");
        s_ui.met = og_draws;
        return;
    }
    t = og_draws - s_ui.met;
    ses_field(b->head, 1, f[0], sizeof f[0]), ses_field(b->head, 13, f[1], sizeof f[1]);
    int d = ses_int(b->head, 2), after = ses_int(b->head, 3), ok = ses_int(b->head, 4), ol = ses_int(b->head, 5), nk = ses_int(b->head, 6), nl = ses_int(b->head, 7);
    int lo = ses_int(b->head, 8), nx = ses_int(b->head, 9), games = ses_int(b->head, 10), need = ses_int(b->head, 11), streak = ses_int(b->head, 14);
    side(f[0][0] == 'W' ? T_GREEN : f[0][0] == 'L' ? T_RED : T_WHITE, num("VS %s", f[1]), f[0][0] == 'W' ? "VICTORY!" : f[0][0] == 'L' ? "DEFEAT" : f[0][0] == 'D' ? "DRAW" : "NO RESULT");
    if (f[0][0] == 'V') { side(T_GREY, NULL, "THE FIGHT WAS CUT SHORT."); side(T_GREY, NULL, "YOUR RP IS THE SAME."); return; }
    if (after < 0) {
        side(T_WHITE, num("%d/%d", games, need), "PLACEMENT FIGHTS");
        s_ui.bar = games * 40 / (need ? need : 1);
        HELP("%d more and you get\nyour first rank!", need - games);
        return;
    }
    if (ok < 0) d = after;                    /* (the first rank: the whole count runs) */
    float go = t < 70 ? 0 : t > 170 ? 1 : (float)(t - 70) / 100.0f;
    int rp = after - d + (int)((float)d * go), up = ok < 0 || nk > ok || (nk == ok && nl > ol), changed = nk != ok || nl != ol, shown = go >= 1 || !changed;
    int k = shown ? nk : ok, l = shown ? nl : ol;
    s_ui.emblem = k;
    if (changed && shown && t < 240) s_ui.pulse = 1.0f + (up ? 0.8f : -0.35f) * (float)(240 - (t < 170 ? 170 : t)) / 70.0f;
    if (changed && t == 171) s_ui.left = up ? 2 : 1;      /* (a sound) */
    side(T_WHITE, rank_level(k, l), "%s", k < 0 ? tr("PLACEMENTS DONE!") : rank_name(k));
    side(T_WHITE, num("%s%d", d >= 0 ? "+" : "", d), "%d RP", rp);
    s_ui.bar = !shown ? (up ? 40 : 0) : nx > lo ? (rp - lo) * 40 / (nx - lo) : 40;
    if (s_ui.bar < 0) s_ui.bar = 0;
    if (shown && nx > 0) side(T_GREY, num("%d RP TO GO", nx - rp), "NEXT LEVEL");
    if (streak > 1) side(T_GOLD, NULL, "%d WINS IN A ROW!", streak);
    if (changed && shown) side(up ? T_GOLD : T_RED, NULL, ok < 0 ? "YOUR FIRST RANK!" : up ? (nk > ok ? "PROMOTION! A NEW RANK!" : "PROMOTION!") : "DEMOTION...");
    if (changed && shown) HELP(up ? "Awesome! You got stronger!\nI knew you could do it!" : "Don't worry about it.\nTrain and come back!");
    else HELP(d >= 0 ? "That was a great fight!" : "You'll get them next time!");
}

static void lobby_page(void) {
    const char *h = lobby()->head, *l;
    char name[16], a[12], b[12];
    ses_field(h, 1, name, sizeof name);
    TITLE("%s", name[0] ? name : "LOBBY");
    int pend = lobby_count('C');
    if (pend) row(OT_SMALL, A_PAGE, PG_CHALS, "Somebody wants\nto fight you!", "CHALLENGES  %d", pend);
    for (int i = 0; (l = lobby_line('S', i)); i++) {
        int n = ses_int(l, 0), st = ses_int(l, 3);
        char mode[4];
        ses_field(l, 1, mode, sizeof mode), ses_field(l, 4, a, sizeof a), ses_field(l, 5, b, sizeof b);
        if (st == 0) row(OT_SMALL, A_STATION, n, "A free station.\nWait there for a rival!", "%d  FREE", n);
        else if (b[0]) row(OT_SMALL, A_STATION, n, st == 2 ? "A fight! You can watch it." : "They're about to start.", "%d  %s X %s", n, a, b);
        else row(OT_SMALL, A_STATION, n, "Somebody waits there.\nGo fight!", "%d  %s%s", n, a, mode[0] == 'K' ? " (1)" : " ...");
        if (s_ui.row == s_ui.n - 1) station_side(l);
    }
    row(OT_MENU, A_PAGE, PG_PEOPLE, "Who is here? Challenge them!", "PLAYERS");
    row(OT_MENU, A_PAGE, PG_CHAT, "Talk to everybody here.", "CHAT");
    if (!pend) row(OT_MENU, A_PAGE, PG_CHALS, "The challenges you sent\nand got.", "CHALLENGES");
    row(OT_MENU, A_PAGE, PG_FRIENDS, "Call your friends here!", "INVITE");
    row(OT_MENU, A_LLEAVE, 0, "Leave this lobby?", "LEAVE");
    if (!s_ui.sides) {
        char code[8];
        ses_field(h, 0, code, sizeof code);
        side(T_GOLD, num("%d/%d", ses_int(h, 3), ses_int(h, 4)), "%s", name);
        side(T_WHITE, code, "%s", ses_int(h, 5) ? "PRIVATE, CODE" : "CODE");
    }
    side(T_WHITE, NULL, " ");
    chat_side(SIDE);
}

static void station_page(void) {
    const char *l = lobby_line('S', s_station - 1);
    char who[12], mode[4];
    TITLE("STATION %d", s_station);
    if (l) {
        int st = ses_int(l, 3), mine = 0;
        const char *me = lobby_player(my_id());
        mine = me && ses_int(me, 4) == 3;
        ses_field(l, 1, mode, sizeof mode), ses_field(l, 4, who, sizeof who);
        station_side(l);
        if (mine) row(OT_MENU, A_STAND, 0, "Give up your place?", "STAND UP");
        else if (st == 0) {
            row(OT_SMALL, A_MODE, 0, s_mode ? "The winner stays until\nsomebody beats them!" : "One fight, and the station\nis free again.", "< %s >", s_mode ? tr("KING OF THE HILL") : tr("DUEL"));
            if (s_mode) row(OT_SMALL, A_WINS, 0, "After this many wins in a row\nthe king leaves too.", "MOST WINS  < %d >", s_wins);
            row(OT_SMALL, A_SPRIVATE, 0, "Private: nobody sits down\nor watches.", "PRIVATE  < %s >", s_sprivate ? tr("YES") : tr("NO"));
            row(OT_MENU, A_SIT, 0, "I'll wait for a rival here!", "SIT DOWN");
        } else if (!ses_int(l, 2)) {
            if (mode[0] == 'K') row(OT_MENU, A_SIT, 0, "Get in line for the king!", "GET IN LINE");
            else if (st == 1) row(OT_MENU, A_SIT, 0, "Let's fight!", "FIGHT %s", who);
        }
        if (st == 2) row(OT_MENU, A_WATCH, 0, ses_int(l, 11) ? "Watch them fight!" : "This one can't be\nwatched now.", "WATCH")->dim = !ses_int(l, 11);
        if (st == 2) ses_field(l, 8, s_ids[0], sizeof s_ids[0]);
        const SesBlock *b = want(SES_THRONES, 900, "THRONES %d", s_station);
        if (b->n) side(T_GOLD, tr("WINS  BEST"), "KINGS OF THIS STATION");
        for (int i = 0; i < b->n && s_ui.sides < SIDE; i++) {
            ses_field(b->line[i] + 2, 0, who, sizeof who);
            side(T_WHITE, num("%d   %d", ses_int(b->line[i] + 2, 1), ses_int(b->line[i] + 2, 2)), "%d  %s", i + 1, who);
        }
    }
    BACK_ROW;
}

static void player_page(void) {
    const SesBlock *b = want(SES_PROF, 1800, "PROF %s", s_player);
    char name[12];
    ses_field(b->head, 1, name, sizeof name);
    TITLE("%s", name[0] ? name : "PLAYER");
    const char *l = in_lobby() ? lobby_player(s_player) : NULL, *me = in_lobby() ? lobby_player(my_id()) : NULL;
    int self = !strcmp(s_player, my_id());
    if (l && !self) {
        int free = ses_int(l, 4) == 0 && me && ses_int(me, 4) == 0;
        row(OT_MENU, A_CHALLENGE, 0, free ? "Fight them!\nThey have to accept." : "Not now:\nsomebody is busy.", "CHALLENGE")->dim = !free;
        row(OT_SMALL, A_PRIVATE, 0, "Private: nobody watches.", "PRIVATE  < %s >", s_cprivate ? tr("YES") : tr("NO"))->dim = !free;
    }
    if (b->head[0] && !self) {
        int f = ses_int(b->head, 24), k = ses_int(b->head, 25);
        if (in_lobby() && !l && ses_int(b->head, 23)) row(OT_MENU, A_INVITE, 0, "Call them to this lobby!", "INVITE");
        row(OT_MENU, A_FRIEND, !f, f ? "Take them off\nyour friends?" : "Keep them in your friends.", f ? "UNFRIEND" : "ADD FRIEND");
        row(OT_MENU, A_BLOCK, !k, k ? "Hear from them again?" : "No chat, no challenges and\nno fights with them.", k ? "UNBLOCK" : "BLOCK");
        row(OT_MENU, A_PAGE, PG_REPORT, "Tell the server's owner\nwhat they did.", "REPORT");
        char owner[8];
        ses_field(lobby()->head, 2, owner, sizeof owner);
        if (l && !strcmp(owner, my_id())) {
            row(OT_MENU, A_SILENCE, 0, "Your lobby, your rules:\nthey stop talking.", ses_int(l, 5) ? "UNMUTE" : "MUTE");
            row(OT_MENU, A_KICK, 0, "Out of your lobby,\nfor good.", "KICK");
        }
    }
    row(OT_MENU, A_PAGE, PG_HISTORY, "Their last fights.", "HISTORY");
    BACK_ROW;
    card(b, 1);
}

static void page_layout(void) {
    char t[24], a[16], b[16];
    s_ui.n = s_ui.sides = 0, s_ui.emblem = s_ui.bar = -1, s_ui.pulse = 1;
    TITLE("ONLINE");
    HELP(" ");
    switch (s_ui.page) {
    case PG_ONLINE:
        row(OT_MENU, A_RANKED, 0, "Win and your rank goes up!\nThe rules are the same.", "RANKED MATCH");
        row(OT_MENU, A_QUICK, 0, "Let's go! I'll take you to the\nfirst opponent I find!", "QUICK MATCH");
        if (s_inv_code[0]) row(OT_SMALL, A_INVITED, 0, "They're calling you!", "JOIN %s", s_inv_from);
        if (in_lobby()) row(OT_MENU, A_PAGE, PG_LOBBY, "Back to your lobby!", "MY LOBBY");
        row(OT_MENU, A_PAGE, PG_FIND, "Rooms: yours, a friend's\nor of anybody waiting!", "ROOMS");
        if (!in_lobby()) row(OT_MENU, A_PAGE, PG_LOBBIES, "Places to meet, talk, fight\nand watch!", "LOBBIES");
        row(OT_MENU, A_SHOP, 0, "Every fight gives you Zeni.\nCome and spend them!", "SHOP")->dim = s_local;
        row(OT_MENU, A_CARD, 0, "You, your friends\nand the ranking!", "PROFILE")->dim = s_local;
        row(OT_MENU, A_BACK, 0, "Back to the main menu.", "BACK");
        card(want(SES_PROF, 1800, "PROF"), 0);
        break;
    case PG_FIND:
        TITLE("ROOMS");
        rooms_page();
        row(OT_MENU, A_PAGE, PG_ROOM, "Open a room and wait\nfor a challenger!", "CREATE ROOM");
        row(OT_MENU, A_PAGE, PG_JOIN, "Got a code from a friend?\nGo right to their room!", "JOIN BY CODE");
        if (!s_local) row(OT_MENU, A_PAGE, PG_WATCH, "See the others fight!", "WATCH");
        row(OT_MENU, A_PAGE, PG_REPLAYS, "Let's see your old fights\nagain!", "REPLAYS");
        BACK_ROW;
        break;
    case PG_ROOM:
        TITLE("CREATE ROOM");
        edit_row(E_ROOM, "", "NAME", "The room's name.\nPress to change it.");
        row(OT_SMALL, A_PUBLIC, 0, s_set.visible ? "Everybody sees it\nin ROOMS." : "Only who has the code\ngets in.", "< %s >", s_set.visible ? tr("PUBLIC") : tr("PRIVATE"));
        edit_row(E_PASS, "PASSWORD", "NONE", "Letters and numbers,\nor none.");
        row(OT_SMALL, A_DELAY, 0, "Steps from button to move.\nThe server adds what it needs.", "DELAY  < %d >", s_set.delay);
        row(OT_MENU, A_HOST, 0, "Open it and wait!", "OPEN");
        BACK_ROW;
        break;
    case PG_WAIT: {
        int st = np_state(), others, secs = np_waited(&others);
        int queue = s_ui.at;                  /* (what was asked: 1 a queue, 2 ranked, 3 watching) */
        TITLE(st == NP_HOSTING && !queue ? "YOUR ROOM" : st == NP_CONNECTED ? "FOUND!" : queue == 1 ? "QUICK MATCH" : queue == 2 ? "RANKED" : "CONNECTING");
        if (st == NP_HOSTING && !queue) {
            side(T_GOLD, s_set.visible ? tr("PUBLIC") : tr("PRIVATE"), "%s", s_set.title);
            side(T_WHITE, np_code()[0] ? np_code() : "...", "CODE FOR FRIENDS");
            side(T_WHITE, s_pass[0] ? s_pass : tr("NONE"), "PASSWORD");
            side(T_GREY, num("%s", np_local_addr()), "ADDRESS");
            side(T_GREY, num("%d", s_set.port), "PORT");
            side(T_WHITE, "1/2", "PLAYERS");
            side(T_WHITE, span(secs), "WAITING");
        } else if (st != NP_CONNECTED && queue && queue < 3) {
            row(OT_SMALL, A_NO, 0, "", "SEARCHING...");
            side(T_GOLD, queue == 2 ? tr("RANKED") : tr("CASUAL"), "SEARCHING%.*s", DOTS);
            side(T_WHITE, span(secs), "WAITING");
            side(T_WHITE, num("%d", others), "IN THE QUEUE");
            side(T_GREY, s_set.near_only ? tr("MINE ONLY") : tr("ANY"), "REGION");
            if (secs > 20) side(T_GREY, NULL, "THE SEARCH IS WIDER NOW.");
        }
        if (st == NP_CONNECTED) {
            if (np_watching()) row(OT_SMALL, A_NO, 0, "", "%s X %s", np_player(0), np_player(1));
            else row(OT_SMALL, A_NO, 0, "", "VS %s", np_peer());
            side(T_GOLD, NULL, np_replaying() ? "REPLAY" : np_watching() ? "YOU ARE WATCHING" : "OPPONENT FOUND!");
            side(T_WHITE, np_watching() ? np_player(1) : np_peer(), "%s", np_watching() ? np_player(0) : s_set.name);
            if (np_is_ranked() && !np_watching()) side(T_WHITE, NULL, "THIS FIGHT COUNTS!");
            if (!np_replaying()) side(T_WHITE, NULL, "TOURNAMENT RULES");
            side(T_WHITE, NULL, "5 HEALTH BARS EACH");
        }
        row(OT_MENU, A_CANCEL, 0, NULL, "CANCEL");
        s_ui.row = s_ui.n - 1;
        if (st == NP_CONNECTED) HELP(np_watching() ? "Let's see this fight!" : "%s is here!\nGet ready!", np_peer());
        else if (st == NP_HOSTING && !queue) HELP("Waiting for a challenger%.*s", DOTS);
        else HELP(queue == 3 ? "Going there%.*s" : "Looking for an opponent%.*s", DOTS);
        break;
    }
    case PG_JOIN:
        TITLE("JOIN ROOM");
        edit_row(E_CODE, "CODE", "-----", "The room's code.\nPress to write it.");
        edit_row(E_PASS, "PASSWORD", "NONE", "Only if the room has one.");
        row(OT_MENU, A_CODE, 0, "Here we go!", "CONNECT")->dim = !s_code[0];
        row(OT_MENU, A_PAGE, PG_ADDR, "Straight to a computer,\nwithout the server.", "BY ADDRESS");
        BACK_ROW;
        break;
    case PG_ADDR:
        TITLE("JOIN ROOM");
        edit_row(E_ADDRESS, "", "", "Your rival's address.\nPress to change it.");
        row(OT_SMALL, A_PORT, 0, "The port of the room.", "PORT  < %d >", s_set.port);
        row(OT_MENU, A_ADDR, 0, "Here we go!", "CONNECT");
        BACK_ROW;
        break;
    case PG_PASS:
        TITLE("PASSWORD");
        edit_row(E_PASS, "PASSWORD", "-----", "The room asks for it.\nPress to write it.");
        row(OT_MENU, A_PASS, 0, "Here we go!", "CONNECT")->dim = !s_room_pass[0];
        BACK_ROW;
        break;
    case PG_PROFILE: {
        const SesBlock *p = want(SES_PROF, 1800, "PROF");
        TITLE("ACCOUNT");
        edit_row(E_NAME, "NAME", "PLAYER", "The name others see.\nIt changes once a day.");
        ses_field(p->head, 3, a, sizeof a);
        row(OT_SMALL, A_REGION, region_of(a), "Where you play from:\nrivals near you come first.", "< %s >", region_of(a) ? tr(k_region_name[region_of(a)]) : tr("REGION?"));
        row(OT_MENU, A_PAGE, PG_SEASONS, "The seasons you fought in,\nand the titles you won!", "SEASONS");
        row(OT_MENU, A_PAGE, PG_NEWPASS, "A new one, and every other\ncomputer is logged out.", "PASSWORD");
        row(OT_MENU, A_LOGOUT, 0, s_sure ? "Sure? Press it again!" : "Leave your account\non this computer.", "LOG OUT");
        if (s_ui.row != s_ui.n - 1) s_sure = 0;
        BACK_ROW;
        card(p, 1);
        break;
    }
    case PG_HISTORY: {
        const SesBlock *p = ses_block(SES_PROF);
        TITLE("HISTORY");
        for (int i = 0; i < p->n; i++) {
            const char *l = p->line[i] + 2;
            char res[4], kind[4], why[16];
            ses_field(l, 0, kind, sizeof kind), ses_field(l, 1, res, sizeof res), ses_field(l, 5, s_ids[i], sizeof s_ids[i]), ses_field(l, 6, a, sizeof a), ses_field(l, 8, why, sizeof why);
            const char *word = res[0] == 'W' ? "WIN" : res[0] == 'L' ? "LOSS" : "DRAW";
            row(OT_SMALL, A_PLAYER, i, "Press to see the player.", "%s  %s", tr(word), a);
            if (s_ui.row != s_ui.n - 1) continue;
            side(res[0] == 'W' ? T_GREEN : res[0] == 'L' ? T_RED : T_WHITE, span(ses_int(l, 7)), "%s", tr(word));
            side(T_WHITE, kind[0] == 'R' ? num("%s%d RP", ses_int(l, 2) >= 0 ? "+" : "", ses_int(l, 2)) : "",
                 kind[0] == 'R' ? "RANKED" : kind[0] == 'L' ? "LOBBY DUEL" : kind[0] == 'K' ? "KING OF THE HILL" : kind[0] == 'Q' ? "QUICK MATCH" : "ROOM");
            side(T_WHITE, NULL, "%s", fighter(ses_int(l, 3)));
            side(T_GREY, NULL, "AGAINST");
            side(T_WHITE, a, "%s", fighter(ses_int(l, 4)));
            if (!strcmp(why, "abandono")) side(T_RED, NULL, "SOMEBODY LEFT THE FIGHT.");
        }
        if (!p->n) row(OT_SMALL, A_NO, 0, "", "NO FIGHTS YET");
        BACK_ROW;
        break;
    }
    case PG_SEASONS: {
        const SesBlock *p = want(SES_SEASON, 0, "SEASON");
        TITLE("SEASONS");
        if (p->head[0]) {
            side(T_GOLD, num("%s LEFT", span(ses_int(p->head, 1) > 0 ? ses_int(p->head, 1) : 0)), "SEASON %d", ses_int(p->head, 0));
            side(T_GREY, NULL, "WHEN IT ENDS, YOUR RP");
            side(T_GREY, NULL, "FALLS A PART OF THE WAY.");
        }
        row(OT_SMALL, A_TITLE, -1, "Show no title.", "NO TITLE");
        for (int i = 0; i < p->n; i++) {
            const char *l = p->line[i] + 2;
            if (p->line[i][0] == 'W') row(OT_SMALL, A_TITLE, i, "Press to wear this title.", "%s", l);
            else side(T_WHITE, num("%d RP  #%d", ses_int(l, 2), ses_int(l, 1)), "%d  %s", ses_int(l, 0), rank_name(ses_int(l, 3)));
        }
        BACK_ROW;
        break;
    }
    case PG_FRIENDS: {
        const SesBlock *p = want(SES_FRIENDS, 600, "FRIENDS");
        int call = in_stack(PG_LOBBY);
        TITLE(call ? "INVITE" : "FRIENDS");
        for (int i = 0; i < p->n; i++) {
            const char *l = p->line[i] + 2;
            int on = ses_int(l, 2);
            ses_field(l, 0, s_ids[i], sizeof s_ids[i]), ses_field(l, 1, a, sizeof a);
            row(OT_SMALL, call ? A_INVITE : A_PLAYER, i + call, call ? (on ? "Press to call them!" : "Not online now.") : "Press to see the player.", "%s  %s", a, on ? tr("ONLINE") : "-")->dim = call && !on;
        }
        if (!p->n) row(OT_SMALL, A_NO, 0, "", p->serial ? "NO FRIENDS YET" : "LOADING...");
        BACK_ROW;
        side(T_GREY, NULL, "FIND THEM IN ONLINE,");
        side(T_GREY, NULL, "PROFILE: WRITE THEIR NAME.");
        break;
    }
    case PG_PLAYER: player_page(); break;
    case PG_REPORT: {                        /* (Servidor/avisos.py: REASONS, in this order) */
        static const char *const k_why[] = {"CHEATING", "LEAVING FIGHTS", "INSULTS IN THE CHAT", "OFFENSIVE NAME", "SOMETHING ELSE"};
        TITLE("REPORT");
        for (int i = 0; i < 5; i++) row(OT_MENU, A_REPORT, i, "Your last fight with them\ngoes along.", k_why[i]);
        BACK_ROW;
        side(T_WHITE, NULL, "WHAT DID THEY DO?");
        side(T_GREY, NULL, "ONLY THE SERVER'S OWNER");
        side(T_GREY, NULL, "WILL SEE THIS.");
        break;
    }
    case PG_RESULT: result_page(); break;
    case PG_LOBBIES: {
        const SesBlock *p = want(SES_LOBBIES, 240, "LOBBIES");
        TITLE("LOBBIES");
        if (s_inv_code[0]) row(OT_SMALL, A_INVITED, 0, "They're calling you!", "JOIN %s", s_inv_from);
        for (int i = 0; i < p->n; i++) {
            const char *l = p->line[i] + 2;
            ses_field(l, 0, s_ids[i], sizeof s_ids[i]), ses_field(l, 1, a, sizeof a), ses_field(l, 5, b, sizeof b);
            row(OT_SMALL, A_LOBBY, i, "Press to go in!", "%s  %d/%d", a, ses_int(l, 2), ses_int(l, 3));
            if (s_ui.row != s_ui.n - 1) continue;
            side(T_GOLD, s_ids[i], "%s", a);
            side(T_WHITE, num("%d/%d", ses_int(l, 2), ses_int(l, 3)), "PLAYERS");
            side(T_WHITE, num("%d", ses_int(l, 4)), "FIGHTS NOW");
            side(T_WHITE, tr(k_region_name[region_of(b)]), "REGION");
        }
        edit_row(E_CODE, "CODE", "-----", "A private lobby's code.\nWrite it to go in.");
        row(OT_MENU, A_PAGE, PG_LMAKE, "A lobby of your own!", "CREATE");
        BACK_ROW;
        break;
    }
    case PG_LMAKE:
        TITLE("CREATE LOBBY");
        edit_row(E_LOBBY, "", "NAME", "The lobby's name.\nPress to change it.");
        row(OT_SMALL, A_LPRIVATE, 0, s_lprivate ? "Only who has the code\ngets in." : "Everybody can come in.", "< %s >", s_lprivate ? tr("PRIVATE") : tr("PUBLIC"));
        row(OT_SMALL, A_LSIZE, 0, "How many players fit.", "PLAYERS  < %d >", s_lsize);
        row(OT_MENU, A_LMAKE, 0, "Open it!", "OPEN");
        BACK_ROW;
        break;
    case PG_LOBBY: lobby_page(); break;
    case PG_STATION: station_page(); break;
    case PG_PEOPLE: {
        static const char *const st[5] = {"FREE", "FIGHTING", "WATCHING", "AT A STATION", "AWAY"};
        const char *l;
        TITLE("PLAYERS");
        for (int i = 0; (l = lobby_line('U', i)); i++) {
            int k = ses_int(l, 2), s = ses_int(l, 4);
            ses_field(l, 0, s_ids[i], sizeof s_ids[i]), ses_field(l, 1, a, sizeof a);
            const int ms = ses_int(l, 6);      /* (their ping to the server; 0: an older server or game) */
            if (ms > 0) row(OT_SMALL, A_PLAYER, i, "Press to see the player,\nor to challenge them!", "%s   %d MS", a, ms);
            else row(OT_SMALL, A_PLAYER, i, "Press to see the player,\nor to challenge them!", "%s", a);
            if (s_ui.row != s_ui.n - 1) continue;
            s_ui.emblem = k;
            side(T_GOLD, tr(st[s < 0 || s > 4 ? 0 : s]), "%s", a);
            side(T_WHITE, rank_level(k, ses_int(l, 3)), "%s", rank_name(k));
            if (ses_int(l, 5)) side(T_RED, NULL, "MUTED");
        }
        BACK_ROW;
        break;
    }
    case PG_CHALS: {
        const char *l;
        int n = 0;
        TITLE("CHALLENGES");
        for (int i = 0; (l = lobby_line('C', i)); i++, n++) {
            ses_field(l, 0, s_ids[n], sizeof s_ids[n]), ses_field(l, 1, a, sizeof a);
            row(OT_SMALL, A_PENDING, n, "They want to fight!\nPress to answer.", "%s  %d", a, ses_int(l, 2));
        }
        for (int i = 0; (l = lobby_line('O', i)); i++, n++) {
            ses_field(l, 0, s_ids[n], sizeof s_ids[n]), ses_field(l, 1, a, sizeof a);
            row(OT_SMALL, A_WITHDRAW, n, "Sent by you.\nPress to take it back.", "TO %s  %d", a, ses_int(l, 2));
        }
        if (!n) row(OT_SMALL, A_NO, 0, "", "NONE NOW");
        BACK_ROW;
        break;
    }
    case PG_CHAL: {
        const char *l = lobby_player(s_player);
        ses_field(l ? l : "", 1, a, sizeof a);
        TITLE("CHALLENGE");
        row(OT_MENU, A_ACCEPT, 0, "Let's do it!", "ACCEPT");
        row(OT_MENU, A_REFUSE, 0, "Not now.", "REFUSE");
        BACK_ROW;
        if (!l) break;
        s_ui.emblem = ses_int(l, 2);
        side(T_GOLD, NULL, "%s", a);
        side(T_WHITE, rank_level(ses_int(l, 2), ses_int(l, 3)), "%s", rank_name(ses_int(l, 2)));
        break;
    }
    case PG_CHAT: {
        static const char *const say[] = {"Hi!", "Anybody up for a fight?", "Good fight!", "Wow!", "One more?", "Thanks!", "Bye!"};
        TITLE("CHAT");
        edit_row(E_CHAT, "", "WRITE...", "Press and write.\nEverybody here reads it.");
        for (int i = 0; i < 7; i++) row(OT_SMALL, A_SAY, i, "Press to say it.", "%s", say[i]);
        BACK_ROW;
        chat_side(SIDE);
        break;
    }
    case PG_WATCH: {
        const SesBlock *p = want(SES_MATCHES, 180, "MATCHES");
        TITLE("WATCH");
        for (int i = 0; i < p->n; i++) {
            const char *l = p->line[i] + 2;
            ses_field(l, 0, s_ids[i], sizeof s_ids[i]), ses_field(l, 2, a, sizeof a), ses_field(l, 3, b, sizeof b), ses_field(l, 1, t, sizeof t);
            row(OT_SMALL, A_WATCH, i, "Press to watch them fight!", "%s X %s", a, b);
            if (s_ui.row != s_ui.n - 1) continue;
            side(T_GOLD, span(ses_int(l, 6)), t[0] == 'R' ? "RANKED" : t[0] == 'K' ? "KING OF THE HILL" : t[0] == 'L' ? "LOBBY DUEL" : "CASUAL");
            side(T_WHITE, fighter(ses_int(l, 4)), "%s", a);
            side(T_WHITE, fighter(ses_int(l, 5)), "%s", b);
            side(T_WHITE, num("%d", ses_int(l, 7)), "WATCHING");
            ses_field(l, 8, t, sizeof t);
            if (t[0] != '-') side(T_GREY, NULL, "%s", t);
            if (strchr("R", l[9]) && l[9]) side(T_GREY, NULL, "SHOWN WITH A DELAY.");
        }
        if (!p->n) row(OT_SMALL, A_NO, 0, "", p->serial ? "NO FIGHTS NOW" : "LOADING...");
        BACK_ROW;
        break;
    }
    case PG_REPLAYS:
        TITLE("REPLAYS");
        for (int i = 0; i < s_reps; i++) {
            row(OT_SMALL, A_REPLAY, i, "Press to choose this one!", "%s X %s", s_rep[i].h.names[0], s_rep[i].h.names[1]);
            if (s_ui.row == s_ui.n - 1) replay_side(&s_rep[i].h);
        }
        if (!s_reps) row(OT_SMALL, A_NO, 0, "", "NONE YET"), side(T_WHITE, NULL, "EVERY ONLINE FIGHT YOU"), side(T_WHITE, NULL, "PLAY OR WATCH IS KEPT"), side(T_WHITE, NULL, "HERE.");
        BACK_ROW;
        break;
    case PG_REPLAY: {
        int old = s_rep[s_rep_at].h.version != rp_version();
        TITLE("REPLAY");
        row(OT_MENU, A_RSEE, 0, old ? "This one is from another\nversion of the game." : "R1 goes faster.\nSTART held stops it.", "WATCH")->dim = old;
        row(OT_MENU, A_RDEL, 0, s_sure ? "Sure? Press it again!" : "Throw this one away.", "DELETE");
        if (s_ui.row != s_ui.n - 1) s_sure = 0;
        BACK_ROW;
        replay_side(&s_rep[s_rep_at].h);
        break;
    }
    case PG_LOGIN:
        TITLE("WELCOME!");
        row(OT_MENU, A_SIGN, 0, "You have an account?\nCome on in!", "LOG IN");
        row(OT_MENU, A_SIGN, 1, "New around here? Pick a name\nand a password!", "CREATE ACCOUNT");
        if (s_depth) row(OT_MENU, A_OFFLINE, 1, "No account: only who is on\nyour own network.", "LOCAL NETWORK");
        else row(OT_MENU, A_OFFLINE, 0, "Just the game, by yourself\nor with who is beside you.", "PLAY OFFLINE");
        if (s_depth) BACK_ROW;
        side(T_GOLD, NULL, "YOUR ACCOUNT");
        side(T_WHITE, NULL, "YOUR RANK, YOUR FIGHTS AND");
        side(T_WHITE, NULL, "YOUR FRIENDS STAY WITH IT,");
        side(T_WHITE, NULL, "ON ANY COMPUTER.");
        side(T_GREY, NULL, " ");
        side(T_GREY, NULL, "THEY ARE KEPT BY THE SERVER:");
        side(T_GREY, NULL, "NOTHING IN YOUR SAVE COUNTS.");
        break;
    case PG_SIGN:
        TITLE(s_make ? "NEW ACCOUNT" : "LOG IN");
        edit_row(E_USER, "NAME", "...", s_make ? "The name everybody sees.\nNobody else can have it." : "Your account's name.");
        edit_row(E_PW, "PASSWORD", "...", s_make ? "8 to 24 characters.\nDon't use another site's!" : "Your account's password.");
        if (s_make) edit_row(E_PW2, "AGAIN", "...", "The same password,\nto be sure.");
        row(OT_MENU, s_entering ? A_NO : A_ENTER, 0, s_make ? "All set? Let's go!" : "Let's go!", s_entering ? "WAIT%.*s" : s_make ? "CREATE" : "ENTER", DOTS);
        if (!s_entering) BACK_ROW;
        if (s_make) {
            side(T_GOLD, NULL, "KEEP YOUR PASSWORD SAFE");
            side(T_WHITE, NULL, "THERE IS NO E-MAIL TO GET IT");
            side(T_WHITE, NULL, "BACK: ONLY WHO RUNS THE");
            side(T_WHITE, NULL, "SERVER CAN GIVE A NEW ONE.");
        } else {
            side(T_GOLD, NULL, "THIS COMPUTER REMEMBERS YOU");
            side(T_WHITE, NULL, "YOU ENTER ONCE. TO LEAVE:");
            side(T_WHITE, NULL, "ONLINE, PROFILE, ACCOUNT,");
            side(T_WHITE, NULL, "LOG OUT.");
        }
        break;
    case PG_NEWPASS:
        TITLE("PASSWORD");
        edit_row(E_OLD, "OLD", "...", "The one of now. None, if\nyou never made one.");
        edit_row(E_PW, "NEW", "...", "8 to 24 characters.");
        edit_row(E_PW2, "AGAIN", "...", "The new one again.");
        row(OT_MENU, A_NEWPASS, 0, "Change it!", "CHANGE");
        BACK_ROW;
        break;
    }
    static int empty_page;                   /* (a list that was empty: what comes first is what was waited for) */
    if (empty_page == s_ui.page && !s_ui.r[0].dim && s_ui.row == 1) s_ui.row = 0;
    empty_page = s_ui.r[0].act == A_NO ? s_ui.page : PG_NONE;
    if (s_ui.row >= s_ui.n) s_ui.row = s_ui.n - 1;
    if (s_ui.row < 0) s_ui.row = 0;
    for (int k = 0; k < s_ui.n && s_ui.r[s_ui.row].dim; k++) s_ui.row = (s_ui.row + 1) % s_ui.n;
    if (s_ui.top > s_ui.row) s_ui.top = s_ui.row;
    if (s_ui.top < s_ui.row - (ROWS - 1)) s_ui.top = s_ui.row - (ROWS - 1);
    if (s_ui.top > s_ui.n - ROWS) s_ui.top = s_ui.n - ROWS;
    if (s_ui.top < 0) s_ui.top = 0;
    const char *h = s_ui.r[s_ui.row].help;
    if (h && s_ui.page != PG_RESULT) HELP("%s", tr(h));
    if (s_ui.note[0] && (int32_t)(s_ui.note_until - og_draws) > 0) HELP("%s", s_ui.note);
}

static int row_free(int r) { return r >= 0 && r < s_ui.n && !s_ui.r[r].dim; }
static void move_row(int by) {
    for (int k = 0, r = s_ui.row; k < s_ui.n; k++) {
        r = (r + by + s_ui.n) % s_ui.n;
        if (row_free(r)) { s_ui.row = r; return; }
    }
}

/* ---- writing ---- */
static void edit_begin(int e) {
    const char *v = edit_value(e);
    memset(s_ui.buf, 0, sizeof s_ui.buf);
    if (e == E_ADDRESS) addr_wide(v, s_ui.buf);
    else snprintf(s_ui.buf, sizeof s_ui.buf, "%-*s", k_edit[e].max, v);
    s_ui.at = e == E_ADDRESS ? 0 : (int)strlen(v);
    if (s_ui.at >= k_edit[e].max) s_ui.at = k_edit[e].max - 1;
    s_ui.edit = e + 1;
    while (ses_typed()) {}
    g_ses_typing = 1;
}
static void edit_end(int keep) {
    int e = s_ui.edit - 1, n = (int)strlen(s_ui.buf);
    char *v = edit_value(e), *b = s_ui.buf;
    s_ui.edit = 0, g_ses_typing = 0;
    if (!keep) return;
    if (e == E_ADDRESS) { addr_narrow(b, s_set.addr); set_save(); return; }
    while (n > 0 && b[n - 1] == ' ') b[--n] = 0;
    while (*b == ' ') b++;
    if (e == E_CHAT) { if (*b) ses_ask("CHAT %s", b); return; }
    if (e == E_NAME) {
        if (!*b || !strcmp(b, s_set.name)) return;
        if (ses_state() == 2) { ses_ask("NAME %s", b); s_renamed = 1; }
        snprintf(s_set.name, sizeof s_set.name, "%s", b);
    } else snprintf(v, (size_t)k_edit[e].max + 1, "%s", b);
    if (e == E_NAME || e == E_ROOM) set_save();
    if ((account_page(s_ui.page) || s_ui.page == PG_NEWPASS) && *v) s_ui.row++;      /* (on to the next one) */
    if (e == E_CODE && s_ui.page == PG_LOBBIES && s_code[0]) { ses_ask("LJOIN %s", s_code); s_asked_lobby = 1; }
}
/* a step of it; what to sound */
static int edit_step(uint32_t press, uint32_t rep) {
    int e = s_ui.edit - 1, len = k_edit[e].max, n = (int)strlen(k_edit[e].set), key, snd = 0;
    const char *set = k_edit[e].set;
    while ((key = ses_typed())) {
        if (key == '\n' || key == 27) { edit_end(key == '\n'); return key == '\n' ? SND_OK : SND_BACK; }
        if (key == '\b') {
            if (s_ui.at > 0 && (s_ui.at < len - 1 || s_ui.buf[s_ui.at] == ' ')) s_ui.at--;
            if (e == E_ADDRESS && s_ui.buf[s_ui.at] == '.') s_ui.at--;
            s_ui.buf[s_ui.at] = e == E_ADDRESS ? '0' : ' ';
            snd = SND_MOVE;
            continue;
        }
        if (e != E_CHAT && !secret(e) && key >= 'a' && key <= 'z') key -= 32;
        if (!strchr(set, key)) continue;
        s_ui.buf[s_ui.at] = (char)key;
        if (s_ui.at < len - 1) s_ui.at++;
        if (e == E_ADDRESS && s_ui.buf[s_ui.at] == '.') s_ui.at++;
        snd = SND_MOVE;
    }
    if (press & (B_OK | B_START | B_BACK)) { edit_end(!(press & B_BACK)); return press & B_BACK ? SND_BACK : SND_OK; }
    if (rep & (B_LEFT | B_RIGHT)) {
        int by = rep & B_RIGHT ? 1 : -1;
        do s_ui.at = (s_ui.at + by + len) % len; while (e == E_ADDRESS && s_ui.buf[s_ui.at] == '.');
        return SND_MOVE;
    }
    if (rep & (B_UP | B_DOWN)) {
        const char *p = strchr(set, s_ui.buf[s_ui.at]);
        int k = p && *p ? (int)(p - set) : 0;
        s_ui.buf[s_ui.at] = set[(k + (rep & B_UP ? 1 : n - 1)) % n];
        return SND_MOVE;
    }
    return snd;
}

/* ---- what the rows do ---- */
static void open_wait(int queue) { go(PG_WAIT); s_ui.at = queue; }

static int act(const Row *r, int by) {     /* by: left -1, right 1, pressed 0; what to sound */
    int one = by ? by : 1;
    if (by)                                  /* (the rows with a value) */
        switch (r->act) {
        case A_PUBLIC: case A_DELAY: case A_PORT: case A_REGION:
        case A_LPRIVATE: case A_LSIZE: case A_MODE: case A_SPRIVATE: case A_WINS: case A_PRIVATE: break;
        default: return 0;
        }
    switch (r->act) {
    case A_BACK: back(); return SND_BACK;
    case A_PAGE: if (r->arg == PG_REPLAYS) s_reps = rp_list(s_rep, RP_LIST); go(r->arg); return SND_OK;
    case A_REPLAY: s_rep_at = r->arg, s_sure = 0; go(PG_REPLAY); return SND_OK;
    case A_RSEE:
        if (!np_replay(s_rep[s_rep_at].file)) { note("This replay can't be\nopened."); return SND_NO; }
        open_wait(3);
        return SND_OK;
    case A_RDEL:
        if (!s_sure) { s_sure = 1; return SND_MOVE; }
        s_sure = 0;
        rp_remove(s_rep[s_rep_at].file);
        s_reps = rp_list(s_rep, RP_LIST);
        back();
        if (s_ui.row >= s_reps) s_ui.row = s_reps ? s_reps - 1 : 0;
        return SND_OK;
    case A_RANKED: np_ranked(); open_wait(2); return SND_OK;
    case A_QUICK: np_quick(s_set.port); open_wait(1); return SND_OK;
    case A_HOST: set_save(); np_host(s_set.port, s_set.visible, s_set.title, s_pass); open_wait(0); return SND_OK;
    case A_LAN: np_join(s_ui.room[r->arg].addr, s_ui.room[r->arg].port); open_wait(0); return SND_OK;
    case A_NET: {
        const char *l = ses_block(SES_ROOMS)->line[r->arg] + 2;
        if (ses_int(l, 2) > 1) { note("The room is full."); return SND_NO; }
        snprintf(s_room_id, sizeof s_room_id, "%s", s_ids[r->arg]);
        if (ses_int(l, 1)) { s_room_pass[0] = 0; go(PG_PASS); return SND_OK; }
        np_join_net(s_room_id, "");
        open_wait(0);
        return SND_OK;
    }
    case A_PASS: np_join_net(s_room_id, s_room_pass); open_wait(0); return SND_OK;
    case A_CODE: np_join_net(s_code, s_pass); open_wait(0); return SND_OK;
    case A_ADDR: set_save(); np_join(s_set.addr, s_set.port); open_wait(0); return SND_OK;
    case A_CANCEL: np_cancel(); back(); return SND_BACK;
    case A_EDIT: edit_begin(r->arg); return SND_OK;
    case A_PUBLIC: s_set.visible = !s_set.visible; return SND_MOVE;
    case A_DELAY: s_set.delay = cycle(s_set.delay, one, 1, 8); set_save(); return SND_MOVE;
    case A_PORT: s_set.port = cycle(s_set.port, one, 1024, 65535); set_save(); return SND_MOVE;
    case A_REGION: snprintf(s_set.region, sizeof s_set.region, "%s", k_region[cycle(r->arg, one, 1, 6)]); set_save(); ses_ask("REGION %s", s_set.region); again(SES_PROF); return SND_MOVE;
    case A_SHOP: ui_open(UI_SHOP, 0, 1); return SND_OK;
    case A_CARD: ui_player("", 1); return SND_OK;
    case A_PLAYER:
        snprintf(s_player, sizeof s_player, "%.7s", s_ids[r->arg]);
        go(PG_PLAYER);
        return SND_OK;
    case A_TITLE: ses_ask("TITLE %s", r->arg < 0 ? "" : ses_block(SES_SEASON)->line[r->arg] + 2); again(SES_PROF); return SND_OK;
    case A_LOBBY: ses_ask("LJOIN %s", s_ids[r->arg]); s_asked_lobby = 1; return SND_OK;
    case A_INVITED: ses_ask("LJOIN %s", s_inv_code); s_inv_code[0] = 0; s_asked_lobby = 1; return SND_OK;
    case A_LPRIVATE: s_lprivate = !s_lprivate; return SND_MOVE;
    case A_LSIZE: s_lsize = cycle(s_lsize, one, 2, 16); return SND_MOVE;
    case A_LMAKE: ses_ask("LMAKE %d|%d|%s", s_lprivate, s_lsize, s_lname); s_asked_lobby = 1; return SND_OK;
    case A_LLEAVE: ses_ask("LLEAVE"); ses_forget(SES_LOBBY); back_to(PG_ONLINE); return SND_BACK;
    case A_STATION: s_station = r->arg; go(PG_STATION); return SND_OK;
    case A_MODE: s_mode = !s_mode; return SND_MOVE;
    case A_SPRIVATE: s_sprivate = !s_sprivate; return SND_MOVE;
    case A_PRIVATE: s_cprivate = !s_cprivate; return SND_MOVE;
    case A_WINS: s_wins = cycle(s_wins, one, 1, 10); return SND_MOVE;
    case A_SIT: ses_ask("SIT %d %s %d %d", s_station, s_mode ? "K" : "D", s_sprivate, s_wins); back_to(PG_LOBBY); return SND_OK;
    case A_STAND: ses_ask("STAND"); return SND_OK;
    case A_WATCH: np_watch(s_ids[r->arg]); open_wait(3); return SND_OK;
    case A_CHALLENGE: ses_ask("CHAL %s %d", s_player, s_cprivate); back(); return SND_OK;
    case A_PENDING: snprintf(s_player, sizeof s_player, "%.7s", s_ids[r->arg]); go(PG_CHAL); return SND_OK;
    case A_ACCEPT: ses_ask("ACC %s", s_player); back_to(PG_LOBBY); return SND_OK;
    case A_REFUSE: ses_ask("DEC %s", s_player); back(); return SND_BACK;
    case A_WITHDRAW: ses_ask("CANC %s", s_ids[r->arg]); return SND_OK;
    case A_INVITE: ses_ask("INV %s", r->arg ? s_ids[r->arg - 1] : s_player); return SND_OK;
    case A_FRIEND: ses_ask("FRIEND %d %s", r->arg, s_player); again(SES_PROF); return SND_OK;
    case A_BLOCK: ses_ask("BLOCK %d %s", r->arg, s_player); again(SES_PROF); return SND_OK;
    case A_REPORT: ses_ask("REPORT %d %s", r->arg, s_player); back(); return SND_OK;
    case A_SILENCE: ses_ask("SILENCE %s", s_player); return SND_OK;
    case A_KICK: ses_ask("KICK %s", s_player); back(); return SND_OK;
    case A_SAY: {                            /* (in the player's language; the chat's letters have no accents) */
        static const char base[] = "AAAAAAACEEEEIIIIDNOOOOOxOUUUUYTsaaaaaaaceeeeiiiidnooooo/ouuuuyty";
        char t[64];
        int n = 0;
        for (const char *p = r->text; *p && n < 63; p++) { uint8_t ch = (uint8_t)*p; if (ch >= 0xc0) t[n++] = base[ch - 0xc0]; else if (ch < 128) t[n++] = (char)ch; }
        t[n] = 0;
        ses_ask("CHAT %s", t);
        return SND_OK;
    }
    case A_SIGN:
        s_make = r->arg;
        if (!s_user[0] && strcmp(s_set.name, "PLAYER")) snprintf(s_user, sizeof s_user, "%s", s_set.name);
        secrets_wipe();
        go(PG_SIGN);
        return SND_OK;
    case A_ENTER:
        if (!s_user[0]) { note("What's your name?"); s_ui.row = 0; return SND_NO; }
        if (strlen(s_pw) < (s_make ? 8u : 1u)) { note("The password needs\n8 characters or more."); s_ui.row = 1; return SND_NO; }
        if (s_make && strcmp(s_pw, s_pw2)) { note("The two passwords\nare not the same."); s_pw2[0] = 0; s_ui.row = 2; return SND_NO; }
        s_entering = 1;
        ses_enter(s_make, s_user, s_pw);
        return SND_OK;
    case A_OFFLINE:
        if (r->arg) { s_local = 1; show(PG_ONLINE, 0, 0); s_depth = 0; }
        else show(PG_NONE, 0, 0), s_depth = 0;
        return SND_OK;
    case A_NEWPASS:
        if (strlen(s_pw) < 8) { note("The password needs\n8 characters or more."); s_ui.row = 1; return SND_NO; }
        if (strcmp(s_pw, s_pw2)) { note("The two passwords\nare not the same."); s_pw2[0] = 0; s_ui.row = 2; return SND_NO; }
        if (ses_state() != 2) { note("The server could not\nbe reached."); return SND_NO; }
        ses_ask("PASSWD %s|%s", s_old, s_pw);
        secrets_wipe();
        return SND_OK;
    case A_LOGOUT:
        if (!s_sure) { s_sure = 1; return SND_MOVE; }
        s_sure = 0;
        if (ses_state() == 2) ses_ask("LOGOUT");         /* (hear: this computer's key is thrown away at both ends) */
        else np_forget_account(), s_gone = 1;
        return SND_OK;
    }
    return 0;
}

/* what the server said by itself, or in answer; what to sound */
static int hear(void) {
    static const struct { const char *word, *say; } k_no[] = {
        {"GONE", "They are not there\nanymore."}, {"BUSY", "Somebody is busy."}, {"FULL", "There is no place left."}, {"KICKED", "You can't go in there\nanymore."},
        {"TWICE", "You already challenged them."}, {"PRIVATE", "That station is private."}, {"MANY", "Too many challenges\nwaiting for an answer."},
        {"NOSTATION", "Every station is taken."}, {"DECLINED", "They said no this time."}, {"SPAM", "Slow down a little!"}, {"SILENCED", "The lobby's owner\nmuted you."},
        {"REPORTED", "You already reported\nthem today."}, {"REPORTS", "That's enough reports\nfor today."},
        {"NAME", "That name won't do."}, {"TAKEN", "Somebody already has\nthat name."}, {"WEAK", "That password is too easy:\n8 to 24, not your name."},
        {"WRONG", "That is not the password\nof now."}, {"DAY", "The name changes\nonly once a day."}, {"TITLE", "You don't have that title."}};
    char l[64], mid[12], token[20];
    int snd = 0;
    while (ses_said(l, sizeof l)) {
        if (!strcmp(l, "LX KICKED")) { note("The owner took you out\nof the lobby."); snd = SND_NO; }
        if (!strncmp(l, "OK CHAL", 7)) note("Challenge sent!\nLet's see what they say!");
        else if (!strncmp(l, "OK INV", 6)) note("They got your invitation!");
        else if (!strncmp(l, "OK REPORT", 9)) note("Thank you! The server's\nowner will look into it.");
        else if (!strncmp(l, "OK TITLE", 8)) note("Looking good!");
        else if (!strcmp(l, "OK PASSWD")) { note("Password changed!"); if (s_ui.page == PG_NEWPASS) back(); snd = SND_OK; }
        else if (!strcmp(l, "OK LOGOUT")) { np_forget_account(); s_gone = 1; }
        else if (!strncmp(l, "OK NAME", 7)) { s_renamed = 0; again(SES_PROF); }
        else if (!strncmp(l, "NO ", 3)) {
            const char *say = "That didn't work.";
            for (unsigned i = 0; i < sizeof k_no / sizeof *k_no; i++) if (!strncmp(l + 3, k_no[i].word, strlen(k_no[i].word))) say = k_no[i].say;
            if (s_renamed && (!strcmp(l, "NO NAME") || !strcmp(l, "NO DAY") || !strcmp(l, "NO TAKEN"))) {    /* (the server's name stays) */
                s_renamed = 0;
                if (ses_block(SES_PROF)->head[0] && !strcmp(s_want[SES_PROF].cmd, "PROF")) ses_field(ses_block(SES_PROF)->head, 1, s_set.name, sizeof s_set.name);
                set_save();
            }
            s_asked_lobby = 0;
            note(say);
            snd = SND_NO;
        }
    }
    if (ses_invite(s_inv_code, s_inv_from, s_inv_lobby)) {
        char t[96];
        snprintf(t, sizeof t, tr("%s calls you to\n%s!"), s_inv_from, s_inv_lobby);
        note(t);
        snd = SND_OK;
    }
    static uint32_t told;                    /* (a region chosen in the launcher, or before there was a server) */
    if (ses_state() == 2 && told != ses_links()) { told = ses_links(); if (s_set.region[0]) { ses_ask("REGION %s", s_set.region); again(SES_PROF); } }
    static int had;
    int pend = lobby_count('C');
    if (pend > had) {
        char t[96], who[12];
        ses_field(lobby_line('C', pend - 1), 1, who, sizeof who);
        snprintf(t, sizeof t, tr("%s challenges you!"), who);
        note(t);
        snd = SND_OK;
    }
    had = pend;
    {   /* the account's name is the one everybody sees: the server's counts, not what is written here */
        static uint32_t seen;
        const SesBlock *p = ses_block(SES_PROF);
        char name[NP_NAME];
        if (p->serial != seen && !strcmp(s_want[SES_PROF].cmd, "PROF") && p->head[0]) {
            seen = p->serial;
            ses_field(p->head, 1, name, sizeof name);
            if (!s_renamed && name[0] && strcmp(name, s_set.name)) { snprintf(s_set.name, sizeof s_set.name, "%s", name); set_save(); }
        }
    }
    if (s_asked_lobby && in_lobby()) { s_asked_lobby = 0; back_to(PG_ONLINE); go(PG_LOBBY); }
    if (in_stack(PG_LOBBY) && !in_lobby() && s_ui.page != PG_WAIT) {
        if (ses_state() != 2) s_ui.left = og_draws;
        else if (!s_ui.left) s_ui.left = og_draws;
        else if (og_draws - s_ui.left > 180u) { back_to(PG_ONLINE); note("You are not in the lobby\nanymore."); }
    } else if (s_ui.page != PG_RESULT) s_ui.left = 0;
    if (ses_match(mid, token)) {
        if (s_ui.page == PG_WAIT) { np_cancel(); back(); }
        np_enter(mid, token);
        open_wait(3);
        snd = SND_OK;
    }
    return snd;
}

/* the account's pages: the server's answer */
static int account_step(void) {
    char t[96];
    int got = s_entering ? ses_account(t, sizeof t) : 0;
    if (got != 2 && got >= 0) return 0;
    s_entering = 0;
    if (got < 0) {                           /* (back to what has to be written again) */
        int name = strstr(t, "name.") && !strstr(t, "or password");
        note(t);
        secrets_wipe();
        s_ui.row = name ? 0 : 1;
        return SND_NO;
    }
    secrets_wipe();
    snprintf(s_set.name, sizeof s_set.name, "%.11s", t);
    set_save();
    s_user[0] = 0, s_gone = 0, s_local = 0;
    for (int i = 0; i < SES_N; i++) again(i);
    int online = s_depth > 1;                /* (asked for from ONLINE: there; before the main menu: to it) */
    snprintf(t, sizeof t, tr("Welcome, %s!"), s_set.name);
    s_depth = 0;
    show(online ? PG_ONLINE : PG_NONE, 0, 0);
    if (online) ses_on(1);
    note(t);
    return SND_OK;
}

/* the pointer over the list: the row under it, or -1; *y in the menu's units (600 x 448 the whole picture) */
#define PITCH 38.0f
#define ROW_Y(y) (56.0f + ((y) - 57.0f) * (PITCH / 40.0f))
static int pointed(int rows, int *moved, int *hit, int *where) {
    float x, y;
    *moved = *hit = *where = 0;
    if (!ui_game_mouse(&x, &y, moved, hit)) return -1;
    x *= 600, y *= 448, *where = (int)x;
    if (x < 22 || x > 250) return -1;
    int i = (int)floorf((y - ROW_Y(57.0f) + PITCH / 2) / PITCH);
    return i >= 0 && i < rows ? i : -1;
}

/* a step of the ONLINE pages. The match begins: 1 */
static int pages_step(CPU *restrict c, uint8_t *restrict m) {
    uint32_t press = PRESSED, rep = REPEAT;
    int snd = 0, st = np_state();
    if (np_must_update() && !s_local && s_ui.page != PG_RESULT && st != NP_CONNECTED && st != NP_PLAYING) {      /* (a new version came out) */
        np_cancel();
        ses_on(0);
        s_depth = 0;
        show(PG_NONE, 0, 0);
        wr(rd(CTX) + C_ROW, ONLINE_ROW);
        ui_open(UI_UPDATE, 0, 1);
        return 0;
    }
    if (st == NP_FAILED || st == NP_LOST) {
        note(np_error());
        np_cancel();
        if (s_ui.page == PG_WAIT) { back(); if (s_ui.page == PG_PASS) s_room_pass[0] = 0; }
        og_sound(c, m, SND_NO);
        return 0;
    }
    if (st == NP_CONNECTED) {
        if (s_ui.page != PG_WAIT) open_wait(0);
        if (!s_ui.met) s_ui.met = og_draws;
        if (og_draws - s_ui.met > 120u) return 1;       /* ("... is here!" for two seconds) */
    } else if (s_ui.page != PG_RESULT) s_ui.met = 0;
    if (account_page(s_ui.page)) snd = account_step();
    else snd = hear();
    if (snd) og_sound(c, m, snd), snd = 0;
    if (!s_ui.page) return 0;
    {   /* the account of this computer is gone (logged out, or the server does not take its key): to its page */
        static int was;
        int st_ = ses_state();
        if (st_ != was && st_ < 0) s_gone = -1;
        was = st_;
        if (s_gone < 0) s_gone = np_has_server() && !np_has_account();
        if (s_gone && !s_local && !account_page(s_ui.page) && s_ui.page != PG_WAIT && s_ui.page != PG_RESULT) {
            note(st_ < 0 ? ses_error() : "See you!");
            ses_on(0);
            ses_forget(SES_PROF);
            s_depth = 0, s_ui.page = PG_NONE;
            go(PG_LOGIN);
        }
    }
    page_layout();
    if (s_ui.edit) {
        snd = edit_step(press, rep);
        page_layout();
        if (snd) og_sound(c, m, snd);
        return 0;
    }
    if (s_ui.page == PG_RESULT && s_ui.left) { og_sound(c, m, s_ui.left == 2 ? SND_OK : SND_NO); s_ui.left = 0; }
    int was_account = account_page(s_ui.page) && !s_depth;
    int old = s_ui.row, by = rep & B_RIGHT ? 1 : rep & B_LEFT ? -1 : 0, moved, hit, where, on = pointed(ROWS, &moved, &hit, &where);
    {   /* the inventory's button in the corner: Right goes to it, Left back */
        static int lit;
        const int here = s_ui.page == PG_ONLINE && !s_local && ses_state() == 2;
        if (!here || !ui_bag_on() || (on >= 0 && (moved || hit))) lit = 0;
        if (here) ui_bag(lit);
        { static int tick; if (here && !(tick++ % 600)) ses_ask("BOX"); if (!here) tick = 0; }      /* (how many gifts wait) */
        if (here && !lit && by > 0 && !(rep & (B_UP | B_DOWN)) && !(press & B_OK) && ui_bag_on()) lit = 1, by = 0, snd = SND_MOVE;
        else if (lit == 1 && rep & B_UP) lit = 2, snd = SND_MOVE, rep = 0;                 /* (the box of gifts is over it) */
        else if (lit == 2 && rep & B_DOWN) lit = 1, snd = SND_MOVE, rep = 0;
        else if (lit && (rep & (B_LEFT | B_UP | B_DOWN) || press & B_BACK)) lit = 0, snd = SND_MOVE, press = rep = 0, by = 0;
        else if (lit && press & (B_OK | B_START)) ui_bag_go(), snd = SND_OK;
        if (lit || snd) { if (snd) og_sound(c, m, snd); return 0; }
    }
    if (press & B_START && s_ui.page != PG_RESULT) press |= B_OK;
    on = on < 0 ? -1 : on + s_ui.top;
    if (on >= 0 && row_free(on) && (moved || hit)) {
        s_ui.row = on;
        if (hit) press |= B_OK, old = on;     /* (one click, also on a row it was not at: a finger has no way to point first) */
    }
    int wish = ui_wish();
    if (wish == UW_ACCOUNT && s_ui.page == PG_ONLINE) go(PG_PROFILE);
    else if (wish == UW_REPLAYS && s_ui.page == PG_ONLINE) { s_reps = rp_list(s_rep, RP_LIST); go(PG_REPLAYS); }
    if (rep & B_UP) move_row(-1);
    else if (rep & B_DOWN) move_row(1);
    if (old != s_ui.row) snd = SND_MOVE;
    else if (press & (B_OK | B_BACK)) {
        Row r = s_ui.r[s_ui.row];
        s_ui.note_until = og_draws;
        if (press & B_BACK) r.act = s_ui.page == PG_WAIT ? A_CANCEL : A_BACK;
        if (s_ui.page == PG_LOBBY && r.act == A_BACK) { back_to(PG_ONLINE); snd = SND_BACK; }
        else snd = act(&r, 0);
    } else if (by && !s_ui.r[s_ui.row].dim) { Row r = s_ui.r[s_ui.row]; snd = act(&r, by); }
    if (!s_ui.page) {                         /* (out of ONLINE: a lobby is left too) */
        if (in_lobby()) { ses_ask("LLEAVE"); ses_forget(SES_LOBBY); }
        ses_on(0);
        wr(rd(CTX) + C_ROW, was_account ? 0 : ONLINE_ROW);
    }
    page_layout();
    if (snd) og_sound(c, m, snd);
    return 0;
}

/* ---- the match: what both games start with ---- */
#define PROGRESS 0x5c0c90u
#define PROGRESS_LEN 0x4070u
void ux_own_all(uint8_t *m);             /* runtime/ux.c */
void ux_own_fighters(uint8_t *m);
static uint8_t *s_mine;                  /* this game's progress, while a match has another in its place */
static int match_begin(CPU *restrict c, uint8_t *restrict m) {
    /* what the two games must have alike to run alike: the progress and options (who can be chosen, and how a fight
       is set), from 0x5c0c90 to the menus' own words; the C library's random number (its reent at *0x40ed48) and the
       game's own (F_00127ca0: a word at gp - 0x7fe8); the two pads' state (how long each button has been up or down,
       counted from the game's start) */
    NpRegion same[4] = {{PROGRESS, PROGRESS_LEN}, {adr(rd(0x40ed48u) + 0xa8u), 8}, {GPA(0x7fe8), 4}, {0x4ad6c0u, 2 * 0xbcu}};
    uint8_t *mine = malloc(PROGRESS_LEN);
    if (!mine) return 0;
    memcpy(mine, m + PROGRESS, PROGRESS_LEN);
    if (getenv("IW_NET_PROG")) {             /* (tests) this game's progress, as it is */
        FILE *f = fopen(getenv("IW_NET_PROG"), "wb");
        uint8_t *all = malloc(PROGRESS_LEN);
        if (all) { memcpy(all, mine, PROGRESS_LEN); ux_own_all(m); }
        if (f) { fwrite(mine, 1, PROGRESS_LEN, f); fwrite(m + PROGRESS, 1, PROGRESS_LEN, f); fclose(f); }
        if (all) { memcpy(m + PROGRESS, all, PROGRESS_LEN); free(all); }
    }
    if (np_is_host() && !np_by_server()) ux_own_fighters(m);      /* (what is sent to the guest) */
    if (!np_begin(same, 4)) { memcpy(m + PROGRESS, mine, PROGRESS_LEN); free(mine); return 0; }
    if (np_by_server()) ux_own_all(m);               /* (nobody's save has a say, the host's neither) */
    s_mine = mine;                       /* (given back at the main menu: nothing of ONLINE stays in the story or in VERSUS) */
    s_after = np_replaying() ? PG_REPLAYS : np_watching() ? (in_lobby() ? PG_LOBBY : PG_WATCH) : np_is_ranked() ? PG_RESULT : in_lobby() && np_one_fight() ? PG_LOBBY : PG_ONLINE;
    wr(rd(CTX) + C_ROW, 1);              /* DRAGON DUEL, as if chosen: the game's own way there */
    wr16(0x4ad6ceu, B_OK);
    wr16(0x4ad78au, 0);
    wr16(0x4ad6d2u, 0), wr16(0x4ad732u, 0), wr16(0x4ad78eu, 0), wr16(0x4ad7eeu, 0);
    __real_F_002c58a0(c, m);
    /* The screen it asked for (6) with 1 for its argument is the way the game goes back to the characters after a
       fight: no choice of who plays, the last one taken again. That last choice, its two words as F_002dcfe0 keeps
       them, is made the menu's second row, 1P VS 2P. */
    wr(GPA(0x7214), 1);
    wr(GPA(0x7afc), 0);
    wr(GPA(0x7af8), 1);
    /* The fight before this match may have ended toward the main menu (gp-0x737c = 2). Left there, the load after
       this match's character selection keeps a screen behind it and the loading picture never ends. */
    wr(GPA(0x737c), 0);
    return 1;
}

/* DRAGON DUEL's start (how: 1 the characters, else the choice of who plays, where Back at the characters leads).
   In a match there is nothing to choose: Back ends it, by the same two calls as the characters' way to the main menu
   (0x2dc344). So does the way back to the characters after the only fight of a match that has one, or after one cut short. */
void __wrap_F_002debd0(CPU *restrict c, uint8_t *restrict m) {
    int over = np_finished() || (np_left() && (np_one_fight() || np_watching()));
    if (!(netplay_active() || np_left()) || ((int16_t)gpr(c, 4) == 1 && !over)) { __real_F_002debd0(c, m); return; }
    c->r[4].d[0] = 5, c->r[5].d[0] = 0;
    F_002ad920(c, m);
    c->r[4].d[0] = 10, c->r[5].d[0] = 0;
    F_002ad840(c, m);
}

/* (rematch.c) the menu after the fight was decided: where this player goes, and what they are told there. Who chose
   MAIN MENU goes to the game's own; the other one to the ONLINE page, or to the result of a ranked fight. */
void om_after(int flow, int mine, const char *text) {
    snprintf(s_after_note, sizeof s_after_note, "%s", text);
    if (mine == NV_MAIN) {
        s_after = 0;
        if (in_lobby()) { ses_ask("LLEAVE"); ses_forget(SES_LOBBY); }
        ses_on(0);
    } else if (flow == NV_MAIN && !np_is_ranked()) s_after = PG_ONLINE;
}

/* ---- the menu's tasks ---- */
void __wrap_F_002c64f0(CPU *restrict c, uint8_t *restrict m) {
    __real_F_002c64f0(c, m);
    og_m = m;
    if (!rd(CTX)) return;
    c->r[4].d[0] = BLOCK_SIZE;
    c->r[5].d[0] = c->r[6].d[0] = c->r[7].d[0] = 0;
    F_00134e50(c, m);
    og_block = gpr(c, 2);
    if (og_block) og_pack();
    else rt_log("online: no room in the game's heap for the menu's pictures (%u bytes): the menu as it was", BLOCK_SIZE);
    set_load();
    memset(&s_ui, 0, sizeof s_ui);
    s_depth = 0;
    if (s_mine) { memcpy(m + PROGRESS, s_mine, PROGRESS_LEN); free(s_mine); s_mine = NULL; }
    int st = np_state();
    if (s_after_note[0]) { note(s_after_note); s_after_note[0] = 0; }
    else if (st == NP_LOST && !np_finished()) note(np_error());
    if (st == NP_PLAYING || st == NP_LOST) np_cancel();   /* (back at the main menu: the match is over) */
    if (s_after) {
        wr(rd(CTX) + C_ROW, ONLINE_ROW);
        show(PG_ONLINE, 0, 0);
        if (s_after == PG_REPLAYS) s_reps = rp_list(s_rep, RP_LIST);
        if (s_after != PG_ONLINE) go(s_after);
        again(SES_PROF);
        s_after = 0;
    }
    s_booted = 1;
}

void __wrap_F_002c58a0(CPU *restrict c, uint8_t *restrict m) {
    og_m = m;
    uint32_t ctx = rd(CTX);
    if (!og_block || !ctx) { __real_F_002c58a0(c, m); return; }
    if (s_ui.page) {
        if (pages_step(c, m) && match_begin(c, m)) {
            s_set.matches += !np_watching();
            set_save();
            s_depth = 0;
            show(PG_NONE, 0, 0);
        }
        return;
    }
    {   /* a new version is out: said once by itself, and in the corner (ui.c) */
        static int told;
        np_look_latest();
        if (!told && np_latest()[0] && !ui_up()) { told = 1; ui_open(UI_UPDATE, 0, 1); return; }
    }
    int was = (int)rd(ctx + C_ROW);
    uint32_t press = PRESSED, rep = REPEAT;
    int moved, hit, where, on = pointed(cloud_mode() == 1 ? ROWS - 1 : ROWS, &moved, &hit, &where);
    if (on >= 0 && (moved || hit)) {
        if (on != was) { wr(ctx + C_ROW, (uint32_t)on); og_sound(c, m, SND_MOVE); }
        was = on;
        if (hit) press |= B_OK, wr16(0x4ad6ceu, rd16(0x4ad6ceu) | B_OK);
    } else if (press & B_START) press |= B_OK, wr16(0x4ad6ceu, rd16(0x4ad6ceu) | B_OK);
    {   /* the button in the corner: Right goes to it, Left back */
        static int lit;
        if (!ui_corner_on() || (on >= 0 && (moved || hit))) lit = 0;
        ui_corner(lit);
        if (!lit && (rep & B_RIGHT) && !(rep & (B_UP | B_DOWN)) && !(press & (B_OK | B_HELP)) && ui_corner_on()) lit = 1, og_sound(c, m, SND_MOVE);
        else if (lit && (rep & (B_LEFT | B_UP | B_DOWN) || press & B_BACK)) { lit = 0, og_sound(c, m, SND_MOVE); return; }
        else if (lit && press & B_OK) ui_corner_go(), og_sound(c, m, SND_OK);
        if (lit) return;
    }
    if (ui_wish() == UW_OPTIONS) was = OPTIONS_ROW, wr(ctx + C_ROW, OPTIONS_ROW), wr16(0x4ad6ceu, B_OK), press = 0;
    else if (was == OPTIONS_ROW && (press & B_OK) && !(rep & (B_UP | B_DOWN)) && !(press & (B_BACK | B_HELP))) {
        og_sound(c, m, SND_OK);
        ui_open(UI_SETTINGS, UT_VIDEO, 1);       /* (the game's own page is a button there) */
        return;
    }
    __real_F_002c58a0(c, m);             /* (from row 6 it goes up to 5 and down to 0 by itself; Cross does nothing) */
    if (press & B_HELP) return;
    if (cloud_mode() == 1) ;                                      /* (offline: no ONLINE row) */
    else if ((was == 5 && (rep & B_DOWN) && !(rep & B_UP)) || (was == 0 && (rep & B_UP) && !(rep & B_DOWN))) wr(ctx + C_ROW, ONLINE_ROW);
    else if (was == ONLINE_ROW && (press & B_OK) && !(rep & (B_UP | B_DOWN)) && !(press & B_BACK)) {
        og_sound(c, m, SND_OK);
        if (np_must_update()) { ui_open(UI_UPDATE, 0, 1); return; }
        s_depth = 0;
        s_local = 0;
        s_gone = np_has_server() && !np_has_account();
        if (!s_gone) ses_on(1);
        show(PG_ONLINE, 0, 0);
        s_depth = 0;
        if (s_gone) s_ui.page = PG_NONE, go(PG_LOGIN);
        page_layout();
    }
}

/* the rows: the game's are 40 apart, ours 38, so that seven fit in a panel 25 longer (the robot and its banner are
   just under it). A height y of the game's rows: */
#define GROW 25.0f
#define ROWS_X 3.0f              /* (the first letter under the game's) */
static uint32_t s_spr_n, s_list_n;

static Spr *spr_new(const Spr *from, float z) {
    if (s_spr_n >= SPR_MAX || s_list_n >= LIST_MAX) return NULL;
    uint32_t at = og_block + OFF_SPR + 0x60u * s_spr_n++;
    Spr *s = (Spr *)(og_m + adr(at));
    *s = *from;
    wr(og_block + OFF_LIST + 8u * s_list_n, at);
    memcpy(og_m + adr(og_block + OFF_LIST + 8u * s_list_n + 4u), &z, 4);
    s_list_n++;
    return s;
}
/* the game's panel (its frame or fill, w x h texels) over x0 y0 .. x1 y1: the corners cut texels as they are, the rest stretched */
static void nine(const Spr *from, float z, float w, float h, float cut, float k, float x0, float y0, float x1, float y1) {
    float u[4] = {0, cut, w - cut, w}, v[4] = {0, cut, h - cut, h}, x[4] = {x0, x0 + cut * k, x1 - cut * k, x1}, y[4] = {y0, y0 + cut * k, y1 - cut * k, y1};
    for (int j = 0; j < 3; j++)
        for (int i = 0; i < 3; i++) {
            Spr *d = spr_new(from, z);
            if (!d) return;
            d->x = d->y = 0;
            d->l = x[i], d->r = x[i + 1], d->t = y[j], d->b = y[j + 1];
            d->u0 = from->u0 + u[i], d->u1 = from->u0 + u[i + 1], d->v0 = from->v0 + v[j], d->v1 = from->v0 + v[j + 1];
        }
}
static void side_text(const Spr *model, float z, const char *s, int tint, float x, float y, int right, float in) {
    static const float c[6][3] = {{1, 1, 1}, {1, .84f, .25f}, {.72f, .76f, .84f}, {.5f, 1, .5f}, {1, .5f, .45f}, {.55f, .85f, 1}};
    int slot = s[0] && strcmp(s, " ") ? og_text(s, OT_TINY, 256) : -1;
    Spr *d = slot >= 0 ? spr_new(model, z) : NULL;
    if (!d) return;
    og_spr(d, slot, 1);
    d->x = right ? x - og_slot[slot].w : x, d->y = y;
    for (int i = 0; i < 3; i++) d->col[i] *= c[tint][i];
    d->col[3] *= in;
}
/* (between the list and the picture's right end, 600; under the title's flag and over the help line) */
#define SIDE_X0 284.0f
#define SIDE_X1 594.0f
#define SIDE_Y0 92.0f
#define SIDE_Y1 322.0f
/* nearer than all of the characters: their eyes, which blink, are sprites of their own at 61000 to 72000, in front of
   the bodies and of the list's panel (100000). The title's flag is at 50000, the help line at 10000 */
#define SIDE_Z 45000.0f

/* the main menu's rows, for the languages the game does not have */
static const char *const k_main[6] = {"DRAGON MISSION", "DRAGON DUEL", "WARRIOR'S TRAINING", "WARRIOR'S ROOM", "OPTIONS", "FIGHTER'S ROAD"};
static const char *const k_main_help[7] = {"Live the whole story of\nDragon Ball Z!", "Fight a friend,\nor the computer.", "Train your moves and combos.", "Your capsules, your skills\nand Babidi's shop.",
    "Video, graphics, sound,\ncontrols and language.", "One rival after another!", "Wanna fight somebody far\naway? Let's go ONLINE!"};
static void layout(uint32_t ctx) {
    uint32_t list = rd(QUEUE), n = rd(QUEUED), pack = rd(ctx + C_PACK), help = rd(ctx + C_HELP);
    if (n > LIST_MAX - SPR_MAX) n = LIST_MAX - SPR_MAX;
    s_spr_n = s_list_n = 0;
    const Spr *model = NULL;             /* a row of the game's: how ours come in, go out and are blended */
    float model_z = 0;
    Spr keep, frame, fill;
    int main_row = (int)rd(ctx + C_ROW), page = s_ui.page, panel = 0;
    static int dump = -1;
    if (dump < 0) dump = getenv("IW_MENU_DUMP") ? 3 : 0;
    for (uint32_t i = 0; i < n; i++) {
        uint32_t at = rd(list + 8u * i);
        float z;
        memcpy(&z, og_m + adr(list + 8u * i + 4u), 4);
        const Spr *s = (const Spr *)(og_m + adr(at));
        int ours = 0;
        if (dump && page && og_draws - s_ui.since > 60u)
            rt_log("spr %u z %.3f pack %s tex %d/%d fl %x bl %x cl %x rgb %x rot %.2f at %.1f %.1f  %.1f %.1f %.1f %.1f  uv %.0f %.0f %.0f %.0f  col %.2f %.2f %.2f %.2f", i, z,
                   s->pack == pack ? "menu" : s->pack == help ? "help" : "-", s->tex, s->sub, s->flags, s->blend, s->clamp, s->rgb, s->rot, s->x, s->y, s->l, s->t, s->r, s->b, s->u0, s->v0,
                   s->u1, s->v1, s->col[0], s->col[1], s->col[2], s->col[3]);
        if ((s->flags & 1u) && s->pack == pack && pack) {
            /* the characters' eyes, when they blink: small pieces drawn over everything, the side panel too */
            if (page && s_ui.sides && s->tex == 8 && fabsf(s->u1 - s->u0) < 40 && fabsf(s->v1 - s->v0) < 24) continue;
            if (s->tex == 0 || s->tex == 20) {                 /* a row's words */
                int r = (int)((s->y - 39.0f) / 40.0f + 0.5f);
                ours = 1;
                if (r == 5) { keep = *s; keep.y = s->y; model = &keep; model_z = z; }
                if (!page) {
                    int slot = g_lang && s->tex == 0 && r >= 0 && r < 6 ? og_text(tr(k_main[r]), OT_MENU, 196) : -1;
                    Spr *d = spr_new(s, z);
                    if (d && slot >= 0) og_spr(d, slot, 0.9f), d->x += ROWS_X;
                    if (d) d->y = ROW_Y(s->y + 18.0f) - 18.0f;
                }
            } else if (s->tex == 12) {                         /* the highlight */
                Spr *d = spr_new(s, z);
                float y = page ? 57.0f + 40.0f * (s_ui.row - s_ui.top) : s->y;
                ours = 1;
                if (d) { d->y = ROW_Y(y); d->t *= PITCH / 40.0f; d->b *= PITCH / 40.0f; }
            } else if (s->tex == 6) {                          /* the panel's fill */
                Spr *d = spr_new(s, z);
                ours = 1;
                fill = *s, panel |= 1;
                if (d) d->b += GROW * (s->b - s->t) / 272.0f;
            } else if (s->tex == 3) {                          /* its frame: the corners as they are, the sides longer */
                float k = (s->b - s->t) / 304.0f, cut[4] = {0, 60, 244, 304};
                ours = 1;
                frame = *s, panel |= 2;
                for (int p = 0; p < 3; p++) {
                    Spr *d = spr_new(s, z);
                    if (!d) break;
                    float grow0 = p == 2 ? GROW : 0, grow1 = p >= 1 ? GROW : 0;
                    d->t = s->t + (cut[p] + grow0) * k, d->b = s->t + (cut[p + 1] + grow1) * k;
                    d->v0 = s->v0 + cut[p], d->v1 = s->v0 + cut[p + 1];
                }
            } else if (s->tex == 1 && (page || g_lang)) {      /* the title */
                int slot = og_text(page ? s_ui.title : tr("MAIN MENU"), OT_TITLE, 216);
                ours = 1;
                Spr *d = slot >= 0 ? spr_new(s, z) : NULL;
                if (d) {
                    float k = (s->r - s->l) / 216.0f, mid = (s->l + s->r) / 2, top = s->t;
                    og_spr(d, slot, k);
                    d->l = mid - d->r / 2, d->r = mid + d->r / 2, d->t = top, d->b += top;
                }
            }
        } else if ((s->flags & 1u) && s->pack == help && help && (page || g_lang || main_row == ONLINE_ROW)) {   /* the help line */
            int slot = og_text(page ? s_ui.help : tr(k_main_help[main_row >= 0 && main_row < 7 ? main_row : 0]), OT_HELP, 272);
            ours = 1;
            Spr *d = slot >= 0 ? spr_new(s, z) : NULL;
            if (d) {
                float cx = s->x + (s->l + s->r) / 2, cy = s->y + (s->t + s->b) / 2;
                int lines = 1;
                for (const char *p = og_slot[slot].text; *p; p++) lines += *p == '\n';
                og_spr(d, slot, 1);
                d->x = cx - d->r / 2, d->y = cy - (float)lines * 13.0f;
            }
        }
        if (!ours && s_list_n < LIST_MAX) {
            wr(og_block + OFF_LIST + 8u * s_list_n, at);
            memcpy(og_m + adr(og_block + OFF_LIST + 8u * s_list_n + 4u), &z, 4);
            s_list_n++;
        }
    }
    if (dump && page && og_draws - s_ui.since > 60u) dump--;
    if (model && !page && cloud_mode() != 1) {                 /* ONLINE, under the last row (not offline) */
        int slot = og_text("ONLINE", OT_MENU, 264);
        Spr *d = slot >= 0 ? spr_new(model, model_z) : NULL;
        if (d) { og_spr(d, slot, 0.9f); d->y = ROW_Y(model->y + 58.0f) - 18.0f; d->x = model->x + ROWS_X; }
    } else if (model) {
        float in = (float)(og_draws - s_ui.since) / 8.0f;       /* the page's rows come in from the left */
        if (in > 1) in = 1;
        for (int i = s_ui.top; i < s_ui.n && i < s_ui.top + ROWS; i++) {
            int slot = og_text(s_ui.r[i].text, s_ui.r[i].style, 232);
            Spr *d = slot >= 0 ? spr_new(model, model_z) : NULL;
            if (!d) continue;
            og_spr(d, slot, 0.9f);
            d->x = model->x + ROWS_X - 40.0f * (1 - in) * (1 - in), d->y = ROW_Y(57.0f + 40.0f * (i - s_ui.top)) - 18.0f;
            d->col[3] *= in * (s_ui.r[i].dim ? 0.6f : 1);
        }
        if (s_ui.n > ROWS) side_text(model, model_z, num("%d/%d", s_ui.row + 1, s_ui.n), T_WHITE, 158.0f, ROW_Y(57.0f + 40.0f * 6) + 12.0f, 1, in);
        if (s_ui.sides && panel == 3) {                        /* the side panel, in front of everybody */
            float y = SIDE_Y0 + 14, room = SIDE_Y1 - 14 - y - (s_ui.bar >= 0 ? 14 : 0), step = room / (float)s_ui.sides;
            int big = s_ui.emblem >= 0, at_bar = big ? 2 : 1;      /* the bar is under this line */
            if (step > 21) step = 21;
            if (at_bar >= s_ui.sides) at_bar = s_ui.sides - 1;
            fill.col[3] = .88f;                                /* (darker: small letters over the characters) */
            nine(&fill, SIDE_Z + 2000.0f, fill.u1 - fill.u0, fill.v1 - fill.v0, 20, .5f, SIDE_X0 + 8, SIDE_Y0 + 8, SIDE_X1 - 8, SIDE_Y1 - 8);
            nine(&frame, SIDE_Z + 1000.0f, frame.u1 - frame.u0, frame.v1 - frame.v0, 60, .4f, SIDE_X0, SIDE_Y0, SIDE_X1, SIDE_Y1);
            if (big) {                                         /* on the left, the first lines beside it */
                int slot = og_text(num("%d", s_ui.emblem), PIC_EMBLEM, 96);
                float beat = s_ui.pulse;
                for (int e = beat > 1.02f ? 3 : 0; slot >= 0 && e >= 0; e--) {       /* (a promotion: it lands from far, with echoes) */
                    Spr *d = spr_new(model, SIDE_Z);
                    float k = .75f * (1 + (beat - 1) * (1 + .5f * (float)e));
                    if (!d) break;
                    og_spr(d, slot, k);
                    d->x = SIDE_X0 + 54 - 48 * k, d->y = y + 38 - 48 * k;
                    d->col[3] *= in * (e ? .25f : 1);
                }
            }
            for (int i = 0; i < s_ui.sides; i++, y += step) {
                SideLine *l = &s_ui.side[i];
                float x = SIDE_X0 + (big && y < SIDE_Y0 + 14 + 70 ? 98 : 18);
                if (l->emblem >= 0) {
                    int slot = og_text(num("%d", l->emblem), PIC_EMBLEM, 96);
                    Spr *d = slot >= 0 ? spr_new(model, SIDE_Z) : NULL;
                    if (d) { og_spr(d, slot, .34f); d->x = x - 2, d->y = y - 19; d->col[3] *= in; }
                }
                side_text(model, SIDE_Z, l->l, l->tint, x, y - 3, 0, in);
                side_text(model, SIDE_Z, l->r, l->tint, SIDE_X1 - 18, y - 3, 1, in);
                if (i == at_bar && s_ui.bar >= 0) {
                    int slot = og_text(num("%d", s_ui.bar > 40 ? 40 : s_ui.bar), PIC_BAR, 176);
                    Spr *d = slot >= 0 ? spr_new(model, SIDE_Z) : NULL;
                    if (d) { og_spr(d, slot, 1); d->x = x, d->y = y + step - 1; d->col[3] *= in; }
                    y += 14;
                }
            }
        }
    }
    wr(QUEUE, og_block + OFF_LIST);
    wr(QUEUED, s_list_n);
}

volatile uint32_t g_menu_draws;                    /* the main menu's pictures so far (thor/app_sdl.c) */
void __wrap_F_002c5800(CPU *restrict c, uint8_t *restrict m) {
    og_m = m;
    g_menu_draws++;
    c->r[4].d[0] = c->r[5].d[0] = 0;
    F_001b1a00(c, m);
    uint32_t ctx = rd(CTX), list = rd(QUEUE);
    og_draws++;
    if (og_block && ctx) layout(ctx);
    F_001b8210(c, m);
    wr(QUEUE, list);
}
#endif
