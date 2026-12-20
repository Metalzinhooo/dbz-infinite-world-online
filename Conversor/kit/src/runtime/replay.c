/* Replays. A fight is the same whenever it has the same start and the same pads (netplay.c), so a file has only those:
 * the regions of memory both games began with, both pads of every step, the states to compare with, and what was decided
 * in the menu after each fight. They are the frames a watcher gets from the server; seeing one is watching it.
 * A few tens of KB for a fight. In the data folder, replays/YYYYMMDD-HHMMSS.iwr, the RP_LIST newest ones. */
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#ifdef _WIN32
#include <direct.h>
#define mkdir(p, m) _mkdir(p)
#endif
#include "rt.h"
#include "replay.h"

#define SPADS 13u             /* (netplay.c M_SPADS) */
#define BATCH 60u
#define MOST (32u << 20)
static FILE *s_f;
static RpHead s_h;
static uint8_t s_batch[BATCH * 17u + 5u], s_last[16];
static uint32_t s_n, s_at, s_fight_at;
static int s_bad;

static void path(char *o, size_t n, const char *file) { snprintf(o, n, "%s/replays%s%s", plat_data_dir(), *file ? "/" : "", file); }
static uint32_t crc(uint32_t c, const uint8_t *p, uint32_t n) {
    for (c = ~c; n--; p++) { c ^= *p; for (int i = 0; i < 8; i++) c = c >> 1 ^ (0xedb88320u & (0u - (c & 1u))); }
    return ~c;
}
static void out(const void *p, uint32_t n) {
    s_h.crc = crc(s_h.crc, p, n);
    if (fwrite(p, 1, n, s_f) != n) s_bad = 1;
}
static void frame(uint8_t type, const void *p, uint32_t n) {
    uint8_t head[4] = {type, (uint8_t)n, (uint8_t)(n >> 8), (uint8_t)(n >> 16)};
    out(head, 4);
    if (n) out(p, n);
}
static void flush(void) {
    if (!s_n) return;
    uint32_t first = s_h.steps - s_n;
    memcpy(s_batch, &first, 4);
    s_batch[4] = (uint8_t)s_n;
    frame(SPADS, s_batch, 5 + s_at);
    s_n = s_at = 0;
}

void rp_begin(const RpHead *h) {
    char p[400];
    rp_end();
    path(p, sizeof p, "");
    mkdir(p, 0755);
    path(p, sizeof p, "now.tmp");
    s_f = fopen(p, "wb");
    if (!s_f) { rt_log("replay: %s could not be written", p); return; }
    s_h = *h;
    memcpy(s_h.magic, "IWRP", 4);
    s_h.when = (int64_t)time(NULL);
    s_h.crc = s_h.steps = 0;
    s_n = s_at = s_fight_at = 0, s_bad = 0;
    for (int i = 0; i < 16; i++) s_last[i] = (i & 7) < 4 ? 0 : 0x80;
    if (fwrite(&s_h, sizeof s_h, 1, s_f) != 1) s_bad = 1;
}
void rp_put(uint8_t type, const void *p, uint32_t n) { if (s_f) { flush(); frame(type, p, n); } }
void rp_pads(const void *two) {
    if (!s_f) return;
    const uint8_t *p = two;
    uint8_t *flag = &s_batch[5 + s_at++];
    *flag = 0;
    for (int k = 0; k < 2; k++)
        if (memcmp(p + 8 * k, s_last + 8 * k, 8)) { *flag |= (uint8_t)(1 << k); memcpy(s_batch + 5 + s_at, p + 8 * k, 8); s_at += 8; }
    memcpy(s_last, p, 16);
    s_h.steps++;
    if (++s_n == BATCH) flush();
}
void rp_fight(int c0, int c1) { s_h.chars[0] = (int16_t)c0, s_h.chars[1] = (int16_t)c1; if (!s_h.fights) s_fight_at = s_h.steps; s_h.fights++; }
void rp_won(int side) { if (side == 0 || side == 1) s_h.wins[side]++; }

static int newest(const void *a, const void *b) { return strcmp(((const RpItem *)b)->file, ((const RpItem *)a)->file); }
/* the names only, newest first; as many as there are. to free() */
static RpItem *names(int *n) {
    char p[400];
    RpItem *l = NULL;
    int cap = 0;
    *n = 0;
    path(p, sizeof p, "");
    DIR *d = opendir(p);
    for (struct dirent *e; d && (e = readdir(d));) {
        size_t k = strlen(e->d_name);
        if (k < 5 || k >= sizeof l->file || strcmp(e->d_name + k - 4, ".iwr")) continue;
        if (*n == cap) { void *b = realloc(l, (size_t)(cap += 64) * sizeof *l); if (!b) break; l = b; }
        memset(&l[*n], 0, sizeof *l);
        strcpy(l[(*n)++].file, e->d_name);
    }
    if (d) closedir(d);
    if (*n) qsort(l, (size_t)*n, sizeof *l, newest);
    return l;
}
void rp_remove(const char *file) {
    char p[400];
    if (!*file || strpbrk(file, "/\\:")) return;
    path(p, sizeof p, file);
    remove(p);
}
void rp_end(void) {
    char a[400], b[400], name[24];
    if (!s_f) return;
    flush();
    if (fseek(s_f, 0, SEEK_SET) || fwrite(&s_h, sizeof s_h, 1, s_f) != 1) s_bad = 1;
    if (fclose(s_f)) s_bad = 1;
    s_f = NULL;
    path(a, sizeof a, "now.tmp");
    if (s_bad || !s_h.fights || s_h.steps - s_fight_at < 300u) { remove(a); return; }      /* (under five seconds of fight) */
    time_t t = (time_t)s_h.when;
    struct tm *l = localtime(&t);
    if (!l || !strftime(name, sizeof name, "%Y%m%d-%H%M%S.iwr", l)) return;
    path(b, sizeof b, name);
    remove(b);
    if (rename(a, b)) { rt_log("replay: %s could not be written", b); return; }
    rt_log("replay: %s: %u steps, %d fights", name, s_h.steps, s_h.fights);
    int n;
    RpItem *all = names(&n);
    for (int i = RP_LIST; i < n; i++) rp_remove(all[i].file);
    free(all);
}

static int head_ok(RpHead *h) {
    if (memcmp(h->magic, "IWRP", 4)) return 0;
    for (int i = 0; i < 2; i++) {            /* (a file may come from anybody) */
        h->names[i][11] = 0;
        for (char *c = h->names[i]; *c; c++) if (*c < ' ' || *c > '~' || *c == '%') *c = '?';
    }
    return 1;
}
int rp_list(RpItem *o, int max) {
    int n, k = 0;
    RpItem *all = names(&n);
    for (int i = 0; i < n && k < max; i++) {
        char p[400];
        path(p, sizeof p, all[i].file);
        FILE *f = fopen(p, "rb");
        if (f && fread(&all[i].h, sizeof all[i].h, 1, f) == 1 && head_ok(&all[i].h)) o[k++] = all[i];
        if (f) fclose(f);
    }
    free(all);
    return k;
}
uint8_t *rp_read(const char *file, RpHead *h, uint32_t *n) {
    char p[400];
    uint8_t *b = NULL;
    path(p, sizeof p, file);
    FILE *f = fopen(p, "rb");
    if (!f) return NULL;
    if (!fseek(f, 0, SEEK_END)) {
        long k = ftell(f) - (long)sizeof *h;
        if (k > 0 && (unsigned long)k < MOST && !fseek(f, 0, SEEK_SET) && fread(h, sizeof *h, 1, f) == 1 && head_ok(h) && (b = malloc((size_t)k))) {
            *n = (uint32_t)k;
            if (fread(b, 1, *n, f) != *n || crc(0, b, *n) != h->crc) { free(b); b = NULL; }
        }
    }
    fclose(f);
    return b;
}
