/* The pictures of the ONLINE menus (online_gfx.h). */
#include "online_gfx.h"
#ifdef IW_ONLINE_MENU
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include "emblems.h"
#include "cover.h"

FN(F_0013f2b0);          /* the sound effects' volume */
FN(F_0013f0f0);          /* plays one: (0, 0, number, 0) */
uint8_t *og_m;
uint32_t og_block, og_draws;
static uint32_t s_serial;
Slot og_slot[SLOTS];

void og_sound(CPU *restrict c, uint8_t *restrict m, int n) {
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

/* ---- the pictures: a texture pack in the game's format, each slot a picture of ours ----
   An entry: id, 0x21, 0x13 (8-bit), log2 width | log2 height << 16, width | height << 16, the pixels' place, their size,
   1 (has colours), 0, the colours' place, their size, 0xffb8. Both places hold two quadwords first: the VIF and GIF
   tags of an image transfer. The id is the game's texture cache's key: a new one each time a slot is drawn anew.
   Three sizes of slots: titles and help, rows and emblems, the side panel's lines. */
static uint32_t slot_px(int i) { return i < N_BIG ? PX_BIG : i < N_BIG + N_ROW ? PX_ROW : PX_TINY; }
static uint32_t slot_at(int i) {
    uint32_t a = OFF_SLOTS + (uint32_t)i * SLOT_EXTRA;
    for (int k = 0; k < i; k++) a += slot_px(k);
    return a;
}
static void image_tags(uint32_t at, uint32_t bytes) {
    uint32_t q = bytes / 16u, t[8] = {0, 0, 0, 0x50000000u | (q + 1u), 0x8000u | q, 0x08000000u, 0, 0};
    memcpy(og_m + adr(at), t, sizeof t);
}

void og_pack(void) {
    uint32_t b = og_block, head[8] = {0x544d4121u, 0x20, 0, 1, SLOTS, 0x20, 0, 0};
    memset(og_m + adr(b), 0, BLOCK_SIZE);
    memcpy(og_m + adr(b), head, sizeof head);
    for (uint32_t i = 0; i < SLOTS; i++) wr(b + 0x20u + 4u * i, 0x20u + 4u * SLOTS + 0x30u * i);
    memset(og_slot, 0, sizeof og_slot);
}

/* A player's arrow, pointing right: a head and a notched tail with a black outline. k 0: the first player's, blue; 1:
   the second's, red. Colours of the palette: 1 + light (0 to 7) * 25 + outline (0 to 4) * 5 + inside (0 to 4). */
static float seg_dist(float px, float py, const float *a, const float *b) {
    float dx = b[0] - a[0], dy = b[1] - a[1], t = ((px - a[0]) * dx + (py - a[1]) * dy) / (dx * dx + dy * dy);
    t = t < 0 ? 0 : t > 1 ? 1 : t;
    return hypotf(px - a[0] - t * dx, py - a[1] - t * dy);
}
static void arrow_draw(int k, uint8_t *px, uint8_t pal[1024]) {
    static const float p[8][2] = {{5, 10.5f}, {23, 10.5f}, {23, 3.5f}, {43.5f, 16}, {23, 28.5f}, {23, 21.5f}, {5, 21.5f}, {11, 16}};
    static const float top[2][3] = {{170, 232, 255}, {255, 205, 160}}, low[2][3] = {{16, 72, 255}, {232, 14, 18}};
    memset(pal, 0, 1024);
    for (int g = 0; g < 8; g++)
        for (int o = 1; o < 5; o++)
            for (int i = 0; i <= o; i++) {
                uint8_t *q = pal + 4 * (1 + g * 25 + o * 5 + i);
                for (int n = 0; n < 3; n++) q[n] = (uint8_t)((top[k][n] + (low[k][n] - top[k][n]) * g / 7) * i / o);
                q[3] = (uint8_t)(128 * o / 4);
            }
    for (int y = 0; y < ARROW_H; y++)
        for (int x = 0; x < ARROW_W; x++) {
            int outer = 0, inner = 0;
            for (int s = 0; s < 16; s++) {
                float u = x + (s % 4 + .5f) / 4, v = y + (s / 4 + .5f) / 4, d = 1e9f;
                int in = 0;
                for (int i = 0, j = 7; i < 8; j = i++) {
                    if ((p[i][1] > v) != (p[j][1] > v) && u < (p[j][0] - p[i][0]) * (v - p[i][1]) / (p[j][1] - p[i][1]) + p[i][0]) in = !in;
                    d = fminf(d, seg_dist(u, v, p[i], p[j]));
                }
                inner += in, outer += in || d < 2.4f;
            }
            int o = (outer + 3) / 4, i = inner / 4, g = (y - 3) * 8 / 26;
            px[y * ARROW_W + x] = (uint8_t)(o ? 1 + (g < 0 ? 0 : g > 7 ? 7 : g) * 25 + o * 5 + (i > o ? o : i) : 0);
        }
}

int og_text(const char *s, int style, int max_w) {
    int at = -1, lo = style == OT_TINY ? N_BIG + N_ROW : style == OT_TITLE || style == OT_HELP || style == PIC_COVER ? 0 : N_BIG;
    int hi = style == OT_TINY ? SLOTS : style == OT_TITLE || style == OT_HELP || style == PIC_COVER ? N_BIG : N_BIG + N_ROW;
    for (int i = lo; i < hi; i++) {
        if (og_slot[i].used && og_slot[i].style == style && !strcmp(og_slot[i].text, s)) { og_slot[i].last = og_draws; return i; }
        /* (one the draw thread may still read is left alone: drawn in the last eight pictures) */
        if ((!og_slot[i].used || og_draws - og_slot[i].last > 8u) && (at < 0 || og_slot[i].last < og_slot[at].last || !og_slot[i].used)) at = i;
    }
    if (at < 0) return -1;
    static uint8_t px[PX_BIG];
    uint8_t pal[1024];
    int full, h, used;
    if (style == PIC_EMBLEM) {
        int k = atoi(s);
        if (k < 0 || k > 12) return -1;
        full = h = used = 96;
        memcpy(px, k_emblem_px[k], sizeof k_emblem_px[k]);
        memcpy(pal, k_emblem_pal[k], 1024);
    } else if (style == PIC_BAR) {           /* how much of the way to the next level, in 40ths */
        static const uint8_t c[4][4] = {{0, 0, 0, 0}, {12, 16, 40, 110}, {255, 190, 40, 128}, {255, 255, 255, 128}};
        int k = atoi(s);
        full = used = 176, h = 12;
        memset(pal, 0, sizeof pal);
        memcpy(pal, c, sizeof c);
        for (int y = 0; y < h; y++)
            for (int x = 0; x < full; x++) px[y * full + x] = y < 2 || y >= h - 2 || x < 2 || x >= full - 2 ? 3 : (x - 2) * 40 < k * (full - 4) ? 2 : 1;
    } else if (style == PIC_ARROW) {
        full = used = ARROW_W, h = ARROW_H;
        arrow_draw(atoi(s) & 1, px, pal);
    } else if (style == PIC_GLOW) {          /* a soft band of light, for the row both arrows are on */
        full = used = 128, h = 32;
        for (int i = 0; i < 256; i++) pal[4 * i] = pal[4 * i + 1] = pal[4 * i + 2] = 255, pal[4 * i + 3] = (uint8_t)(i / 2);
        for (int y = 0; y < h; y++)
            for (int x = 0; x < full; x++) px[y * full + x] = (uint8_t)(255 * sinf((x + .5f) / full * 3.14159f) * powf(sinf((y + .5f) / h * 3.14159f), .6f));
    } else if (style == PIC_COVER) {         /* what hides a side of the characters' screen, in strips: side * 10 + strip */
        int k = atoi(s);
        full = used = COVER_W, h = COVER_H;
        memcpy(px, k_cover_px[k % 10 % COVER_PARTS], sizeof k_cover_px[0]);
        memcpy(pal, k_cover_pal[k / 10 & 1], 1024);
    } else if (style == PIC_FILL) {
        unsigned long k = strtoul(s, NULL, 10);
        full = used = h = 16;
        memset(pal, 0, sizeof pal);
        pal[4] = (uint8_t)(k >> 16), pal[5] = (uint8_t)(k >> 8), pal[6] = (uint8_t)k, pal[7] = 128;
        memset(px, 1, 256);
    } else if (style == PIC_QUESTION) {
        full = used = QUESTION_W, h = QUESTION_H;
        memcpy(px, k_question_px, sizeof k_question_px);
        memcpy(pal, k_question_pal, 1024);
    } else {
        int w = online_text_width(s, style);
        h = online_text_height(style);
        if (w > max_w) w = max_w;
        full = (w + 15) & ~15;               /* (whole quadwords a row) */
        if ((uint32_t)(full * h) > slot_px(at)) {        /* (too wide for a slot: it is made narrower, it does not go missing) */
            rt_log("online: too wide by %d dots: %s", full - (int)(slot_px(at) / (uint32_t)h & ~15u), s);
            full = (int)(slot_px(at) / (uint32_t)h & ~15u);
        }
        used = online_text_draw(s, style, px, full, h);
        if (used > full) used = full;
        online_text_palette(pal, style);
    }
    uint32_t po = slot_at(at), co = po + 0x20u + slot_px(at), n = (uint32_t)(full * h);
    image_tags(og_block + po, n);
    memcpy(og_m + adr(og_block + po + 0x20u), px, n);
    image_tags(og_block + co, 0x400u);
    for (uint32_t k = 0; k < 256; k++)   /* (the GS's order of a 256-colour table) */
        memcpy(og_m + adr(og_block + co + 0x20u + 4u * ((k & ~0x18u) | (k & 8u) << 1 | (k & 16u) >> 1)), pal + 4 * k, 4);
    uint32_t lw = 0, lh = 0;
    while ((1 << lw) < full) lw++;
    while ((1 << lh) < h) lh++;
    uint32_t e[12] = {s_serial++ & 0x3fffu, 0x21, 0x13, lw | lh << 16, (uint32_t)full | (uint32_t)h << 16, po, n, 1, 0, co, 0x400, 0xffb8};
    memcpy(og_m + adr(og_block + 0x20u + 4u * SLOTS + 0x30u * (uint32_t)at), e, sizeof e);
    snprintf(og_slot[at].text, sizeof og_slot[at].text, "%s", s);
    og_slot[at].style = style, og_slot[at].w = used, og_slot[at].h = h, og_slot[at].used = 1, og_slot[at].last = og_draws;
    return at;
}

/* the sprite shows a slot's picture, k the size of its texels */
void og_spr(Spr *s, int slot, float k) {
    s->pack = og_block, s->base = KEY_BASE, s->tex = (int16_t)slot, s->sub = 0;
    s->l = 0, s->t = 0, s->r = og_slot[slot].w * k, s->b = og_slot[slot].h * k;
    s->u0 = 0, s->v0 = 0, s->u1 = (float)og_slot[slot].w, s->v1 = (float)og_slot[slot].h;
}
#endif
