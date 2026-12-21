/* Who plays, chosen at Roshi's menu (who.c): offline, with the memory card of this computer (<data>/mc0) and no ONLINE in
   the main menu; or with an account, whose card is kept by the server and only in memory here: fetched when one enters,
   read and written by the game in memory (mc.c), sent back a little after each time the game writes it and when the game
   closes, never written to this computer's disc. Every fighter and stage is free (ux.c). The server takes only the game's
   own three files and keeps them per account (Servidor/salas.py SAVEGET, SAVEPUT); nothing else of the account changes
   through here. */
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "rt.h"
#include "netplay.h"

#define GAME "BASLUS-21842DBZIW"
static const char *const k_files[3] = {GAME, "icon.sys", "icon0.ico"};
enum { FILE_MAX = 65536 };
static volatile int s_mode;                   /* 0 not chosen yet, 1 offline, 2 an account */
static pthread_mutex_t s_mx = PTHREAD_MUTEX_INITIALIZER;

static uint32_t cloud_ms(void) { return (uint32_t)(plat_time_us() / 1000u); }
int cloud_mode(void) { return s_mode; }
void cloud_offline(void) { s_mode = 1; }

static const char k_b64[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
static size_t b64_out(const uint8_t *in, size_t n, char *out) {
    size_t o = 0;
    for (size_t i = 0; i < n; i += 3) {
        uint32_t v = (uint32_t)in[i] << 16 | (i + 1 < n ? (uint32_t)in[i + 1] << 8 : 0) | (i + 2 < n ? in[i + 2] : 0);
        out[o++] = k_b64[v >> 18 & 63], out[o++] = k_b64[v >> 12 & 63];
        out[o++] = i + 1 < n ? k_b64[v >> 6 & 63] : '=', out[o++] = i + 2 < n ? k_b64[v & 63] : '=';
    }
    out[o] = 0;
    return o;
}
static int b64_in(const char *in, uint8_t *out, size_t room, size_t *n) {   /* 0: not base64, or too much */
    uint32_t v = 0;
    int bits = 0;
    for (; *in && *in != '='; in++) {
        const char *p = strchr(k_b64, *in);
        if (!p || !*in) return 0;
        v = v << 6 | (uint32_t)(p - k_b64), bits += 6;
        if (bits >= 8) {
            if (*n >= room) return 0;
            out[(*n)++] = (uint8_t)(v >> (bits - 8)), bits -= 8;
        }
    }
    return 1;
}

/* ---- the account's card, in memory: its folders and files by their path on the card ("/BASLUS-21842DBZIW/icon.sys") */
typedef struct { char path[64]; int dir; uint8_t *d; uint32_t n, cap; } Ent;
enum { ENTS = 24, CARD_MAX = 262144 };
static Ent s_e[ENTS];
static int find(const char *p) { for (int i = 0; i < ENTS; i++) if (s_e[i].path[0] && !strcmp(s_e[i].path, p)) return i; return -1; }
static int make(const char *p, int dir) {
    if (strlen(p) >= sizeof s_e[0].path) return -1;
    for (int i = 0; i < ENTS; i++)
        if (!s_e[i].path[0]) { memset(&s_e[i], 0, sizeof s_e[i]); snprintf(s_e[i].path, sizeof s_e[i].path, "%s", p); s_e[i].dir = dir; return i; }
    return -1;
}
static int put(int i, uint32_t at, const uint8_t *in, uint32_t n) {   /* bytes written */
    if (i < 0 || s_e[i].dir || at > CARD_MAX || n > CARD_MAX - at) return -1;
    if (at + n > s_e[i].cap) {
        uint32_t cap = (at + n + 4095u) & ~4095u;
        uint8_t *d = realloc(s_e[i].d, cap);
        if (!d) return -1;
        memset(d + s_e[i].cap, 0, cap - s_e[i].cap);
        s_e[i].d = d, s_e[i].cap = cap;
    }
    memcpy(s_e[i].d + at, in, n);
    if (at + n > s_e[i].n) s_e[i].n = at + n;
    return (int)n;
}
static void drop(int i) { free(s_e[i].d); memset(&s_e[i], 0, sizeof s_e[i]); }
static void card_file(const char *name, const uint8_t *d, uint32_t n) {
    char p[64];
    snprintf(p, sizeof p, "/" GAME "/%s", name);
    if (find("/" GAME) < 0) make("/" GAME, 1);
    int i = find(p);
    if (i < 0) i = make(p, 0);
    if (i >= 0) s_e[i].n = 0, put(i, 0, d, n);
}

/* (mc.c, the game's thread) the card's calls, while it is an account's */
int cmem_on(void) { return s_mode == 2; }
int cmem_find(const char *p) { pthread_mutex_lock(&s_mx); int i = find(p); pthread_mutex_unlock(&s_mx); return i; }
int cmem_make(const char *p, int dir) { pthread_mutex_lock(&s_mx); int i = find(p) < 0 ? make(p, dir) : -1; pthread_mutex_unlock(&s_mx); return i; }
int cmem_dir(int i) { return i >= 0 && i < ENTS && s_e[i].dir; }
uint32_t cmem_size(int i) { return i >= 0 && i < ENTS ? s_e[i].n : 0; }
int cmem_read(int i, uint32_t at, uint8_t *out, uint32_t n) {
    pthread_mutex_lock(&s_mx);
    int k = i < 0 || i >= ENTS || at >= s_e[i].n ? 0 : (int)(n < s_e[i].n - at ? n : s_e[i].n - at);
    if (k) memcpy(out, s_e[i].d + at, (size_t)k);
    pthread_mutex_unlock(&s_mx);
    return k;
}
int cmem_write(int i, uint32_t at, const uint8_t *in, uint32_t n) {
    pthread_mutex_lock(&s_mx);
    int k = i >= 0 && i < ENTS ? put(i, at, in, n) : -1;
    pthread_mutex_unlock(&s_mx);
    return k;
}
const char *cmem_path(int i) { return i >= 0 && i < ENTS && s_e[i].path[0] ? s_e[i].path : NULL; }   /* (the walk of a folder) */
int cmem_delete(const char *p) {
    pthread_mutex_lock(&s_mx);
    int i = find(p);
    size_t l = strlen(p);
    if (i >= 0) for (int k = 0; k < ENTS; k++) if (k == i || (s_e[k].path[0] && !strncmp(s_e[k].path, p, l) && s_e[k].path[l] == '/')) drop(k);
    pthread_mutex_unlock(&s_mx);
    return i >= 0 ? 0 : -1;
}
int cmem_rename(const char *a, const char *b) {
    pthread_mutex_lock(&s_mx);
    int i = find(a), ok = i >= 0 && find(b) < 0 && strlen(b) < sizeof s_e[0].path;
    if (ok) snprintf(s_e[i].path, sizeof s_e[i].path, "%s", b);
    pthread_mutex_unlock(&s_mx);
    return ok ? 0 : -1;
}
int cloud_has_save(void) { return cmem_find("/" GAME "/" GAME) >= 0; }

static long read_file(const char *file, uint8_t *buf) {     /* (this computer's card) */
    char p[400];
    snprintf(p, sizeof p, "%s/mc0/" GAME "/%s", plat_data_dir(), file);
    FILE *f = fopen(p, "rb");
    if (!f) return -1;
    long n = (long)fread(buf, 1, FILE_MAX, f);
    int more = fgetc(f) != EOF;
    fclose(f);
    return more ? -1 : n;
}

/* (the account's connection already said who it is) the card to the server: 1 taken */
static int send_card(void) {
    char err[96], l[300];
    static uint8_t buf[FILE_MAX];
    static char b64[FILE_MAX * 4 / 3 + 8];
    int64_t s = np_login(err, sizeof err);
    if (s < 0) return 0;
    int ok = np_say(s, "SAVEPUT\n"), files = 0;
    for (int i = 0; ok && i < 3; i++) {
        char p[64];
        snprintf(p, sizeof p, "/" GAME "/%s", k_files[i]);
        pthread_mutex_lock(&s_mx);                          /* (the file as it is now: the game may be writing) */
        int e = find(p);
        long n = e >= 0 && s_e[e].n <= FILE_MAX ? (long)s_e[e].n : 0;
        if (n) memcpy(buf, s_e[e].d, (size_t)n);
        pthread_mutex_unlock(&s_mx);
        if (n <= 0) continue;
        snprintf(l, sizeof l, "F %s %ld\n", k_files[i], n);
        ok = np_say(s, l), files++;
        size_t len = b64_out(buf, (size_t)n, b64);
        for (size_t at = 0; ok && at < len; at += 240) { snprintf(l, sizeof l, "D %.240s\n", b64 + at); ok = np_say(s, l); }
    }
    ok = ok && files && np_say(s, "END\n") && np_line(s, l, sizeof l, 8000) > 0 && !strcmp(l, "OK SAVE");
    np_hang_up(s);
    rt_log("cloud: the card %s the server (%d files)", ok ? "is at" : "did not reach", files);
    return ok;
}
/* the server's card for this account, into memory; -1 could not, 0 it has none, 1 here */
static int fetch_card(char *err, int n) {
    static uint8_t buf[FILE_MAX];
    char l[300], name[32] = "";
    size_t got = 0, want = 0;
    int64_t s = np_login(err, n);
    if (s < 0) return -1;
    int files = 0, k = 0, ok = np_say(s, "SAVEGET\n");
    while (ok && (k = np_line(s, l, sizeof l, 8000)) > 0) {
        if (!strncmp(l, "D ", 2) && name[0]) { if (!b64_in(l + 2, buf, sizeof buf, &got)) break; continue; }
        if (name[0]) {                                      /* (a file ends where the next line is not its) */
            if (got != want) break;
            pthread_mutex_lock(&s_mx);
            card_file(name, buf, (uint32_t)got);
            pthread_mutex_unlock(&s_mx);
            files++, name[0] = 0;
        }
        if (!strcmp(l, "END")) { np_hang_up(s); return files > 0; }
        long w = 0;
        if (sscanf(l, "F %31s %ld", name, &w) != 2 || w <= 0 || w > FILE_MAX) break;
        want = (size_t)w, got = 0;
    }
    np_hang_up(s);
    snprintf(err, (size_t)n, "Your save could not be fetched. Try again.");
    return -1;
}
/* (waits for the server) the account this computer has the key to: its card fetched into memory. The first time the
   account has none, this computer's own card goes up to it (and stays where it was). 1 ready, 0 err says why */
static volatile uint32_t s_sent_at;
static void flush(void);
int cloud_enter(char *err, int n) {
    char id[8];
    np_local_addr();                                       /* (the network started: sockets, on Windows) */
    if (!np_account_id(id)) { snprintf(err, (size_t)n, "Log in to your account."); return 0; }
    pthread_mutex_lock(&s_mx);
    for (int i = 0; i < ENTS; i++) drop(i);
    pthread_mutex_unlock(&s_mx);
    int r = fetch_card(err, n);
    if (r < 0) return 0;
    if (r == 0) {                                          /* (a new account: this computer's card, once) */
        static uint8_t buf[FILE_MAX];
        int copied = 0;
        pthread_mutex_lock(&s_mx);
        for (int i = 0; i < 3; i++) {
            long k = read_file(k_files[i], buf);
            if (k > 0) card_file(k_files[i], buf, (uint32_t)k), copied++;
        }
        pthread_mutex_unlock(&s_mx);
        if (copied && send_card()) s_sent_at = cloud_ms() | 1u;
        rt_log("cloud: a new account's card: %d files of this computer's", copied);
    }
    s_mode = 2;
    atexit(flush);
    return 1;
}

/* (mc.c) the game wrote to the card: it goes to the server once the game has been quiet a moment (the server takes one
   every 3 s: again later when it did not) */
static volatile uint32_t s_dirty_at;
static void *sender(void *arg) {
    (void)arg;
    for (;;) {
        plat_sleep_us(250000);
        uint32_t at = s_dirty_at;
        if (!at || s_mode != 2 || (uint32_t)(cloud_ms() - at) < 1200) continue;
        if (send_card()) s_sent_at = cloud_ms() | 1u, __sync_bool_compare_and_swap(&s_dirty_at, at, 0);
        else s_dirty_at = cloud_ms() | 1u;
    }
    return NULL;
}
void cloud_written(void) {
    static int started;
    if (s_mode != 2) return;
    s_dirty_at = cloud_ms() | 1u;
    if (!started++) { pthread_t t; if (!pthread_create(&t, NULL, sender, NULL)) pthread_detach(t); }
}
/* the game closing: what is not at the server yet goes now */
static void flush(void) {
    if (s_mode != 2 || !s_dirty_at) return;
    uint32_t since = cloud_ms() - s_sent_at;
    if (s_sent_at && since < 3200) plat_sleep_us((3200 - since) * 1000u);
    rt_log("cloud: the game closes: its card %s", send_card() ? "is at the server" : "could not be sent");
}
