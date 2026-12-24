/* The demons' colours and pictures (skins.c includes it). What each picture of their clothes is, its own colour (0: white, that
   takes any) and whose. */
enum { D_SKIN, D_TOP, D_LEGS, D_BOOTS, D_TRIM, D_HAIR, D_PARTS };
#include "roster_cloth.h"
/* each one's forms: his skin (0: as it is; what white becomes), clothes above and below, boots, what trims them, his hair's light;
   then of the pieces: the plate, the bone, the fire, its light, the skin of the wings */
typedef struct { uint32_t cloth[D_PARTS], plate, bone, fire, light, web; } Fiend;
static const Fiend *fiend_of(int look, int form);           /* (packs_paint.h) */
/* a Super Saiyan's light takes more of a colour */
static uint32_t demon_lit(int look, int form, uint32_t c) {
    const int chr = look % DEMONS, lit = c && ((chr == CHR_GOKU && form >= 2) || ((chr == CHR_VEGETA || chr == CHR_GOHAN) && (form == 1 || form == 2)) || (form > 0 && (chr == CHR_TRUNKS || chr == 1 || chr == 3 || chr == 6 || chr == 8 || chr == 10)));
    uint32_t o = 0;
    for (int j = 0; j < 24; j += 8) { const uint32_t v = lit ? (c >> j & 255) * 118 / 100 + 14 : c >> j & 255; o |= (v > 255 ? 255 : v) << j; }
    return o;
}
/* the hair of one who wears a hat at Christmas: what is behind his head is made with it (natal.h); 0: he has none there */
static uint32_t natal_hair(int who, int form) {
    static const uint32_t gold = 0xf4d850;
    switch (who) {
    case CHR_GOKU: return form >= 2 && form <= 4 ? gold : 0x20202a;
    case 1: case 3: case 6: case 8: case 35: return form ? gold : 0x20202a;
    case 7: return form == 1 || form == 2 ? gold : 0x20202a;
    case 10: return form ? gold : 0x9c94c4;
    case 14: case 15: case 16: case 18: case 25: case 34: case 39: return 0x20202a;
    case 22: return 0xd86020;
    case 27: return 0xd4d8e0;
    }
    return 0;
}
static const uint32_t *demon_colours(int look, int form) {
    static _Thread_local uint32_t c[SK_SOLIDS];
    const Fiend *f = fiend_of(look, form);
    const int tech = look >= DEMONS;
    c[SK_MAIN] = f->plate, c[SK_TRIM] = f->bone, c[SK_DARK] = mix(f->plate, 0, look / DEMONS == PACK_SPACE ? .74f : .62f), c[SK_METAL] = tech ? mix(mix(f->bone, 0x8a90a0, .6f), f->plate, .15f) : mix(f->bone, f->plate, .55f), c[SK_LIGHT1] = f->fire;
    c[SK_LIGHT2] = f->light, c[SK_ACCENT] = f->web, c[SK_SILVER] = tech ? mix(f->plate, 0xffffff, .45f) : f->bone, c[SK_GLASS] = f->fire, c[SK_GLOW] = mix(f->light, f->fire, .25f);
    if (look / DEMONS == PACK_DRUID) c[SK_METAL] = mix(mix(f->bone, 0x5a3c22, .74f), f->plate, .15f), c[SK_SILVER] = mix(f->bone, f->plate, .35f);      /* (wood) */
    if (look / DEMONS == PACK_NATAL) c[SK_DARK] = 0x2a2026, c[SK_METAL] = 0x8a5830, c[SK_SILVER] = 0xf8faff, c[SK_GLASS] = natal_hair(look % DEMONS, form) ? natal_hair(look % DEMONS, form) : 0xc8e8ff, c[SK_GLOW] = 0xffe880;      /* (leather, fur, a globe's glass) */
    for (int i = 0; i < SK_SOLIDS; i++) c[i] = demon_lit(look, form, c[i]);
    return c;
}
static uint32_t demon_cloth(int who, uint64_t hash) {
    if (who == CHR_SBUU && hash == 0x21cfd3f1d1c703bbull) return 1;      /* (TAN_SHADE) */
    for (int i = k_demon_first[who]; i < k_demon_first[who + 1]; i++) if (k_demon_cloth[i].hash == hash) return 1;
    return 0;
}
/* stone skin: the edges of cells that do not repeat, w wide; 0 to 1: how deep in a crack. cell, how far that cell is from the middle grey */
static float crack(float x, float y, float w, float *cell) {
    float a = 9, b = 9;
    const int ix = (int)x, iy = (int)y;
    for (int i = ix - 1; i <= ix + 1; i++)
        for (int j = iy - 1; j <= iy + 1; j++) {
            uint32_t q = (uint32_t)(i + 7) * 73856093u ^ (uint32_t)(j + 3) * 19349663u;
            q = (q ^ q >> 13) * 1274126177u, q ^= q >> 16;
            const float dx = x - (float)i - .15f - .7f * (float)(q & 255) / 255, dy = y - (float)j - .15f - .7f * (float)(q >> 8 & 255) / 255, d = sqrtf(dx * dx + dy * dy);
            if (d < a) b = a, a = d, *cell = (float)(q >> 16 & 255) / 255 - .5f; else if (d < b) b = d;
        }
    return b - a < w ? 1 - (b - a) / w : 0;
}
/* less: what the shade takes from a white skin; given back to all that is to be seen in it, after the folds */
static void basalt_skin(int form, const Fiend *f, uint32_t less, uint32_t *px, uint32_t w, uint32_t h, const uint8_t *was) {
    static const float wide[4] = {.075f, .11f, .15f, .20f};
    const float open = wide[form < 0 ? 0 : form > 3 ? 3 : form], n = w > 128 ? 6 : 3.5f;
    for (uint32_t y = 0; y < h; y++)
        for (uint32_t x = 0; x < w; x++) {
            uint8_t *p = (uint8_t *)&px[y * w + x];
            const float light = (float)was[y * w + x], soft = (light - 120) / 90, back = light > 80 ? 1 : light / 80;      /* (no crack on what is drawn: his eyes, his mouth, his folds) */
            float cell = 0, t = 0;
            uint32_t in_ = 0;
            if (soft > 0) {
                const float a = (float)x / (float)w * n, b = (float)y / (float)w * n, c = crack(a + .18f * sinf(b * 5), b + .18f * sinf(a * 6), open, &cell);
                in_ = c > .62f ? mix(f->fire, f->light, (c - .62f) * (.3f + .5f * (float)form)) : mix(0x141018, f->fire, c > .3f ? (c - .3f) * 3.1f : 0);
                t = (c > .18f ? 1 : c / .18f) * (soft > 1 ? 1 : soft);
            }
            for (int j = 0; j < 3; j++) {
                const int at = 16 - 8 * j;
                const float ash = (float)(f->cloth[D_SKIN] >> at & 255) * light / 255 * (1 + cell * .22f), o = ash * (1 - t) + (float)(in_ >> at & 255) * .62f * t + (float)(less >> at & 255) * back * (j ? 1.05f : .93f);
                p[j] = (uint8_t)(o > 255 ? 255 : o);
            }
        }
}
/* Super Buu's second costume has an orange shade over the same white skin, that no colour under it can undo: the first's instead */
#define TAN_SHADE 0x21cfd3f1d1c703bbull
static void tan_shade(uint32_t *px, uint32_t n) {
    static const uint32_t k[4][2] = {{0x2a9bd3, 0x178993}, {0x0a6fac, 0x0d5a65}, {0x3fb0e7, 0x2aacb6}, {0x46afe1, 0x092e34}};
    for (uint32_t i = 0; i < n; i++) {
        uint8_t *p = (uint8_t *)&px[i];
        for (int c = 0; c < 4; c++)
            if (abs(p[0] - (int)(k[c][0] >> 16)) < 4 && abs(p[1] - (int)(k[c][0] >> 8 & 255)) < 4 && abs(p[2] - (int)(k[c][0] & 255)) < 4) {
                for (int j = 0; j < 3; j++) p[j] = (uint8_t)(k[c][1] >> (16 - 8 * j));
                break;
            }
    }
}
static void demon_texture(int look, int form, uint64_t hash, uint32_t *px, uint32_t w, uint32_t h) {
    const uint32_t n = w * h;
    if (hash == TAN_SHADE) { if (fiend_of(look, form)->cloth[D_SKIN]) tan_shade(px, n); return; }
    uint8_t *was = look / DEMONS == PACK_BASALT ? malloc(n) : NULL;
    for (uint32_t i = 0; was && i < n; i++) { const uint8_t *p = (const uint8_t *)&px[i]; was[i] = (uint8_t)((p[0] + p[1] + p[2]) / 3); }
    const Fiend *f = fiend_of(look, form);
    const int who = look % DEMONS;
    uint8_t *a = malloc(n);
    if (!a) { free(was); return; }
    for (uint32_t i = 0; i < n; i++) { a[i] = (uint8_t)(px[i] >> 24); px[i] &= 0xFFFFFF; }
    for (int i = k_demon_first[who]; i < k_demon_first[who + 1]; i++) {
        if (k_demon_cloth[i].hash != hash || !f->cloth[k_demon_cloth[i].part]) continue;
        uint32_t to = demon_lit(look, form, f->cloth[k_demon_cloth[i].part]), less = k_demon_cloth[i].less;
        for (int j = 0; less && j < 24; j += 8) { const uint32_t v = (to >> j & 255) + (less >> j & 255); to = (to & ~(255u << j)) | (v > 255 ? 255 : v) << j; }      /* (its shade takes that away again) */
        if (k_demon_cloth[i].from) { recolour(px, n, k_demon_cloth[i].from, to, 1, 1); continue; }
        for (uint32_t k = 0; k < n; k++) {                  /* (white: it takes the colour, whatever is drawn on it stays) */
            uint8_t *p = (uint8_t *)&px[k];
            for (int j = 0; j < 3; j++) p[j] = (uint8_t)(p[j] * (to >> (16 - 8 * j) & 255) / 255);
        }
    }
    for (uint32_t i = 0; was && i < n; i++) {                /* (his gold: dull stone) */
        uint8_t *p = (uint8_t *)&px[i];
        if (p[0] < 110 || p[1] * 10 < p[0] * 6 || p[2] * 10 > p[0] * 6) continue;
        for (int j = 0; j < 3; j++) p[j] = (uint8_t)((f->cloth[D_TRIM] >> (16 - 8 * j) & 255) * was[i] / 170 > 255 ? 255 : (f->cloth[D_TRIM] >> (16 - 8 * j) & 255) * was[i] / 170);
    }
    for (int i = k_demon_first[who]; was && i < k_demon_first[who + 1]; i++) if (k_demon_cloth[i].hash == hash && k_demon_cloth[i].part == D_SKIN) { basalt_skin(form, f, k_demon_cloth[i].less, px, w, h, was); break; }
    for (uint32_t i = 0; i < n; i++) px[i] = (px[i] & 0xFFFFFF) | (uint32_t)a[i] << 24;
    free(a), free(was);
}
/* four of the pictures are others on a demon: a wing's skin, a skull, stone with fire in its cracks, an eye */
static uint32_t demon_drawn(const uint32_t *c, int which, float x, float y) {
    const float dx = x - .5f, dy = y - .5f;
    if (which == P_VENT) {                                  /* y: from its root to its edge */
        const float vein = ab(fr(x * 3 + .12f * sinf(y * 9)) - .5f), thin = ab(fr(x * 6 + y * 1.7f) - .5f);
        if (y > .955f) return c[SK_LIGHT1];
        if (vein > .465f || (thin > .478f && y > .35f)) return mix(c[SK_DARK], c[SK_ACCENT], .25f);
        return y < .55f ? mix(c[SK_DARK], c[SK_ACCENT], .35f + y * .8f) : mix(c[SK_ACCENT], c[SK_LIGHT1], (y - .55f) * .8f);
    }
    if (which == P_SCREEN) {
        const float ex = (ab(dx) - .19f) / .13f, ey = (dy + .06f + ab(dx) * .25f) / .12f, e = ex * ex + ey * ey;
        if (e < .16f) return c[SK_LIGHT2];
        if (e < .42f) return c[SK_LIGHT1];
        if (e < 1) return c[SK_DARK];
        if (dy > .08f && dy < .19f && ab(dx) < .055f * (1 - (dy - .08f) * 3)) return c[SK_DARK];
        if (dy > .25f && dy < .43f && ab(dx) < .30f) return ab(dy - .335f) < .014f || ab(fr(dx * 9 + .5f) - .5f) > .42f ? c[SK_DARK] : c[SK_TRIM];
        return dx * dx + dy * dy > .20f ? c[SK_METAL] : c[SK_TRIM];
    }
    if (which == P_STRIPE) {                                /* the nearest and the next of some points: its cracks between them */
        float a = 9, b = 9;
        for (int i = -1; i <= 4; i++)
            for (int j = -1; j <= 4; j++) {
                const int q = ((i + 4) % 4) * 7 + ((j + 4) % 4) * 13, r = (q * 37 + 11) % 17;
                const float px = ((float)i + .2f + .6f * (float)(q % 11) / 10) / 4, py = ((float)j + .2f + .6f * (float)r / 16) / 4, d = sqrtf((x - px) * (x - px) + (y - py) * (y - py));
                if (d < a) b = a, a = d; else if (d < b) b = d;
            }
        const float e = b - a;
        return e < .018f ? c[SK_LIGHT2] : e < .042f ? c[SK_LIGHT1] : e < .058f ? c[SK_DARK] : mix(c[SK_MAIN], c[SK_DARK], a * 2.2f);
    }
    if (which == P_BOLT) {
        const float r = sqrtf(dx * dx + dy * dy);
        if (r > .44f) return c[SK_DARK];
        if (ab(dx) < .07f * (1 - ab(dy) * 2.4f)) return 0x100810;
        return r < .22f ? c[SK_LIGHT2] : r < .34f ? c[SK_LIGHT1] : mix(c[SK_LIGHT1], c[SK_DARK], .5f);
    }
    return drawn(c, which, x, y);
}
static uint32_t pack_drawn(int pack, const uint32_t *c, int which, float x, float y);
static void demon_palette(int look, int form, uint32_t *px, uint32_t w, uint32_t h) {
    const uint32_t *c = demon_colours(look, form);
    for (uint32_t y = 0; y < h; y++)
        for (uint32_t x = 0; x < w; x++) {
            const float u = ((float)x + .5f) / (float)w, v = ((float)y + .5f) / (float)h;
            const uint32_t k = (uint32_t)(u * 8) + 8 * (uint32_t)(v * 8);
            const uint32_t o = v < .25f ? c[k < SK_SOLIDS ? k : 0] : pack_drawn(look / DEMONS, c, P_FIRST + (int)(u * 4) + 4 * (int)((v - .25f) * 4), fr(u * 4), fr((v - .25f) * 4));
            px[y * w + x] = (o >> 16 & 255) | (o & 0xFF00) | (o & 255) << 16;
        }
}
