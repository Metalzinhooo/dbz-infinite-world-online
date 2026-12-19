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
#include <stdlib.h>
#include <string.h>
#include "rt.h"
#include "target.h"
#include "netplay.h"
#include "online_text.h"

void __real_F_002debd0(CPU *restrict c, uint8_t *restrict m);
void F_002ad920(CPU *restrict c, uint8_t *restrict m);      /* the next screen (its number, its argument) */
void F_002ad840(CPU *restrict c, uint8_t *restrict m);      /* the fade out to it */

#define GPA(o) ((IW_GP - (o)) & (IW_RAM_SIZE - 1u))
#define FN(a) void a(CPU *restrict c, uint8_t *restrict m)
FN(__real_F_002c58a0);   /* the menu's pads */
FN(__real_F_002c64f0);   /* makes the menu's context */
FN(F_001b1a00);          /* the 2D scene goes on a step, its sprites queued */
FN(F_001b8210);          /* the sprite queue sorted and drawn */
FN(F_00134e50);          /* the game's heap: (size, 0, 0, 0); what a screen takes is given back with the screen */
FN(F_0013f2b0);          /* the sound effects' volume */
FN(F_0013f0f0);          /* plays one: (0, 0, number, 0) */

/* ---- the game's memory ---- */
static uint8_t *g_m;
static inline uint32_t adr(uint32_t a) { return a & (IW_RAM_SIZE - 1u); }
static inline uint32_t rd(uint32_t a) { uint32_t v; memcpy(&v, g_m + adr(a), 4); return v; }
static inline void wr(uint32_t a, uint32_t v) { memcpy(g_m + adr(a), &v, 4); }
static inline uint32_t rd16(uint32_t a) { uint16_t v; memcpy(&v, g_m + adr(a), 2); return v; }
static inline void wr16(uint32_t a, uint32_t v) { uint16_t w = (uint16_t)v; memcpy(g_m + adr(a), &w, 2); }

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
enum { SND_MOVE = 2, SND_OK = 3, SND_BACK = 5, SND_NO = 6 };

typedef struct {         /* a queued sprite */
    float rot;
    uint32_t flags, blend, clamp, pack, base;
    int16_t tex, sub;
    uint32_t rgb;
    float x, y, z, one, l, t, r, b, u0, v0, u1, v1, col[4];
} Spr;
_Static_assert(sizeof(Spr) == 0x60, "a sprite of the game's");

static void sound(CPU *restrict c, uint8_t *restrict m, int n) {
    float vol;
    memcpy(&vol, m + 0x5c4ce4u, 4);
    c->r[4].d[0] = c->r[5].d[0] = 0;
    c->f[12] = vol;
    F_0013f2b0(c, m);
    memcpy(&vol, m + 0x5c4ce4u, 4);
    if (vol <= 0) return;
    c->r[4].d[0] = c->r[5].d[0] = c->r[7].d[0] = 0;
    c->r[6].d[0] = (uint64_t)n;
    F_0013f0f0(c, m);
}

/* ---- the pictures: a texture pack in the game's format, each slot a word of ours ----
   An entry: id, 0x21, 0x13 (8-bit), log2 width | log2 height << 16, width | height << 16, the pixels' place, their size,
   1 (has colours), 0, the colours' place, their size, 0xffb8. Both places hold two quadwords first: the VIF and GIF
   tags of an image transfer. The id is the game's texture cache's key: a new one each time a slot is drawn anew. */
enum { SLOTS = 20, SLOT_PX = 0x5c00, SLOT = 0x20 + SLOT_PX + 0x20 + 0x400, PACK_HEAD = 0x20 + 4 * SLOTS + 0x30 * SLOTS,
       LIST_MAX = 400, SPR_MAX = 96, KEY_BASE = 0x4000 };
#define A16(v) (((v) + 15u) & ~15u)
#define OFF_SLOTS A16(PACK_HEAD)
#define OFF_LIST (OFF_SLOTS + SLOTS * SLOT)
#define OFF_SPR A16(OFF_LIST + LIST_MAX * 8u)
#define BLOCK_SIZE (OFF_SPR + SPR_MAX * 0x60u + 64u)
static uint32_t s_block;                /* in the game's heap, for as long as the menu's context is */
static uint32_t s_draws, s_serial;
static struct { char text[96]; int style, w, h, used; uint32_t last; } s_slot[SLOTS];

static void image_tags(uint32_t at, uint32_t bytes) {
    uint32_t q = bytes / 16u, t[8] = {0, 0, 0, 0x50000000u | (q + 1u), 0x8000u | q, 0x08000000u, 0, 0};
    memcpy(g_m + adr(at), t, sizeof t);
}

static void pack_make(void) {
    uint32_t b = s_block, head[8] = {0x544d4121u, 0x20, 0, 1, SLOTS, 0x20, 0, 0};
    memset(g_m + adr(b), 0, BLOCK_SIZE);
    memcpy(g_m + adr(b), head, sizeof head);
    for (uint32_t i = 0; i < SLOTS; i++) wr(b + 0x20u + 4u * i, 0x20u + 4u * SLOTS + 0x30u * i);
    memset(s_slot, 0, sizeof s_slot);
}

/* the slot with that text, drawn if none has it; -1: none free */
static int text_slot(const char *s, int style, int max_w) {
    int at = -1;
    for (int i = 0; i < SLOTS; i++) {
        if (s_slot[i].used && s_slot[i].style == style && !strcmp(s_slot[i].text, s)) { s_slot[i].last = s_draws; return i; }
        /* (one the draw thread may still read is left alone: drawn in the last eight pictures) */
        if ((!s_slot[i].used || s_draws - s_slot[i].last > 8u) && (at < 0 || s_slot[i].last < s_slot[at].last || !s_slot[i].used)) at = i;
    }
    if (at < 0) return -1;
    int w = online_text_width(s, style), h = online_text_height(style);
    if (w > max_w) w = max_w;
    int full = (w + 15) & ~15;           /* (whole quadwords a row) */
    if (full * h > SLOT_PX) return -1;
    static uint8_t px[SLOT_PX];
    int used = online_text_draw(s, style, px, full, h);
    if (used > full) used = full;
    uint8_t pal[1024];
    online_text_palette(pal);
    uint32_t po = OFF_SLOTS + (uint32_t)at * SLOT, co = po + 0x20u + SLOT_PX, n = (uint32_t)(full * h);
    image_tags(s_block + po, n);
    memcpy(g_m + adr(s_block + po + 0x20u), px, n);
    image_tags(s_block + co, 0x400u);
    for (uint32_t k = 0; k < 256; k++)   /* (the GS's order of a 256-colour table) */
        memcpy(g_m + adr(s_block + co + 0x20u + 4u * ((k & ~0x18u) | (k & 8u) << 1 | (k & 16u) >> 1)), pal + 4 * k, 4);
    uint32_t lw = 0, lh = 0;
    while ((1 << lw) < full) lw++;
    while ((1 << lh) < h) lh++;
    uint32_t e[12] = {s_serial++ & 0x3fffu, 0x21, 0x13, lw | lh << 16, (uint32_t)full | (uint32_t)h << 16, po, n, 1, 0, co, 0x400, 0xffb8};
    memcpy(g_m + adr(s_block + 0x20u + 4u * SLOTS + 0x30u * (uint32_t)at), e, sizeof e);
    snprintf(s_slot[at].text, sizeof s_slot[at].text, "%s", s);
    s_slot[at].style = style, s_slot[at].w = used, s_slot[at].h = h, s_slot[at].used = 1, s_slot[at].last = s_draws;
    return at;
}

/* ---- what the player set: online.txt in the data folder ---- */
static struct { char name[NP_NAME]; char addr[16], server[64]; int port, delay, visible, matches, loaded; } s_set =
    {"PLAYER", "192.168.0.2", NP_SERVER, NP_PORT, 3, 1, 0, 0};

static void set_path(char *p, size_t n) { snprintf(p, n, "%s/online.txt", plat_data_dir()); }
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
        else if (!strcmp(k, "port")) s_set.port = atoi(v);
        else if (!strcmp(k, "delay")) s_set.delay = atoi(v);
        else if (!strcmp(k, "visible")) s_set.visible = atoi(v) != 0;
        else if (!strcmp(k, "matches")) s_set.matches = atoi(v);
    }
    if (f) fclose(f);
    if (s_set.port < 1024 || s_set.port > 65535) s_set.port = NP_PORT;
    if (s_set.delay < 1 || s_set.delay > 8) s_set.delay = 3;
    np_name(s_set.name);
    np_delay(s_set.delay);
    np_server(s_set.server);
}
static void set_save(void) {
    char p[300];
    set_path(p, sizeof p);
    FILE *f = fopen(p, "w");
    if (!f) { rt_log("online: %s could not be written", p); return; }
    fprintf(f, "name=%s\naddress=%s\nport=%d\ndelay=%d\nvisible=%d\nmatches=%d\nserver=%s\n", s_set.name, s_set.addr, s_set.port, s_set.delay, s_set.visible, s_set.matches, s_set.server);
    fclose(f);
    np_name(s_set.name);
    np_delay(s_set.delay);
    np_server(s_set.server);
}

/* ---- the pages ---- */
enum { ROWS = 7, ONLINE_ROW = 6 };
enum { PG_NONE, PG_ONLINE, PG_FIND, PG_WAIT, PG_JOIN, PG_PROFILE, PG_SETTINGS };
typedef struct { char text[40]; int style, dim; } Row;
static struct {
    int page, row, n, from, edit, at;      /* edit: the cursor is inside the row's value, on character at */
    uint32_t since, met, note_until;
    char buf[20], note[96], title[20], help[96];
    Row r[ROWS];
    NpRoom room[NP_ROOMS];
    int rooms, top;                        /* (top: the first of the rooms shown, six at a time) */
} s_ui;

static void note(const char *s) { snprintf(s_ui.note, sizeof s_ui.note, "%s", s); s_ui.note_until = s_draws + 240u; }
static void go(int page, int row) {
    if ((s_ui.page == PG_FIND) != (page == PG_FIND)) np_browse(page == PG_FIND);
    s_ui.page = page, s_ui.row = row, s_ui.edit = 0, s_ui.since = s_draws;
}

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

static Row *row(int style, const char *fmt, ...) {
    if (s_ui.n >= ROWS) return &s_ui.r[ROWS - 1];
    Row *r = &s_ui.r[s_ui.n++];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(r->text, sizeof r->text, fmt, ap);
    va_end(ap);
    r->style = style, r->dim = 0;
    return r;
}
#define HELP(...) snprintf(s_ui.help, sizeof s_ui.help, __VA_ARGS__)
/* the value being edited, its character under the cursor blinking */
static const char *edited(void) {
    static char t[20];
    snprintf(t, sizeof t, "%s", s_ui.buf);
    if ((s_draws / 12u) & 1) t[s_ui.at] = '_';
    return t;
}

static void page_layout(void) {
    char t[20];
    s_ui.n = 0;
    snprintf(s_ui.title, sizeof s_ui.title, "ONLINE");
    switch (s_ui.page) {
    case PG_ONLINE: {
        static const char *const help[ROWS] = {
            "Let's go! I'll take you to the\nfirst opponent I find!", "Wanna see who's waiting\nfor a fight?",
            "Open a room and wait\nfor a challenger!", "Know your rival's address?\nGo right to their room!",
            "Tell everybody\nwho you are!", "The port, the delay and\nwho can see your room.", "Back to the main menu."};
        row(OT_MENU, "QUICK MATCH"); row(OT_MENU, "FIND MATCH"); row(OT_MENU, "CREATE ROOM"); row(OT_MENU, "JOIN ROOM");
        row(OT_MENU, "PLAYER PROFILE"); row(OT_MENU, "SETTINGS"); row(OT_MENU, "BACK");
        HELP("%s", help[s_ui.row]);
        break;
    }
    case PG_FIND: {
        int had = s_ui.rooms;
        snprintf(s_ui.title, sizeof s_ui.title, "FIND MATCH");
        s_ui.rooms = np_rooms(s_ui.room, NP_ROOMS);
        if (s_ui.top > s_ui.rooms - (ROWS - 1)) s_ui.top = s_ui.rooms - (ROWS - 1);
        if (s_ui.top < 0 || !had) s_ui.top = 0;
        for (int i = s_ui.top; i < s_ui.rooms && i < s_ui.top + ROWS - 1; i++) row(OT_SMALL, "%s  %s", s_ui.room[i].name, s_ui.room[i].net ? "ONLINE" : s_ui.room[i].addr);
        if (!s_ui.rooms) row(OT_SMALL, "SEARCHING%.*s", (int)(s_draws / 20u % 4u), "...")->dim = 1;
        row(OT_MENU, "BACK");
        if (s_ui.row >= s_ui.n) s_ui.row = s_ui.n - 1;
        if (!s_ui.rooms) s_ui.row = 1;
        else if (!had) s_ui.row = 0;       /* (the first room found: on it, not on BACK) */
        if (s_ui.rooms) HELP("%d room%s open.\nPick one!", s_ui.rooms, s_ui.rooms == 1 ? "" : "s");
        else HELP(np_server_state() < 0 ? "The server does not answer.\nOnly your network's rooms..." : "Nobody's here yet...");
        break;
    }
    case PG_WAIT: {
        int st = np_state();
        snprintf(s_ui.title, sizeof s_ui.title, st == NP_HOSTING ? "YOUR ROOM" : "CONNECTING");
        if (st == NP_HOSTING) { row(OT_SMALL, "%s", np_local_addr())->dim = 1; row(OT_SMALL, "PORT %d", s_set.port)->dim = 1; }
        if (st == NP_CONNECTED) row(OT_SMALL, "VS %s", np_peer())->dim = 1;
        row(OT_MENU, "CANCEL");
        s_ui.row = s_ui.n - 1;
        if (st == NP_HOSTING) HELP("Waiting for a challenger%.*s", (int)(s_draws / 20u % 4u), "...");
        else if (st == NP_CONNECTED) HELP("%s is here!\nGet ready!", np_peer());
        else HELP("Looking for the other player%.*s", (int)(s_draws / 20u % 4u), "...");
        break;
    }
    case PG_JOIN:
        snprintf(s_ui.title, sizeof s_ui.title, "JOIN ROOM");
        addr_wide(s_set.addr, t);
        row(OT_SMALL, "%s", s_ui.edit && s_ui.row == 0 ? edited() : t);
        row(OT_SMALL, "PORT  < %d >", s_set.port);
        row(OT_MENU, "CONNECT");
        row(OT_MENU, "BACK");
        if (s_ui.edit) HELP("Left, right: the digit.\nUp, down: change it.");
        else if (s_ui.row == 0) HELP("Your rival's address.\nPress to change it.");
        else if (s_ui.row == 1) HELP("The port of the room.");
        else HELP(s_ui.row == 2 ? "Here we go!" : "Back to ONLINE.");
        break;
    case PG_PROFILE:
        snprintf(s_ui.title, sizeof s_ui.title, "PROFILE");
        row(OT_SMALL, "NAME  %s", s_ui.edit ? edited() : s_set.name);
        row(OT_SMALL, "MATCHES  %d", s_set.matches)->dim = 1;
        row(OT_SMALL, "%s", np_local_addr())->dim = 1;
        row(OT_MENU, "BACK");
        if (s_ui.edit) HELP("Left, right: the letter.\nUp, down: change it.");
        else HELP(s_ui.row == 0 ? "The name others see.\nPress to change it." : "Back to ONLINE.");
        break;
    case PG_SETTINGS:
        snprintf(s_ui.title, sizeof s_ui.title, "SETTINGS");
        row(OT_SMALL, "PORT  < %d >", s_set.port);
        row(OT_SMALL, "DELAY  < %d >", s_set.delay);
        row(OT_SMALL, "VISIBLE  < %s >", s_set.visible ? "ON" : "OFF");
        row(OT_MENU, "BACK");
        if (s_ui.row == 0) HELP("The port your room opens on.");
        else if (s_ui.row == 1) HELP("Steps from button to move.\nMore for far-off rivals!");
        else if (s_ui.row == 2) HELP("Show your room to the\nother players?");
        else HELP("Back to ONLINE.");
        break;
    }
    if (s_ui.note[0] && (int32_t)(s_ui.note_until - s_draws) > 0) HELP("%s", s_ui.note);
}

static int row_free(int r) { return r >= 0 && r < s_ui.n && !s_ui.r[r].dim; }
static void move_row(int by) {
    for (int k = 0, r = s_ui.row; k < s_ui.n; k++) {
        r = (r + by + s_ui.n) % s_ui.n;
        if (row_free(r)) { s_ui.row = r; return; }
    }
}

static void edit_begin(const char *v) {
    snprintf(s_ui.buf, sizeof s_ui.buf, "%s", v);
    s_ui.edit = 1, s_ui.at = 0;
}
/* 1: something changed (a sound) */
static int edit_step(uint32_t rep, const char *set, int len) {
    int n = (int)strlen(set), old = s_ui.at;
    if (rep & (B_LEFT | B_RIGHT)) {
        int by = rep & B_RIGHT ? 1 : -1;
        do s_ui.at = (s_ui.at + by + len) % len; while (s_ui.buf[s_ui.at] == '.' && n <= 10);
        return s_ui.at != old;
    }
    if (rep & (B_UP | B_DOWN)) {
        const char *p = strchr(set, s_ui.buf[s_ui.at]);
        int k = p && *p ? (int)(p - set) : 0;
        s_ui.buf[s_ui.at] = set[(k + (rep & B_UP ? 1 : n - 1)) % n];
        return 1;
    }
    return 0;
}

static void open_wait(void) { go(PG_WAIT, 0); }

/* a step of the ONLINE pages. The match begins: 1 */
static int pages_step(CPU *restrict c, uint8_t *restrict m) {
    uint32_t press = PRESSED, rep = REPEAT;
    int snd = 0, st = np_state();
    if (st == NP_FAILED || st == NP_LOST) {
        note(np_error());
        np_cancel();
        if (s_ui.page == PG_WAIT) go(s_ui.from ? s_ui.from : PG_ONLINE, s_ui.from == PG_JOIN ? 2 : 0);
        sound(c, m, SND_NO);
        return 0;
    }
    if (st == NP_CONNECTED) {
        if (s_ui.page != PG_WAIT) open_wait();
        if (!s_ui.met) s_ui.met = s_draws;
        if (s_draws - s_ui.met > 120u) return 1;       /* ("... is here!" for two seconds) */
    } else s_ui.met = 0;
    page_layout();
    if (s_ui.edit) {
        static const char letters[] = " ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-._!";
        int name = s_ui.page == PG_PROFILE;
        if (press & (B_OK | B_START | B_BACK)) {
            if (!(press & B_BACK)) {
                if (name) {
                    int n = (int)strlen(s_ui.buf);
                    while (n > 0 && s_ui.buf[n - 1] == ' ') s_ui.buf[--n] = 0;
                    snprintf(s_set.name, sizeof s_set.name, "%.11s", s_ui.buf[0] ? s_ui.buf : "PLAYER");
                } else addr_narrow(s_ui.buf, s_set.addr);
                set_save();
            }
            s_ui.edit = 0;
            snd = press & B_BACK ? SND_BACK : SND_OK;
        } else if (edit_step(rep, name ? letters : "0123456789", name ? NP_NAME - 1 : 15)) snd = SND_MOVE;
        page_layout();
        if (snd) sound(c, m, snd);
        return 0;
    }
    int find = s_ui.page == PG_FIND && s_ui.rooms > ROWS - 1;      /* (more rooms than rows: the list moves) */
    if (find && (rep & B_UP) && s_ui.row == 0 && s_ui.top > 0) { s_ui.top--; snd = SND_MOVE; }
    else if (find && (rep & B_DOWN) && s_ui.row == ROWS - 2 && s_ui.top + ROWS - 1 < s_ui.rooms) { s_ui.top++; snd = SND_MOVE; }
    else if (rep & B_UP) { int o = s_ui.row; move_row(-1); if (o != s_ui.row) snd = SND_MOVE; }
    else if (rep & B_DOWN) { int o = s_ui.row; move_row(1); if (o != s_ui.row) snd = SND_MOVE; }
    int by = rep & B_RIGHT ? 1 : rep & B_LEFT ? -1 : 0;
    int ok = (press & B_OK) != 0, back = (press & B_BACK) != 0, last = s_ui.row == s_ui.n - 1;
    if (ok || back) s_ui.note_until = s_draws;
    switch (s_ui.page) {
    case PG_ONLINE:
        if (back || (ok && last)) { go(PG_NONE, 0); wr(rd(CTX) + C_ROW, ONLINE_ROW); snd = SND_BACK; break; }
        if (!ok) break;
        snd = SND_OK;
        s_ui.from = PG_ONLINE;
        if (s_ui.row == 0) { np_quick(s_set.port); open_wait(); }
        else if (s_ui.row == 1) go(PG_FIND, 0);
        else if (s_ui.row == 2) { np_host(s_set.port, s_set.visible); open_wait(); }
        else go(s_ui.row == 3 ? PG_JOIN : s_ui.row == 4 ? PG_PROFILE : PG_SETTINGS, 0);
        break;
    case PG_FIND:
        if (back || (ok && last)) { go(PG_ONLINE, 1); snd = SND_BACK; }
        else if (ok && s_ui.top + s_ui.row < s_ui.rooms) {
            const NpRoom *r = &s_ui.room[s_ui.top + s_ui.row];
            s_ui.from = PG_FIND;
            if (r->net) np_join_net(r->id);
            else np_join(r->addr, r->port);
            open_wait();
            snd = SND_OK;
        }
        break;
    case PG_WAIT:
        if (ok || back) { np_cancel(); go(s_ui.from ? s_ui.from : PG_ONLINE, 0); snd = SND_BACK; }
        break;
    case PG_JOIN:
        if (back || (ok && last)) { set_save(); go(PG_ONLINE, 3); snd = SND_BACK; }
        else if (s_ui.row == 1 && by) { s_set.port = s_set.port + by < 1024 ? 65535 : s_set.port + by > 65535 ? 1024 : s_set.port + by; snd = SND_MOVE; }
        else if (ok && s_ui.row == 0) { char t[20]; addr_wide(s_set.addr, t); edit_begin(t); snd = SND_OK; }
        else if (ok && s_ui.row == 2) { set_save(); s_ui.from = PG_JOIN; np_join(s_set.addr, s_set.port); open_wait(); snd = SND_OK; }
        break;
    case PG_PROFILE:
        if (back || (ok && last)) { go(PG_ONLINE, 4); snd = SND_BACK; }
        else if (ok && s_ui.row == 0) { char t[20]; snprintf(t, sizeof t, "%-11s", s_set.name); edit_begin(t); snd = SND_OK; }
        break;
    case PG_SETTINGS:
        if (back || (ok && last)) { set_save(); go(PG_ONLINE, 5); snd = SND_BACK; break; }
        if (ok && s_ui.row == 2) by = 1;
        if (!by || s_ui.row > 2) break;
        snd = SND_MOVE;
        if (s_ui.row == 0) s_set.port = s_set.port + by < 1024 ? 65535 : s_set.port + by > 65535 ? 1024 : s_set.port + by;
        else if (s_ui.row == 1) s_set.delay = (s_set.delay - 1 + by + 8) % 8 + 1;
        else s_set.visible = !s_set.visible;
        break;
    }
    page_layout();
    if (snd) sound(c, m, snd);
    return 0;
}

/* ---- the match: what both games start with ---- */
#define PROGRESS 0x5c0c90u
#define PROGRESS_LEN 0x4070u
static uint8_t *s_mine;                  /* this game's progress, while a match has the host's in its place */
static int match_begin(CPU *restrict c, uint8_t *restrict m) {
    /* what the two games must have alike to run alike: the progress and options (who can be chosen, and how a fight
       is set), from 0x5c0c90 to the menus' own words; the C library's random number (its reent at *0x40ed48) and the
       game's own (F_00127ca0: a word at gp - 0x7fe8); the two pads' state (how long each button has been up or down,
       counted from the game's start) */
    NpRegion same[4] = {{PROGRESS, PROGRESS_LEN}, {adr(rd(0x40ed48u) + 0xa8u), 8}, {GPA(0x7fe8), 4}, {0x4ad6c0u, 2 * 0xbcu}};
    uint8_t *mine = malloc(PROGRESS_LEN);
    if (!mine) return 0;
    memcpy(mine, m + PROGRESS, PROGRESS_LEN);
    if (!np_begin(same, 4)) { memcpy(m + PROGRESS, mine, PROGRESS_LEN); free(mine); return 0; }
    if (np_is_host()) free(mine);        /* (the match has this game's progress: it goes on as after any duel) */
    else s_mine = mine;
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
    return 1;
}

/* DRAGON DUEL's start (how: 1 the characters, else the choice of who plays, where Back at the characters leads).
   In a match there is nothing to choose: Back ends it, by the same two calls as the characters' way to the main menu
   (0x2dc344) */
void __wrap_F_002debd0(CPU *restrict c, uint8_t *restrict m) {
    if (!(netplay_active() || np_left()) || (int16_t)gpr(c, 4) == 1) { __real_F_002debd0(c, m); return; }
    c->r[4].d[0] = 5, c->r[5].d[0] = 0;
    F_002ad920(c, m);
    c->r[4].d[0] = 10, c->r[5].d[0] = 0;
    F_002ad840(c, m);
}

/* ---- the menu's tasks ---- */
void __wrap_F_002c64f0(CPU *restrict c, uint8_t *restrict m) {
    __real_F_002c64f0(c, m);
    g_m = m;
    if (!rd(CTX)) return;
    c->r[4].d[0] = BLOCK_SIZE;
    c->r[5].d[0] = c->r[6].d[0] = c->r[7].d[0] = 0;
    F_00134e50(c, m);
    s_block = gpr(c, 2);
    if (s_block) pack_make();
    else rt_log("online: no room in the game's heap for the menu's pictures (%u bytes): the menu as it was", BLOCK_SIZE);
    set_load();
    memset(&s_ui, 0, sizeof s_ui);
    if (s_mine) { memcpy(m + PROGRESS, s_mine, PROGRESS_LEN); free(s_mine); s_mine = NULL; }
    if (np_state() == NP_PLAYING) np_cancel();   /* (back at the main menu: the match is over) */
    else if (np_state() == NP_LOST) { wr(rd(CTX) + C_ROW, ONLINE_ROW); go(PG_ONLINE, 0); }   /* (it says why) */
}

void __wrap_F_002c58a0(CPU *restrict c, uint8_t *restrict m) {
    g_m = m;
    uint32_t ctx = rd(CTX);
    if (!s_block || !ctx) { __real_F_002c58a0(c, m); return; }
    if (s_ui.page) {
        if (pages_step(c, m) && match_begin(c, m)) {
            s_set.matches++;
            set_save();
            go(PG_NONE, 0);
        }
        return;
    }
    int was = (int)rd(ctx + C_ROW);
    uint32_t press = PRESSED, rep = REPEAT;
    __real_F_002c58a0(c, m);             /* (from row 6 it goes up to 5 and down to 0 by itself; Cross does nothing) */
    if (press & B_HELP) return;
    if ((was == 5 && (rep & B_DOWN) && !(rep & B_UP)) || (was == 0 && (rep & B_UP) && !(rep & B_DOWN))) wr(ctx + C_ROW, ONLINE_ROW);
    else if (was == ONLINE_ROW && (press & B_OK) && !(rep & (B_UP | B_DOWN)) && !(press & B_BACK)) {
        sound(c, m, SND_OK);
        go(PG_ONLINE, 0);
        page_layout();
    }
}

/* the rows: the game's are 40 apart, ours 38, so that seven fit in a panel 25 longer (the robot and its banner are
   just under it). A height y of the game's rows: */
#define PITCH 38.0f
#define GROW 25.0f
#define ROWS_X 3.0f              /* (the first letter under the game's) */
#define ROW_Y(y) (56.0f + ((y) - 57.0f) * (PITCH / 40.0f))
static uint32_t s_spr_n, s_list_n;

static Spr *spr_new(const Spr *from, float z) {
    if (s_spr_n >= SPR_MAX || s_list_n >= LIST_MAX) return NULL;
    uint32_t at = s_block + OFF_SPR + 0x60u * s_spr_n++;
    Spr *s = (Spr *)(g_m + adr(at));
    *s = *from;
    wr(s_block + OFF_LIST + 8u * s_list_n, at);
    memcpy(g_m + adr(s_block + OFF_LIST + 8u * s_list_n + 4u), &z, 4);
    s_list_n++;
    return s;
}
/* the sprite shows a slot's picture, k the size of its texels */
static void spr_text(Spr *s, int slot, float k) {
    s->pack = s_block, s->base = KEY_BASE, s->tex = (int16_t)slot, s->sub = 0;
    s->l = 0, s->t = 0, s->r = s_slot[slot].w * k, s->b = s_slot[slot].h * k;
    s->u0 = 0, s->v0 = 0, s->u1 = (float)s_slot[slot].w, s->v1 = (float)s_slot[slot].h;
}

static void layout(uint32_t ctx) {
    uint32_t list = rd(QUEUE), n = rd(QUEUED), pack = rd(ctx + C_PACK), help = rd(ctx + C_HELP);
    if (n > LIST_MAX - SPR_MAX) n = LIST_MAX - SPR_MAX;
    s_spr_n = s_list_n = 0;
    const Spr *model = NULL;             /* a row of the game's: how ours come in, go out and are blended */
    float model_z = 0;
    Spr keep;
    int main_row = (int)rd(ctx + C_ROW), page = s_ui.page;
    for (uint32_t i = 0; i < n; i++) {
        uint32_t at = rd(list + 8u * i);
        float z;
        memcpy(&z, g_m + adr(list + 8u * i + 4u), 4);
        const Spr *s = (const Spr *)(g_m + adr(at));
        int ours = 0;
        if ((s->flags & 1u) && s->pack == pack && pack) {
            if (s->tex == 0 || s->tex == 20) {                 /* a row's words */
                int r = (int)((s->y - 39.0f) / 40.0f + 0.5f);
                ours = 1;
                if (r == 5) { keep = *s; keep.y = s->y; model = &keep; model_z = z; }
                if (!page) { Spr *d = spr_new(s, z); if (d) d->y = ROW_Y(s->y + 18.0f) - 18.0f; }
            } else if (s->tex == 12) {                         /* the highlight */
                Spr *d = spr_new(s, z);
                float y = page ? 57.0f + 40.0f * s_ui.row : s->y;
                ours = 1;
                if (d) { d->y = ROW_Y(y); d->t *= PITCH / 40.0f; d->b *= PITCH / 40.0f; }
            } else if (s->tex == 6) {                          /* the panel's fill */
                Spr *d = spr_new(s, z);
                ours = 1;
                if (d) d->b += GROW * (s->b - s->t) / 272.0f;
            } else if (s->tex == 3) {                          /* its frame: the corners as they are, the sides longer */
                float k = (s->b - s->t) / 304.0f, cut[4] = {0, 60, 244, 304};
                ours = 1;
                for (int p = 0; p < 3; p++) {
                    Spr *d = spr_new(s, z);
                    if (!d) break;
                    float grow0 = p == 2 ? GROW : 0, grow1 = p >= 1 ? GROW : 0;
                    d->t = s->t + (cut[p] + grow0) * k, d->b = s->t + (cut[p + 1] + grow1) * k;
                    d->v0 = s->v0 + cut[p], d->v1 = s->v0 + cut[p + 1];
                }
            } else if (s->tex == 1 && page) {                  /* the title */
                int slot = text_slot(s_ui.title, OT_TITLE, 216);
                ours = 1;
                Spr *d = slot >= 0 ? spr_new(s, z) : NULL;
                if (d) {
                    float k = (s->r - s->l) / 216.0f, mid = (s->l + s->r) / 2, top = s->t;
                    spr_text(d, slot, k);
                    d->l = mid - d->r / 2, d->r = mid + d->r / 2, d->t = top, d->b += top;
                }
            }
        } else if ((s->flags & 1u) && s->pack == help && help && (page || main_row == ONLINE_ROW)) {   /* the help line */
            int slot = text_slot(page ? s_ui.help : "Wanna fight somebody far\naway? Let's go ONLINE!", OT_HELP, 272);
            ours = 1;
            Spr *d = slot >= 0 ? spr_new(s, z) : NULL;
            if (d) {
                float cx = s->x + (s->l + s->r) / 2, cy = s->y + (s->t + s->b) / 2;
                int lines = 1;
                for (const char *p = s_slot[slot].text; *p; p++) lines += *p == '\n';
                spr_text(d, slot, 1);
                d->x = cx - d->r / 2, d->y = cy - (float)lines * 13.0f;
            }
        }
        if (!ours && s_list_n < LIST_MAX) {
            wr(s_block + OFF_LIST + 8u * s_list_n, at);
            memcpy(g_m + adr(s_block + OFF_LIST + 8u * s_list_n + 4u), &z, 4);
            s_list_n++;
        }
    }
    if (model && !page) {                                      /* ONLINE, under the last row */
        int slot = text_slot("ONLINE", OT_MENU, 264);
        Spr *d = slot >= 0 ? spr_new(model, model_z) : NULL;
        if (d) { spr_text(d, slot, 0.9f); d->y = ROW_Y(model->y + 58.0f) - 18.0f; d->x = model->x + ROWS_X; }
    } else if (model) {
        float in = (float)(s_draws - s_ui.since) / 8.0f;       /* the page's rows come in from the left */
        if (in > 1) in = 1;
        for (int i = 0; i < s_ui.n; i++) {
            int slot = text_slot(s_ui.r[i].text, s_ui.r[i].style, 232);
            Spr *d = slot >= 0 ? spr_new(model, model_z) : NULL;
            if (!d) continue;
            spr_text(d, slot, 0.9f);
            d->x = model->x + ROWS_X - 40.0f * (1 - in) * (1 - in), d->y = ROW_Y(57.0f + 40.0f * i) - 18.0f;
            d->col[3] *= in * (s_ui.r[i].dim ? 0.6f : 1);
        }
    }
    wr(QUEUE, s_block + OFF_LIST);
    wr(QUEUED, s_list_n);
}

void __wrap_F_002c5800(CPU *restrict c, uint8_t *restrict m) {
    g_m = m;
    c->r[4].d[0] = c->r[5].d[0] = 0;
    F_001b1a00(c, m);
    uint32_t ctx = rd(CTX), list = rd(QUEUE);
    s_draws++;
    if (s_block && ctx) layout(ctx);
    F_001b8210(c, m);
    wr(QUEUE, list);
}
#endif
