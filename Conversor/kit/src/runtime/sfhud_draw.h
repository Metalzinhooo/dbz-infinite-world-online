/* The "New" fight bars (sfhud.h), drawn into the port's picture over the game. (only ui.c includes it)
   Laid out as today's fighting games lay theirs (a face at each corner, the health draining towards the middle, the time
   between them), in the colours of the port's own menus: orange for the first player and blue for the second, on
   their dark blue. */
Img *panel_bust(int id, int red, int w, int h);                      /* thor/panel.c */
typedef struct { int chr; Img *img; } SfFace;              /* the game's own picture of him */
static SfFace s_sf_face[2];
static float s_sf_trail[2], s_sf_last_hp[2];
static uint32_t s_sf_hit[2];
static int s_sf_side;                 /* 1: everything mirrored, the second player's */

/* over what is there, the picture's own transparency kept (most of it is see-through) */
static void sf_px(int x, int y, uint32_t c, float a) {
    if (x < 0 || y < 0 || x >= UI_W || y >= UI_H || a <= 0.004f) return;
    uint32_t *p = &U[y * UI_W + x], d = *p;
    const float sa = a > 1 ? 1 : a, da = (float)(d >> 24) / 255, oa = sa + da * (1 - sa);
    uint32_t o = (uint32_t)(oa * 255 + .5f) << 24;
    for (int k = 0; k < 24; k += 8) {
        const float v = ((float)(c >> k & 255) * sa + (float)(d >> k & 255) * da * (1 - sa)) / oa;
        o |= (uint32_t)(v + .5f) << k;
    }
    *p = o;
}
static uint32_t sf_mix(uint32_t a, uint32_t b, float k) {
    uint32_t o = 0xFF000000u;
    k = clamp01(k);
    for (int s = 0; s < 24; s += 8) o |= (uint32_t)((float)(a >> s & 255) * (1 - k) + (float)(b >> s & 255) * k + .5f) << s;
    return o;
}
/* a shape of straight sides, smooth edges, one colour to another down it */
static void sf_poly(const float (*p)[2], int n, uint32_t top, uint32_t low, float alpha) {
    static float cov[UI_W + 2];
    float y0 = 1e9f, y1 = -1e9f;
    for (int i = 0; i < n; i++) y0 = fminf(y0, p[i][1]), y1 = fmaxf(y1, p[i][1]);
    for (int y = (int)floorf(y0); y < (int)ceilf(y1); y++) {
        int lo = UI_W, hi = 0;
        memset(cov, 0, sizeof cov);
        for (int s = 0; s < 4; s++) {
            const float sy = (float)y + ((float)s + .5f) / 4;
            float xs[24];
            int m = 0;
            for (int i = 0, j = n - 1; i < n; j = i++)
                if ((p[i][1] > sy) != (p[j][1] > sy) && m < 24) xs[m++] = p[i][0] + (sy - p[i][1]) * (p[j][0] - p[i][0]) / (p[j][1] - p[i][1]);
            for (int i = 1; i < m; i++)
                for (int j = i; j && xs[j] < xs[j - 1]; j--) { const float t = xs[j]; xs[j] = xs[j - 1], xs[j - 1] = t; }
            for (int i = 0; i + 1 < m; i += 2) {
                float l = xs[i], r = xs[i + 1];
                if (s_sf_side) { const float t = l; l = (float)UI_W - r, r = (float)UI_W - t; }
                l = fmaxf(l, 0), r = fminf(r, (float)UI_W);
                for (int x = (int)l; x < (int)ceilf(r); x++) {
                    cov[x] += .25f * clamp01(fminf(r, (float)(x + 1)) - fmaxf(l, (float)x));
                    if (x < lo) lo = x;
                    if (x + 1 > hi) hi = x + 1;
                }
            }
        }
        const uint32_t c = sf_mix(top, low, ((float)y + .5f - y0) / fmaxf(1, y1 - y0));
        for (int x = lo; x < hi; x++) sf_px(x, y, c, cov[x] * alpha);
    }
}
/* a slanted piece: x0..x1 at its foot, y..y+h, its top moved right by lean */
static void sf_slant(float x0, float x1, float y, float h, float lean, uint32_t top, uint32_t low, float a) {
    if (x1 - x0 < .2f) return;
    const float p[4][2] = {{x0 + lean, y}, {x1 + lean, y}, {x1, y + h}, {x0, y + h}};
    sf_poly(p, 4, top, low, a);
}
/* x and at as on the first player's side; mirrored for the second, the letters not */
#include "sffont.h"
static void sf_word(float x, float y, const char *s, int size, uint32_t c, int at, int max) {
    if (s_sf_side) x = (float)UI_W - x, at = at == LEFT ? RIGHT : at == RIGHT ? LEFT : MID;
    text(x, y, s, size, c, at, max);
}

/* ---- the pieces. x as on the first player's side; the second's is the same mirrored, his letters not. Everything leans
   the same way: a plate of steel with his drawing at its end, the health along it, the ki standing under that */
#define SF_LEAN .33f                                      /* how far a side goes over for each step down */
/* one of the game's coloured bars: ink round it, three flat tones as its drawings are painted; x0 to x1 at its foot */
static void sf_ink(float x0, float x1, float y, float h) { sf_slant(x0 - 2.2f - 2 * SF_LEAN, x1 + 2.2f - 2 * SF_LEAN, y - 2, h + 4, (h + 4) * SF_LEAN, RGB(12, 14, 20), RGB(12, 14, 20), 1); }
static void sf_part(float x0, float x1, float y, float h, float from, float to, uint32_t c, float a) {      /* from and to: parts of its height */
    const float in = SF_LEAN * h * (1 - to);
    sf_slant(x0 + in, x1 + in, y + h * from, h * (to - from), SF_LEAN * h * (to - from), c, c, a);
}
static void sf_paint(float x0, float x1, float y, float h, uint32_t light, uint32_t mid, uint32_t deep) {
    if (x1 - x0 < .3f) return;
    sf_part(x0, x1, y, h, 0, .24f, light, 1), sf_part(x0, x1, y, h, .24f, .66f, mid, 1), sf_part(x0, x1, y, h, .66f, 1, deep, 1);
}
static void sf_line(float ax, float ay, float bx, float by, float w, uint32_t c, float a) {
    const float dx = bx - ax, dy = by - ay, l = sqrtf(dx * dx + dy * dy), nx = -dy / l * w / 2, ny = dx / l * w / 2, ex = dx / l * w / 2, ey = dy / l * w / 2;
    const float p[4][2] = {{ax + nx - ex, ay + ny - ey}, {bx + nx + ex, by + ny + ey}, {bx - nx + ex, by - ny + ey}, {ax - nx - ex, ay - ny - ey}};
    sf_poly(p, 4, c, c, a);
}
static void sf_round(const float (*p)[2], int n, float w, uint32_t c, float a) { for (int i = 0; i < n; i++) sf_line(p[i][0], p[i][1], p[(i + 1) % n][0], p[(i + 1) % n][1], w, c, a); }
/* the game's steel: pale above, blue below, ink round it and a light just inside the ink */
static void sf_steel(const float (*p)[2], const float (*in)[2], int n) {
    sf_poly(p, n, RGB(206, 218, 234), RGB(62, 104, 150), .86f);
    sf_round(in, n, 1.6f, C_WHITE, .55f);
    sf_round(p, n, 3, RGB(26, 30, 42), 1);
}
enum { SF_H0 = 146, SF_H1 = 584, SF_TALL = 116 };                        /* where the health begins and ends */
static const float k_sf_win[5][2] = {{42, 12}, {146, 12}, {121, 87}, {15, 87}, {15, 52}};       /* his window */

/* the bars' own letters, from the right end on the first player's side */
static void sf_say(float x, float y, const char *s, float h, uint32_t top, uint32_t mid, uint32_t low, float ink, int max) {
    if (!sff_text(s_sf_side ? (float)UI_W - x : x, y, s, h, top, mid, low, ink, s_sf_side ? LEFT : RIGHT, (float)max)) sf_word(x, y + h / 2, s, (int)(h * 1.2f), mid, RIGHT, max);
}
static void sf_portrait(int side) {
    const Img *m = s_sf_face[side].img;
    const uint32_t up = side ? RGB(92, 170, 255) : RGB(255, 176, 72), low = side ? RGB(14, 40, 120) : RGB(170, 40, 10);
    sf_poly(k_sf_win, 5, up, low, 1);
    for (int y = 12; m && y < 87; y++) for (int x = 12; x < 148; x++) {
        const int i = x - 12, j = y - 12;
        if (i >= m->w || j >= m->h) continue;
        const float r = 146 - (float)(y - 12) / 3, l = y < 52 ? 42 - (float)(y - 12) * .675f : 15, k = clamp01((float)x + 1 - l) * clamp01(r - (float)x);
        const uint32_t c = m->px[j * m->w + (side ? m->w - 1 - i : i)];
        if (k > 0) sf_px(side ? UI_W - 1 - x : x, y, c, k * (float)(c >> 24) / 255);
    }
    sf_round(k_sf_win, 5, 3, RGB(26, 30, 42), 1);
}

enum { SF_STEP = 35 };
static int sf_big(const SfSide *p) { return p->big < 1 ? 1 : p->big > 7 ? 7 : p->big; }
static void sf_fixed(const SfHud *h, int side) {           /* what stays as it is through a fight */
    const SfSide *p = &h->s[side];
    char t[48];
    s_sf_side = side;
    const float e = 141 + SF_STEP * (float)sf_big(p) + 3;        /* it goes down round the tall blocks, as the game's does */
    const float out[10][2] = {{38, 7}, {606, 7}, {594, 45}, {408, 45}, {398, 75}, {e + 13, 75}, {e, 92}, {10, 92}, {10, 50}, {24, 28}},
        in[10][2] = {{39, 9.5f}, {602.6f, 9.5f}, {592, 42.5f}, {406, 42.5f}, {396, 72.5f}, {e + 11.5f, 72.5f}, {e - 1.5f, 89.5f}, {12.5f, 89.5f}, {12.5f, 51}, {26, 29.4f}};
    sf_steel(out, in, 10);
    /* who plays */
    if (h->name[side][0] && strcmp(h->name[side], "PLAYER")) snprintf(t, sizeof t, "%s", h->name[side]);
    else snprintf(t, sizeof t, tr("Player %d"), side + 1);
    sf_say(591, 51, t, 15, C_WHITE, side ? RGB(150, 210, 255) : RGB(255, 206, 140), side ? RGB(70, 150, 255) : RGB(255, 134, 40), 2.3f, 178);
    sf_portrait(side);
}
/* health in layers, as the game has it: each 1000 a bar of its own colour over the next one's, small lights for how many
   there are. Light, middle and deep of each, from the last bar up */
static const uint32_t k_sf_bar[7][3] = {{RGB(255, 200, 120), RGB(255, 128, 0), RGB(196, 72, 0)}, {RGB(255, 252, 170), RGB(250, 226, 0), RGB(206, 150, 0)}, {RGB(178, 255, 150), RGB(34, 226, 44), RGB(0, 154, 40)},
    {RGB(140, 226, 255), RGB(0, 164, 236), RGB(0, 96, 176)}, {RGB(200, 244, 255), RGB(84, 206, 244), RGB(30, 142, 196)}, {RGB(232, 255, 250), RGB(164, 232, 224), RGB(96, 172, 172)}, {RGB(255, 255, 255), RGB(230, 236, 240), RGB(164, 176, 190)}};
typedef struct { int top, max; float in, was; } SfBars;    /* top: the bar being emptied, 0 none; in: what is left of it; was: of what he had a moment ago */
static SfBars sf_bars(const SfSide *p, float trail) {
    SfBars b;
    const float hp = p->hp < 0 ? 0 : p->hp > 7000 ? 7000 : p->hp, one = p->max > 1 && p->max < 1000 ? p->max : 1000;
    b.top = (int)ceilf(hp / one), b.max = (int)ceilf(p->max / one);
    if (b.max > 7) b.max = 7;
    if (b.top > 7) b.top = 7;
    b.in = b.top ? clamp01(hp / one - (float)(b.top - 1)) : 0, b.was = clamp01(trail / one - (float)(b.top ? b.top - 1 : 0));
    return b;
}
static int sf_low(const SfSide *p) { return p->hp <= (p->max > 1000 ? 1000 : p->max * .25f); }
static void sf_side(const SfHud *h, int side) {
    const SfSide *p = &h->s[side];
    s_sf_side = side;
    /* health: what is left stays by the middle */
    const SfBars b = sf_bars(p, s_sf_trail[side]);
    const float W = SF_H1 - SF_H0, y = 13, H = 20, left = SF_H1 - W * b.in, was = SF_H1 - W * b.was;
    sf_ink(SF_H0, SF_H1, y, H);
    if (b.top > 1) sf_paint(SF_H0, SF_H1, y, H, k_sf_bar[b.top - 2][0], k_sf_bar[b.top - 2][1], k_sf_bar[b.top - 2][2]);
    else sf_slant(SF_H0, SF_H1, y, H, H * SF_LEAN, RGB(74, 10, 22), RGB(40, 6, 16), 1);
    sf_paint(was, left, y, H, C_WHITE, RGB(255, 226, 214), RGB(255, 140, 120));
    if (b.top) {
        sf_paint(left, SF_H1, y, H, k_sf_bar[b.top - 1][0], k_sf_bar[b.top - 1][1], k_sf_bar[b.top - 1][2]);
        if (b.in < .995f) sf_slant(left - 1, left + 1, y, H, H * SF_LEAN, RGB(12, 14, 20), RGB(12, 14, 20), .8f);
    }
    for (int i = 0; i < 7; i++) {                       /* the first by the middle: they go out towards his picture */
        const float x1 = 484 - 10.5f * (float)i, x0 = x1 - 7.5f;
        if (i >= b.max && i >= b.top) continue;
        sf_slant(x0 - 1.7f, x1 + 1.7f, 35.3f, 8.4f, 8.4f * SF_LEAN, RGB(12, 14, 20), RGB(12, 14, 20), 1);
        if (i < b.top) sf_slant(x0, x1, 36.8f, 5.4f, 5.4f * SF_LEAN, RGB(190, 255, 160), RGB(20, 214, 40), 1);
        else sf_slant(x0, x1, 36.8f, 5.4f, 5.4f * SF_LEAN, RGB(60, 74, 66), RGB(40, 52, 48), 1);
    }
    /* ki: the game's seven blocks of 1000, those of his level tall and the others two thirds of that; the one being filled
       rises from its foot */
    const int big = sf_big(p), full = p->ki >= 6999.5f, shown = !full ? 7 : big > 4 ? 4 : big;
    for (int i = 0; i < shown; i++) {
        const float Y = 46, K = i < big ? 39 : 24, a = 139 + SF_STEP * (float)i + (39 - K) * SF_LEAN, b = a + 25, q = clamp01((p->ki - (float)i * 1000) / 1000);
        sf_ink(a, b, Y, K);
        sf_slant(a, b, Y, K, K * SF_LEAN, RGB(24, 26, 34), RGB(40, 44, 56), 1);
        if (q >= .999f) {
            sf_paint(a, b, Y, K, RGB(255, 252, 150), RGB(255, 226, 0), RGB(244, 156, 0));
            sf_slant(a + 3, a + 6.5f, Y + 3, K - 6, (K - 6) * SF_LEAN, C_WHITE, C_WHITE, .7f);
        } else if (q > .02f) sf_part(a, b, Y, K, 1 - q, 1, RGB(255, 132, 0), 1), sf_part(a, b, Y, K, 1 - q, fminf(1, 1 - q + .1f), RGB(255, 206, 120), 1);
    }
    if (full) {                                         /* the game writes MAX! in their place too */
        const float K = big > 4 ? 39 : 24, a = 139 + SF_STEP * (float)shown + (39 - K) * SF_LEAN, b = 139 + SF_STEP * 6 + 25 + (39 - K) * SF_LEAN, x = (a + b + K * SF_LEAN) / 2;
        sf_ink(a, b, 46, K);
        sf_paint(a, b, 46, K, RGB(255, 200, 90), RGB(255, 140, 0), RGB(226, 74, 0));
        sff_text(s_sf_side ? (float)UI_W - x : x, 46 + K / 2 - 8.5f, "MAX!", 17, C_WHITE, RGB(255, 250, 200), RGB(255, 230, 90), 2.6f, MID, b - a - 6);
    }
    /* stamina: a thin line under the health, blue until he tires */
    const float fresh = 1 - clamp01(p->tired / 1000), s1 = 577, s0 = 496;
    sf_slant(s0 - 1.5f, s1 + 1.5f, 36.5f, 6, 6 * SF_LEAN, RGB(12, 14, 20), RGB(12, 14, 20), 1);
    sf_slant(s1 - (s1 - s0) * fresh, s1, 37.5f, 4, 4 * SF_LEAN, fresh > .3f ? RGB(150, 240, 255) : RGB(255, 170, 150), fresh > .3f ? RGB(0, 160, 255) : RGB(240, 40, 40), 1);
    if (fresh <= .01f) sf_say(586, 76, tr("TIRED"), 12, RGB(255, 220, 200), RGB(255, 90, 60), RGB(214, 20, 30), 2.2f, 170);
}

static void sf_clock(const SfHud *h) {                    /* the time, on the same steel */
    const int last = h->time >= 0 && h->time <= 10;
    static const float p[6][2] = {{613, 5}, {667, 5}, {680, 33}, {662, 62}, {618, 62}, {600, 33}}, in[6][2] = {{614.5f, 7.5f}, {665.5f, 7.5f}, {677, 33}, {660.5f, 59.5f}, {619.5f, 59.5f}, {603, 33}},
        dark[6][2] = {{617, 11}, {663, 11}, {673, 33}, {658.5f, 56}, {621.5f, 56}, {607, 33}};
    s_sf_side = 0;
    sf_steel(p, in, 6);
    sf_poly(dark, 6, last ? RGB(170, 24, 24) : RGB(34, 44, 84), last ? RGB(70, 6, 14) : RGB(12, 14, 30), 1);
    sf_round(dark, 6, 1.6f, RGB(26, 30, 42), 1);
    char t[8];
    if (h->time < 0) snprintf(t, sizeof t, "--");
    else snprintf(t, sizeof t, "%d", (int)ceilf(h->time));
    sff_text(640, 21, t, 25, C_WHITE, last ? RGB(255, 240, 120) : RGB(255, 238, 150), last ? RGB(255, 150, 30) : RGB(255, 178, 30), 2.4f, MID, 50);
}
#include "sfclassic.h"
/* The combo counter, in both bars' own letters, on the side of the one who strikes: how many blows, and what they took. It
   stands inside of the training's inputs, and stays a moment once the combo is over. */
enum { CB_X = 154, CB_Y = 200, CB_STAY = 1300, CB_POP = 140 };
static struct { int n, took; uint32_t at; } s_cb[2];
static int combo_up(int side, uint32_t now) { return s_cb[side].n > 1 && now - s_cb[side].at < CB_STAY + 2000u; }
static void combo_take(const SfHud *h, uint32_t now) {
    for (int side = 0; side < 2; side++) {
        const int n = h->blows[!side], took = (int)(h->hurt[!side] + .5f);
        if (n && (n != s_cb[side].n || took > s_cb[side].took)) s_cb[side].n = n, s_cb[side].took = took, s_cb[side].at = now;
        else if (!n && s_cb[side].n && now - s_cb[side].at > CB_STAY) s_cb[side].n = s_cb[side].took = 0;
    }
}
static void combo_draw(int side, uint32_t now, int classic) {
    if (!combo_up(side, now)) return;
    char n[8], t[40];
    const float pop = 1 - clamp01((float)(now - s_cb[side].at) / CB_POP);
    snprintf(n, sizeof n, "%d", s_cb[side].n), snprintf(t, sizeof t, "%s %d", tr("DAMAGE"), s_cb[side].took);
    s_sf_side = 0;
    if (classic) {
        const int edge = (CB_X - UI_W / 2) / SFC, v = CB_Y / SFC;
        int w = -1;
        for (const char *q = n; *q; q++) w += k_sff[sff_find(*q)].w + 1;
        const int x = side ? -edge - 34 - w : edge;         /* ("HITS": 32 dots) */
        sfc_big(x + w / 2, v, n, RGB(255, 255, 255), pop > 0 ? RGB(255, 255, 255) : side ? RGB(130, 200, 255) : RGB(255, 222, 40), side ? RGB(40, 120, 240) : RGB(255, 140, 0), 0);
        sfc_word(x + w + 3, v + 6, "HITS", RGB(255, 255, 255), side ? RGB(130, 200, 255) : RGB(255, 206, 60), LEFT);
        sfc_word(side ? -edge : edge, v + 19, t, RGB(255, 255, 255), RGB(255, 150, 90), side ? RIGHT : LEFT);
        return;
    }
    const uint32_t mid = side ? RGB(196, 226, 255) : RGB(255, 226, 120), low = side ? RGB(64, 140, 255) : RGB(255, 132, 20);
    const float big = 48 + 12 * pop, k = big / 14, x = side ? (float)(UI_W - CB_X) - 66 : (float)CB_X, foot = CB_Y + 48;
    sff_text(x, foot - big, n, big, C_WHITE, mid, low, 3, side ? RIGHT : LEFT, 160);
    sff_text(side ? x + 6 : x + sff_width(n) * k + 6, foot - 24, "HITS", 24, C_WHITE, mid, low, 2.4f, LEFT, 80);
    sff_text(side ? (float)(UI_W - CB_X) : (float)CB_X, foot + 9, t, 17, C_WHITE, RGB(255, 226, 200), RGB(255, 140, 90), 2.2f, side ? RIGHT : LEFT, 200);
}
/* 1: a new picture */
static int sf_draw(const SfHud *h, int training) {
    static uint32_t was;
    static int opened;                       /* (the faces are read from the disc: as when a menu opens) */
    const int classic = ux_hud() == 4;
    if (!opened) {
        char p[600];
        const char *d = getenv("IW_DATA");
        opened = 1;
        snprintf(p, sizeof p, "%s/disc.iso", d && *d ? d : "data");
#ifdef __SWITCH__
        { FILE *t = fopen(p, "rb"); if (t) fclose(t); else snprintf(p, sizeof p, "%s/disc.iso.iso", d && *d ? d : "data"); }
#endif
        panel_open_disc(p);
    }
    const uint32_t now = now_ms();
    for (int i = 0; i < 2; i++) {
        SfFace *f = &s_sf_face[i];
        const SfSide *p = &h->s[i];
        if (!classic && (!f->img || f->chr != p->chr)) art_free(f->img), f->chr = p->chr, f->img = panel_bust(p->chr, !i, 136, 75);
        if (p->hp < s_sf_last_hp[i] - .5f) s_sf_hit[i] = now;
        s_sf_last_hp[i] = p->hp;
        if (p->hp >= s_sf_trail[i] || s_sf_trail[i] > p->max) s_sf_trail[i] = p->hp;
        else if (now - s_sf_hit[i] > 450) s_sf_trail[i] = fmaxf(p->hp, s_sf_trail[i] - p->max * .012f);
    }
    uint32_t sig = 2166136261u, who_ = 2166136261u;
    #define SF_ADD(v) sig = (sig ^ (uint32_t)(int)(v)) * 16777619u
    for (int i = 0; i < 2; i++) {
        const SfSide *p = &h->s[i];
        SF_ADD(p->hp), SF_ADD(p->max), SF_ADD(p->ki / 8), SF_ADD(p->ki >= 6999.5f), SF_ADD(p->kimax), SF_ADD(p->tired / 8), SF_ADD(s_sf_trail[i]), SF_ADD(p->chr);
        for (const char *c = h->name[i]; *c; c++) SF_ADD(*c);
        who_ = ((who_ ^ (uint32_t)(p->chr | sf_big(p) << 8)) * 16777619u ^ (uint32_t)(s_sf_face[i].img != NULL)) * 16777619u;
        for (const char *c = h->name[i]; *c; c++) who_ = (who_ ^ (uint8_t)*c) * 16777619u;
        SF_ADD(who_);
    }
    static uint32_t fixed;
    const uint32_t who = (who_ ^ (uint32_t)g_lang) * 16777619u | 1;
    SF_ADD(h->time < 0 ? -1 : (int)ceilf(h->time));
    SF_ADD(training);
    const int blink = classic && now / 130 % 2;             /* (it flashes only when there is something to flash about) */
    int flash = h->time >= 0 && h->time <= 10;
    for (int i = 0; i < 2; i++) flash |= sf_low(&h->s[i]) || h->s[i].tired >= 990 || h->s[i].ki >= 6999.5f;
    SF_ADD(classic), SF_ADD(blink && flash);
    if (classic) SF_ADD(sfc_faces(h));
    combo_take(h, now);
    for (int i = 0; i < 2; i++) SF_ADD(combo_up(i, now) ? s_cb[i].n : 0), SF_ADD(s_cb[i].took), SF_ADD(now - s_cb[i].at < CB_POP ? (now - s_cb[i].at) / 30 : 9);
    #undef SF_ADD
    if (sig == was && !training) return 0;
    was = sig;
    const int over = s_over;
    memset(U, 0, UI_W * UI_H * 4);
    s_sf_side = 0;
    s_over = 1;
    if (classic) { sfc_draw(h, blink); combo_draw(0, now, 1), combo_draw(1, now, 1); s_sf_side = 0, s_over = over; return 1; }
    static uint32_t base[UI_W * SF_TALL];                /* (kept: a light picture for the phones) */
    if (who != fixed) sf_fixed(h, 0), sf_fixed(h, 1), memcpy(base, U, sizeof base), fixed = who;
    else memcpy(U, base, sizeof base);
    sf_side(h, 0), sf_side(h, 1);
    sf_clock(h);
    combo_draw(0, now, 0), combo_draw(1, now, 0);
    s_sf_side = 0, s_over = over;
    return 1;
}
