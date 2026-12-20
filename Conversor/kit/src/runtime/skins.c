/* Skins: the fighters' clothes in other colours. Only the picture changes, on this computer: neither the fight nor what the
   two games of an online match compare knows of it.
   A costume is a few pictures of the disc's, known by the hash of their upload (Gs_TextureUploadHash); a skin says which
   colour becomes which in each one. The shades and the lines drawn over the cloth are kept: each texel's new colour is as
   much darker than its cloth's new one as it was than the old one.
   IW_SKIN=n picks one (0 or none: the game's). To find a costume's pictures: IW_TEX_DUMP, with IW_PC_DEBUG. */
#include <stdint.h>
#include <stdlib.h>
#include "rt.h"

typedef struct { uint64_t hash; uint32_t from, to; } Cloth;      /* 0xRRGGBB: the cloth's lit colour, the new one */
typedef struct { const char *name; Cloth cloth[12]; } Skin;
static const Skin k_skins[] = {
    {"GOKU BLACK GOLD", {                                        /* his first costume */
        {0x9d6350419cc297a1ull, 0xd8761c, 0x35354a},             /* the shirt */
        {0x76b7d384f5dd7101ull, 0xd8761c, 0x35354a},             /* the trousers */
        {0x24825cd8b3409f12ull, 0x3c5090, 0xe0a828},             /* the shirt under it, the belt, the wrist bands */
        {0x3619419398ea3867ull, 0x44547f, 0xe0a828},             /* the boots */
        /* a Super Saiyan's: their shades are of another hue */
        {0xa769b01ce70e3bb9ull, 0xcc9920, 0x35354a}, {0xa769b01ce70e3bb9ull, 0x9e5510, 0x262635},
        {0x7551e8c2a1a35099ull, 0xcc9920, 0x35354a}, {0x7551e8c2a1a35099ull, 0x9e5510, 0x262635},
        {0xf21c8cfcd18f32ccull, 0x8998ca, 0xe0a828}, {0xf21c8cfcd18f32ccull, 0x293969, 0xa1781c},
        {0x521f08661796d8b9ull, 0x7280bf, 0xe0a828},
    }},
    {"GOKU ASTRONAUT", {                                         /* the same, with a helmet and more: skins3d.c */
        {0x9d6350419cc297a1ull, 0xd8761c, 0xf4f4fa},
        {0x76b7d384f5dd7101ull, 0xd8761c, 0xf4f4fa},
        {0x24825cd8b3409f12ull, 0x3c5090, 0xf08028},
        {0x3619419398ea3867ull, 0x44547f, 0xb8bcc8},
        /* a Super Saiyan's: their shades are of another hue */
        {0xa769b01ce70e3bb9ull, 0xcc9920, 0xf4f4fa}, {0xa769b01ce70e3bb9ull, 0x9e5510, 0xafafb4},
        {0x7551e8c2a1a35099ull, 0xcc9920, 0xf4f4fa}, {0x7551e8c2a1a35099ull, 0x9e5510, 0xafafb4},
        {0xf21c8cfcd18f32ccull, 0x8998ca, 0xf08028}, {0xf21c8cfcd18f32ccull, 0x293969, 0xac5c1c},
        {0x521f08661796d8b9ull, 0x7280bf, 0xb8bcc8},
    }},
};

int skin_chosen(void) {
    static int n = -1;
    if (n < 0) {
        const char *e = getenv("IW_SKIN");
        n = e ? atoi(e) : 0;
        if (n < 0 || n > (int)(sizeof k_skins / sizeof *k_skins)) n = 0;
        if (n) rt_log("skins: %s", k_skins[n - 1].name);
    }
    return n;
}
static int lum(int r, int g, int b) { return 2 * r + 5 * g + b; }
/* (the GPU back end) a texture just decoded, RGBA, from the upload of this hash */
void skin_texture(uint64_t hash, uint32_t *px, uint32_t n) {
    int s = skin_chosen();
    if (!s || !hash) return;
    for (const Cloth *c = k_skins[s - 1].cloth; c->hash; c++) {
        if (c->hash != hash) continue;
        int fr = c->from >> 16 & 255, fg = c->from >> 8 & 255, fb = c->from & 255, full = lum(fr, fg, fb);
        for (uint32_t i = 0; i < n; i++) {
            uint8_t *p = (uint8_t *)&px[i];
            int l = lum(p[0], p[1], p[2]);
            /* the cloth's own hue, at any shade: the rest (skin, red trims, white) stays */
            int dr = p[0] * full - fr * l, dg = p[1] * full - fg * l, db = p[2] * full - fb * l, far = 34 * full;
            if (abs(dr) > far || abs(dg) > far || abs(db) > far) continue;
            for (int k = 0; k < 3; k++) {
                int v = (int)(c->to >> (16 - 8 * k) & 255) * l / full;
                p[k] = (uint8_t)(v > 255 ? 255 : v);
            }
        }
    }
    if (s == 2 && n == 256 * 256) {
        /* the pieces' colours (skins3d.c), two rows of columns, in the empty right half of the shirt's texture: of any like
           it, as his Kaioken has the same shirt and hair in other colours, and nothing is drawn with an empty part */
        static const uint8_t k[10][3] = {{250, 250, 255}, {255, 190, 60}, {52, 56, 72}, {150, 154, 168}, {235, 60, 50},
                                         {60, 120, 230}, {250, 135, 45}, {205, 210, 222}, {120, 205, 255}};
        uint32_t any = 0;
        for (uint32_t i = 0; i < n; i++)
            if ((i & 255) >= 136) any |= px[i];
        for (uint32_t i = 0; !any && i < n; i++)
            if ((i & 255) >= 136) {
                const uint8_t *q = k[((i & 255) - 136) / 24 + (i >> 15) * 5];
                px[i] = q[0] | (uint32_t)q[1] << 8 | (uint32_t)q[2] << 16;
            }
    }
}
