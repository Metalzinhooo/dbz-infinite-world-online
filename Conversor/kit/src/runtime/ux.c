/*
 * The port's own settings: what the player chooses, kept in the data folder's settings.txt.
 *
 *   menus=stretched | border | black   the menus (all but a fight, a Dragon Mission field and the films) across
 *                                       the 16:9 screen as before (the default), or 4:3 in the middle with a
 *                                       border or black bars at the sides (the border: bars.c, z3xox's gold from
 *                                       the PC Tenkaichi3Decomp, or the player's own bars/trim.png and fill.png)
 *   hud=edges | middle | stretched     a fight's HUD in 16:9: each piece its 4:3 shape, kept at its own side (the
 *                                       default); in the middle as in 4:3; or stretched as before
 *   unlock_all=0 | 1                   every fighter, stage and capsule and the most Zenni for each save loaded
 *                                       (below)
 *
 * The tests' environment overrides them (IW_MENUS, IW_HUD, IW_UNLOCK_ALL: the same words, or 0 / 1 / 2).
 *
 * The HUD. In 16:9 (wide.c) the game's 3D is projected for the wider screen but its 2D is still laid out in the
 * 640-pixel frame that the screen stretches by a third: the health bars, the gauges, the faces and the timer came
 * out a third too wide. The 2D goes through the game's immediate-mode packets (0x131350 / 0x130d80 begin a batch:
 * a DMA tag, a GIF tag and A+D register writes; 0x1319f0 and its kin add vertices; 0x132310 ends it, patching the
 * counts in, and sends it unless batches are being gathered). While the fight's HUD is drawn (Battle_HudDrawAll
 * 0x2562a0 and Battle_TimerDrawSprites 0x2428b0, both from "FIX DRAW" 0x243030), each batch's vertices are narrowed
 * as it ends, by the 4:3 width over the screen's (725.3 / 960), about the screen's left edge for a piece in its left
 * half and the right edge for one in its right half (hud=edges), or about its middle (the timer, and everything with
 * hud=middle). A piece three quarters of the screen wide or more is left as it is (a band, a fill).
 */
#include <stdlib.h>
#include <string.h>
#include "netplay.h"
#include "ui.h"
#include "rt.h"
#include "target.h"
#include <pthread.h>
#include "sfhud.h"
int np_look(int side);   /* (netplay.c: the skin and magic a side wears) */

/* ------------------------------------------------------------------ the settings */
/* (cheats.c) the extras and cheats */
int cheats_count(void);
const char *cheats_key(int i);
const char *cheats_name(int i);
int cheats_values(int i);
const char *cheats_label(int i, int v);
const char *cheats_word(int i, int v);
const char *cheats_help(int i);
int *cheats_var(int i);
int cheats_setting(const char *k, const char *v);
void cheats_describe(char *out, size_t n);
void cheats_step(uint8_t *m, int fight);
static int s_loaded;
static int s_menus;       /* 0 stretched, 1 4:3 with a border, 2 4:3 with black bars */
static int s_hud;         /* 0 edges, 1 middle, 2 stretched, 3 the port's modern ones, 4 its classic ones */
static int s_unlock;      /* 0 / 1 */
static int s_pace;        /* (build 254) fights: 0 as fast as the threads keep up (up to 60), 1 an even pace (tasks.c IW_DEC_EVEN) */
static const char *const k_menus[3] = {"stretched", "border", "black"};
static const char *const k_pace[2] = {"fast", "even"};
static int s_perf_off;    /* (the automatic performance mode online, netplay.c: on unless turned off) */
static int s_res =
#ifdef __SWITCH__
    3; /* 70%: default on Switch (Tegra X1). User can change in settings (takes effect on next start). */
#else
    0; /* (build 258, players' feedback) 100/90/80/70% (read once at start; change takes effect on next start) */
#endif
static const char *const k_res[4] = {"100", "90", "80", "70"};
static const int k_res_pct[4] = {100, 90, 80, 70};
static const char *const k_hud[5] = {"edges", "middle", "stretched", "modern", "classic"};

static int word_of(const char *v, const char *const *w, int n, int def) {
    while (*v == ' ' || *v == '\t') v++;
    for (int i = 0; i < n; i++) {
        size_t l = strlen(w[i]);
        if (!strncmp(v, w[i], l)) return i;
    }
    if (*v >= '0' && *v <= '9') {
        int k = atoi(v);
        return k >= 0 && k < n ? k : def;
    }
    return def;
}

/* (a test's IW_MENUS / IW_HUD / IW_UNLOCK_ALL: its changes to settings-test.txt, the player's file left alone) */
static int settings_tested(void) { return getenv("IW_MENUS") || getenv("IW_HUD") || getenv("IW_UNLOCK_ALL"); }
static void settings_path(char *out, size_t n) {
    snprintf(out, n, "%s/settings%s.txt", plat_data_dir(), settings_tested() ? "-test" : "");
}

static void settings_load(void) {
    if (s_loaded) return;
    s_loaded = 1;
    char p[256], line[160];
    settings_path(p, sizeof p);
    FILE *f = fopen(p, "r");
    if (f) {
        while (fgets(line, sizeof line, f)) {
            char *eq = strchr(line, '=');
            if (line[0] == '#' || !eq) continue;
            *eq = 0;
            const char *k = line, *v = eq + 1;
            if (!strcmp(k, "menus")) s_menus = word_of(v, k_menus, 3, 0);
            else if (!strcmp(k, "hud")) s_hud = word_of(v, k_hud, 5, 0);
            else if (!strcmp(k, "unlock_all")) s_unlock = atoi(v) != 0;
            else if (!strcmp(k, "fight_pace")) s_pace = word_of(v, k_pace, 2, 0);
            else if (!strcmp(k, "resolution")) s_res = word_of(v, k_res, 4, 0);
            else if (!strcmp(k, "auto_perf")) s_perf_off = atoi(v) == 0;
            else cheats_setting(k, v);   /* (cheats.c: the extras and cheats) */
        }
        fclose(f);
    }
    const char *e;
    if ((e = getenv("IW_MENUS"))) s_menus = word_of(e, k_menus, 3, s_menus);
    if ((e = getenv("IW_HUD"))) s_hud = word_of(e, k_hud, 5, s_hud);
    if ((e = getenv("IW_UNLOCK_ALL"))) s_unlock = atoi(e) != 0;
    if ((e = getenv("IW_RESOLUTION"))) s_res = word_of(e, k_res, 4, s_res);   /* (tests: 100, 90, 80, 70) */
    if ((e = getenv("IW_AUTOPERF"))) s_perf_off = atoi(e) == 0;
    if ((e = getenv("IW_CHEATS"))) {   /* (build 260, tests: "p1_health=infinite;p1_ki=infinite", over the file's) */
        char buf[256], *save = NULL;
        snprintf(buf, sizeof buf, "%s", e);
        for (char *t = strtok_r(buf, ";", &save); t; t = strtok_r(NULL, ";", &save)) {
            char *q = strchr(t, '=');
            if (q) { *q = 0; cheats_setting(t, q + 1); }
        }
    }
    char ch[400];
    cheats_describe(ch, sizeof ch);
    rt_log("settings (%s%s): menus %s, HUD %s, fights' pace %s, Unlock All %s; extras and cheats: %s", p,
           f ? "" : ", not there: the defaults", k_menus[s_menus], k_hud[s_hud], k_pace[s_pace],
           s_unlock ? "on" : "off", ch);
}

void ux_settings_save(void) {
    char p[256], t[260];
    settings_path(p, sizeof p);
    snprintf(t, sizeof t, "%s.tmp", p);
    FILE *f = fopen(t, "w");
    if (!f) {
        rt_log("settings: %s could not be written", t);
        return;
    }
    fprintf(f, "# Infinite World: the port's settings \n");
    fprintf(f, "# menus=stretched|border|black  hud=edges|middle|stretched  fight_pace=fast|even  resolution=100|90|80|70\n");
    fprintf(f, "# unlock_all=0|1  auto_perf=1|0 (online: a lighter picture when the device cannot keep up)\n");
    fprintf(f, "auto_perf=%d\n", !s_perf_off);
    fprintf(f, "menus=%s\nhud=%s\nfight_pace=%s\nresolution=%s\nunlock_all=%d\n", k_menus[s_menus], k_hud[s_hud],
            k_pace[s_pace], k_res[s_res], s_unlock);
    fprintf(f, "# extras and cheats (cheats.c): the first word of each choice is the game as it is\n");
    for (int i = 0; i < cheats_count(); i++) fprintf(f, "%s=%s\n", cheats_key(i), cheats_word(i, *cheats_var(i)));
    fclose(f);
    remove(p);
    if (rename(t, p) != 0) rt_log("settings: %s could not be renamed to %s", t, p);
    else {
        char ch[400];
        cheats_describe(ch, sizeof ch);
        rt_log("settings saved: menus %s, HUD %s, fights' pace %s, Unlock All %s; extras and cheats: %s",
               k_menus[s_menus], k_hud[s_hud], k_pace[s_pace], s_unlock ? "on" : "off", ch);
    }
}

int ux_menus(void) { settings_load(); return s_menus; }
int ux_hud(void) { settings_load(); return s_hud; }
int ux_unlock_all(void) { settings_load(); return s_unlock; }   /* (the player's own choice; ONLINE has everything by itself, below) */
int ux_auto_perf(void) { settings_load(); return !s_perf_off; }
void ux_set_auto_perf(int v) { settings_load(); s_perf_off = !v; }
int ux_res_pct(void) { settings_load(); return k_res_pct[s_res]; }   /* (gs_gles.c res_init, once) */
/* (tasks.c, each drawn step of a fight) the even pace asked for: the setting, or IW_DEC_EVEN for tests */
int ux_fight_even(void) {
    static int env = -2;
    if (env == -2) env = getenv("IW_DEC_EVEN") ? atoi(getenv("IW_DEC_EVEN")) > 0 : -1;
    if (env >= 0) return env;
    settings_load();
    return s_pace;
}
void ux_set_menus(int v) { settings_load(); s_menus = v < 0 || v > 2 ? 0 : v; }
void ux_set_hud(int v) { settings_load(); s_hud = v < 0 || v > 4 ? 0 : v; }
const char *ux_menus_word(int v) { return k_menus[v < 0 || v > 2 ? 0 : v]; }
const char *ux_hud_word(int v) { return k_hud[v < 0 || v > 4 ? 0 : v]; }

/* ------------------------------------------------------------------ the fight's HUD */
void F_00132310(CPU *restrict c, uint8_t *restrict m);
void F_002562a0(CPU *restrict c, uint8_t *restrict m);
void F_002428b0(CPU *restrict c, uint8_t *restrict m);

#define GPA(o) ((IW_GP - (o)) & (IW_RAM_SIZE - 1u))
#define PRIM_OPEN GPA(0x777cu)   /* gp-0x777c: the open batch's kind (-1: none; odd: a VU1 batch, not A+D) */
#define PRIM_HEAD GPA(0x7770u)   /* gp-0x7770: its DMA tag (the GIF tag 16 bytes on, its A+D writes after that) */
#define PRIM_PUT GPA(0x77c8u)    /* gp-0x77c8: the packet buffer's write pointer */
#define SCREEN_W GPA(0x75bcu)    /* gp-0x75bc: the screen's width (0x133a30's full-screen fill) */

static int s_hud_ctx;            /* 0 not the HUD, 1 the players' panels, 2 the timer */
static int s_task_ctx;
static uint32_t s_task_now;
static int s_hud_hide;           /* (the modern bars) the panels and the timer being drawn go off the screen */
static uint32_t s_foreign;       /* a batch open before the HUD's draw began (not the HUD's) */
volatile uint32_t g_ux_hud_batches, g_ux_hud_wide;   /* (the log) batches narrowed; left as they were (wide) */

static inline uint32_t rw(const uint8_t *m, uint32_t a) {
    uint32_t v;
    memcpy(&v, m + (a & (IW_RAM_SIZE - 1u)), 4);
    return v;
}

/* the 4:3 width over the screen's: 544 * 4 / 3 over 960 */
#define HUD_K 0.7555556f

static void hud_narrow(uint8_t *m) {
    uint32_t kind = rw(m, PRIM_OPEN);
    if (kind == ~0u || (kind & 1u)) return;
    uint32_t head = rw(m, PRIM_HEAD) & (IW_RAM_SIZE - 1u), put = rw(m, PRIM_PUT) & (IW_RAM_SIZE - 1u);
    if (head == s_foreign || put <= head + 0x20u || put - head > 0x10000u || (head & 15u)) return;
    uint32_t x0 = 0xffffu, x1 = 0, n = 0;
    for (uint32_t a = head + 0x20u; a + 16u <= put; a += 16u) {
        uint32_t r0 = rw(m, a + 8u), r1 = rw(m, a + 12u);
        if (r1 || (r0 != 4u && r0 != 5u && r0 != 0xcu && r0 != 0xdu)) continue;
        uint32_t x = rw(m, a) & 0xffffu;
        if (x < x0) x0 = x;
        if (x > x1) x1 = x;
        n++;
    }
    if (!n) return;
    uint32_t w = rw(m, SCREEN_W);
    if (w < 256u || w > 1024u) w = 640u;
    const float mid = 32768.0f, half = (float)(w * 8u);   /* (12.4 fixed point, the screen centred on 2048) */
    if ((float)(x1 - x0) >= 1.5f * half) {
        g_ux_hud_wide++;
        return;
    }
    const int old = s_hud >= 3 && s_task_ctx && (s_task_now == 0x246410u || s_task_now == 0x246500u || s_task_now == 0x2465f0u);   /* (the disc's own combo counter, coming, there and going: the modern bars have theirs) */
    if (s_hud_hide || old) {   /* (far to the left of the screen; what is across the middle, "READY?" and the like, stays) */
        if (s_hud_ctx != 1 || !((float)x0 < mid && (float)x1 > mid)) {
            for (uint32_t a = head + 0x20u; a + 16u <= put; a += 16u) {
                uint32_t r0 = rw(m, a + 8u), r1 = rw(m, a + 12u);
                if (r1 || (r0 != 4u && r0 != 5u && r0 != 0xcu && r0 != 0xdu)) continue;
                memset(m + a, 0, 2);
            }
            return;
        }
    }
    const float in = s_task_ctx && s_hud >= 3 && !((float)x0 < mid && (float)x1 > mid) ? half * (.5f * (float)(x0 + x1) < mid ? .19f : -.19f) : 0;   /* (the modern bars: the fight's words, beside the training's inputs) */
    if (!iw_wide() && !in) return;
    float pivot = mid;
    /* (one across the middle, "READY?", "WINNER!", "RING OUT!" and the like, stays there) */
    if (s_hud_ctx == 1 && s_hud != 1 && !((float)x0 < mid && (float)x1 > mid))
        pivot = 0.5f * (float)(x0 + x1) < mid ? mid - half : mid + half;
    for (uint32_t a = head + 0x20u; a + 16u <= put; a += 16u) {
        uint32_t r0 = rw(m, a + 8u), r1 = rw(m, a + 12u);
        if (r1 || (r0 != 4u && r0 != 5u && r0 != 0xcu && r0 != 0xdu)) continue;
        uint8_t *p = m + a;
        uint16_t x;
        memcpy(&x, p, 2);
        float nx = pivot + ((float)x - pivot) * (iw_wide() ? HUD_K : 1) + in;
        x = (uint16_t)(nx < 0.0f ? 0 : nx > 65535.0f ? 65535 : (int)(nx + 0.5f));
        memcpy(p, &x, 2);
    }
    g_ux_hud_batches++;
}

static void hud_begin(uint8_t *m, int ctx) {
    uint32_t kind = rw(m, PRIM_OPEN);
    s_foreign = kind == ~0u ? ~0u : rw(m, PRIM_HEAD) & (IW_RAM_SIZE - 1u);
    s_hud_ctx = ctx;
}

static void hud_end(uint8_t *m) {
    hud_narrow(m);   /* (a batch the HUD left open: its vertices are in) */
    uint32_t kind = rw(m, PRIM_OPEN);
    s_foreign = kind == ~0u ? ~0u : rw(m, PRIM_HEAD) & (IW_RAM_SIZE - 1u);
    s_hud_ctx = 0;
}

static int hud_on(void) {
    settings_load();
    return iw_wide() && s_hud != 2;
}

/* (the PC: IW_UX_STATS=1) a fight's other 2D batches by task: how many, where */
typedef struct { uint32_t task, n, x0, x1, wmin, wmax; } BStat;
static BStat s_bst[48];
static void batch_stat(uint8_t *m) {
    static int on = -1;
    if (on < 0) on = getenv("IW_UX_STATS") != NULL;
    extern int g_in_fight;
    extern volatile uint32_t g_task_cur;
    if (!on || !g_in_fight) return;
    uint32_t kind = rw(m, PRIM_OPEN);
    if (kind == ~0u || (kind & 1u)) return;
    uint32_t head = rw(m, PRIM_HEAD) & (IW_RAM_SIZE - 1u), put = rw(m, PRIM_PUT) & (IW_RAM_SIZE - 1u);
    if (put <= head + 0x20u || put - head > 0x10000u) return;
    uint32_t x0 = 0xffffu, x1 = 0;
    for (uint32_t a = head + 0x20u; a + 16u <= put; a += 16u) {
        uint32_t r0 = rw(m, a + 8u), r1 = rw(m, a + 12u);
        if (r1 || (r0 != 4u && r0 != 5u && r0 != 0xcu && r0 != 0xdu)) continue;
        uint32_t x = rw(m, a) & 0xffffu;
        if (x < x0) x0 = x;
        if (x > x1) x1 = x;
    }
    if (x1 < x0) return;
    for (int i = 0; i < 48; i++) {
        BStat *b = &s_bst[i];
        if (b->n && b->task != g_task_cur) continue;
        if (!b->n) { b->task = g_task_cur; b->x0 = 0xffffu; b->wmin = 0xffffu; }
        b->n++;
        if (x0 < b->x0) b->x0 = x0;
        if (x1 > b->x1) b->x1 = x1;
        if (x1 - x0 < b->wmin) b->wmin = x1 - x0;
        if (x1 - x0 > b->wmax) b->wmax = x1 - x0;
        return;
    }
}
void ux_batch_stats_log(void) {
    for (int i = 0; i < 48 && s_bst[i].n; i++) {
        BStat *b = &s_bst[i];
        rt_log("ux: fight 2D batches of task %06x (%s): %u, x %.0f..%.0f, widths %.0f..%.0f", b->task, guest_fn_name(b->task),
               b->n, b->x0 / 16.0 - 1728.0, b->x1 / 16.0 - 1728.0, b->wmin / 16.0, b->wmax / 16.0);
    }
    memset(s_bst, 0, sizeof s_bst);
}

/* The fight's popups, drawn by their own tasks (tasks.c's task_call tells each task's start): the hit and damage
   counters, the moves' names, the icons (0x244e80 .. 0x246de0: Menu_UpdateIconPopupA_Task, ..B_Task,
   Menu_UpdateBackgroundPopup_Task, Menu_SkipPopupOnButton, Menu_UpdatePopupTask, Menu_PopupFlushOnButton,
   Battle_HitCounterFlushOnButton_A / B / C, Battle_DamageCounterFlushOnButton_A / B): each batch narrowed as the
   players' panels are, at the side of the screen it is on. Only in a fight. */
void ux_task_start(uint8_t *m, uint32_t target) {
    if (s_task_ctx && target != s_task_now) s_task_ctx = 0, hud_end(m);      /* (what the last one left open is its own) */
    s_task_now = target;
    switch (target) {
    case 0x244e80u: case 0x245220u: case 0x2454a0u: case 0x2455c0u: case 0x245790u: case 0x246410u:
    case 0x246500u: case 0x2465f0u: case 0x246c20u: case 0x246d00u: case 0x246de0u:
        break;
    default:
        if (s_task_ctx) {   /* (the popups' tasks over: tasks do not nest, and the HUD's own draws come in a task) */
            s_task_ctx = 0;
            hud_end(m);
        }
        return;
    }
    extern int g_in_fight;
    if (!g_in_fight || (!hud_on() && s_hud < 3) || s_hud_ctx) return;
    if (!s_task_ctx) hud_begin(m, 1);
    s_task_ctx = 1;
}

/* (config/hle.txt) every call of 0x132310, the 2D batch's end */
void hle_prim2d_end(CPU *restrict c, uint8_t *restrict m) {
    if (s_hud_ctx) hud_narrow(m);
    else batch_stat(m);
    F_00132310(c, m);
}

/* (the modern bars) what they show, taken as the game draws its own: the fighters' words (cheats.c) */
static SfHud s_sf;
static float s_hurt[2];                  /* what the combo he is in took from him */
static int s_hurt_new[2] = {1, 1};
void sfhud_hurt(int side, float lost) {
    side &= 1;
    if (s_hurt_new[side]) s_hurt[side] = 0, s_hurt_new[side] = 0;
    if (lost > 0) s_hurt[side] += lost;
}
static pthread_mutex_t s_sf_mx = PTHREAD_MUTEX_INITIALIZER;
static void sf_take(const uint8_t *m) {
    SfHud h;
    memset(&h, 0, sizeof h);
    for (int p = 0; p < 2; p++) {
        const uint8_t *f = m + 0x5306e0u + 0x20d0u * (unsigned)p;
        SfSide *s = &h.s[p];
        memcpy(&s->hp, f, 4), memcpy(&s->max, f + 4, 4), memcpy(&s->ki, f + 0xc, 4), memcpy(&s->kimax, f + 0x10, 4), memcpy(&s->tired, f + 0x18, 4);
        s->chr = (int)rw(m, (rw(m, GPA(0x7380u)) & (IW_RAM_SIZE - 1u)) + 0x800u + 0x20d0u * (unsigned)p + 0xb8cu), s->look = np_look(p);   /* (the fighter in the fight: story battles leave the choosing screen's bytes alone) */
        {   /* the fight has numbers of its own: the game's table (0x497570) gives the choosing screen's, that of the faces.
               None for the story's extra enemies, and for a fusion: that one keeps the face he had */
            static int had[2] = {-1, -1};
            static uint64_t seen[2];
            const uint64_t now = rt_now_us();
            const int id = s->chr >= 0 && s->chr < 57 ? (int16_t)(m[0x497570u + 2 * (unsigned)s->chr] | m[0x497571u + 2 * (unsigned)s->chr] << 8) : -1;
            if (now - seen[p] > 2000000u) had[p] = -1;
            if (id >= 0 && id < 42) had[p] = id;
            s->chr = had[p] < 0 ? 42 : had[p], seen[p] = now;      /* (42: the drawings have a dark figure for nobody) */
        }
        snprintf(h.name[p], sizeof h.name[p], "%s", np_hud_name(p));
        {   /* (HealthBar_KiBarsVisualScript 0x2247f0) */
            const uint32_t b = 0x5306e0u - 0x1850u + 0x20d0u * (unsigned)p, R = IW_RAM_SIZE - 4u;
            const uint32_t f1 = rw(m, (rw(m, b + 0x1d78u) + 4 * (rw(m, b + 0xb94u) & 15u) + 0xf8u) & R) & R;
            s->big = (int16_t)(rw(m, f1) >> 16);
            const int n = (int)rw(m, b + 0x1aacu);        /* (the blows of the combo he is in) */
            h.blows[p] = n > 0 && n < 1000 ? n : 0, h.hurt[p] = s_hurt[p];
            if (!h.blows[p]) s_hurt_new[p] = 1;
        }
    }
    const uint32_t t = rw(m, GPA(0x7e30u)) & (IW_RAM_SIZE - 1u);
    h.time = -1;
    if (t && t < IW_RAM_SIZE - 0x1100u) {   /* (Battle_TimerDigitsUpdate 0x242be0: the limit, below 0 none; the steps left) */
        float limit, left;
        memcpy(&limit, m + t + 0x1074u, 4), memcpy(&left, m + t + 0x780u, 4);
        if (limit != -1.f && limit != -2.f) h.time = left > 0 ? left / 60.f : 0;
    }
    { static int n; if (getenv("IW_SF_LOG") && n++ % 600 == 30) { const uint32_t b = (rw(m, GPA(0x7380u)) & (IW_RAM_SIZE - 1u)) + 0x800u;
        rt_log("sf: ids %u %u %u %u %u %u time %.1f", m[0x5d7f84], m[0x5d7f85], m[0x5d7f86], m[0x5d7f87], m[0x5d7f88], m[0x5d7f89], h.time);
        for (uint32_t o = 0; o < 0x20d0u; o += 4) { const uint32_t a = rw(m, b + o), c = rw(m, b + 0x20d0u + o); if (a != c && a < 64 && c < 64) rt_log("sf: +%x %u %u", o, a, c); } } }
    h.at = rt_now_us();
    pthread_mutex_lock(&s_sf_mx);
    s_sf = h;
    pthread_mutex_unlock(&s_sf_mx);
}
int sfhud_last(SfHud *out) {                             /* (a pause: the game draws none of its own then, its picture stands still) */
    if (s_hud < 3) return 0;
    pthread_mutex_lock(&s_sf_mx);
    *out = s_sf;
    pthread_mutex_unlock(&s_sf_mx);
    return out->at != 0;
}
int sfhud_get(SfHud *out) {
    if (s_hud < 3) return 0;
    pthread_mutex_lock(&s_sf_mx);
    *out = s_sf;
    pthread_mutex_unlock(&s_sf_mx);
    return out->at && rt_now_us() - out->at < 250000u;
}

/* Battle_HudDrawAll 0x2562a0: the players' panels (faces, health, Ki, the gauges' segments, the fusion icons) */
void hle_hud_draw(CPU *restrict c, uint8_t *restrict m) {
    settings_load();
    if (s_hud < 3 && !hud_on()) {
        F_002562a0(c, m);
        return;
    }
    if (s_hud >= 3) {   /* (the fight's stage: 0 the place and the fighters are shown, 5 on the winner's scene. The game's own bars are not seen in either) */
        const uint32_t stage = rw(m, (rw(m, GPA(0x7380u)) & (IW_RAM_SIZE - 1u)) + 0x8b8cu);
        if (stage && stage < 5) sf_take(m);
        else { pthread_mutex_lock(&s_sf_mx); s_sf.at = 0; pthread_mutex_unlock(&s_sf_mx); }
    }
    s_hud_hide = s_hud >= 3;
    hud_begin(m, 1);
    F_002562a0(c, m);
    hud_end(m);
    s_hud_hide = 0;
}

/* Battle_TimerDrawSprites 0x2428b0: the timer, in the middle */
void hle_timer_draw(CPU *restrict c, uint8_t *restrict m) {
    settings_load();
    if (s_hud < 3 && !hud_on()) {
        F_002428b0(c, m);
        return;
    }
    s_hud_hide = s_hud >= 3;
    hud_begin(m, 2);
    F_002428b0(c, m);
    hud_end(m);
    s_hud_hide = 0;
}

/* ------------------------------------------------------------------ Unlock All
 * IW keeps everything the player unlocks as capsules: a byte per capsule of the game's table (gp-0x7bc0: [0] loaded,
 * [2] its header, +4 the count; Capsule_LoadAndInitData 0x2ab3f0), 0x80 on sale at Babidi's shop, 0xe0 owned
 * (Babidy_sShopAcceptX's purchase ORs 0xe0 in, then Capsule_UpdateUnlockFlags 0x2aaf00 puts on sale what that
 * opens). The fighters (CapsuleCharactersModeration 0x2aae20 via Char_BuildUnlockMasks 0x2db4d0), the stages
 * (CapsuleStagesModeration 0x2aad80) and the costumes (ExtraCostumes_CapsulesModeration 0x2aab80) are capsules too.
 * Two copies: the game's progress at 0x5c0c90 (0x4080 bytes: the capsules at +0xc4, 0x580 of them; the Zenni at +0xbc;
 * Char_LoadRecordFromSave 0x2acff0 fills it from a save) and the saves read from the memory cards' two slots at
 * 0x5cb090 + 0x4320 * slot (the file's own layout: the capsules at +0x671, the Zenni at +0xbf4; gp-0x7200 + 4 * slot
 * & 0x7fff is 4 when one is there; the character select's and the shop's checks read these).
 * Dragon Mission's points are capsules too (numbers 2000 and up, the table's last part: its header's +0x14): 0x80 on
 * the map, 0xe0 won, 1 its arrival shown.
 * While on, outside fights, twice a second: every capsule owned and the Zenni at 9,999,999, in the progress and in the
 * slots whose save is the progress's (its 0x24 bytes at +0x30 / +0x80). Saving the game keeps them. */
#define ST_BASE 0x5c0c90u
#define ST_CAPS 0xc4u
#define ST_MONEY 0xbcu
#define ST_ID 0x80u
#define SL_BASE 0x5cb090u
#define SL_SIZE 0x4320u
#define SL_CAPS 0x671u
#define SL_MONEY 0xbf4u
#define SL_ID 0x30u
#define SL_STATE GPA(0x7200u)
#define N_CAPS 0x580u
#define CAPS_ALL 1372u   /* the capsules in the USA disc's table */
#define ZENNI_MAX 9999999u

volatile uint32_t g_ux_unlock_applied;

/* the slots whose save is the one the progress came from (bit per slot) */
static int own_slots(const uint8_t *m) {
    int k = 0;
    for (int s = 0; s < 2; s++)
        if ((rw(m, SL_STATE + 4u * s) & 0x7fffu) == 4u &&
            !memcmp(m + SL_BASE + SL_SIZE * s + SL_ID, m + ST_BASE + ST_ID, 0x24))
            k |= 1 << s;
    return k;
}

/* the first of Dragon Mission's capsules, when the game's table is there */
static uint32_t story_caps(const uint8_t *m) {
    uint32_t t = rw(m, GPA(0x7bc0u)) & (IW_RAM_SIZE - 1u), h = t && rw(m, t) ? rw(m, t + 8u) & (IW_RAM_SIZE - 1u) : 0;
    uint32_t i = h ? rw(m, h + 0x14u) & 0xFFFFu : 0;
    return i ? i : N_CAPS;
}

static void unlock_apply(uint8_t *m, uint32_t base, uint32_t caps, uint32_t money, uint32_t n, uint32_t story) {
    uint8_t *c = m + base + caps;
    for (uint32_t i = 1; i < n; i++) c[i] |= i >= story ? 0xe1u : 0xe0u;
    if (rw(m, base + money) != ZENNI_MAX) {
        uint32_t z = ZENNI_MAX;
        memcpy(m + base + money, &z, 4);
    }
}

/* (build 260, tests) IW_DM_FORCE=n: Dragon Mission's next battle point started as the mission record n of the game's
   table (0x476cd0, 0x60 bytes each: its stage at halfword 4, player 1's fighter and form at 11 / 12, player 2's at 29 /
   30; records 0-95 the story's battles, e.g. 36 Goku against Frieza on Namek, 37 Super Saiyan Goku against him on
   Namek destroyed), for reaching a story battle without the story before it (the players' planet scenes). The story
   map's state (gp - 0x7064) gives a started battle point's record by its +0x10 (and +0x14 non-zero for a battle):
   written while its mission menu (task 0x2fbb30) is up. Test builds only (env.txt). */
static uint32_t task_running(const uint8_t *m, uint32_t fn) {   /* where it is, or 0 */
    uint32_t n, v;
    memcpy(&n, m + 0x4acd58u, 4);
    for (int k = 0; k < 256 && n && (n & 0x1FFFFFFu) != 0x4acd70u; k++) {
        memcpy(&v, m + ((n + 0x1cu) & 0x1FFFFFFu), 4);
        if (v == fn) return n & 0x1FFFFFFu;
        memcpy(&n, m + ((n + 0x28u) & 0x1FFFFFFu), 4);
    }
    return 0;
}
static void dm_force_step(uint8_t *m) {
    static int want = -2;
    if (want == -2) {
        const char *e = getenv("IW_DM_FORCE");
        want = e ? atoi(e) : -1;
    }
    if (want < 0) return;
    uint32_t st = rw(m, GPA(0x7064u));
    if (!st || st >= IW_RAM_SIZE - 0x400u) return;
    static uint32_t last[3] = {~0u, ~0u, ~0u};
    uint32_t now[3] = {rw(m, st + 0x10u), rw(m, st + 0x14u), rw(m, st + 0x18u)};
    if (memcmp(now, last, sizeof now)) {
        memcpy(last, now, sizeof now);
        rt_log("dm force: story map state %06x: +0x10 %u +0x14 %u +0x18 %x (menu %d)", st, now[0], now[1], now[2],
               task_running(m, 0x2fbb30u));
    }
    if (!task_running(m, 0x2fbb30u)) return;
    if (now[0] != (uint32_t)want || now[1] == 0) {
        uint32_t one = 1, w = (uint32_t)want;
        memcpy(m + st + 0x10u, &w, 4);
        if (!now[1]) memcpy(m + st + 0x14u, &one, 4);
        rt_log("dm force: the mission menu's battle made record %d (+0x14 %u)", want, rw(m, st + 0x14u));
    }
}

/* (tasks.c) each step of the game's */
extern int pad_dm_field(void);
void ux_batch_stats_log(void);
volatile int g_ux_menu43;   /* (gs_gles.c's present, wide.c's projection) 1 / 2: this step's picture in 4:3 */
/* After Unlock All the screen is loaded again, so that it shows what is now there. The game has a jump of its own from
 * any screen to the main menu (0x2ac9f0, which every screen's task calls: the progress's +0x71 set, +0x72 the screen, 5;
 * 0x2ac780 starts everything afresh). From there it goes on to the screen it was (the progress's first byte), as the
 * menus do at the end of their fade (0x2ad8f0): gp-0x721c the next screen, gp-0x7214 its parameter, gp-0x7220 faded.
 * Dragon Mission goes back to its title (CONTINUE).
 * 5 main menu, 6 duel's fighters, 8 training's, 11 Warrior's Room, 14 Dragon Mission's title, 15 its map, 17 and 18 its
 * Warrior's Room and shop, 19 Fighter's Road. Not from fights, nor where nothing shows what is locked. */
static volatile int s_refresh;   /* 1 asked for; 2 the main menu is coming */
static void ww(uint8_t *m, uint32_t a, uint32_t v) { memcpy(m + a, &v, 4); }
static void refresh_go(uint8_t *m, uint32_t screen, uint32_t param) {
    ww(m, GPA(0x721cu), screen);
    ww(m, GPA(0x7214u), param);
    ww(m, GPA(0x7220u), 1);
    rt_log("Unlock All: on to screen %u", screen);
}
/* The fighters' wheel need not be loaded again: it takes new fighters in as it turns, for a memory card put in late
 * (0x2db4d0, 0x2ba770). The task 0x2dc8d0 holds a wheel per player: +0x18 the fighters and +0x2c the costumes to show,
 * +0x74 the player's record (+0x38 fighters, +0x40 costumes, +0x314 capsules). */
static int refresh_wheel(uint8_t *m) {
    uint32_t t = task_running(m, 0x2dc8d0u), w0 = t ? rw(m, t + 0x38u) & 0x1FFFFFFu : 0;
    if (!w0) return 0;
    uint64_t all = 0;   /* (fighter 0x2a of 43 is the random one, 0x497570 the capsules' fighters on the wheel) */
    for (uint32_t i = 0; i < 64; i++) {
        uint32_t k = m[0x497570u + 2u * i] | (uint32_t)m[0x497571u + 2u * i] << 8;
        if (k < 64u) all |= 1ull << k;
    }
    for (uint32_t p = 0; p < 2; p++) {
        uint32_t wt = rw(m, w0 + 4u * p) & 0x1FFFFFFu, w = wt ? rw(m, wt + 0x30u) & 0x1FFFFFFu : 0;
        if (!w) continue;
        uint64_t have, can;
        memcpy(&have, m + w + 0x18u, 8);
        memcpy(&can, m + w + 0x20u, 8);
        have |= all & can;
        memcpy(m + w + 0x18u, &have, 8);
        ww(m, w + 0x2cu, rw(m, w + 0x2cu) | 0xfffffu);
        uint32_t r = rw(m, w + 0x74u) & 0x1FFFFFFu;
        if (!r) continue;
        memcpy(&have, m + r + 0x38u, 8);
        have |= (1ull << 57) - 1;
        memcpy(m + r + 0x38u, &have, 8);
        ww(m, r + 0x40u, rw(m, r + 0x40u) | 0xfffffu);
        for (uint32_t i = 1; i < CAPS_ALL; i++) m[r + 0x314u + i] |= 0xe0u;
    }
    rt_log("Unlock All: the fighters' wheel filled");
    return 1;
}
/* O treino usa o save, mas ali tudo fica aberto: lutadores, fases, roupas e capsulas. Ao voltar ao menu, o save
   volta ao que era, para o Versus e a historia nao ganharem o que ainda nao foi liberado. */
static uint8_t s_tr_caps[CAPS_ALL], s_tr_slot[2][CAPS_ALL];
static int s_tr, s_tr_slots, s_tr_wheel;
static void caps_own(uint8_t *c, uint32_t story) {
    for (uint32_t i = 1; i < CAPS_ALL; i++) c[i] |= i >= story ? 0xe1u : 0xe0u;
}
static void training_step(uint8_t *m) {
    if (netplay_active()) return;
    int menu = task_running(m, 0x2c5800u) || task_running(m, 0x2da070u);
    if (!s_tr && (m[ST_BASE] == 8 || task_running(m, 0x24aac0u))) {
        memcpy(s_tr_caps, m + ST_BASE + ST_CAPS, CAPS_ALL);
        s_tr = 1, s_tr_slots = 0, s_tr_wheel = 0;
        rt_log("treino: tudo liberado");
    }
    if (!s_tr) return;
    for (int s = 0; s < 2; s++)
        if (!(s_tr_slots & (1 << s)) && (rw(m, SL_STATE + 4u * (uint32_t)s) & 0x7fffu) == 4u) {
            memcpy(s_tr_slot[s], m + SL_BASE + SL_SIZE * (uint32_t)s + SL_CAPS, CAPS_ALL);
            s_tr_slots |= 1 << s;
        }
    if (menu && m[ST_BASE] != 8 && !task_running(m, 0x24aac0u)) {
        memcpy(m + ST_BASE + ST_CAPS, s_tr_caps, CAPS_ALL);
        for (int s = 0; s < 2; s++)
            if (s_tr_slots & (1 << s)) memcpy(m + SL_BASE + SL_SIZE * (uint32_t)s + SL_CAPS, s_tr_slot[s], CAPS_ALL);
        s_tr = 0;
        rt_log("treino: o save voltou ao que era");
        return;
    }
    uint32_t story = story_caps(m);
    caps_own(m + ST_BASE + ST_CAPS, story);
    for (int s = 0; s < 2; s++)
        if (s_tr_slots & (1 << s)) caps_own(m + SL_BASE + SL_SIZE * (uint32_t)s + SL_CAPS, story);
    if (!s_tr_wheel && refresh_wheel(m)) s_tr_wheel = 1;
}
static void refresh_step(uint8_t *m, int fight) {
    static uint32_t screen, param, wait, total;
    if (!s_refresh) return;
    uint32_t now = m[ST_BASE], idle = rw(m, GPA(0x721cu)) == 0xFFFFFFFFu;
    if (s_refresh == 1) {
        if (fight || !(0xe8960u >> now & 1u)) { s_refresh = 0; return; }   /* (the screens above, but 14) */
        if (!idle || !g_ux_unlock_applied) return;
        if (refresh_wheel(m)) { s_refresh = 0; return; }
        screen = now;
        param = rw(m, GPA(0x7214u));
        m[ST_BASE + 0x71u] = 1;
        m[ST_BASE + 0x72u] = 5;
        rt_log("Unlock All: screen %u loaded again", screen);
        s_refresh = 2;
        wait = total = 0;
        return;
    }
    if (++total > 1800u) { s_refresh = 0; return; }   /* (something else happened: it is left there) */
    if (s_refresh == 2) {
        if (m[ST_BASE + 0x71u]) return;
        if (screen == 5u) { s_refresh = 0; return; }
        if (now != 5u || !idle || !task_running(m, 0x2c5800u)) { wait = 0; return; }
        if (++wait < 20u) return;
        int map = screen == 15u || screen == 17u || screen == 18u;
        refresh_go(m, map ? 14u : screen, param);
        s_refresh = 0;
    }
}

static void wear_step(void);
void ux_step(uint8_t *m, int fight) {
    static uint32_t n_step;
    n_step++;
    wear_step();
    settings_load();
    {   /* (not in a fight, nor in Dragon Mission's fields: pad.c) */
        g_ux_menu43 = iw_wide() && s_menus && !fight && !pad_dm_field() ? s_menus : 0;
    }
    static int bare = -1;   /* IW_BARE=1 (tests): no cheats, no bottom screen's step */
    if (bare < 0) bare = getenv("IW_BARE") != NULL;
    if (!bare && !netplay_active()) cheats_step(m, fight);
#ifdef IW_THOR
    if (!bare) {   /* (thor/panel.c: the bottom screen) */
        extern void panel_step(uint8_t *m, int fight);
        extern void panel_settings_flush(void);
        panel_step(m, fight);
        panel_settings_flush();
    }
#endif
    dm_force_step(m);
    if (!(n_step % 600u)) {
        extern volatile uint32_t g_ux_proj43, g_ux_proj169, g_ux_borders;
        rt_log("ux: step %u, fight %d, menus 4:3 %d; projections built 4:3 %u, 16:9 %u; borders %u; HUD batches %u (wide %u)",
               n_step, fight, g_ux_menu43, g_ux_proj43, g_ux_proj169, g_ux_borders, g_ux_hud_batches, g_ux_hud_wide);
        ux_batch_stats_log();
    }
    refresh_step(m, fight);
    training_step(m);
    { extern void om_train_step(uint8_t *m, int fight); om_train_step(m, fight); }
    { extern void trainhud_step(uint8_t *m, int fight); trainhud_step(m, fight); }
    if (!fight && !netplay_active() && !(n_step & 31u)) { extern void caps_give_all(void); caps_give_all(); }
    if (!ux_unlock_all() || fight || (n_step & 31u)) return;
    uint32_t n = CAPS_ALL;   /* (not read from the game's table: it is there only in some menus) */
    int sl = own_slots(m);   /* (the memory card's copy is read only in some menus) */
    uint32_t story = story_caps(m);
    unlock_apply(m, ST_BASE, ST_CAPS, ST_MONEY, n, story);
    for (int s = 0; s < 2; s++)
        if (sl & (1 << s)) unlock_apply(m, SL_BASE + SL_SIZE * s, SL_CAPS, SL_MONEY, n, story);
    if (!g_ux_unlock_applied++)
        rt_log("Unlock All: every capsule (%u) owned, %u Zenni (the progress and memory card slots %d; the story from %u)", n, ZENNI_MAX, sl, story);
}

/* (online_menu.c) the progress every match by the server begins with, in both games: a new game's, as the game itself
   leaves it (its options the ones of the disc, no skill set of anybody's), and every fighter. What a player's save
   holds is not looked at, so a save that was tampered with changes nothing online. */
void ux_own_all(uint8_t *m) {
    static const struct { uint16_t at; uint8_t n; const char *b; } k[] = {
        {0x8eb, 1, "\x02"}, {0x8f1, 7, "\x80\x63\x44\x00\x00\x43\x44"}, {0x3ffd, 1, "\x02"},
        {0x4002, 53, "\x2b\x44\x00\x80\xe7\x43\x00\x00\x20\x03\x10\x40\x02\x08\x04\x01\x00\x00\x20\x03\x10\x40\x02\x08\x04\x01\x01\x00\x01\x00\xff\xff\x01\x01\x00\x00"
                     "\x20\x03\x10\x40\x02\x08\x04\x01\x00\x00\x20\x03\x10\x40\x02\x08\x04"},
        {0x4037, 2, "\x01"}, {0x4042, 1, "\x1a"}, {0x404c, 1, "\x01"}, {0x4052, 10, "\x80\x3f\x00\x00\x80\x3f\x00\x00\x80\x3f"}};
    uint8_t *p = m + ST_BASE, screen[2] = {p[0], p[1]};
    memset(p, 0, 0x4070);
    memcpy(p, screen, 2);                     /* (the screen the game is in, not the player's) */
    p[0x25] = 0xff;
    memset(p + 0x646, 0xff, 672);
    for (uint32_t at = 0x95c; at <= 0x3cf4; at += 0x68) memset(p + at, 0xff, 6);
    memset(p + 0x3cfd, 0xff, 768);
    for (unsigned i = 0; i < sizeof k / sizeof *k; i++) memcpy(p + k[i].at, k[i].b, k[i].n);
    unlock_apply(m, ST_BASE, ST_CAPS, ST_MONEY, CAPS_ALL, story_caps(m));
}

/* (online_menu.c) a room of the local network goes by its host's progress and options: with every fighter and stage, for
   the match only (the host gets its own back at the main menu, as in a match by the server) */
void ux_own_fighters(uint8_t *m) { unlock_apply(m, ST_BASE, ST_CAPS, ST_MONEY, CAPS_ALL, story_caps(m)); }

/* (thor/panel.c) the save loaded already has everything */
int ux_unlocked(const uint8_t *m) {
    for (uint32_t i = 1; i < CAPS_ALL; i++)
        if ((m[ST_BASE + ST_CAPS + i] & 0xe0u) != 0xe0u) return 0;
    return 1;
}

/* (thor/panel.c) its button: there is no way back for a save made after it */
void ux_unlock_toggle(int on) {
    settings_load();
    s_unlock = on != 0;
    g_ux_unlock_applied = 0;
    if (on) s_refresh = 1;
}

/* ------------------------------------------------------------------ the skins on the fighters' wheel
 * Left and right go through a fighter's costumes there (CostumesScript 0x2ba7b0: the side, which way, the costumes he
 * may wear; it answers with the next). The skins this account has come right after the first costume, whose clothes they
 * are: the answer stays "the first", so the game loads nothing again, and only who wears what changes. The server is
 * told a moment after the last press. IW_OWN=1,4: the skins one has, for tests. */
#include "skins.h"
#include "netses.h"
void np_own_look(int look);                /* runtime/netplay.c */
int np_own_look_now(void);
void np_own_skin(int skin, int held);
void np_own_has(uint64_t skins, const uint64_t *some);
int np_skins(int side, int chr, uint64_t *has, int *skin);
int np_skin_pick(int side, int chr, int skin);
void np_own_suits(const uint8_t *suit);
void np_suits_read(const char *l, uint8_t *suit);
enum { SUITS = 48 };
void F_002ba7b0(CPU *restrict c, uint8_t *restrict m);
/* this account's skins and the one worn, as last known, in wardrobe.txt: to choose among without a connection too. held: chosen
   here and not told to the server yet */
static struct { uint64_t has, held; int wait; uint64_t some[SKINS + 1]; uint8_t suit[SUITS]; } s_wardrobe;      /* some: of a skin for all of them, the fighters it is had for */
static void wardrobe_file(int save) {
    char p[300];
    snprintf(p, sizeof p, "%s/wardrobe.txt", plat_data_dir());
    FILE *f = fopen(p, save ? "w" : "r");
    if (!f) return;
    if (save) {
        fprintf(f, "%llu %d %d\n", (unsigned long long)s_wardrobe.has, 0, 0);
        for (int k = 1; k <= SKINS; k++) if (s_wardrobe.some[k]) fprintf(f, "%d %llx\n", k, (unsigned long long)s_wardrobe.some[k]);
        fprintf(f, "-1 %llx\n", (unsigned long long)s_wardrobe.held);
        for (int k = 0; k < SUITS / 8; k++) { uint64_t v; memcpy(&v, s_wardrobe.suit + 8 * k, 8); fprintf(f, "%d %llx\n", -2 - k, (unsigned long long)v); }
        fclose(f);
        return;
    }
    int skin = 0, held = 0;
    if (fscanf(f, "%llu %d %d", (unsigned long long *)&s_wardrobe.has, &skin, &held) != 3 || skin < 0 || skin > SKINS) memset(&s_wardrobe, 0, sizeof s_wardrobe);
    else for (int k; ;) { unsigned long long v; if (fscanf(f, "%d %llx", &k, &v) != 2) break; if (k > 0 && k <= SKINS) s_wardrobe.some[k] = v; else if (k == -1) s_wardrobe.held = v; else if (k < -1 && k > -2 - SUITS / 8) { uint64_t u = v; memcpy(s_wardrobe.suit + 8 * (-2 - k), &u, 8); } }
    for (int i = 0; i < SUITS; i++) if (s_wardrobe.suit[i] > SKINS) s_wardrobe.suit[i] = 0; else if (skin) s_wardrobe.suit[i] = (uint8_t)skin;      /* (skin: of a file of before) */
    fclose(f);
}
static int skins_of(uint64_t has, int chr, int out[SKINS]) {
    int n = 0;
    for (int k = 1; k <= SKINS; k++) if (has >> k & 1u && skin_fits(k, chr)) out[n++] = k;
    return n;
}
/* the model shown beside the wheel: runtime/skins3d.c dresses it (a0: its task; +0x30 the record) */
uint32_t g_wheel;
void F_002be530(CPU *restrict c, uint8_t *restrict m);
void F_002be940(CPU *restrict c, uint8_t *restrict m);
static uint32_t wheel_of(const CPU *c, const uint8_t *m) { uint32_t v; memcpy(&v, m + ((c->r[4].w[0] + 0x30) & (IW_RAM_SIZE - 4u)), 4); return v; }
void hle_wheel_draw(CPU *restrict c, uint8_t *restrict m) { g_wheel = wheel_of(c, m); F_002be530(c, m); g_wheel = 0; }
void hle_wheel_wait(CPU *restrict c, uint8_t *restrict m) { g_wheel = wheel_of(c, m); F_002be940(c, m); g_wheel = 0; }
/* left and right: after the first costume come the skins for it, then the other costumes. In a match both games do this for
   both sides, from the same pads (netplay.c) */
void hle_costume_next(CPU *restrict c, uint8_t *restrict m) {
    const int side = (int16_t)c->r[4].w[0], way = (int16_t)c->r[5].w[0];
    uint64_t has;
    int own[SKINS], skin;
    const int chr = side < 0 || side > 1 ? -1 : (int16_t)(m[0x5d7f84u + 2 * side] | m[0x5d7f85u + 2 * side] << 8);
    if (side < 0 || side > 1 || !way || !np_skins(side, chr, &has, &skin)) { F_002ba7b0(c, m); return; }
    const int was = (int8_t)m[0x5d7f8cu + side], n = skins_of(has, chr, own);
    if (!n) { F_002ba7b0(c, m); return; }
    int at = 0;                            /* 0 the first costume as it is, then the skins */
    for (int i = 0; i < n; i++) if (own[i] == skin && !was) at = i + 1;
    if (!was && (way > 0 ? at < n : at > 0)) {
        at += way > 0 ? 1 : -1;
        c->r[2].w[0] = c->r[2].w[1] = 0;
    } else {
        F_002ba7b0(c, m);
        at = !c->r[2].w[0] && way < 0 ? n : 0;
    }
    skin = at ? own[at - 1] : 0;
    if (np_skin_pick(side, chr, skin) && chr >= 0 && chr < SUITS) {
        s_wardrobe.suit[chr] = (uint8_t)skin, s_wardrobe.held |= 1ull << chr, s_wardrobe.wait = 45;
        np_own_suits(s_wardrobe.suit);
    }
}
/* (select.c) the skins this account has for a fighter: how many; the one he wears; to wear another. Away from a match only */
int wardrobe_in(int side, int chr, int own[SKINS], int *skin) {
    uint64_t has;
    return np_skins(side, chr, &has, skin) ? skins_of(has, chr, own) : 0;
}
int wardrobe_of(int chr, int own[SKINS], int *skin) { return wardrobe_in(0, chr, own, skin); }
void wardrobe_wear(int chr, int skin) {
    if (chr < 0 || chr >= SUITS || s_wardrobe.suit[chr] == skin || !np_skin_pick(0, chr, skin)) return;
    s_wardrobe.suit[chr] = (uint8_t)skin, s_wardrobe.held |= 1ull << chr, s_wardrobe.wait = 45;
    np_own_suits(s_wardrobe.suit);
}
static void wear_step(void) {
    static int loaded;
    static uint32_t asked, seen;
    static SesBlock goods;
    if (!loaded) {
        loaded = 1;
        wardrobe_file(0);
        for (const char *e = getenv("IW_OWN"); e && *e; e = strchr(e, ',') ? strchr(e, ',') + 1 : NULL) s_wardrobe.has |= 1ull << (atoi(e) & 63);     /* (tests) */
        np_own_has(s_wardrobe.has, s_wardrobe.some), np_own_suits(s_wardrobe.suit);
    }
    if (s_wardrobe.wait && !--s_wardrobe.wait) wardrobe_file(1);
    if (ses_state() != 2) return;
    if (asked != ses_links()) asked = ses_links(), ses_ask("SHOP");
    if (ses_block(SES_SHOP)->serial != seen) {
        ses_copy(SES_SHOP, &goods);
        seen = goods.serial;
        uint64_t has = 0, some[SKINS + 1] = {0};
        uint8_t suit[SUITS] = {0};
        for (int i = 0; i < goods.n; i++) {
            char icon[8];
            int k;
            unsigned long long who;
            if (sscanf(goods.line[i], "H %d|%llx", &k, &who) == 2 && k > 0 && k <= SKINS) some[k] = who;
            if (goods.line[i][0] == 'W') np_suits_read(goods.line[i] + 2, suit);
            if (goods.line[i][0] != 'I') continue;
            ses_field(goods.line[i] + 2, 5, icon, sizeof icon);
            if (icon[0] != 'S') continue;
            if (ses_int(goods.line[i] + 2, 3)) has |= 1ull << (atoi(icon + 1) & 63);
        }
        for (int i = 0; i < SUITS; i++) if (s_wardrobe.held >> i & 1) suit[i] = s_wardrobe.suit[i];
        if (has != s_wardrobe.has || memcmp(suit, s_wardrobe.suit, sizeof suit) || memcmp(some, s_wardrobe.some, sizeof some)) {
            s_wardrobe.has = has;
            memcpy(s_wardrobe.suit, suit, sizeof suit);
            memcpy(s_wardrobe.some, some, sizeof some);
            np_own_has(has, some), np_own_suits(suit);
            wardrobe_file(1);
        }
    }
    if (!s_wardrobe.held || s_wardrobe.wait || !seen) return;
    int chr = 0;                           /* (one at a time: a few steps between them) */
    while (!(s_wardrobe.held >> chr & 1)) chr++;
    char id[16] = "", icon[8];
    const int was = s_wardrobe.suit[chr], k = (s_wardrobe.has >> was & 1u) || (s_wardrobe.some[was] >> chr & 1u) ? was : 0;
    for (int i = 0; k && i < goods.n; i++) {
        if (goods.line[i][0] != 'I') continue;
        ses_field(goods.line[i] + 2, 5, icon, sizeof icon);
        if (icon[0] == 'S' && atoi(icon + 1) == k) ses_field(goods.line[i] + 2, 0, id, sizeof id);
    }
    ses_ask("WEAR SKINS|%s|%d", id, chr);
    s_wardrobe.suit[chr] = (uint8_t)k, s_wardrobe.held &= ~(1ull << chr);
    if (s_wardrobe.held) s_wardrobe.wait = 10;
    else ses_ask("SHOP");
    np_own_suits(s_wardrobe.suit);
    wardrobe_file(1);
}

/* ------------------------------------------------------------------ the game's own Options
 * The functions config/hle.txt gives the port, as the game has them. */
void F_002ca3a0(CPU *restrict c, uint8_t *restrict m);
void F_001b87e0(CPU *restrict c, uint8_t *restrict m);
void F_002c6f90(CPU *restrict c, uint8_t *restrict m);
void F_002c7550(CPU *restrict c, uint8_t *restrict m);
void hle_opt_screen_page(CPU *restrict c, uint8_t *restrict m) { F_002ca3a0(c, m); }
void hle_tex_render(CPU *restrict c, uint8_t *restrict m) { F_001b87e0(c, m); }
void hle_help_set(CPU *restrict c, uint8_t *restrict m) { F_002c6f90(c, m); }
void F_002c7430(CPU *restrict c, uint8_t *restrict m);
void F_002b1230(CPU *restrict c, uint8_t *restrict m);
void pointer_list(uint32_t at);            /* (pointer.c) */
void pointer_card(void);
void hle_cursor_step(CPU *restrict c, uint8_t *restrict m) { pointer_list(c->r[5].w[0]); F_002c7550(c, m); }
void hle_cursor_side(CPU *restrict c, uint8_t *restrict m) { pointer_list(c->r[5].w[0]); F_002c7430(c, m); }
void hle_card_yesno(CPU *restrict c, uint8_t *restrict m) { pointer_card(); F_002b1230(c, m); }
