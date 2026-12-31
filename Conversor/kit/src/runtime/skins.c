/* Skins: the fighters' clothes in other colours, one's own in each of his forms. Only the picture changes: neither the
   fight nor what the two games of an online match compare knows of it.
   A costume is a few pictures of the disc's, known by the hash of their upload (Gs_TextureUploadHash); a skin says which
   part of the suit each one is, and the suit's colours in each form. The shades and the lines drawn over the cloth are
   kept: each texel's new colour is as much darker than its cloth's new one as it was than the old one.
   Who wears what is set from outside (skin_wear): the account's own things, and those the server says the rival has.
   IW_SKIN=n, IW_AURA=n (or n,m for both sides): for trying them. To find a costume's pictures: IW_TEX_DUMP, IW_PC_DEBUG. */
#include <pthread.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "rt.h"
#include "skins.h"

enum { SHIRT, TROUSERS, UNDER, BOOTS, FUR, PARTS };
typedef struct { uint64_t hash; uint32_t from, shade; uint8_t part; } Cloth;      /* 0xRRGGBB: the cloth's lit colour and, when of another hue, its shade */
static const Cloth k_goku[] = {                                                   /* his first costume */
    {0x9d6350419cc297a1ull, 0xd97619, 0x9e5510, SHIRT}, {0x76b7d384f5dd7101ull, 0xd97619, 0x9e5510, TROUSERS},
    {0x24825cd8b3409f12ull, 0x3c5191, 0x293969, UNDER}, {0x3619419398ea3867ull, 0x405482, 0, BOOTS},
    /* Kaioken: in greys, the red is the light's */
    {0x1d623dd439670a47ull, 0xf3f3f3, 0, SHIRT}, {0xfb99507654cf062full, 0xf3f3f3, 0, TROUSERS},
    {0x54446c6e3310f408ull, 0xffffff, 0, UNDER}, {0xc10a3dce3c1339ecull, 0xffffff, 0, BOOTS},
    /* Super Saiyan, and the second */
    {0xa769b01ce70e3bb9ull, 0xcc9920, 0x9e5510, SHIRT}, {0x7551e8c2a1a35099ull, 0xcc9920, 0x9e5510, TROUSERS},
    {0xf21c8cfcd18f32ccull, 0x8998ca, 0x293969, UNDER}, {0x521f08661796d8b9ull, 0x7280bf, 0, BOOTS},
    /* the third (the last two the same) */
    {0xbf0418a48c76da33ull, 0xd3b212, 0x9e5510, SHIRT}, {0x12d6fb2be414f565ull, 0xd3b212, 0x9e5510, TROUSERS},
    /* the fourth: the trousers; the belt, the wrist bands and the boots; the fur */
    {0x8ab8f9001ff70037ull, 0xccbd01, 0, TROUSERS}, {0x0b22ea942e928ff4ull, 0x565479, 0x66676d, UNDER},
    {0xb77276e18bd336afull, 0x555379, 0x4c4c4c, BOOTS}, {0x6c6081089d626f32ull, 0xc64251, 0, FUR},
    {0x9ebe1d93979d0a97ull, 0xc64251, 0, FUR}, {0x7fc6e2b13b16fa4eull, 0xc64251, 0, FUR}, {0x49fb51790bf1a900ull, 0xc64251, 0, FUR},
    {0}};

/* a suit in one form: the cloth's colours (0: as the game has it), and those of the pieces (skins3d.c) */
typedef struct { uint32_t cloth[PARTS], c[SK_SOLIDS]; } Look;
typedef struct { const char *name; Look look[6]; } Skin;
static const Skin k_skins[SKIN_DEMON] = {
    {"GOKU BLACK GOLD", {
        {{0x35354a, 0x35354a, 0xe0a828, 0xe0a828}, {0x2c2c40, 0xe8b038, 0x181822, 0x8a6a2c, 0xffd860, 0xfff0b0, 0x8a1c2c, 0xd8d4c8, 0xffd860, 0xfff4c8}}, {{0x6a3038, 0x6a3038, 0xffc860, 0xffc860}, {0x6a2830, 0xffc050, 0x3a1218, 0xa06030, 0xff8040, 0xffe0a0, 0x3a1218, 0xf0d0b0, 0xff9050, 0xffe8b0}},
        {{0x35354a, 0x35354a, 0xffd040, 0xffd040}, {0x30304a, 0xffd040, 0x1a1a28, 0xa88430, 0xfff080, 0xfffbd0, 0xc87818, 0xf0ecdc, 0xffe870, 0xfffad8}}, {{0x2a2a52, 0x2a2a52, 0xffe070, 0xffe070}, {0x26264e, 0xffe070, 0x141430, 0xa89040, 0x70d8ff, 0xf0fcff, 0x3a58c0, 0xf0f0f4, 0x90e0ff, 0xf4fcff}},
        {{0x4a2a10, 0x4a2a10, 0xffe070, 0xffe070}, {0x3c2414, 0xffd850, 0x1c100a, 0xb88830, 0xfff4a0, 0xffffe0, 0xe08818, 0xfff4d8, 0xfff090, 0xfffbe0}}, {{0x202028, 0x202028, 0xe0a828, 0xe0a828, 0x8a1420}, {0x1e1e28, 0xe8b030, 0x101016, 0x8a6424, 0xff3040, 0xffc070, 0x8a1420, 0xd8ccb0, 0xff5040, 0xffe0a0}},
    }},
    /*   shirt     trousers  under     boots          MAIN      TRIM      DARK      METAL     LIGHT1    LIGHT2    ACCENT    SILVER    GLASS     GLOW */
    {"GOKU ASTRONAUT", {
        {{0xf4f4fa, 0xf4f4fa, 0xf08028, 0xb8bcc8}, {0xfafaff, 0xffbe3c, 0x343848, 0x969aa8, 0xeb3c32, 0x3c78e6, 0xfa872d, 0xcdd2de, 0x78cdff, 0xd8f4ff}},
        {{0xffe8e0, 0xffe8e0, 0x70202c, 0x503038}, {0xfff0ea, 0xff7048, 0x4c1820, 0x8c6468, 0xffe060, 0xff9040, 0xd02830, 0xf0c8c0, 0xff9080, 0xffe8c8}},
        {{0x2c62d8, 0x2c62d8, 0xffc838, 0xf0f2fa}, {0x3a78f0, 0xffcc3c, 0x142250, 0xb8c4e0, 0xffe878, 0x58e0ff, 0xf6f8ff, 0xf0f4ff, 0xffdc64, 0xfff4b0}},
        {{0x34246a, 0x34246a, 0x30d8e8, 0xc0c8e8}, {0x5238a8, 0x3ce4f4, 0x180f38, 0x8c88c0, 0x9cf8ff, 0xd070ff, 0x24b8e0, 0xd4dcff, 0x78f0ff, 0xc8ffff}},
        {{0xffc93c, 0xffc93c, 0xf8f4ea, 0xf8f4ea}, {0xffcf48, 0xfffaf0, 0x2a3c78, 0xa89470, 0x58f0ff, 0x2c78e8, 0xff7a1c, 0xf0f2fa, 0xffa820, 0xfffbe0}},
        {{0x34343e, 0x34343e, 0xb01c28, 0x50505e, 0x44444f}, {0x3e3e4a, 0xe8eaf2, 0x16161c, 0x9a9eac, 0xff5020, 0xffa040, 0xc8202c, 0xc4c8d4, 0xff5038, 0xffe0a0}},
    }},
    {"GOKU DEMON", {
        {{0xf4f4fa, 0xf4f4fa, 0xf08028, 0xb8bcc8}, {0xfafaff, 0xffbe3c, 0x343848, 0x969aa8, 0xeb3c32, 0x3c78e6, 0xfa872d, 0xcdd2de, 0x78cdff, 0xd8f4ff}},
        {{0xffe8e0, 0xffe8e0, 0x70202c, 0x503038}, {0xfff0ea, 0xff7048, 0x4c1820, 0x8c6468, 0xffe060, 0xff9040, 0xd02830, 0xf0c8c0, 0xff9080, 0xffe8c8}},
        {{0x2c62d8, 0x2c62d8, 0xffc838, 0xf0f2fa}, {0x3a78f0, 0xffcc3c, 0x142250, 0xb8c4e0, 0xffe878, 0x58e0ff, 0xf6f8ff, 0xf0f4ff, 0xffdc64, 0xfff4b0}},
        {{0x34246a, 0x34246a, 0x30d8e8, 0xc0c8e8}, {0x5238a8, 0x3ce4f4, 0x180f38, 0x8c88c0, 0x9cf8ff, 0xd070ff, 0x24b8e0, 0xd4dcff, 0x78f0ff, 0xc8ffff}},
        {{0x3c2c34, 0x3c2c34, 0xffb428, 0xd89018}, {0x4c3640, 0xffbe30, 0x120c10, 0xb87818, 0xff6a18, 0xfff0a0, 0xff8c1c, 0xffe088, 0xffb030, 0xfff6c8}},
        {{0x2c2434, 0x2c2434, 0xd8c8a0, 0x3a2e3c, 0xb81c30}, {0x302434, 0xe8dcb8, 0x100a12, 0x8c7c60, 0xff2038, 0xffb040, 0xb0182c, 0xd4c49c, 0xff4050, 0xffd090}},
    }},
};
/* (the driving lesson's, but for the fourth's: painted, casual_paint.h) */
static const Look k_fourth = {{0, 0x4e7cac, 0x6e4826, 0xf0e8c0, 0}, {0}};
static int s_worn[2], s_aura[2], s_magic[2], s_env = -1;
static void both(const char *name, int *a, int max) {
    const char *e = getenv(name);
    if (!e) return;
    a[0] = atoi(e);
    e = strchr(e, ',');
    a[1] = e ? atoi(e + 1) : 0;
    for (int i = 0; i < 2; i++)
        if (a[i] < 0 || a[i] > max) a[i] = 0;
}
static void from_env(void) {
    if (s_env >= 0) return;
    s_env = getenv("IW_SKIN") || getenv("IW_AURA") || getenv("IW_MAGIC");
    both("IW_SKIN", s_worn, SKINS);
    both("IW_AURA", s_aura, AURAS);
    both("IW_MAGIC", s_magic, MAGICS);
}
static void *warm(void *arg);
void skin_wear(int side, int skin, int aura) {
    from_env();
    if (s_env || side < 0 || side > 1) return;
    const int was = s_worn[side];
    s_worn[side] = skin > 0 && skin <= SKINS ? skin : 0;
    if (s_worn[side] != was && s_worn[side] >= SKIN_DRIVER && pack_of(s_worn[side]) < 0) {
        pthread_t t;
        if (!pthread_create(&t, NULL, warm, (void *)(intptr_t)s_worn[side])) pthread_detach(t);
    }
    s_aura[side] = aura > 0 && aura <= AURAS ? aura : 0;
}
#ifdef PREVIEW_TEST
int skin_fx(void) { return !getenv("IW_NOFX"); }
#else
#include "config.h"
int skin_fx(void) { return g_cfg[CF_SKINFX]; }
#endif
int skin_worn(int side) { from_env(); return s_worn[side & 1]; }
int aura_worn(int side) { from_env(); return !s_aura[side & 1] && s_worn[side & 1] == SKIN_OLYMPUS && skin_fx() ? AURA_INFERNO : s_aura[side & 1]; }
void magic_wear(int side, int magic) {
    from_env();
    if (!s_env && side >= 0 && side <= 1) s_magic[side] = magic > 0 && magic <= MAGICS ? magic : 0;
}
int magic_worn(int side) { from_env(); return !s_magic[side & 1] && s_worn[side & 1] == SKIN_OLYMPUS && skin_fx() ? MAGIC_CRIMSON : s_magic[side & 1]; }

static uint32_t mix(uint32_t a, uint32_t b, float t);
static float ab(float v);
static float fr(float v);
static _Thread_local int s_supreme;         /* the colours asked for are a supreme one's */
#include "casual_paint.h"
#include "wild_paint.h"
#include "fox_paint.h"
#include "robes_paint.h"
static uint32_t drawn(const uint32_t *c, int which, float x, float y);
static void recolour(uint32_t *px, uint32_t n, uint32_t from, uint32_t to, int num, int den);
#include "demons_paint.h"
#include "packs_paint.h"
/* Goku's own two (the astronaut, the first demons), supreme */
static Look supreme_look(const Look *l, int pack) {
    const Fiend *f = &k_supreme[pack];
    Look o = *l;
    const uint32_t cloth[PARTS] = {f->cloth[D_TOP], f->cloth[D_LEGS], f->cloth[D_TRIM], f->cloth[D_BOOTS], 0};
    for (int i = 0; i < FUR; i++) if (o.cloth[i]) o.cloth[i] = cloth[i];
    const uint32_t c[SK_SOLIDS] = {f->plate, f->bone, mix(f->plate, 0, .6f), mix(f->bone, f->plate, .4f), f->fire, f->light, f->web, mix(f->bone, 0xffffff, .35f), o.c[SK_GLASS], f->light};
    memcpy(o.c, c, sizeof o.c);
    return o;
}
static int lum(int r, int g, int b);
#include "simple_paint.h"
uint32_t skin_side_look[2];
/* what a picture is for a skin: v as it is, or 0 when it is not one of its */
static uint32_t variant(uint64_t hash, uint32_t v);
uint32_t skin_variant(uint64_t hash, uint32_t v) {
    if (v & SK_GUESS) {
        const uint32_t his = v & 0x1FFF, other = skin_side_look[v & SK_GUESS_1 ? 1 : 0], w = his ? skin_variant(hash, his) : 0;
        return w ? w : other ? skin_variant(hash, other) : 0;
    }
    int sup;
    return variant(hash, sk_plain(v, &sup)) ? v : 0;
}
static uint32_t variant(uint64_t hash, uint32_t v) {
    if (v & SK_PALETTE) {
        /* (on Goku's own suits not the toon ramp, whose pass goes by with the pieces' look too: it is what shades them) */
        if ((SK_WHO(v)) != SKIN_ASTRONAUT && (SK_WHO(v)) != SKIN_DEMON) return v;
        for (const Cloth *c = k_goku; hash && c->hash; c++) if (c->hash == hash) return v;
        return 0;
    }
    if ((v & 7) >= RICH_FORM) return hash && (SK_WHO(v)) >= SK_DEMONS && (demon_cloth((int)((SK_WHO(v)) - SK_DEMONS) % DEMONS, hash) || (SK_WHO(v) >= SK_DEMONS + DEMONS * PACK_OLIMPO && SK_WHO(v) < SK_DEMONS + DEMONS * PACK_TOP && greek_more((int)(SK_WHO(v) - SK_DEMONS) % DEMONS, hash))) ? v : 0;
    if ((SK_WHO(v)) >= SK_DEMONS) return hash && demon_cloth(pack_look((int)(SK_WHO(v))) % DEMONS, hash) ? v : 0;
    if ((SK_WHO(v)) >= SKIN_RANGER && skin_chr((int)(SK_WHO(v))) != CHR_GOKU) return hash && wild_cloth((int)(SK_WHO(v)), hash) ? v : 0;
    for (const Cloth *c = k_goku; hash && c->hash; c++)
        if (c->hash == hash) return v;
    if (hash && (SK_WHO(v)) == SKIN_POSTBOY)
        for (int i = 0; k_piccolo[i].hash; i++) if (k_piccolo[i].hash == hash) return v;
    return 0;
}
static int lum(int r, int g, int b) { return 2 * r + 5 * g + b; }
static void recolour(uint32_t *px, uint32_t n, uint32_t from, uint32_t to, int num, int den) {
    int fr = from >> 16 & 255, fg = from >> 8 & 255, fb = from & 255, full = lum(fr, fg, fb);
    for (uint32_t i = 0; i < n; i++) {
        uint8_t *p = (uint8_t *)&px[i];
        int l = lum(p[0], p[1], p[2]);
        /* the cloth's own hue, at any shade: the rest (skin, red trims, white) stays */
        int dr = p[0] * full - fr * l, dg = p[1] * full - fg * l, db = p[2] * full - fb * l, far = 34 * full;
        if (p[3] || abs(dr) > far || abs(dg) > far || abs(db) > far) continue;
        for (int k = 0; k < 3; k++) {
            int v = (int)(to >> (16 - 8 * k) & 255) * l / full * num / den;
            p[k] = (uint8_t)(v > 255 ? 255 : v);
        }
        p[3] = 1;   /* (done: its new hue may be like another cloth's; put back below) */
    }
}
/* (the GPU back end) a texture just decoded, RGBA, from the upload of this hash, for the look v */
static void palette(int skin, int form, const Look *l, uint32_t *px, uint32_t w, uint32_t h);
static void solids(const uint32_t *c, uint32_t *px, uint32_t w, uint32_t h);
void skin_texture(uint64_t hash, uint32_t v, uint32_t *px, uint32_t w, uint32_t h) {
    v = sk_plain(v, &s_supreme);
    const uint32_t s = SK_WHO(v), form = (v & 7) < 6 ? v & 7 : 0, n = w * h;
    if (s >= SK_DEMONS && s < SK_DEMONS + DEMONS * (PACK_TOP + 1)) {
        if ((v & 7) >= RICH_FORM) { if (!(v & SK_PALETTE)) simple_texture((int)s - SK_DEMONS, (v & 7) == RICH_FORM, hash, px, w, h); return; }
        if (v & SK_PALETTE) demon_palette(pack_look((int)s), (int)form, px, w, h);
        else demon_texture(pack_look((int)s), (int)form, hash, px, w, h);
        return;
    }
    if (!s || s > SKINS) return;
    if (s >= SKIN_RANGER && skin_chr((int)s) != CHR_GOKU && !(v & SK_PALETTE)) { wild_texture((int)s, hash, px, w, h); return; }
    if ((s == SKIN_DRIVER || s == SKIN_POSTBOY) && !(v & SK_PALETTE) && form != 5) { casual_texture((int)s, (int)form, hash, px, w, h); return; }
    const Look *l = s == SKIN_NOMAD || s == SKIN_COAT_GOKU ? &k_robe_look[s == SKIN_COAT_GOKU][form == 1] : s >= SKIN_DRIVER ? &k_fourth : &k_skins[s - 1].look[form];
    Look own;
    if (s_supreme) own = supreme_look(l, s == SKIN_ASTRONAUT ? PACK_SPACE : PACK_DEMON), l = &own;
    if (v & SK_PALETTE) { palette((int)s, (int)form, l, px, w, h); return; }
    for (const Cloth *c = k_goku; c->hash; c++) {
        if (c->hash != hash || !l->cloth[c->part]) continue;
        uint8_t *a = malloc(n);
        if (!a) return;
        for (uint32_t i = 0; i < n; i++) { a[i] = (uint8_t)(px[i] >> 24); px[i] &= 0xFFFFFF; }
        recolour(px, n, c->from, l->cloth[c->part], 1, 1);
        if (c->shade) recolour(px, n, c->shade, l->cloth[c->part], 7, 10);
        for (uint32_t i = 0; c->part == BOOTS && s >= SKIN_NOMAD && i < n; i++) {      /* (the red cords of his boots: leather, darker) */
            uint8_t *p = (uint8_t *)&px[i];
            const uint32_t to = l->cloth[BOOTS];
            if (p[3] == 1 || p[0] < 60 || p[0] < 2 * p[1] || p[0] < 2 * p[2]) continue;
            for (int j = 0; j < 3; j++) p[j] = (uint8_t)((to >> (16 - 8 * j) & 255) * p[0] * 6 / 2550);
        }
        for (uint32_t i = 0; i < n; i++) px[i] = (px[i] & 0xFFFFFF) | (uint32_t)a[i] << 24;
        free(a);
    }
}

/* whole clothes are drawn finer than the picture they stand in for. That takes a while: once for each skin and each light
   (light_of), by a thread of its own as soon as it is worn, so that no fight waits for it */
enum { FINE = 1024 };
static uint32_t *s_fine[SKINS + 1][3];
static pthread_mutex_t s_fine_mx = PTHREAD_MUTEX_INITIALIZER;
static const uint32_t *fine(int skin, int light) {
    pthread_mutex_lock(&s_fine_mx);
    uint32_t *p = s_fine[skin][light];
    if (!p && (p = malloc((size_t)FINE * FINE * 4)) != NULL) {
        palette(skin, light, &k_fourth, p, FINE, FINE);      /* (a form with that light has its number) */
        for (int i = 0; i < FINE * FINE; i++) p[i] |= 0xFF000000u;
        s_fine[skin][light] = p;
    }
    pthread_mutex_unlock(&s_fine_mx);
    return p;
}
static void *warm(void *arg) {
    const int skin = (int)(intptr_t)arg;
    fine(skin, 0);
    for (int light = 1; light < 3; light++)
        for (int form = 0; form < 6; form++) if (light_of(skin, form) == light) { fine(skin, light); break; }
    return NULL;
}
/* *px, w by h, in its place: 1 when it is */
int skin_large(uint32_t v, uint32_t **px, uint32_t *w, uint32_t *h) {
    v = sk_plain(v, &s_supreme);
    const uint32_t s = SK_WHO(v), form = (v & 7) < 6 ? v & 7 : 0;
    if (v & SK_PALETTE && ((s >= SK_DEMONS + DEMONS * PACK_NATAL && s < SK_DEMONS + DEMONS * PACKS) || (s_supreme && s >= SK_DEMONS && (pack_look((int)s) == CYCLOPS || ep_drawn(pack_look((int)s)))))) {       /* (what is knitted and tied has fine lines) */
        const int look = pack_look((int)s), once = s_supreme && (look == CYCLOPS || ep_drawn(look)), side = once ? FINE : 256;
        uint32_t *q = malloc((size_t)side * side * 4);
        if (!q) return 0;
        if (once) {                             /* (painted once) */
            static uint32_t *all[4];
            uint32_t **at = &all[look == CYCLOPS ? 0 : look % DEMONS - 23], *done;
            pthread_mutex_lock(&s_fine_mx);
            done = *at;
            if (!done && (done = *at = malloc((size_t)side * side * 4)) != NULL) demon_palette(look, (int)form, done, side, side);
            if (done) memcpy(q, done, (size_t)side * side * 4);
            pthread_mutex_unlock(&s_fine_mx);
        } else demon_palette(look, (int)form, q, 256, 256);
        for (int i = 0; i < side * side; i++) q[i] |= 0xFF000000u;
        free(*px);
        *px = q, *w = *h = side;
        return 1;
    }
    if (!(v & SK_PALETTE) || s < SKIN_DRIVER || s > SKINS || pack_of((int)s) >= 0) return 0;
    const uint32_t *from = fine((int)s, light_of((int)s, (int)form));
    uint32_t *q = from ? malloc((size_t)FINE * FINE * 4) : NULL;
    if (!q) return 0;
    memcpy(q, from, (size_t)FINE * FINE * 4);
    solids(s >= SKIN_RANGER ? robe_colours((int)s, light_of((int)s, (int)form)) : piece_colours((int)s == SKIN_POSTBOY, (int)form), q, FINE, FINE);
    free(*px);
    *px = q, *w = *h = FINE;
    return 1;
}

/* ---- the pieces' picture: the plain colours in the first quarter, then twelve squares drawn here (skins.h) */
static uint32_t mix(uint32_t a, uint32_t b, float t) {
    t = t < 0 ? 0 : t > 1 ? 1 : t;
    uint32_t o = 0;
    for (int k = 0; k < 24; k += 8) o |= (uint32_t)((float)(a >> k & 255) * (1 - t) + (float)(b >> k & 255) * t + .5f) << k;
    return o;
}
static float ab(float v) { return v < 0 ? -v : v; }
static float fr(float v) { return v - (float)(int)v; }
static uint32_t drawn(const uint32_t *c, int which, float x, float y) {
    const float dx = x - .5f, dy = y - .5f, r = sqrtf(dx * dx + dy * dy);
    switch (which) {
    case P_PANEL: {   /* plates with seams and rivets */
        float sx = ab(fr(x * 2) - .5f), sy = ab(fr(y * 2) - .5f), rx = ab(sx - .4f), ry = ab(sy - .4f);
        if (sx > .47f || sy > .47f) return mix(c[SK_MAIN], c[SK_DARK], .75f);
        if (rx * rx + ry * ry < .0016f) return c[SK_METAL];
        return mix(c[SK_MAIN], c[SK_DARK], .06f + .12f * fr(y * 2));
    }
    case P_VENT: return fr(y * 5) < .55f ? c[SK_DARK] : mix(c[SK_METAL], c[SK_DARK], fr(y * 5) - .55f);
    case P_HEX: {
        float u = x * 5, v = y * 5 * .866f + (float)((int)(x * 5) & 1) * .5f, a = ab(fr(u) - .5f), b = ab(fr(v) - .5f);
        return a > .42f || b > .42f ? c[SK_LIGHT2] : mix(c[SK_DARK], c[SK_MAIN], 1 - (a + b));
    }
    case P_CORE: {    /* a reactor: its light, the ring, its teeth */
        if (r < .17f) return mix(0xffffff, c[SK_GLOW], r * 6);
        if (r < .27f) return mix(c[SK_GLOW], c[SK_LIGHT1], (r - .17f) * 10);
        if (r < .31f) return c[SK_DARK];
        if (r < .42f) return (ab(dx) < .05f || ab(dy) < .05f || ab(ab(dx) - ab(dy)) < .06f) ? c[SK_LIGHT1] : c[SK_TRIM];
        return c[SK_METAL];
    }
    case P_SCREEN: {  /* a trace and two bars */
        float w = .35f + .16f * (ab(fr(x * 3) - .5f) * 4 - 1) * (x > .25f && x < .75f ? 1.f : .15f);
        if (ab(y - w) < .045f) return c[SK_GLOW];
        if (y > .68f && y < .76f && x > .1f && x < .7f) return c[SK_TRIM];
        if (y > .82f && y < .9f && x > .1f && x < .45f) return c[SK_LIGHT1];
        return mix(c[SK_LIGHT2], c[SK_DARK], .55f + .2f * (fr(y * 12) > .5f));
    }
    case P_STRIPE: return fr(x * 4 + y * 1.0001f) < .5f ? c[SK_ACCENT] : c[SK_DARK];
    case P_STAR: {    /* a star in a ring */
        float a = ab(dx) + ab(dy) + 3.2f * (ab(dx) < ab(dy) ? ab(dx) : ab(dy));
        if (a < .34f) return mix(c[SK_GLOW], c[SK_TRIM], a * 2.4f);
        if (r > .36f && r < .43f) return c[SK_TRIM];
        return mix(c[SK_DARK], c[SK_MAIN], r);
    }
    case P_BOLT: {    /* lightning along x */
        float w = .5f + .2f * (ab(fr(x * 2.5f) - .5f) * 4 - 1), d = ab(y - w);
        return d < .05f ? 0xffffff : d < .12f ? c[SK_TRIM] : mix(c[SK_TRIM], c[SK_MAIN], .55f + d);
    }
    case P_SCALE: {
        float u = x * 5 + ((int)(y * 6) & 1) * .5f, a = fr(u) - .5f, b = fr(y * 6), d = a * a * 3 + b * b;
        return d > .85f ? c[SK_DARK] : mix(c[SK_ACCENT], c[SK_MAIN], d);
    }
    case P_BLADE: return y < .12f ? c[SK_GLOW] : y < .3f ? c[SK_TRIM] : mix(c[SK_TRIM], c[SK_METAL], (y - .3f) * 1.3f);
    case P_HORN: return mix(mix(c[SK_DARK], c[SK_TRIM], y * 1.4f), c[SK_METAL], fr(y * 5) < .2f ? .6f : 0);
    case P_RAY: return mix(c[SK_GLOW], c[SK_LIGHT1], ab(y - .5f) * 2);
    }
    return c[SK_MAIN];
}
/* the plain colours, in the picture's first quarter */
static void solids(const uint32_t *c, uint32_t *px, uint32_t w, uint32_t h) {
    for (uint32_t y = 0; y < h / 4; y++)
        for (uint32_t x = 0; x < w; x++) {
            const uint32_t k = x * 8 / w + 8 * (y * 8 / h), o = c[k < SK_SOLIDS ? k : 0];
            px[y * w + x] = (o >> 16 & 255) | (o & 0xFF00) | (o & 255) << 16 | 0xFF000000u;
        }
}
static void palette(int skin, int form, const Look *l, uint32_t *px, uint32_t w, uint32_t h) {
    const int casual = skin >= SKIN_DRIVER;
    const uint32_t *k10 = skin >= SKIN_RANGER ? robe_colours(skin, light_of(skin, form)) : casual ? piece_colours(skin == SKIN_POSTBOY, form) : l->c;
    for (uint32_t y = 0; y < h; y++)
        for (uint32_t x = 0; x < w; x++) {
            const float u = ((float)x + .5f) / (float)w, v = ((float)y + .5f) / (float)h;
            uint32_t c;
            if (v < .25f) {
                const uint32_t k = (uint32_t)(u * 8) + 8 * (uint32_t)(v * 8);
                c = !casual && k == SK_SHADE ? mix(k10[SK_MAIN], 0x181420, .24f) : !casual && k == SK_FOLD ? mix(k10[SK_MAIN], 0x100c14, .82f) : k10[k < SK_SOLIDS ? k : 0];
            } else if (casual)
                c = skin == SKIN_RANGER ? fox_drawn(k10, u, v) : skin > SKIN_RANGER ? robes_drawn(skin - SKIN_MONK, k10, u, v) : casual_drawn(k10, skin == SKIN_POSTBOY, u, v);
            else
                c = drawn(l->c, P_FIRST + (int)(u * 4) + 4 * (int)((v - .25f) * 4), fr(u * 4), fr((v - .25f) * 4));
            px[y * w + x] = (c >> 16 & 255) | (c & 0xFF00) | (c & 255) << 16;
        }
}
