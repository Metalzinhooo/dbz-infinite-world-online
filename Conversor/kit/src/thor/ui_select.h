/* The port's own selection (runtime/select.c): the stage's screen, and the one that says who fights whom while the fight
   loads. The fighters are the game's models, drawn by preview.c. (only ui.c includes it) */
#include "select.h"
#define STB_IMAGE_IMPLEMENTATION
#define STB_IMAGE_STATIC
#define STBI_ONLY_JPEG
#define STBI_NO_STDIO
#define STBI_NO_THREAD_LOCALS
#undef T
#include "third_party/stb_image.h"
#define T tr
extern const uint8_t k_thor_stages[];                    /* thor/font.S: 13 offsets, 12 JPEGs of 1280 x 720 */
static const char *const k_sl_stage[SEL_STAGES] = {"World Tournament", "Time Chamber", "Archipelago", "Urban Area", "Mountains", "Plains", "Gohan's House", "Planet Namek", "Cell Ring", "World of the Kais", "Inside Buu", "Red Ribbon Base", "Random"};
#define S_ONE RGB(255, 150, 54)
#define S_ONE_ RGB(214, 76, 10)
#define S_TWO RGB(26, 118, 236)
#define S_TWO_ RGB(8, 74, 176)
enum { TW = 88, TH = 62, TG = 7, TY = 588 };
#define SL_ALL (UI_W * UI_H)
static uint32_t *s_sl_base, *s_sl_top, *s_sl_any, s_sl_thumb[SEL_STAGES][TW * TH];      /* what lies behind the fighters, before them */
static int s_sl_base_is = -1;                             /* the stage s_sl_base has, -1 none of them */
static uint32_t s_sl_top_is;                             /* what s_sl_top was made for */
static volatile int s_sl_thumbs;                         /* 1 being made, 2 there */

static void sl_tag(int x, int y, int s);
static uint32_t bil(const uint32_t *p, int w, int h, float x, float y) {   /* (its alpha counts) */
    x -= .5f, y -= .5f; const int x0 = (int)floorf(x), y0 = (int)floorf(y); float s[4] = {0};
    for (int j = 0; j < 2; j++) for (int i = 0; i < 2; i++) { const int a = x0 + i, b = y0 + j; if (a < 0 || b < 0 || a >= w || b >= h) continue; const uint32_t c = p[b * w + a]; const float q = (i ? x - x0 : 1 - x + x0) * (j ? y - y0 : 1 - y + y0), al = (float)(c >> 24) * q; s[3] += al; for (int k = 0; k < 3; k++) s[k] += (float)(c >> 8 * k & 255) * al; }
    if (s[3] < 1) return 0; return (uint32_t)s[3] << 24 | (uint32_t)(s[2] / s[3]) << 16 | (uint32_t)(s[1] / s[3]) << 8 | (uint32_t)(s[0] / s[3]);
}
static float rnd(int i) { uint32_t h = (uint32_t)i * 2654435761u; h ^= h >> 15, h *= 2246822519u, h ^= h >> 13; return (float)(h & 65535) / 65535; }
static void sum(int x, int y, uint32_t c, float a) { if (x < 0 || y < 0 || x >= UI_W || y >= UI_H || a <= 0) return; uint32_t p = U[y * UI_W + x], o = 0xFF000000u; for (int k = 0; k < 24; k += 8) { const int v = (int)(p >> k & 255) + (int)((float)(c >> k & 255) * a); o |= (uint32_t)(v > 255 ? 255 : v) << k; } U[y * UI_W + x] = o; }

/* a picture made larger or smaller, its point (sx, sy) at (dx, dy): only inside the window */
static void sl_pic(const uint32_t *p, int w, int h, float sx, float sy, float dx, float dy, float k, int x0, int y0, int x1, int y1) {
    const int32_t st = (int32_t)(65536 / k);
    const float l = dx - sx * k, t = dy - sy * k;
    if (x0 < (int)l) x0 = (int)l;
    if (y0 < (int)t) y0 = (int)t;
    if (x1 > (int)(l + (float)w * k) + 1) x1 = (int)(l + (float)w * k) + 1;
    if (y1 > (int)(t + (float)h * k) + 1) y1 = (int)(t + (float)h * k) + 1;
    for (int y = y0; y < y1; y++) {
        const int32_t v = (int32_t)((sy + ((float)y + .5f - dy) / k - .5f) * 65536);
        const int b = v >> 16, fy = v >> 8 & 255;
        if (b < 0 || b >= h - 1) continue;
        int32_t u = (int32_t)((sx + ((float)x0 + .5f - dx) / k - .5f) * 65536);
        uint32_t *o = U + y * UI_W + x0;
        for (int x = x0; x < x1; x++, o++, u += st) {
            const int a = u >> 16, fx = u >> 8 & 255;
            if (a < 0 || a >= w - 1) continue;
            const uint32_t *q = p + b * w + a, all = q[0] & q[1] & q[w] & q[w + 1];
            if (all >> 24 == 255) *o = mix(mix(q[0], q[1], (uint32_t)fx), mix(q[w], q[w + 1], (uint32_t)fx), (uint32_t)fy);
            else if ((q[0] | q[1] | q[w] | q[w + 1]) >> 24) {
                const uint32_t c = bil(p, w, h, (float)u / 65536 + .5f, (float)v / 65536 + .5f);
                if (c >> 24) *o = mix(*o, c, c >> 24);
            }
        }
    }
}
static void sl_top_rows(int y0, int y1, const void *a_) {
    (void)a_;
    for (int i = y0 * UI_W; i < y1 * UI_W; i++) {
        const uint32_t c = s_sl_top[i], a = c >> 24;
        if (a == 255) U[i] = c;
        else if (a) U[i] = mix(U[i], c, a);
    }
}
static void sl_top(void) { sl_rows(sl_top_rows, NULL, UI_H); }      /* what lies before the fighters */
/* what is chosen: its frame glides from one place to the next */
static void sl_glide(int k, float x, float y, int w, int h, int s, const char *tag) {
    static struct { float x, y; uint32_t t; } g[4];
    const uint32_t t = now_ms();
    const float q = t - g[k].t > 200 ? 1 : 1 - expf(-(float)(t - g[k].t) * .024f);
    g[k].x += (x - g[k].x) * q, g[k].y += (y - g[k].y) * q, g[k].t = t;
    if (fabsf(g[k].x - x) + fabsf(g[k].y - y) < .6f) g[k].x = x, g[k].y = y;
    const int a = (int)(g[k].x + .5f), b = (int)(g[k].y + .5f);
    box(a - 3, b - 3, w + 6, h + 6, 9, 0, 0, 0, s ? C_SKY : C_GOLD, 3.4f);
    if (tag) sl_tag(s ? a + w - 31 : a + 3, b + 3, s);
}
/* ---- the fighters: the two moving in the stance, their faces, and the two as they come in */
typedef struct { uint32_t *px; int have, size, w, h, who; } SlPic;       /* who: the one in the picture held */
static SlPic s_sl_pic[LARGE_N];
static int sl_ask(int slot, const SelView *v, int move, float at, int w, int h, float close, float turn) {
    SlPic *p = &s_sl_pic[slot];
    const int side = slot & 1;
    const PvLarge l = {{v->chr[side], v->skin[side], v->costume[side], 0, move, at}, w, h, close, turn, side ? 0xFFFFE6A0u : 0xFF8CDCFFu};
    if (w * h > p->size) free(p->px), p->px = malloc((size_t)(w * h) * 4), p->size = p->px ? w * h : 0;
    if (!p->px) return 0;
    if (p->w != w || p->h != h) p->w = w, p->h = h, p->have = 0;
    const int now = preview_large(slot, &l, p->px, p->have);
    if (now) p->have = now, p->who = v->chr[side];
    return now;
}
static void sl_ask_vs(const SelView *v) {
    for (int i = 0; i < 2; i++) sl_ask(2 + i, v, 0, .5f, 1100, 900, .56f, .12f);
    for (int i = 0; i < 2; i++) sl_ask(4 + i, v, -1, .3f, 1100, 900, 0, .14f);
}

/* ---- in the menus' own style */
static void sl_panel(int x, int y, int w, int h) { box(x, y, w, h, 16, RGB(255, 132, 48), C_FRAME, 255, RGB(150, 44, 4), 2), box(x + 6, y + 6, w - 12, h - 12, 11, C_PANEL, RGB(20, 30, 44), 255, RGB(96, 34, 6), 2); }
static void sl_side(int x, int y, int w, int h, int r, int s) { box(x, y, w, h, (float)r, s ? S_TWO : S_ONE, s ? S_TWO_ : S_ONE_, 255, s ? C_SKY : RGB(255, 190, 90), 1.2f); }
static void sl_who(float x, float y, float r, int s) { disc(x, y, r, C_WHITE, RGB(214, 222, 236), C_INK, 2), s_plain = 1, text(x, y, s ? T("P2") : T("P1"), (int)(r * .85f), C_INK, MID, 0), s_plain = 0; }
static void sl_tag(int x, int y, int s) { box(x, y, 28, 18, 5, s ? S_TWO : S_ONE, s ? S_TWO_ : S_ONE_, 255, C_INK, 1.4f), text((float)x + 14, (float)y + 10, s ? T("P2") : T("P1"), 11, C_WHITE, MID, 0); }
const char *np_side_name(int side);
static const char *sl_name(const SelView *v, int s) { return v->online ? np_side_name(s) : s ? T("Computer") : fmt(T("Player %d"), 1); }
static const char *sl_kind(const SelView *v) { return T(v->online == 2 ? "Ranked match" : v->online ? "Online" : v->train ? "Training" : "Against the computer"); }
static int sl_seen(const SelView *v, int s) { return v->online ? s != v->hidden : !s || v->side; }
static void sl_around(void) {
    for (int y = 0; y < UI_H; y++) for (int x = 0; x < UI_W; x++) {
        if (x == 44 && y > 44 && y < UI_H - 44) x = UI_W - 44;      /* (nothing of it there) */
        const float qx = fabsf((float)x + .5f - 640) - 616, qy = fabsf((float)y + .5f - 360) - 336, d = sqrtf(fmaxf(qx, 0) * fmaxf(qx, 0) + fmaxf(qy, 0) * fmaxf(qy, 0)) + fminf(fmaxf(qx, qy), 0) - 14;
        if (d >= -2) U[y * UI_W + x] = d < 0 ? RGB(96, 34, 6) : d < 8 ? mix(RGB(255, 140, 56), C_FRAME, (uint32_t)y * 255 / UI_H) : d < 10 ? RGB(150, 44, 4) : RGB(6, 8, 14);
    }
}
static void sl_head(const char *a, const char *b) {
    sl_around(), box(18, 18, 1244, 46, 10, C_CELL, RGB(12, 18, 28), 240, 0, 0), ball(44, 41, 14), text(68, 42, a, 23, C_GOLD, LEFT, 520);
    const int w = (int)text_w(b, 14) + 30;
    box(1250 - w, 26, w, 30, 7, S_TWO, S_TWO_, 255, C_SKY, 1.2f), text(1250 - (float)w / 2, 41, b, 14, C_WHITE, MID, 0);
}
typedef struct { int a, b; const char *s; } SlDo;
static void sl_feet(const SlDo *k, int n, const char *right) {
    float x = 34;
    box(18, 666, 1244, 36, 10, C_CELL, RGB(12, 18, 28), 240, 0, 0);
    for (int i = 0; i < n; i++) x = hint(x, 684, k[i].a, k[i].b, T(k[i].s));
    text(1246, 684, right, 14, C_GOLD, RIGHT, 0);
}

/* ---- the stages' pictures */
static uint32_t *sl_photo(int i) {                       /* (to be freed) */
    uint32_t at[2];
    int w, h, n;
    memcpy(at, k_thor_stages + 4 * i, 8);
    uint8_t *p = stbi_load_from_memory(k_thor_stages + at[0], (int)(at[1] - at[0]), &w, &h, &n, 4);
    if (p && (w != UI_W || h != UI_H)) free(p), p = NULL;
    return (uint32_t *)p;
}
static void *sl_thumbs(void *arg) {                      /* the small ones, and "any": a strip of each */
    uint32_t *any = malloc((size_t)SL_ALL * 4);
    (void)arg;
    plat_thread_pin("preview");
    for (int i = 0; i <= SEL_ANY; i++) {
        uint32_t *p = i < SEL_ANY ? sl_photo(i) : any;
        const float z = (float)UI_H / TH;
        if (!p) continue;
        for (int y = 0; y < TH; y++) for (int x = 0; x < TW; x++) {
            uint32_t c[3] = {0}, n = 0;
            const int X = (int)((float)UI_W / 2 + ((float)(x - TW / 2)) * z), Y = (int)((float)y * z);
            for (int b = Y; b < Y + (int)z; b += 2) for (int a = X; a < X + (int)z; a += 2) if (a >= 0 && a < UI_W && b < UI_H) { const uint32_t q = p[b * UI_W + a]; c[0] += q & 255, c[1] += q >> 8 & 255, c[2] += q >> 16 & 255, n++; }
            s_sl_thumb[i][y * TW + x] = n ? RGB(c[0] / n, c[1] / n, c[2] / n) : C_CELL;
        }
        if (i == SEL_ANY) break;
        for (int y = i & 1 ? 361 : 0; any && y < (i & 1 ? UI_H : 361); y++) for (int x = 0; x < UI_W; x++) {
            const float u = ((float)x + (float)(360 - y) * .28f) / ((float)UI_W / 6), e = u - floorf(u);
            if ((((int)floorf(u) % 6) + 6) % 6 == i / 2) any[y * UI_W + x] = e < .012f || abs(y - 360) < 2 ? RGB(255, 150, 60) : p[y * UI_W + x / 2 + 320];
        }
        free(p);
    }
    s_sl_any = any;
    __atomic_store_n(&s_sl_thumbs, 2, __ATOMIC_RELEASE);
    return NULL;
}
static int sl_ready(void) {                              /* the memory, and the thread that makes the small pictures */
    if (!s_sl_base) s_sl_base = calloc((size_t)SL_ALL, 4);
    if (!s_sl_top) s_sl_top = calloc((size_t)SL_ALL, 4);
    if (!s_sl_thumbs) {
        pthread_t th;
        s_sl_thumbs = 1;
        if (!pthread_create(&th, NULL, sl_thumbs, NULL)) pthread_detach(th);
        else sl_thumbs(NULL);
    }
    return s_sl_base && s_sl_top;
}

/* ---- the stage's screen */
static int sl_row(const SelView *v) { return UI_W / 2 - (v->stages * TW + (v->stages - 1) * TG) / 2; }
static void sl_map_base(int stage) {
    uint32_t *p = stage < SEL_ANY ? sl_photo(stage) : NULL, *const was = U;
    U = s_sl_base;
    if (p || s_sl_any) memcpy(U, p ? p : s_sl_any, (size_t)SL_ALL * 4);
    else box(0, 0, UI_W, UI_H, 0, C_PANEL, C_CELL, 255, 0, 0);
    free(p);
    for (int y = 440; y < UI_H; y++) for (int x = 0; x < UI_W; x++) dot(x, y, RGB(6, 8, 20), (uint32_t)(190 * clamp01((float)(y - 440) / 200)));
    U = was;
}
static void sl_map_top(const SelView *v) {
    uint32_t *const was = U;
    const int n = v->stage[v->at], x0 = sl_row(v);
    U = s_sl_top, s_over = 1;
    memset(U, 0, (size_t)SL_ALL * 4);
    sl_head(v->online ? v->lot == 3 ? fmt(T("%s WANTS ANOTHER FIGHTER"), np_side_name(v->by)) : v->lot ? T(nr_get(np_rules(), NR_STAGE) > 1 ? "THE ROOM'S STAGE" : "DRAWING LOTS...") : T("VOTE FOR THE STAGE") : T("Choose the stage"), v->online && !v->lot ? fmt("0:%02d", v->left) : sl_kind(v));
    sl_panel(430, 478, 420, 76), box(442, 490, 396, 52, 7, v->chosen ? S_ONE : C_CELL, v->chosen ? S_ONE_ : RGB(12, 18, 28), 255, 0, 0);
    if (!v->chosen) arrow(460, 516, 10, 0, C_GOLD), arrow(820, 516, 10, 1, C_GOLD);
    text(640, 517, T(k_sl_stage[n]), 28, v->chosen ? C_WHITE : C_GOLD, MID, 326);
    for (int s = 0; s < 2; s++) {
        const int x = s ? 954 : 22, y = 516;
        sl_panel(x, y, 304, 52), sl_side(x + 12, y + 11, 280, 30, 6, s), sl_tag(x + 18, y + 17, s);
        text((float)x + 54, (float)y + 27, om_fighter(v->chr[s]), 17, C_WHITE, LEFT, 140), text((float)x + 284, (float)y + 27, sl_name(v, s), 12, C_WHITE, RIGHT, 90);
        if (v->online) {                                 /* what each votes for */
            sl_panel(x, 456, 304, 54), text((float)x + 152, 475, v->vote[s] < 0 ? "?" : T(k_sl_stage[v->stage[v->vote[s]]]), 17, C_GOLD, MID, 270);
            text((float)x + 152, 496, T(v->voted[s] ? "VOTED" : "SELECTING"), 12, v->voted[s] ? C_GREEN : C_SOFT, MID, 270);
        }
    }
    for (int i = 0; i < v->stages; i++) {
        const int x = x0 + i * (TW + TG), on = i == v->at, k = v->stage[i];
        for (int q = 0; q < TH; q++) for (int p = 0; p < TW; p++) { const uint32_t c = s_sl_thumbs == 2 && k < SEL_STAGES ? s_sl_thumb[k][q * TW + p] : C_CELL; dot(x + p, TY + q, on ? c : mix(c, RGB(8, 12, 28), 70), 255); }
        if (k == SEL_ANY) text((float)x + TW / 2, TY + TH / 2, "?", 40, C_GOLD, MID, 0);
        box(x - 1, TY - 1, TW + 2, TH + 2, 6, 0, 0, 0, RGB(14, 18, 30), 3);
        if (v->online) for (int s = 0; s < 2; s++) if (v->vote[s] == i) { if (!on) box(x - 3, TY - 3, TW + 6, TH + 6, 8, 0, 0, 0, s ? C_SKY : S_ONE, 3); sl_tag(s ? x + TW - 31 : x + 3, TY + 3, s); }
    }
    static const SlDo k[] = {{IN_CROSS, -1, "Fight!"}, {IN_SQUARE, -1, "Random"}, {IN_TRIANGLE, -1, "Change the fighter"}};
    static const SlDo kv[] = {{IN_CROSS, -1, "Vote"}, {IN_SQUARE, -1, "Random"}, {IN_TRIANGLE, -1, "Change the fighter"}}, kd[] = {{IN_CIRCLE, -1, "Think again"}};
    const int did = v->online && v->voted[v->side];
    sl_feet(did ? kd : v->online ? kv : k, did ? 1 : 3, did && !v->voted[!v->side] ? T("Waiting for the rival") : n < SEL_ANY ? fmt(T("Stage %d of %d"), v->at + 1, v->stages - (v->stage[v->stages - 1] == SEL_ANY)) : "");
    s_over = 0, U = was;
}
static void sl_map(const SelView *v) {
    static int thumbs;
    enum { W = 470, H = 490 };
    const int stage = v->online && v->lot && s_sl_base_is >= 0 ? s_sl_base_is : v->stage[v->at], small = s_sl_thumbs;      /* (the lot goes from one to the other: what lies behind stays) */
    if (stage != s_sl_base_is || (stage == SEL_ANY && thumbs != small)) s_sl_base_is = stage, sl_map_base(stage);
    if (v->serial != s_sl_top_is || thumbs != small) s_sl_top_is = v->serial, thumbs = small, sl_map_top(v);
    memcpy(U, s_sl_base, (size_t)SL_ALL * 4);
    sl_ask_vs(v);                                        /* (made while the stage is being chosen) */
    for (int i = 0; i < 2; i++) if (sl_ask(i, v, -1, -1, W, H, 0, .14f)) sl_pic(s_sl_pic[i].px, W, H, W / 2, H, i ? 1090 : 190, 566, 1, 0, 0, UI_W, 600);
    sl_top();
    sl_glide(2, (float)(sl_row(v) + v->at * (TW + TG)), TY, TW, TH, 0, v->online ? NULL : "");
}
/* ---- the fighters' screen */
enum { CW = 76, CH = 63, CG = 5, GX = UI_W / 2 - (SEL_COLS * CW + (SEL_COLS - 1) * CG) / 2, GY = 138, WW = 600, WH = 640 };
Img *panel_bust(int id, int red, int w, int h);          /* panel.c */
static Img *s_sl_face[2][SEL_WHO];                       /* small; those chosen, in colour */
/* what lies behind the pages: the main menu's own pictures (DATA_USA 129): 9 its sky, 18 the light in the north, 16 a ray of
   the sun. The rays go round behind who stands there; where each dot lies among them is worked out once for a place */
static struct { uint32_t *sky; struct { uint16_t *way; uint8_t *far_; } at[3]; int k; uint8_t edge[4096]; uint32_t ink; } s_oy;
typedef struct { const Img *sky, *green, *ray; float x; int k; } OySrc;
static uint32_t oy_pick(const Img *m, float x, float y) { return bil(m->px, m->w, m->h, x < .5f ? .5f : x > (float)m->w - .5f ? (float)m->w - .5f : x, y < .5f ? .5f : y > (float)m->h - .5f ? (float)m->h - .5f : y); }
static void oy_sky_rows(int y0, int y1, const void *a_) {
    const OySrc *a = a_;
    for (int y = y0; y < y1; y++) for (int x = 0; x < UI_W; x++) {
        uint32_t c = oy_pick(a->sky, ((float)x + .5f) * (float)a->sky->w / UI_W, ((float)y + .5f) * (float)a->sky->h / UI_H) | 0xFF000000u;
        if (a->green && y < 430) { const uint32_t g = oy_pick(a->green, ((float)x + 130) * (float)a->green->w / 1540, ((float)y + 40) * (float)a->green->h / 440); c = mix(c, g, (g >> 24) * 5 / 9) | 0xFF000000u; }
        s_oy.sky[y * UI_W + x] = mix(c, RGB(4, 24, 60), 34 + (uint32_t)(clamp01(((float)y - 420) / 300) * 40)) | 0xFF000000u;
    }
}
static void oy_way_rows(int y0, int y1, const void *a_) {
    const OySrc *a = a_;
    for (int y = y0; y < y1; y++) for (int x = 0; x < UI_W; x++) {
        const float dx = (float)x - a->x, dy = (float)y - 470, d = sqrtf(dx * dx + dy * dy), t = (atan2f(dy, dx) + 3.14159265f) * 9 / 6.2831853f;
        s_oy.at[a->k].way[y * UI_W + x] = (uint16_t)((int)((t - floorf(t)) * 4096) & 4095);
        s_oy.at[a->k].far_[y * UI_W + x] = (uint8_t)(255 * .5f * clamp01(1.12f - d / 980));      /* (as the menu shows them: seen through, and lost far away) */
    }
}
static inline uint32_t oy_dot(int i, uint32_t turn) {
    const uint32_t a = (uint32_t)s_oy.edge[(s_oy.at[s_oy.k].way[i] + turn) & 4095] * s_oy.at[s_oy.k].far_[i] >> 8;
    return a ? mix(s_oy.sky[i], s_oy.ink, a) | 0xFF000000u : s_oy.sky[i];
}
static uint32_t oy_turn(void) { return (uint32_t)((uint64_t)now_ms() * 4096 / 12000) & 4095; }      /* (all the way round in 108 s) */
static void oy_rows(int y0, int y1, const void *a) { const uint32_t t = *(const uint32_t *)a; for (int i = y0 * UI_W; i < y1 * UI_W; i++) U[i] = oy_dot(i, t); }
static int oy_place(int k) {                              /* (each of the three places is worked out once, and kept: 0 right, 1 left, 2 the middle) */
    if (!s_oy.at[k].far_) {
        disc_ready();
        OySrc a = {NULL, NULL, art_load(ART_USA, 129, -1, 16), k == 0 ? 1000.f : k == 1 ? 290.f : 640.f, k};
        if (!s_oy.sky) {
            a.sky = art_load(ART_USA, 129, -1, 9), a.green = art_load(ART_USA, 129, -1, 18);
            if (!(s_oy.sky = malloc((size_t)SL_ALL * 4))) return 0;
            if (a.sky) sl_rows(oy_sky_rows, &a, UI_H);
            else for (int i = 0; i < SL_ALL; i++) s_oy.sky[i] = mix(RGB(24, 140, 160), RGB(6, 40, 84), (uint32_t)(i / UI_W * 255 / UI_H)) | 0xFF000000u;      /* (a disc without it) */
            art_free((Img *)a.sky), art_free((Img *)a.green);
        }
        s_oy.at[k].way = malloc((size_t)SL_ALL * 2), s_oy.at[k].far_ = malloc(SL_ALL);
        if (!s_oy.at[k].way || !s_oy.at[k].far_) { free(s_oy.at[k].way), free(s_oy.at[k].far_), s_oy.at[k].way = NULL, s_oy.at[k].far_ = NULL, art_free((Img *)a.ray); return 0; }
        if (!a.ray) { memset(s_oy.at[k].way, 0, (size_t)SL_ALL * 2), memset(s_oy.at[k].far_, 0, SL_ALL), s_oy.k = k; return 1; }
        s_oy.ink = oy_pick(a.ray, (float)a.ray->w / 2, (float)a.ray->h * .8f);
        for (int i = 0; i < 4096; i++) s_oy.edge[i] = (uint8_t)(255 * clamp01((1040 - fabsf((float)i - 2048)) / 16));
        sl_rows(oy_way_rows, &a, UI_H), art_free((Img *)a.ray);
    }
    s_oy.k = k;
    return 1;
}
static void sl_row_box(int x, int y, int w, int h, const char *n, const char *v, int on, int arrows) {
    enum { NW = 122 };
    box(x, y, w, h, 5, on ? RGB(24, 38, 58) : C_CELL, C_CELL, 255, 0, 0), box(x + NW, y, w - NW, h, 5, on ? RGB(58, 84, 126) : C_VALUE, on ? RGB(44, 66, 104) : C_VALUE, 255, 0, 0);
    if (on) box(x - 2, y - 2, w + 4, h + 4, 7, 0, 0, 0, C_GOLD, 2.4f);
    const float m = (float)y + (float)h / 2;
    ball((float)x + 19, m, 9), text((float)x + 35, m, n, 15, C_WHITE, LEFT, NW - 40);
    if (arrows) arrow((float)x + NW + 16, m, 8, 0, on ? C_GOLD : C_DIM), arrow((float)(x + w) - 16, m, 8, 1, on ? C_GOLD : C_DIM);
    if (v) text((float)x + NW + (float)(w - NW) / 2, m, v, 15, C_WHITE, MID, w - NW - 56);
}
static void sl_bars(float cx, float cy, int n, int of, const uint32_t c[2]) {
    for (int i = 0; i < of; i++) { const int x = (int)(cx - (float)of * 7.5f) + i * 15; box(x, (int)cy - 8, 13, 16, 3, i < n ? c[0] : RGB(26, 34, 50), i < n ? c[1] : RGB(16, 22, 34), 255, C_INK, 1.4f); }
}
static const char *sl_skin_name(int skin) {
    static const char *const k[SKINS + 1] = {"His own clothes", "Golden Eclipse", "Stellar Odyssey", "Infernal Legion", "Saiyan at the Wheel", "Namekian at the Wheel", "Fox of the Dunes", "Master of the Tides", "Wanderer of the Cosmos",
        "Winter Sun", "Prince of Winter", "Dynasty of the Sands", "Neon Protocol", "Ancestral Grove", "Heart of the Volcano", "Night of the Polar Star", "Starlight Cloth", "Ember Cloth", "Caravan Cloth", "Circuit Cloth", "Leaf Cloth",
        "Winter Knit", "Capsule Stripes", "Nebula Silk", "Hellfire Silk", "Royal Sand Silk", "Hologram Silk", "Moonleaf Silk", "Festive Silk", "Capsule Silk", "Galaxy Sovereign", "Blue Flame Overlord", "Sun God", "White Singularity",
        "Autumn Spirit", "Aurora of Ice", "Marble Cloth", "Ambrosia Silk", "Wrath of Olympus", "Heroes and Monsters"};
    return T(k[skin >= 0 && skin <= SKINS ? skin : 0]);
}
/* the small menu's rows for this side, from the top: which, and where */
static int sl_menu_rows(const SelView *v, int out[SEL_ROWS]) {
    int n = 0;
    if (v->online) { for (int k = 0; k < SEL_ROWS; k++) if (k == ROW_SKIN ? v->skins > 1 : k == ROW_LOOK ? v->looks > 1 : k == ROW_TIME ? !v->side && v->online < 3 : k == ROW_SKILL || k == ROW_GO) out[n++] = k; return n; }
    for (int k = 0; k < SEL_ROWS; k++) if (v->train && (k == ROW_HEALTH || k == ROW_TIME || k == ROW_LEVEL)) continue;
        else if (k == ROW_SKIN ? !v->side && v->skins > 1 : k == ROW_LOOK ? v->looks > 1 : k == ROW_SKILL || k == ROW_TIME ? !v->side : k == ROW_LEVEL ? v->side : 1) out[n++] = k;
    return n;
}
/* (under the powers' row, what is in the preset) */
enum { SL_SET = 124 };                                     /* the strip, and the button that edits it */
static int sl_opened(const SelView *v) { return (v->online || !v->side) && v->skill != 1 && (v->skill || v->row == ROW_SKILL); }
static int sl_menu_y(const SelView *v, int n) { return 656 - 12 - n * 42 - (sl_opened(v) ? SL_SET : 0); }
static void sl_plate(int s, int y, const char *n, const char *sub) {
    const int x = s ? 898 : 22;
    sl_panel(x, y, 360, 660 - y), sl_side(x + 12, y + 12, 336, 46, 7, s), sl_who((float)x + 38, (float)y + 35, 15, s);
    text((float)x + 64, (float)y + 36, n, 23, C_WHITE, LEFT, 176), text((float)x + 338, (float)y + 35, sub, 13, C_WHITE, RIGHT, 92);
}
static const char *sl_time(int k) { static const int s[4] = {60, 90, 120, 180}; return k > 3 ? T("No limit") : fmt("%d s", s[k & 3]); }
static const char *sl_level(int k) { static const char *const s[5] = {"Very weak", "Weak", "Normal", "Strong", "Very strong"}; return T(s[k < 0 || k > 4 ? 2 : k]); }
static void sl_menu(const SelView *v) {
    static const uint32_t green[2] = {RGB(132, 244, 120), RGB(34, 160, 60)}, hot_[2] = {RGB(255, 232, 110), RGB(244, 140, 12)};
    int r[SEL_ROWS];
    const int s = v->side, n = sl_menu_rows(v, r), x = s ? 910 : 34;
    const int opened = sl_opened(v);
    for (int i = 0, under = 0; i < n; i++) {
        const int y = sl_menu_y(v, n) + i * 42 + (under ? SL_SET : 0), on = v->row == r[i];
        const float cx = (float)x + 229, cy = (float)y + 18;
        switch (r[i]) {
        case ROW_SKIN: sl_row_box(x, y, 336, 36, T("Skin"), sl_skin_name(v->skin[s]), on, 1); break;
        case ROW_LOOK: sl_row_box(x, y, 336, 36, T("Outfit"), fmt("%d", v->costume[s] + 1), on, 1); break;
        case ROW_SKILL: 
            sl_row_box(x, y, 336, 36, T("Powers"), v->skill >= 2 ? fmt(T("Preset %d"), v->skill - 1) : T(!v->skill ? "The fighter's own" : v->online ? "Skill Edit" : "From Skill Edit"), on, 1);
            if (opened) { int set[PRE_SLOTS]; preset_get(v->skill ? v->skill - 2 : -1, v->chr[s], set), pre_strip(x, y + 40, 336, set, v->online == 2), under = 1;
                box(x, y + 128, 336, 30, 6, RGB(40, 90, 160), RGB(22, 54, 110), 255, on ? C_GOLD : C_SKY, 1.4f), sign(IN_SQUARE, (float)x + 18, (float)y + 143, 10), text((float)x + 176, (float)y + 144, T(v->skill >= 2 ? "Edit the preset" : "Create a preset"), 15, C_WHITE, MID, 260); }
            break;
        case ROW_HEALTH: sl_row_box(x, y, 336, 36, T("Health"), NULL, on, 1), sl_bars(cx, cy, v->health[s], 7, green); break;
        case ROW_TIME: sl_row_box(x, y, 336, 36, T("Time"), sl_time(v->time), on, 1); break;
        case ROW_LEVEL: sl_row_box(x, y, 336, 36, T("Level"), NULL, on, 1), sl_bars(cx, cy, v->level + 1, 5, hot_); break;
        default:
            box(x, y, 336, 38, 7, on ? S_TWO : RGB(30, 50, 80), on ? S_TWO_ : RGB(18, 32, 54), 255, on ? C_GOLD : C_SKY, on ? 2.4f : 1.2f), text((float)x + 168, (float)y + 20, T("READY!"), 21, on ? C_GOLD : C_WHITE, MID, 300);
        }
    }
}
/* the rival of a ranked match: a question mark that breathes, in a flame of ki; nothing of him */
static float sl_line(float x, float y, float ax, float ay, float bx, float by) { const float ex = bx - ax, ey = by - ay, u = clamp01(((x - ax) * ex + (y - ay) * ey) / (ex * ex + ey * ey)), dx = x - ax - ex * u, dy = y - ay - ey * u; return sqrtf(dx * dx + dy * dy); }
static void sl_secret(float cx, float cy, int s, uint32_t ms) {
    const float t = (float)(ms % 6283000u) / 1000, k = 1.62f + .05f * sinf(t * 2.2f), lean = .05f * sinf(t * 1.3f);
    const uint32_t ki = s ? RGB(120, 214, 255) : RGB(255, 206, 110);
    cy += 7 * sinf(t * 1.7f);
    for (int y = (int)cy - 236; y < (int)cy + 214; y++) {  /* the flame: narrow above, its edge never still */
        if (y < 66 || y >= UI_H) continue;
        const float v = ((float)y - cy) / 225, wide = (v < 0 ? 1 - v * v * .9f : 1 - v * v * .55f) * (128 + 7 * sinf((float)y * .045f + t * 7) + 5 * sinf((float)y * .11f + t * 11));
        for (int x = (int)(cx - wide); x <= (int)(cx + wide); x++) { const float u = fabsf((float)x - cx) / wide, e = 1 - u * u, edge = u > .80f ? 1 - fabsf(u - .90f) / .10f : 0; dot(x, y, edge > 0 ? C_WHITE : ki, (uint32_t)(clamp01(1 - fabsf(v) * fabsf(v) * fabsf(v)) * (62 * e + 74 * fmaxf(edge, 0)))); }
    }
    for (int i = 0; i < 26; i++) {                         /* sparks that rise in it */
        const float a = (float)(i * 73 % 101) / 101, b = (float)(i * 37 % 97) / 97, u = fmodf(t * (.32f + .4f * b) + a, 1), r = (2.2f + 3 * b) * (1 - u);
        disc(cx + (a - .5f) * 210 * (1 - .35f * u) + 6 * sinf(t * 4 + (float)i), cy + 190 - 400 * u, r, C_WHITE, ki, ki, 0);
    }
    const float c = cosf(lean), z = sinf(lean);
    for (int y = (int)(cy - 100 * k); y < (int)(cy + 104 * k); y++) for (int x = (int)(cx - 78 * k); x < (int)(cx + 78 * k); x++) {
        const float px = ((float)x - cx) / k, py = ((float)y - cy) / k, a = px * c + py * z, b = py * c - px * z;
        const float ax = a, ay = b + 34, r = sqrtf(ax * ax + ay * ay), an = atan2f(ay, ax);      /* the bow: from the left, over the top, to the foot of the right */
        float d = an > -3.05f && an < .95f ? fabsf(r - 38) : fminf(sl_line(a, b, -37.8f, -37.5f, -37.7f, -37), sl_line(a, b, 22.1f, -3.1f, 22, -3));
        d = fminf(d, fminf(sl_line(a, b, 22.1f, -3.1f, 3, 14), sl_line(a, b, 3, 14, 2, 32))) - 14.5f;
        d = fminf(d, sqrtf((a - 2) * (a - 2) + (b - 70) * (b - 70)) - 17) * k;
        if (d > 17) continue;
        dot(x, y, C_WHITE, (uint32_t)(255 * clamp01(16.5f - d)));
        if (d < 14) dot(x, y, RGB(10, 12, 26), (uint32_t)(255 * clamp01(13 - d)));
        if (d < 1) { const float g = clamp01((b + 86) / 172); dot(x, y, d > -5 && b < 60 && a + b < -40 ? C_WHITE : s ? mix(RGB(246, 252, 255), RGB(72, 158, 255), (uint32_t)(g * 255)) : mix(RGB(255, 250, 226), RGB(255, 150, 30), (uint32_t)(g * 255)), (uint32_t)(255 * clamp01(.5f - d))); }
    }
}
static void sl_who_top(const SelView *v) {
    uint32_t *const was = U;
    static const char *const tabs[3] = {"All", "Favourites", "Recent"};
    U = s_sl_top, s_over = 1;
    memset(U, 0, (size_t)SL_ALL * 4);
    sl_head(T(v->side && !v->online ? "Choose the rival" : "Choose your fighter"), v->online ? fmt("%d:%02d", v->left / 60, v->left % 60) : sl_kind(v));
    sl_panel(388, 82, 504, 578), box(400, 94, 480, 38, 7, C_CELL, C_CELL, 255, 0, 0);
    sign(IN_L1, 405, 113, 12), sign(IN_R1, 875 - sign_w(IN_R1, 12), 113, 12);
    for (int i = 0; i < 3; i++) {
        const int x = 446 + i * 130, on = i == v->list;
        box(x, 97, 126, 32, 7, on ? S_ONE : RGB(40, 54, 76), on ? S_ONE_ : RGB(26, 36, 54), 255, on ? RGB(255, 190, 90) : 0, on ? 1.2f : 0), text((float)x + 63, 114, T(tabs[i]), 15, on ? C_WHITE : C_SOFT, MID, 116);
    }
    for (int i = 0; i < v->shown; i++) {
        const int x = GX + i % SEL_COLS * (CW + CG), y = GY + i / SEL_COLS * (CH + CG), c = v->who[i], a = c == v->chr[0] && sl_seen(v, 0), b = c == v->chr[1] && sl_seen(v, 1), may = (int)(v->may >> c & 1), both = a && b;
        box(x, y, CW, CH, 6, a ? RGB(255, 176, 60) : b ? RGB(84, 170, 255) : C_VALUE, both ? RGB(16, 66, 160) : a ? RGB(190, 70, 10) : b ? RGB(16, 66, 160) : C_CELL, 255, 0, 0);
        Img **m = &s_sl_face[a && !b][c];
        if (may && !*m) *m = panel_bust(c, a && !b, CW - 2, CH - 2);
        if (may && *m) for (int q = 0; q < (*m)->h && q < CH - 2; q++) for (int p = 0; p < (*m)->w && p < CW - 2; p++) { const uint32_t e = (*m)->px[q * (*m)->w + p]; if (e >> 24) dot(x + 1 + p, y + 1 + q, e, e >> 24); }
        if (!may) text((float)x + CW / 2, (float)y + CH / 2, "?", 30, C_DIM, MID, 0);
        box(x, y, CW, CH, 6, 0, 0, 0, RGB(74, 92, 122), 1.4f);
        if (v->fav >> c & 1) star((float)(x + CW) - 11, (float)(y + CH) - 11, 7, C_GOLD);
    }
    if (!v->shown) text(640, 360, T(v->list == 1 ? "No favourites yet" : "Nobody yet"), 18, C_SOFT, MID, 420);
    const int me = v->chr[v->side], fav = (int)(v->fav >> me & 1);
    box(GX, 615, SEL_COLS * CW + 25, 34, 7, C_CELL, C_CELL, 255, 0, 0), ball(GX + 20, 632, 9), text(GX + 38, 633, om_fighter(me), 16, C_GOLD, LEFT, 250);
    if (fav) star(GX + SEL_COLS * CW + 8, 632, 8, C_GOLD), text(GX + SEL_COLS * CW - 6, 633, T("Favourite"), 13, C_SOFT, RIGHT, 160);
    const int open = v->menu && !v->ready[v->side];
    for (int s = 0; s < 2; s++) {
        int r[SEL_ROWS];
        const int mine = s == v->side, state = v->ready[s] ? 2 : mine ? open : v->online ? 0 : 3, y = open && mine ? sl_menu_y(v, sl_menu_rows(v, r)) - 66 : 543;
        sl_plate(s, y, s == v->hidden ? "???" : om_fighter(v->chr[s]), T(state == 2 ? "Ready!" : state == 3 ? s ? "Computer" : "Choosing" : state ? "Preparing" : "Choosing"));
        int set[PRE_SLOTS];
        if (open && mine) sl_menu(v);
        else if (mine && v->online && v->ready[s] && v->skill >= 2 && preset_get(v->skill - 2, v->chr[s], set)) {      /* (his preset goes in, one capsule after another) */
            const int x = s ? 910 : 34;
            sl_row_box(x, 609, 336, 38, fmt(T("Preset %d"), v->skill - 1), NULL, 0, 0);
            for (int i = 0; i < PRE_SLOTS; i++) {
                const int cx = x + 122 + 27 + i * 40;
                if (v->online == 2 && caps_again(set[i])) { padlock(cx, 628, 20, C_GOLD); continue; }
                pill(i > 2, cx, 628, 22);
                if (!(v->fit >> i & 1)) box(cx - 15, 614, 30, 28, 4, C_VALUE, C_VALUE, set[i] ? 165 : 215, 0, 0);
            }
        }
        else if (v->online) sl_row_box(s ? 910 : 34, 609, 336, 38, T("Player"), sl_name(v, s), 0, 0);
        else if (!s) sl_row_box(34, 609, 336, 38, T(v->skin[0] ? "Skin" : "Outfit"), v->skin[0] ? sl_skin_name(v->skin[0]) : fmt("%d", v->costume[0] + 1), 0, 0);
        else sl_row_box(910, 609, 336, 38, T("Level"), sl_level(v->level), 0, 0);
    }
    if (v->hidden >= 0) {                                 /* (a ranked match: he is not seen until both are ready) */
        sl_secret(v->hidden ? 1078 : 202, 346, v->hidden, now_ms());
    }
    if (v->online && v->ready[v->side]) {
        static const SlDo k[] = {{IN_TRIANGLE, -1, "Think again"}};
        int set[PRE_SLOTS], left = 0;
        if (v->skill >= 2 && preset_get(v->skill - 2, v->chr[v->side], set)) for (int i = 0; i < PRE_SLOTS; i++) left += set[i] && !(v->fit >> i & 1) && !(v->online == 2 && caps_again(set[i]));
        sl_feet(k, 1, left ? fmt(T("Equipping Preset %d..."), v->skill - 1) : T(v->ready[!v->side] ? "Wait..." : "Waiting for the rival"));
    } else if (open) {
        static const SlDo k[] = {{IN_UP, IN_DOWN, "Choose"}, {IN_LEFT, IN_RIGHT, "Change"}, {IN_START, -1, "Ready!"}, {IN_TRIANGLE, -1, "Change the fighter"}};
        const int kept = v->online && v->locked;
        sl_feet(k, 4 - kept, v->warn ? T("Press again to leave the match") : kept ? T("The winner keeps the fighter") : "");
    } else {
        static const SlDo k[] = {{IN_CROSS, -1, "Choose"}, {IN_SQUARE, -1, "Random"}, {IN_SELECT, -1, "Favourite"}, {IN_L1, IN_R1, "Another list"}, {IN_TRIANGLE, -1, "Back"}};
        sl_feet(k, 5, v->warn ? T("Press again to leave the match") : "");
    }
    s_over = 0, U = was;
}
static int sl_who_screen(const SelView *v) {
    static float low;                                     /* how far the one with the open menu has come nearer, 0 to 1 */
    if (!oy_place(2)) return 0;
    static int faces;                                     /* (the drawings are read a few at a time) */
    for (const uint64_t t0 = rt_now_us(); faces < SEL_WHO; faces++) {
        if (rt_now_us() - t0 > 9000) { for (int i = 0; i < 2; i++) if (i != v->hidden) sl_ask(i, v, -1, -1, WW, WH, 0, .14f); for (int i = 0; i < SL_ALL; i++) U[i] = 0xFF000000u; return 2; }
        if (!s_sl_face[0][faces]) s_sl_face[0][faces] = panel_bust(faces, 0, CW - 2, CH - 2);
    }
    if (v->serial != s_sl_top_is) s_sl_top_is = v->serial, sl_who_top(v);
    const uint32_t turn = oy_turn();
    sl_rows(oy_rows, &turn, UI_H);
    low += ((v->menu ? 1.f : 0.f) - low) * .22f;
    for (int i = 0; i < 2; i++) {
        /* another fighter: he comes in as soon as he is there, the one before stays until then; other clothes are only put on */
        static struct { int chr, there; uint32_t came; } in[2] = {{-1}, {-1}};
        if (i == v->hidden) { in[i].chr = -1; continue; }
        const uint32_t t = now_ms();
        if (in[i].chr != v->chr[i]) in[i].came = in[i].chr < 0 ? t - 5000 : t, in[i].chr = v->chr[i], in[i].there = 0;
        const int got = sl_ask(i, v, -1, -1, WW, WH, 0, .14f);
        if (got && !in[i].there) in[i].there = 1, in[i].came = t;
        if (!s_sl_pic[i].have || (!in[i].there && t - in[i].came > 1500)) continue;
        const float u = in[i].there ? clamp01((float)(t - in[i].came) / 220) : 1, off = (1 - u) * (1 - u) * (1 - u) * (i ? 300.f : -300.f);
        const float k = 1 + (i == v->side ? low : 0) * .24f;
        sl_pic(s_sl_pic[i].px, WW, WH, WW / 2, WH, (i ? 1078 : 202) + off, 700 + (k - 1) * 640 - (i == v->side ? low : 0) * preview_low(i) * WH * k, k, i ? 640 : 0, 0, i ? UI_W : 640, 664);
    }
    sl_top();
    for (int i = 0; i < v->shown; i++) for (int s = 0; s < 2; s++) if (v->who[i] == v->chr[s] && sl_seen(v, s)) sl_glide(s, (float)(GX + i % SEL_COLS * (CW + CG)), (float)(GY + i / SEL_COLS * (CH + CG)), CW, CH, s, "");
    return 1;
}
static int sl_rows_at(const SelView *v, const int *r, int n, float y) {      /* which row, the preset's part being the powers' */
    if (sl_opened(v)) for (int i = 0; i < n; i++) if (r[i] == ROW_SKILL && y >= (float)(i + 1) * 42) { if (y < (float)(i + 1) * 42 + SL_SET) return i; y -= SL_SET; }
    return (int)floorf(y / 42);
}
static void sl_who_mouse(const SelView *v, float x, float y, int hit) {
    static int over = -1;
    int at = -1, r[SEL_ROWS];
    const int n = sl_menu_rows(v, r), x0 = v->side ? 910 : 34, k = sl_rows_at(v, r, n, y - (float)sl_menu_y(v, n) + 3);
    if (v->menu && !v->ready[v->side] && x >= (float)x0 && x < (float)x0 + 336 && k >= 0 && k < n) at = hit && r[k] != ROW_GO && x < (float)x0 + 160 && x > (float)x0 + 118 ? AT_LESS + r[k] : hit && r[k] != ROW_GO ? AT_MORE + r[k] : AT_ROW + r[k];
    else if (y >= 97 && y < 130 && x >= 446 && x < 836) at = AT_LIST + (int)((x - 446) / 130);
    else if (x >= GX && y >= GY) {
        const int a = (int)((x - GX) / (CW + CG)), b = (int)((y - GY) / (CH + CG));
        if (a < SEL_COLS && b * SEL_COLS + a < v->shown) at = b * SEL_COLS + a;
    }
    if (hit && at == AT_MORE + ROW_SKILL && sl_opened(v)) for (int i = 0; i < n; i++) if (r[i] == ROW_SKILL && y >= (float)(sl_menu_y(v, n) + i * 42 + 40)) at = AT_EDIT;
    if (hit && at == AT_LESS + ROW_SKILL && sl_opened(v)) for (int i = 0; i < n; i++) if (r[i] == ROW_SKILL && y >= (float)(sl_menu_y(v, n) + i * 42 + 40)) at = AT_EDIT;
    if (hit && at < 0 && y >= 666 && x > 500 && x < 900) at = AT_BACK;
    if (at >= 0 && (hit || at != over)) select_point(at, hit);
    over = at;
}
static void sl_mouse(float x, float y, int hit) {          /* (in the picture's own pixels) */
    SelView v;
    select_view(&v);
    if (v.phase == SEL_FIGHTER) sl_who_mouse(&v, x, y, hit);
    if (v.phase != SEL_MAP) return;
    static int over = -1;
    const int i = (int)floorf((x - (float)sl_row(&v)) / (TW + TG)), on = y >= TY - 4 && y < TY + TH + 4 && i >= 0 && i < v.stages ? i : -1;
    if (hit && y >= 478 && y < 554 && x >= 430 && x < 850) { if (x < 490) select_point((v.at + v.stages - 1) % v.stages, 0); else if (x > 790) select_point((v.at + 1) % v.stages, 0); else select_point(v.at, 1); }
    else if (on >= 0 && (hit || on != over)) select_point(on, hit);
    over = on;
}

/* ---- the VS: its two letters, the blow, the bolts */
typedef struct { float x, y; } V2;
enum { LK = 5, LP = 44, SLW = (126 + 2 * LP) * LK, SLH = (136 + 2 * LP) * LK };
static uint32_t *LT[2];
enum { VX = 640, VY = 268 };
static uint32_t over(uint32_t d, uint32_t c, float a) { a = clamp01(a); const float da = (d >> 24) / 255.f, o = a + da * (1 - a); if (o <= 0) return c & 0xFFFFFF; return mix(d, c, (uint32_t)(255 * a / o)) & 0xFFFFFF | (uint32_t)(o * 255 + .5f) << 24; }
/* in the style of the game's own FIGHT!, KO! and START!: fat, leaning, two flat colours, thick black and a thin white line */
static float side(V2 a, V2 b, float x, float y) { const float ex = b.x - a.x, ey = b.y - a.y; return ((y - a.y) * ex - (x - a.x) * ey) / sqrtf(ex * ex + ey * ey); }
static float quad(const V2 *p, float x, float y) { float d = 1e9f; for (int i = 0; i < 4; i++) { const V2 a = p[i], b = p[(i + 1) & 3]; const float ex = b.x - a.x, ey = b.y - a.y, q = ((y - a.y) * ex - (x - a.x) * ey) / sqrtf(ex * ex + ey * ey); if (q < d) d = q; } return d; }      /* (sharp corners, in the outline too) */
static float shape(int s, float x, float y) {
    if (!s) { static const V2 l[4] = {{-10, 6}, {28, 0}, {56, 116}, {40, 118}}, r[4] = {{84, -7}, {118, -12}, {55, 116}, {40, 118}}; return fmaxf(fminf(quad(l, x, y), side(r[1], r[2], x, y)), fminf(quad(r, x, y), side(l[3], l[0], x, y))); }      /* (neither leg goes past the other at the foot) */
    enum { N = 13, Q = 24 }; static const float k[N][3] = {{108, 50, 11}, {101, 24, 12}, {86, 8, 11}, {64, 2, 11}, {42, 9, 13}, {33, 28, 15.5f}, {46, 46, 17}, {66, 62, 17}, {71, 83, 15.5f}, {55, 99, 13}, {33, 100, 12.5f}, {17, 88, 13}, {8, 66, 14}};
    static float c[(N - 1) * Q + 1][3]; static int ok; if (!ok) { ok = 1; for (int i = 0; i < N - 1; i++) for (int j = 0; j <= Q; j++) for (int z = 0; z < 3; z++) { const float t = (float)j / Q, a = k[i ? i - 1 : 0][z], b = k[i][z], e = k[i + 1][z], g = k[i + 2 < N ? i + 2 : N - 1][z]; c[i * Q + j][z] = .5f * (2 * b + (e - a) * t + (2 * a - 5 * b + 4 * e - g) * t * t + (3 * b - a - 3 * e + g) * t * t * t); } }
    float d[3] = {-1e9f, -1e9f, -1e9f}; const int T = (N - 1) * Q; for (int i = 0; i <= T; i++) { const float a = x - c[i][0], b = y - c[i][1], q = c[i][2] - sqrtf(a * a + b * b); const int z = i < Q * 3 / 2 ? 0 : i > T - Q * 3 / 2 ? 2 : 1; if (q > d[z]) d[z] = q; }
    d[0] = fminf(d[0], (30 - y) * .96f - (x - 100) * .28f), d[2] = fminf(d[2], (y - 78) * .97f - (x - 12) * .24f);      /* its ends cut straight */
    return fmaxf(d[1], fmaxf(d[0], d[2]));
}
static void make_letter(int s) {
    if (LT[s] || !(LT[s] = malloc((size_t)SLW * SLH * 4))) return;
    for (int j = 0; j < SLH; j++) for (int i = 0; i < SLW; i++) {
        const float y = (float)j / LK - LP - 13, x = (float)i / LK - LP - 14 - (55 - y) * .13f, d = shape(s, x, y); uint32_t o = 0xFFFFFF;
        #define AA(e) clamp01((d + (e)) * LK * .8f + .5f)
        const float cut = 60 - (x - 55) * .07f; const uint32_t c = y < cut ? (s ? mix(RGB(226, 252, 255), RGB(92, 224, 255), (uint32_t)(255 * clamp01(y / cut))) : mix(RGB(255, 252, 196), RGB(255, 226, 40), (uint32_t)(255 * clamp01(y / cut)))) : (s ? mix(RGB(0, 158, 255), RGB(0, 122, 240), (uint32_t)(255 * clamp01((y - cut) / 55))) : mix(RGB(255, 150, 0), RGB(255, 108, 0), (uint32_t)(255 * clamp01((y - cut) / 55))));
        o = over(o, C_WHITE, AA(14)), o = over(o, RGB(8, 6, 10), AA(9.5f)), o = over(o, c, AA(0)); LT[s][j * SLW + i] = o; }
}
/* the comic's burst behind the blow */
typedef struct { const uint16_t *way, *far_; const float *out; float r, al; } SlStar;
static void star_rows(int y0, int y1, const void *a_) {
    static const uint32_t col[3] = {RGB(8, 6, 10), RGB(255, 196, 0), RGB(255, 250, 214)};
    const SlStar *s = a_;
    const uint16_t *way = s->way, *far_ = s->far_; const float *out = s->out, r = s->r, al = s->al;
    for (int y = (int)fmaxf((float)y0, VY - r); y < y1 && (float)y < VY + r; y++) for (int x = (int)fmaxf(0, VX - r * 1.3f); x < UI_W && (float)x < VX + r * 1.3f; x++) {
        const float l = (float)far_[y * UI_W + x] / 32, k = out[way[y * UI_W + x]];
        if (l > r * k + .5f) continue;
        const float in2 = (r - 26) * k - r * .10f - l + .5f, in1 = (r - 13) * k - l + .5f;
        if (in2 < 1) { if (in1 < 1) dot(x, y, col[0], (uint32_t)(255 * al * clamp01(r * k - l + .5f))); if (in1 > 0) dot(x, y, col[1], (uint32_t)(255 * al * clamp01(in1))); }
        if (in2 > 0) dot(x, y, col[2], (uint32_t)(255 * al * clamp01(in2)));
    }
}
static void pow_star(float r, float rot, float al) {
    enum { TURN = 4096 };
    static uint16_t *way, *far_;                          /* of each point from the middle: which way, how far (1/32) */
    static float out[TURN];
    if (!way) {
        way = malloc((size_t)SL_ALL * 2), far_ = malloc((size_t)SL_ALL * 2);
        if (!way || !far_) { free(way), free(far_), way = NULL; return; }
        for (int y = 0; y < UI_H; y++) for (int x = 0; x < UI_W; x++) { const float a = (float)(x - VX) / 1.3f, b = (float)(y - VY); way[y * UI_W + x] = (uint16_t)((int)((atan2f(b, a) + 3.1416f) * TURN / 6.2832f) & (TURN - 1)), far_[y * UI_W + x] = (uint16_t)(sqrtf(a * a + b * b) * 32); }
    }
    for (int i = 0; i < TURN; i++) { const float an = ((float)i * 6.2832f / TURN + rot) * 18 / 6.2832f, tri = fabsf(an - floorf(an) - .5f) * 2, tip = .82f + .18f * rnd((int)an % 18 + 40); out[i] = .56f + (tip - .56f) * (1 - tri); }
    sl_rows(star_rows, &(SlStar){way, far_, out, r, al}, UI_H);
}
/* k: its size (1: 110 high); sx: longer the way it flies; w: how white it is; tint: its colour alone (a trail) */
typedef struct { int s; float cx, cy, k, sx, rot, al, w; int tint; } SlLetter;
static void letter_rows(int y0, int y1, const void *a_) {
    const SlLetter *l_ = a_;
    const int s = l_->s, tint = l_->tint; const float cx = l_->cx, cy = l_->cy, k = l_->k, sx = l_->sx, rot = l_->rot, al = l_->al, w = l_->w;
    const float c = cosf(rot), r = sinf(rot), R = 118 * k * (sx > 1 ? sx : 1) * 1.25f, m = LK / k, white = clamp01(w) * 255;
    const uint32_t tc = s ? RGB(70, 170, 255) : RGB(255, 140, 20), *L = LT[s];
    const int32_t du = (int32_t)(c / sx * m * 65536), dv = (int32_t)(-r * m * 65536);
    if (!L) return;
    for (int y = (int)fmaxf((float)y0, cy - R); y < y1 && (float)y < cy + R; y++) {
        const int x0 = (int)fmaxf(0, cx - R);
        const float a = (float)x0 - cx, b = (float)y - cy;
        int32_t u = (int32_t)(((a * c + b * r) / sx * m + SLW / 2.f) * 65536), v = (int32_t)(((-a * r + b * c) * m + SLH / 2.f) * 65536);
        for (int x = x0; x < UI_W && (float)x < cx + R; x++, u += du, v += dv) {
            const int i = u >> 16, j = v >> 16;
            if (i < 0 || j < 0 || i >= SLW - 1 || j >= SLH - 1) continue;
            const uint32_t *q = L + j * SLW + i;
            if (tint) { if (q[0] >> 24) sum(x, y, tc, al * (float)(q[0] >> 24) / 255); continue; }
            if (!((q[0] | q[1] | q[SLW] | q[SLW + 1]) >> 24)) continue;
            const uint32_t fx = (uint32_t)u >> 8 & 255, fy = (uint32_t)v >> 8 & 255, p = (q[0] & q[1] & q[SLW] & q[SLW + 1]) >> 24 == 255 ? mix(mix(q[0], q[1], fx), mix(q[SLW], q[SLW + 1], fx), fy) : bil(L, SLW, SLH, (float)u / 65536 + .5f, (float)v / 65536 + .5f);
            if (p >> 24) dot(x, y, white > 0 ? mix(p, C_WHITE, (uint32_t)white) : p, (uint32_t)((float)(p >> 24) * al));
        }
    }
}
static void letter(int s, float cx, float cy, float k, float sx, float rot, float al, float w, int tint) { sl_rows(letter_rows, &(SlLetter){s, cx, cy, k, sx, rot, al, w, tint}, UI_H); }
/* every stroke of a picture goes into one map, the strongest kept, and the map becomes light at once */
static float ZM[UI_W * UI_H];
static int s_zm0 = UI_H, s_zm1;                           /* the rows with something in them */
static void seg(V2 a, V2 b, float w, float g) {
    if (w < 1.15f) w = 1.15f; const float R = w * 3.7f, top_ = fminf(a.y, b.y) - R, low_ = fmaxf(a.y, b.y) + R; if (top_ < (float)s_zm0) s_zm0 = top_ < 0 ? 0 : (int)top_; if (low_ + 1 > (float)s_zm1) s_zm1 = low_ + 1 > UI_H ? UI_H : (int)low_ + 1; const float ex = b.x - a.x, ey = b.y - a.y, l = ex * ex + ey * ey + .001f;
    const float lo = fminf(a.x, b.x) - R, hi = fmaxf(a.x, b.x) + R, half = fabsf(ey) > .1f ? R * sqrtf(l) / fabsf(ey) : 1e9f, R2 = R * R;
    for (int y = (int)fmaxf(0, top_); y < UI_H && (float)y <= low_; y++) {
        const float mid = half < 1e8f ? a.x + ((float)y - a.y) * ex / ey : 0;      /* (only where the stroke crosses this row) */
        const int x0 = (int)fmaxf(0, fmaxf(lo, mid - half)), x1 = (int)fminf(UI_W - 1, fminf(hi, mid + half));
        for (int x = x0; x <= x1; x++) {
            const float t = clamp01((((float)x - a.x) * ex + ((float)y - a.y) * ey) / l), qx = (float)x - a.x - ex * t, qy = (float)y - a.y - ey * t, q = qx * qx + qy * qy;
            if (q >= R2) continue;                         /* (further out it would not be seen: bolts_out) */
            const float d = sqrtf(q) / w, v = g * (d < 1 ? 1 : d < 2 ? 1 - .5f * (d - 1) : .5f * (9 - d) / 7 * (9 - d) / 7);
            if (v > ZM[y * UI_W + x]) ZM[y * UI_W + x] = v;
        }
    }
}
static void bolt(V2 a, V2 b, float w, float g, int seed, int deep) {
    enum { M = 16 }; V2 p[M + 1]; p[0] = a, p[M] = b; const float dx = b.x - a.x, dy = b.y - a.y;
    for (int st = M, z = 0; st > 1; st /= 2, z++) for (int i = 0; i < M; i += st) { const float k = (rnd(seed * 977 + i * 31 + st * 7) - .5f) * .62f / (float)(1 << z) * (z ? 1.25f : .8f); p[i + st / 2] = (V2){(p[i].x + p[i + st].x) / 2 - dy * k, (p[i].y + p[i + st].y) / 2 + dx * k}; }
    for (int i = 0; i < M; i++) { const float f = 1 - .6f * i / M; seg(p[i], p[i + 1], w * f, g); if (deep && rnd(seed * 53 + i * 17) < .13f) { const float an = atan2f(dy, dx) + (rnd(seed + i * 3) - .5f) * 1.9f, l = sqrtf(dx * dx + dy * dy) * (.18f + .28f * rnd(seed + i * 5)); bolt(p[i], (V2){p[i].x + cosf(an) * l, p[i].y + sinf(an) * l}, w * f * .55f, g * .8f, seed * 7 + i, deep - 1); } }
}
static void bolt_rows(int a, int b, const void *n) { (void)n; for (int y = a > s_zm0 ? a : s_zm0; y < b && y < s_zm1; y++) for (int x = 0; x < UI_W; x++) { float *v = ZM + y * UI_W + x; if (*v <= 0) continue; const uint32_t c = x < VX ? RGB(255, 176, 0) : RGB(0, 160, 255); dot(x, y, c, (uint32_t)(255 * clamp01((*v - .30f) * 9))), dot(x, y, C_WHITE, (uint32_t)(255 * clamp01((*v - .47f) * 9))), *v = 0; } }      /* (white inside, the edge in colour, nothing blurred) */
static void bolts_out(void) { sl_rows(bolt_rows, NULL, UI_H); s_zm0 = UI_H, s_zm1 = 0; }
static void ring(float cx, float cy, float r, float w, float g) {
    w *= .16f;
    for (int y = (int)fmaxf(0, cy - r - w); y < UI_H && (float)y < cy + r + w; y++) {
        const float b = ((float)y - cy) * 1.15f, far_ = (r + w) * (r + w) - b * b, in = r > w ? (r - w) * (r - w) - b * b : -1;
        if (far_ <= 0) continue;
        const int x0 = (int)(cx - sqrtf(far_)), x1 = (int)(cx + sqrtf(far_)) + 1, h0 = in > 0 ? (int)(cx - sqrtf(in)) + 1 : x1, h1 = in > 0 ? (int)(cx + sqrtf(in)) : x1;
        for (int x = x0 < 0 ? 0 : x0; x <= x1 && x < UI_W; x++) {
            if (x > h0 && x < h1) x = h1;                  /* (the hole) */
            const float a = (float)x - cx, d = w - fabsf(sqrtf(a * a + b * b) - r);
            if (d > 0) dot(x, y, C_WHITE, (uint32_t)(255 * clamp01(d) * clamp01(g)));
        }
    }
}
/* two powers that meet. What does not change is made once; the rest of a point is a turn of it */
static float *s_ray;                                     /* for each point: sine and cosine of its ray's place, how strong the ray is, how far from the middle line */
static uint32_t *s_ray_c;
static void ray_rows(int y0, int y1, const void *a) {
    const float t = *(const float *)a, c = cosf(t * 5), s = sinf(t * 5);
    for (int y = y0; y < y1; y++) {
        const float bend = 9 * sinf((float)y * .09f + t * 14) + 5 * sinf((float)y * .23f + 1 - t * 23);
        const float *q = s_ray + 4 * y * UI_W;
        for (int x = 0; x < UI_W; x++, q += 4) {
            const float ray = .5f + .5f * (q[0] * c + q[1] * s), z = fabsf(q[3] + bend);
            U[y * UI_W + x] = mix(s_ray_c[y * UI_W + x], q[3] < 0 ? RGB(255, 200, 80) : RGB(150, 220, 255), (uint32_t)(ray * ray * q[2]));
            if (z < 70) sum(x, y, C_WHITE, clamp01(1 - z / 12) + .45f * (1 - z / 70));
        }
    }
}
static void rays(float t) {
    if (!s_ray) {
        s_ray = malloc((size_t)SL_ALL * 16), s_ray_c = malloc((size_t)SL_ALL * 4);
        if (!s_ray || !s_ray_c) { free(s_ray), free(s_ray_c), s_ray = NULL; memset(U, 0, (size_t)SL_ALL * 4); return; }
        for (int y = 0; y < UI_H; y++) for (int x = 0; x < UI_W; x++) {
            const float d = (float)x - (640 + (330 - (float)y) * .24f), dx = (float)x - 640, dy = ((float)y - 300) * 1.2f, an = atan2f(dy, dx), u = clamp01(sqrtf(dx * dx + dy * dy) / 760), p = an * 26 + 2 * sinf(an * 7);
            float *q = s_ray + 4 * (y * UI_W + x);
            q[0] = sinf(p), q[1] = cosf(p), q[2] = 90 * (1 - u), q[3] = d;
            s_ray_c[y * UI_W + x] = d < 0 ? mix(RGB(255, 120, 20), RGB(70, 10, 14), (uint32_t)(u * 255)) : mix(RGB(40, 130, 255), RGB(6, 14, 66), (uint32_t)(u * 255));
        }
    }
    sl_rows(ray_rows, &t, UI_H);
    for (int i = 0; i < 90; i++) {
        const float x = rnd(i) * UI_W, y = rnd(i + 50) * 600, r = 3 + rnd(i + 7) * rnd(i + 3) * 14;
        const uint32_t k = x > 640 ? RGB(170, 220, 255) : RGB(255, 214, 130);
        for (int b = (int)(y - r); b <= (int)(y + r); b++) for (int a = (int)(x - r); a <= (int)(x + r); a++) { const float e = clamp01(1 - sqrtf(((float)a - x) * ((float)a - x) + ((float)b - y) * ((float)b - y)) / r); sum(a, b, k, e * e * .9f); }
    }
}
static const struct { uint8_t who; float k, in, down; } k_face[] = {
    {2, 1, 40, 0}, {11, 1, 10, -40}, {12, 1, 10, -25}, {13, 1, 45, -80}, {20, 1, 10, -45}, {22, .86f, 30, 20}, {27, .9f, 0, 20}, {28, .70f, 60, 30}, {32, 1, 60, -85}, {35, .88f, 20, 20}, {36, .78f, 70, 20}, {39, 1, 70, -10}, {40, .82f, 30, 50}, {41, .78f, 40, 30}};
static void head_rows(int y0, int y1, const void *a) {
    const float in = ((const float *)a)[0], z = ((const float *)a)[1];
    const float o = 520 * (1 - in);
    for (int i = 0; i < 2; i++) {
        const SlPic *p = &s_sl_pic[2 + i];
        if (!p->have) continue;
        float k = 1, in_ = 0, down = 0;                  /* (these are too big, too low or too near the edge as they come) */
        for (size_t q = 0; q < sizeof k_face / sizeof *k_face; q++) if (k_face[q].who == p->who) k = k_face[q].k, in_ = k_face[q].in, down = k_face[q].down;
        sl_pic(p->px, p->w, p->h, 550, 450, i ? 1068 - in_ + o : 212 + in_ - o, 286 + down, .92f * k * z, i ? 520 : 0, y0, i ? UI_W : 760, y1);
    }
    for (int y = y0 > 480 ? y0 : 480; y < y1; y++) { const uint32_t a = (uint32_t)(clamp01((float)(y - 480) / 180) * 170); for (int x = 0; x < UI_W; x++) U[y * UI_W + x] = mix(U[y * UI_W + x], RGB(6, 6, 20), a); }
}
static void heads(float in, float z) {
    sl_rows(head_rows, (const float[2]){in, z}, UI_H);
}
/* the picture shaken and nearer */
static void jolt_rows(int y0, int y1, const void *a) {
    const float dx = ((const float *)a)[0], dy = ((const float *)a)[1], z = ((const float *)a)[2];
    const int32_t st = (int32_t)(65536 / z);
    for (int y = y0; y < y1; y++) {
        int32_t u = (int32_t)(((-640) / z + 640 - dx) * 65536), v = (int32_t)((((float)y - 300) / z + 300 - dy) * 65536);
        v = v < 0 ? 0 : v > (UI_H - 2) * 65536 ? (UI_H - 2) * 65536 : v;
        const uint32_t *r = s_sl_base + (v >> 16) * UI_W, fy = (uint32_t)v >> 8 & 255;
        for (int x = 0; x < UI_W; x++, u += st) {
            const int32_t k = u < 0 ? 0 : u > (UI_W - 2) * 65536 ? (UI_W - 2) * 65536 : u;
            const uint32_t *q = r + (k >> 16), fx = (uint32_t)k >> 8 & 255;
            U[y * UI_W + x] = mix(mix(q[0], q[1], fx), mix(q[UI_W], q[UI_W + 1], fx), fy);
        }
    }
}
static void jolt(float dx, float dy, float z) {
    memcpy(s_sl_base, U, (size_t)SL_ALL * 4), s_sl_base_is = -1;
    sl_rows(jolt_rows, (const float[3]){dx, dy, z}, UI_H);
}
static void name_strip(const SelView *v, float load) {   /* who, who, and where; the seven balls light up as the fight loads */
    for (int s = 0; s < 2; s++) {
        const int x = s ? 806 : 22;
        sl_panel(x, 568, 452, 134), sl_side(x + 12, 580, 428, 62, 8, s), sl_who(s ? (float)x + 412 : (float)x + 40, 611, 17, s);
        text(s ? (float)x + 382 : (float)x + 70, 612, om_fighter(v->chr[s]), 38, C_WHITE, s ? RIGHT : LEFT, 300);
        box(x + 12, 650, 428, 40, 7, C_CELL, RGB(12, 18, 28), 255, 0, 0), text(s ? (float)x + 426 : (float)x + 26, 670, sl_name(v, s), 16, C_WHITE, s ? RIGHT : LEFT, 200);
    }
    sl_panel(484, 584, 312, 118), box(496, 596, 288, 46, 6, C_VALUE, C_VALUE, 255, 0, 0), text(640, 609, T("Stage"), 12, C_GOLD, MID, 0), text(640, 628, T(k_sl_stage[v->stage_won]), 18, C_WHITE, MID, 270), box(496, 648, 288, 42, 6, C_CELL, C_CELL, 255, 0, 0);
    for (int i = 0; i < 7; i++) {
        const float x = 640 + (float)(i - 3) * 38, w = clamp01(load * 7 - (float)i);
        disc(x, 669, 13, RGB(34, 44, 62), RGB(24, 32, 48), RGB(74, 92, 122), 1.4f);
        if (w > 0) ball(x, 669, 14 * (w < 1 ? .5f + .6f * w : 1));
    }
}
#define LSZ 2.05f                                        /* a letter is 110 x this high */
/* t: seconds since the flash that shows the faces; the V lands alone at T_V, the S drives into it at T_HIT and sends it to its place */
#define T_V .52f
#define T_HIT 1.12f
#define REST 106
static void sl_strip(const SelView *v, float load, float k, float off) {      /* k: with the letters, this large */
    const uint32_t is = 0x80000000u | (uint32_t)(k > 0) << 30 | (v->serial & 0xFFFFu) << 8 | (uint32_t)(load * 7 * 16);
    if (s_sl_top_is == is) return;
    uint32_t *const was = U;
    s_sl_top_is = is, U = s_sl_top, s_over = 1;
    memset(U, 0, (size_t)SL_ALL * 4);
    if (k > 0) letter(1, VX + off, VY + 12, k, 1, 0, 1, 0, 0), letter(0, VX - off, VY - 4, k, 1, 0, 1, 0, 0);
    name_strip(v, load), sl_around();
    s_over = 0, U = was;
}
static void dark_rows(int y0, int y1, const void *a) { const uint32_t k = (uint32_t)*(const float *)a; for (int i = y0 * UI_W; i < y1 * UI_W; i++) U[i] = mix(U[i], RGB(4, 4, 16), k); }
static void vs_at(const SelView *w_, float t, float load) {
    const float h = t - T_HIT, in = clamp01(t / .28f), e = 1 - (1 - in) * (1 - in) * (1 - in); const int tick = (int)(t * 20);
    rays(t), heads(e, 1 + fminf(t, 8) * .03f + (h > 0 ? .05f * expf(-h * 7) : 0));
    if (h < 0) { const float dk = clamp01((t - .2f) / .3f) * 110; sl_rows(dark_rows, &dk, UI_H); }      /* darker before the blow */
    const float hit = h > 0 ? expf(-h * 5) : 0;
    const float g = t - T_V;                               /* since the V is there */
    float va = 0, vk = LSZ, vr = 0, vy = VY - 4, vx = 0, sa = 0, sk = LSZ, ss = 1, sr = 0, so = REST, sy = VY + 12;
    if (g < 0) { const float u = clamp01((t - .22f) / (T_V - .22f)), a = u * u * u; va = clamp01(u * 3), vk = LSZ * (4.2f - 3.2f * a), vr = -.55f * (1 - a), vy = VY - 4 - 150 * (1 - a); }
    else {                                                 /* it stands, and gives a little as it does */
        va = 1, vk = LSZ * (1 + .20f * expf(-g * 11) * cosf(g * 34)), vr = .05f * expf(-g * 8) * sinf(g * 40), vy = VY - 4 + 16 * expf(-g * 12) * cosf(g * 38);
        if (h > -.16f && h < 0) vr -= .07f * (h + .16f) / .16f;       /* (it turns to what comes) */
    }
    if (h < 0) { const float u = clamp01((h + .30f) / .30f), a = u * u * u; sa = u > 0, so = 2 * REST - 26 + 900 * (1 - a), ss = 1 + .55f * u * (u < .97f), sr = .34f * (1 - a), sk = LSZ * (1.5f - .5f * a), sy = VY + 12 - 60 * (1 - a); }
    else {
        const float p = expf(-h * 20), wob = 11 * expf(-h * 8) * sinf(h * 46);
        sa = 1, so = REST + (REST - 26) * p + wob, vx = REST * (1 - p) + wob, sk = LSZ * (1 + .22f * expf(-h * 9)), vk = LSZ * (1 + .12f * expf(-h * 9));
        sr = -.15f * expf(-h * 7) * cosf(h * 26), vr = -.24f * expf(-h * 7) * cosf(h * 24); if (h < .05f) ss = .82f;
    }
    if (g > 0 && g < .5f) {                                /* what the V sends up as it lands */
        if (g < .26f) pow_star(235 * (g < .04f ? .7f + 7.5f * g : 1 - .3f * clamp01((g - .04f) / .2f)), .12f * tick, clamp01((.26f - g) * 12));
        ring(VX, VY, 40 + 1000 * g, 18 + 50 * g, .9f * clamp01(1 - g * 2.2f));
        for (int i = 0; i < 46; i++) { const float life = .22f + .26f * rnd(i + 60); if (g > life) continue; const float an = rnd(i + 20) * 6.2832f, w = 700 + 900 * rnd(i + 40), d = (1 - expf(-g * 4)) / 4, e_ = (1 - expf(-fmaxf(g - .03f, 0) * 4)) / 4; seg((V2){VX + cosf(an) * w * d, VY + sinf(an) * w * d * .8f}, (V2){VX + cosf(an) * w * e_, VY + sinf(an) * w * e_ * .8f}, 1.4f + 1.4f * rnd(i), 1 - g / life); }
        bolts_out();
    }
    if (h > 0) { if (h < .42f) pow_star(410 * (h < .05f ? .7f + 6 * h : 1 - .25f * clamp01((h - .05f) / .3f)), .12f * tick, clamp01((.42f - h) * 9)); ring(VX, VY, 60 + 1500 * h, 26 + 90 * h, 1.1f * clamp01(1 - h * 1.6f)), ring(VX, VY, 20 + 900 * h, 12 + 40 * h, .8f * clamp01(1 - h * 1.5f));
        const int big = h < .5f ? 14 : 5;                  /* the great bolts, behind the letters */
        for (int i = 0; i < big; i++) { if (h > .5f && rnd(tick * 13 + i) < .45f) continue; const float an = (i + rnd(tick * 7 + i)) * 6.2832f / big, l = h < .5f ? 520 + 420 * rnd(tick + i * 9) : 250 + 190 * rnd(tick + i * 9); bolt((V2){VX, VY}, (V2){VX + cosf(an) * l, VY + sinf(an) * l * .72f}, h < .5f ? 3.6f - 4 * h : 1.8f, h < .5f ? 1 - .4f * h : .8f, tick * 101 + i, 2); }
        if (h >= .4f) bolt((V2){VX + 60, VY - 262}, (V2){VX - 60, VY + 262}, 3, 1, tick * 17 + 5, 2);      /* after the blow the bolt between them is behind the letters */
        bolts_out(); }
    if (g < 0 && va > 0) for (int n = 2; n > 0; n--) letter(0, VX - vx, vy - n * 34, vk * (1 + .16f * n), 1, vr, .22f * va, 0, 1);
    if (h > -.30f && h < 0) for (int n = 4; n > 0; n--) letter(1, VX + so + n * 58, sy - n * 4, sk, ss * 1.12f, sr, .22f, 0, 1);
    const int quiet = h > .62f;                            /* (the letters are still: they lie in the picture on top) */
    if (quiet) sl_strip(w_, load, LSZ, REST), sl_top();
    else {
        if (sa > 0) letter(1, VX + so, sy, sk, ss, sr, 1, h > 0 ? expf(-h * 14) : 0, 0);
        if (va > 0) letter(0, VX - vx, vy, vk, 1, vr, va, fmaxf(g > 0 ? expf(-g * 13) : 0, h > 0 ? .8f * expf(-h * 14) : 0), 0);
    }
    if (h > -.30f && h < 0) for (int i = 0; i < 5; i++) bolt((V2){VX + so + (rnd(tick + i) - .5f) * 160, sy + (rnd(tick + i * 3) - .5f) * 260}, (V2){VX + 60 + 60 * rnd(i), VY + (rnd(tick * 3 + i) - .5f) * 260}, 1.8f, .9f, tick * 31 + i, 1);
    if (h > 0) {                                           /* before them: the bolt between the two, those that run over them, and the sparks */
        if (h < .4f) bolt((V2){VX + 34, VY - 190}, (V2){VX - 34, VY + 190}, 3.4f - 4 * h, 1 - h, tick * 17 + 5, 2);
        for (int i = 0; i < 4; i++) { if (rnd(tick * 5 + i) < .35f) continue; const float s = i & 1 ? 1.f : -1.f; bolt((V2){VX + s * (30 + 60 * rnd(tick + i)), VY - 150 + 300 * rnd(tick * 3 + i)}, (V2){VX + s * (150 + 90 * rnd(tick * 9 + i)), VY - 160 + 320 * rnd(tick * 11 + i)}, 1.5f, .85f, tick * 41 + i, 1); }
        for (int i = 0; i < 110; i++) { const float life = .35f + .75f * rnd(i + 900); if (h > life) continue; const float an = rnd(i + 300) * 6.2832f, v = 520 + 1100 * rnd(i + 500) * rnd(i + 700), dr = (1 - expf(-h * 3)) / 3, dr2 = (1 - expf(-fmaxf(h - .03f, 0) * 3)) / 3; const V2 a = {VX + cosf(an) * v * dr, VY + sinf(an) * v * dr + 420 * h * h}, b = {VX + cosf(an) * v * dr2, VY + sinf(an) * v * dr2 + 420 * (h - .03f) * (h - .03f)}; seg(a, b, 1.2f + 1.5f * rnd(i), 1 - h / life); }
        bolts_out();
        if (h < .45f) { const float a = 26 * expf(-h * 9); jolt(a * sinf(h * 95), a * cosf(h * 118), 1 + .05f * expf(-h * 10)); }
    } else {
        bolts_out();
        if (g > 0 && g < .3f) { const float a = 13 * expf(-g * 11); jolt(a * .4f * sinf(g * 90), a * cosf(g * 105), 1 + .025f * expf(-g * 10)); }
    }
    if (!quiet) sl_strip(w_, load, 0, 0), sl_top();
}

/* each of them comes in, before the two are seen together */
typedef struct { const SlPic *p; float x, k; } SlOne;
static void pic_rows(int y0, int y1, const void *a) { const SlOne *o = a; sl_pic(o->p->px, o->p->w, o->p->h, 550, 200, o->x, 330, o->k, 0, y0, UI_W, y1); }
static void enter_rows(int y0, int y1, const void *a) {
    const float f = *(const float *)a;
    const int s = f >= 30;
    for (int y = y0; y < y1; y++) {
        const float q = sinf((float)y * .19f + sinf((float)y * .05f) * 3), a0 = ((float)y * .35f + f * 34) * .021f, d = (s ? -.9f : .9f) * .021f, cd = cosf(d), sd = sinf(d);
        const uint32_t p = (uint32_t)(fabsf((float)y - 360) / 360 * 255), c = s ? mix(RGB(30, 110, 240), RGB(4, 10, 50), p) : mix(RGB(255, 116, 20), RGB(60, 8, 12), p);
        float si = sinf(a0), co = cosf(a0);
        for (int x = 0; x < UI_W; x++) {
            const float st = .5f + .5f * si * q, n = si * cd + co * sd;
            U[y * UI_W + x] = mix(c, s ? RGB(170, 226, 255) : RGB(255, 220, 120), (uint32_t)(st * st * 90));
            co = co * cd - si * sd, si = n;
        }
    }
}
static void sl_enter(const SelView *v, float f) {         /* f: 0 to 60, 30 for each */
    const int s = f >= 30;
    const float u = fmodf(f, 30) / 30, e = 1 - (1 - u) * (1 - u) * (1 - u), k = 1.42f + .1f * u, cx = s ? 1500 - 640 * e - 40 * u : -220 + 640 * e + 40 * u;
    sl_rows(enter_rows, &f, UI_H);
    const SlPic *p = &s_sl_pic[4 + s];
    if (p->have) sl_rows(pic_rows, &(SlOne){p, cx, k}, UI_H);
    box(0, 0, UI_W, 74, 0, RGB(6, 8, 14), RGB(6, 8, 14), 255, 0, 0), box(0, 646, UI_W, 74, 0, RGB(6, 8, 14), RGB(6, 8, 14), 255, 0, 0);
    const int nx = (int)(s ? 60 - 500 * (1 - e) : 760 + 560 * (1 - e));
    sl_panel(nx, 480, 460, 134), sl_side(nx + 12, 492, 436, 62, 8, s), text((float)nx + 230, 524, om_fighter(v->chr[s]), 38, C_WHITE, MID, 400), text((float)nx + 230, 584, sl_name(v, s), 18, C_GOLD, MID, 400);
}
#define SL_ENTER 2.f                                     /* seconds: the two come in */
#define SL_WHOLE 5.7f                                    /* the least it is seen */
static int sl_vs(const SelView *v) {                      /* 0: still the stage's screen */
    static uint32_t since, from, out;
    const uint32_t t = now_ms();
    static float heard; static int balls;    /* what is heard, when it is seen */
    if (since != v->since) since = v->since, from = out = 0, heard = -1, balls = 0;
    sl_ask_vs(v), make_letter(0), make_letter(1);
    if (!from) {
        int all = 1;
        for (int i = 2; i < 6; i++) all &= s_sl_pic[i].have > 0 && s_sl_pic[i].who == v->chr[i & 1];
        if (!all && t - since < 2500) return 0;
        from = t | 1;
    }
    const float at = t < from ? 0 : (float)(t - from) / 1000, load = v->loaded ? 1 : fminf(at / SL_WHOLE, .86f);
#define CUE(x) (heard < (x) && at >= (x))
    if (CUE(0)) sfx_play(SFX_ENTER);
    if (CUE(SL_ENTER / 2)) sfx_play(SFX_ENTER);
    if (CUE(SL_ENTER + T_V)) sfx_play(SFX_STAND);
    if (CUE(SL_ENTER + T_HIT - .34f)) sfx_play(SFX_CHARGE);
    if (CUE(SL_ENTER + T_HIT)) sfx_play(SFX_CLASH);
#undef CUE
    heard = at;
    static uint32_t rang;                                 /* (one at a time, when the rest come together) */
    if (balls < (int)(load * 7 + .001f) && (at < SL_ENTER + T_HIT + .3f || t - rang > 105)) { rang = t; if (at > SL_ENTER + T_HIT + .3f) sfx_play(SFX_TICK); balls++; }
    float white = 0;
    if (at < SL_ENTER) {
        const float f = at * 30, u = fmodf(f, 30) / 30;
        sl_enter(v, f), white = u < .12f ? 1 - u / .12f : f >= 57 ? (f - 56) / 3 : 0;
    } else {
        const float q = at - SL_ENTER, h = q - T_HIT;
        vs_at(v, q, load), white = q < .16f ? 1 - q / .16f : h >= 0 && h < .16f ? .8f * (1 - h / .16f) : q >= T_V && q < T_V + .1f ? .35f * (1 - (q - T_V) / .1f) : 0;
    }
    if (white > 0) for (int i = 0; i < SL_ALL; i++) U[i] = mix(U[i], C_WHITE, (uint32_t)(clamp01(white) * 255));
    if (at >= SL_WHOLE && v->loaded && !out) out = t | 1, sfx_play(SFX_GO);
    if (out) {                                            /* the fight is seen through it */
        const uint32_t a = t - out < 350 ? 255 - (t - out) * 255 / 350 : 0;
        for (int i = 0; i < SL_ALL; i++) U[i] = (U[i] & 0xFFFFFFu) | a << 24;
        if (!a) select_shown();
    }
    return 1;
}
static int sl_tick(void) {                               /* 1: a new picture, -1: the one there is stays, 0: nothing of this */
    static uint32_t at, spent, frames;
    static int was;
    SelView v;
    select_view(&v);
    if (!v.phase) { was = 0; return 0; }
    const uint32_t t = now_ms();
    if (was && t - at < 15) return -1;
    at = t;
    if (!was) disc_ready();
    was = 1;
    if (!sl_ready()) return 0;
    const uint64_t t0 = rt_now_us();
    static int phase;
    if (phase != v.phase) phase = v.phase, s_sl_top_is = v.serial - 1;
    if (v.phase == SEL_FIGHTER) {
        static uint32_t open;                             /* it comes out of the dark */
        const int is = sl_who_screen(&v);
        if (!is) return 0;
        if (is == 2 || open - v.since > 60000u) open = t;
        static uint32_t told;                             /* (heard once: it may start over while the pictures come) */
        if (told != v.since) told = v.since, sfx_play(SFX_SCREEN), sfx_play(SFX_CHARGE), rt_log("select: the fighters' screen there after %u ms", t - v.since);
        if (t - open < 220) { const uint32_t a = 255 - (t - open) * 255 / 220; for (int i = 0; i < SL_ALL; i++) U[i] = mix(U[i], 0, a); }
    } else if (v.phase == SEL_MAP || !sl_vs(&v)) {
        if (v.phase != SEL_MAP) v.chosen = 1;
        sl_map(&v);
        if (v.phase == SEL_MAP && t - v.since < 220) { const uint32_t a = 255 - (t - v.since) * 255 / 220; for (int i = 0; i < SL_ALL; i++) U[i] = mix(U[i], 0, a); }
    }
    spent += (uint32_t)(rt_now_us() - t0);
    if (++frames == 60) rt_log("select: phase %d, %u us a picture", v.phase, spent / 60), spent = frames = 0;
    return 1;
}
