/* The three presets (presets.h): presets.txt beside the settings, a line for each fighter's that was touched. What is chosen here
 * reaches a fight through the game's own window of skills: select.c brings its tray to it. */
#include <stdio.h>
#include <string.h>
#include "rt.h"
#include "presets.h"
#include "presets_data.h"

enum { WHO = 42, N_CAPS = sizeof k_caps / sizeof *k_caps };
static struct { short set[PRE_SLOTS]; char own; } s_set[PRESETS][WHO];
static int s_read;

const Caps *caps_of(int first) {
    for (int i = 0; first > 0 && i < N_CAPS; i++) if (k_caps[i].first == first) return &k_caps[i];
    return NULL;
}
int caps_again(int first) { return first == 63 || first == 68; }
int caps_first(int shop) {
    for (int i = 0; shop > 0 && i < N_CAPS; i++) if (shop >= k_caps[i].shop && shop < k_caps[i].shop + k_caps[i].levels) return k_caps[i].first;
    return 0;
}
/* the progress' capsules: a byte for each (ux.c) */
static int had(int shop) { return shop > 0 && shop < 0x580 && (g_ram[0x5c0c90u + 0xc4u + (uint32_t)shop] & 0xe0) == 0xe0; }
/* everybody has every capsule of the fighters (what the server forbids is taken out of a match, balance.c) */
void caps_give_all(void) {
    for (int i = 0; i < N_CAPS; i++) for (int k = 0; k < k_caps[i].levels; k++) {
        const int shop = k_caps[i].shop + k;
        if (shop > 0 && shop < 0x580) g_ram[0x5c0c90u + 0xc4u + (uint32_t)shop] |= 0xe0;
    }
}
int caps_level(const Caps *c) {
    int best = 0, any = 0;
    if (!c) return 0;
    for (int i = 0; i < c->levels; i++) if (had(c->shop + i)) best = i + 1;
    if (best) return best;
    for (int i = 0; i < N_CAPS && !any; i++) any = had(k_caps[i].shop);
    return any ? 0 : c->levels;                   /* (no save read yet: nothing to go by) */
}
int caps_list(int chr, int slot, const Caps **out, int max) {
    int n = 0;
    if (chr < 0 || chr >= WHO) return 0;
    const int kind = slot == 0 ? 1 : slot < 3 ? 2 : 0;
    for (int i = 0; i < 10 && k_moves[chr][i]; i++) {
        const Caps *c = caps_of(k_moves[chr][i]);
        if (c && (c->kind == 3 ? 0 : c->kind) == kind && n < max) out[n++] = c;
    }
    if (!kind) for (int i = 0; i < N_CAPS; i++) if (!k_caps[i].kind && k_caps[i].first < 116 && !caps_again(k_caps[i].first) && n < max) out[n++] = &k_caps[i];
    return n;
}
static int may(int chr, int slot, int first) {
    const Caps *l[48];
    const int n = caps_list(chr, slot, l, 48);
    for (int i = 0; i < n; i++) if (l[i]->first == first) return 1;
    return 0;
}
/* (the game's window, 0x2e0ed0) an ultimate that is a fusion is not taken with a transformation, nor, for three of them,
   with another power than the one the two share */
static int clash(int chr, int ult, int other) {
    static const short k[][3] = {{0, 899, 512}, {0, 902, 512}, {0, 905, 512}, {7, 947, 578}, {7, 950, 578}, {7, 953, 578}, {8, 962, 596}, {6, 941, 0}, {10, 971, 0}};
    const Caps *c = caps_of(other);
    for (unsigned i = 0; c && i < sizeof k / sizeof *k; i++) if (k[i][0] == chr && k[i][1] == ult) return c->kind == 3 || (c->kind == 2 && k[i][2] && other != k[i][2]);
    return 0;
}
static void file(int save) {
    char p[300];
    snprintf(p, sizeof p, "%s/presets.txt", plat_data_dir());
    FILE *f = fopen(p, save ? "w" : "r");
    if (!f) return;
    if (save) {
        for (int n = 0; n < PRESETS; n++) for (int c = 0; c < WHO; c++) if (s_set[n][c].own) {
            const short *k = s_set[n][c].set;
            fprintf(f, "%d %d %d %d %d %d %d\n", n + 1, c, k[0], k[1], k[2], k[3], k[4]);
        }
    } else {
        int n, c, k[PRE_SLOTS];
        while (fscanf(f, "%d %d %d %d %d %d %d", &n, &c, k, k + 1, k + 2, k + 3, k + 4) == 7) {
            if (n < 1 || n > PRESETS || c < 0 || c >= WHO) continue;
            s_set[n - 1][c].own = 1;
            for (int i = 0; i < PRE_SLOTS; i++) s_set[n - 1][c].set[i] = (short)(k[i] && may(c, i, k[i]) && !(i && clash(c, k[0], k[i])) ? k[i] : 0);
        }
    }
    fclose(f);
}
int preset_get(int n, int chr, int set[PRE_SLOTS]) {
    if (!s_read) s_read = 1, file(0);
    const int ok = n >= 0 && n < PRESETS && chr >= 0 && chr < WHO, own = ok && s_set[n][chr].own;
    for (int i = 0; i < PRE_SLOTS; i++) set[i] = own ? s_set[n][chr].set[i] : chr >= 0 && chr < WHO ? k_first[chr][i] : 0;
    return own;
}
const Caps *preset_put(int n, int chr, int slot, int first) {
    int k[PRE_SLOTS];
    const Caps *left = NULL;
    preset_get(n, chr, k);
    if (n < 0 || n >= PRESETS || chr < 0 || chr >= WHO || slot < 0 || slot >= PRE_SLOTS) return NULL;
    const int other = slot == 1 ? 2 : slot == 2 ? 1 : slot == 3 ? 4 : slot == 4 ? 3 : -1;
    if (first && other >= 0 && k[other] == first) k[other] = k[slot];      /* (the same one is not taken twice: the two change places) */
    k[slot] = first;
    for (int i = 1; i < PRE_SLOTS; i++) if (clash(chr, k[0], k[i])) { const int out = slot ? 0 : i; left = caps_of(k[out]), k[out] = 0; }
    for (int i = 0; i < PRE_SLOTS; i++) s_set[n][chr].set[i] = (short)k[i];
    s_set[n][chr].own = 1, file(1);
    return left;
}
void preset_clear(int n, int chr) { if (n >= 0 && n < PRESETS && chr >= 0 && chr < WHO) s_set[n][chr].own = 0, file(1); }
