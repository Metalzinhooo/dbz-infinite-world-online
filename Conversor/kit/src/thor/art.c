/* The game's own pictures, read from the player's disc (see art.h).
 * The disc's .AFS archives hold numbered files: #AMT is a list of pictures, #AMB a list of files. A picture is 4-bit or
 * 8-bit with a palette, or 32-bit; its pixels and its palette each come after 32 bytes of the PS2's own header. */
#include "art.h"
#include "thor.h"
#include <fcntl.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <unistd.h>

static int s_fd = -1;
#ifdef __SWITCH__
static FILE *s_fp;
#endif
static uint64_t s_afs[2];
static uint32_t u32(const uint8_t *p) { uint32_t v; memcpy(&v, p, 4); return v; }
static uint32_t u16(const uint8_t *p) { return (uint32_t)(p[0] | p[1] << 8); }
static int rd(void *d, size_t n, uint64_t o) {
#ifdef __SWITCH__
    if (!s_fp) return 0;
    if (fseeko(s_fp, (off_t)o, SEEK_SET) != 0) return 0;
    size_t got = 0;
    while (got < n) { size_t r = fread((uint8_t *)d + got, 1, n - got, s_fp); if (r == 0) return 0; got += r; }
    return 1;
#else
    return pread(s_fd, d, n, o) == (ssize_t)n;
#endif
}

/* a name in an ISO 9660 folder: where it is and its size */
static int lookup(uint32_t lsn, uint32_t size, const char *name, uint32_t *l, uint32_t *n) {
    if (size > 1u << 20) return 0;
    uint8_t *d = malloc(size);
    int ok = 0;
    size_t nl = strlen(name);
    if (d && rd(d, size, (uint64_t)lsn * 2048))
        for (uint32_t o = 0; o + 34 < size && !ok;) {
            uint32_t len = d[o];
            if (!len) { o = (o / 2048 + 1) * 2048; continue; }
            if (o + len > size) break;
            uint32_t k = d[o + 32];
            if (k >= nl && o + 33 + k <= size && !memcmp(d + o + 33, name, nl) && (k == nl || d[o + 33 + nl] == ';')) {
                *l = u32(d + o + 2);
                *n = u32(d + o + 10);
                ok = 1;
            }
            o += len;
        }
    free(d);
    return ok;
}
int art_open(const char *iso) {
    uint8_t pv[2048];
    uint32_t l, n, ul, un;
#ifdef __SWITCH__
    s_fp = fopen(iso, "rb");
    if (!s_fp) return -1;
    s_fd = 1;
#else
    s_fd = thor_open(iso);
    if (s_fd < 0) return -1;
#endif
    if (rd(pv, 2048, 16 * 2048) && lookup(u32(pv + 158), u32(pv + 166), "USR", &ul, &un)) {
        static const char *const nm[3] = {"DATA_CMN.AFS", "DATA_USA.AFS", "DATA_ENG.AFS"};   /* (ENG: the European game's) */
        for (int i = 0; i < 3; i++)
            if (lookup(ul, un, nm[i], &l, &n)) s_afs[i > 0] = (uint64_t)l * 2048;
        if (s_afs[0] && s_afs[1]) return 0;
    }
#ifdef __SWITCH__
    if (s_fp) { fclose(s_fp); s_fp = NULL; }
#else
    close(s_fd);
#endif
    s_fd = -1;
    return -1;
}

static Img *img(int w, int h) {
    Img *i = malloc(sizeof *i);
    if (!i) return NULL;
    i->w = w;
    i->h = h;
    i->px = calloc((size_t)w * (size_t)h, 4);
    if (!i->px) { free(i); return NULL; }
    return i;
}
void art_free(Img *i) { if (i) { free(i->px); free(i); } }

/* A mod's picture whose maker left its 256 colours out of the order the PS2 keeps them in (Budokai 4's title): px, shown
 * with the colours pal, is put right when that makes it clearly smoother, and its grain (colours mixed by dots) is
 * smoothed, edges kept. Such pictures also say 255 for solid, where the PS2 says 128: the callers look at that first. */
int art_restore(uint32_t *px, const uint32_t pal[256], int w, int h) {
    static const int R = 3;
    uint32_t key[1024];
    int16_t to[1024];
    memset(to, -1, sizeof to);
    for (int i = 0; i < 256; i++) {
        uint32_t k = (pal[i] * 2654435761u) >> 22;
        while (to[k] >= 0 && key[k] != pal[i]) k = (k + 1) & 1023;
        if (to[k] < 0) { key[k] = pal[i]; to[k] = (int16_t)((i & ~0x18) | (i & 8) << 1 | (i & 16) >> 1); }
    }
    size_t n = (size_t)w * (size_t)h;
    uint32_t *o = malloc(n * 4);
    float *g = malloc(n * 3 * sizeof *g);
    uint64_t was = 0, now = 0;
    if (!o || !g) { free(o); free(g); return 0; }
    for (size_t i = 0; i < n; i++) {
        uint32_t k = (px[i] * 2654435761u) >> 22;
        while (to[k] >= 0 && key[k] != px[i]) k = (k + 1) & 1023;
        o[i] = to[k] < 0 ? px[i] : pal[to[k]];
        if (i % (size_t)w)
            for (int c = 0; c < 24; c += 8) {
                was += (uint64_t)abs((int)(px[i] >> c & 255) - (int)(px[i - 1] >> c & 255));
                now += (uint64_t)abs((int)(o[i] >> c & 255) - (int)(o[i - 1] >> c & 255));
            }
    }
    if (now * 4 >= was * 3) { free(o); free(g); return 0; }
    for (int y = 0; y < h; y++)   /* the picture blurred a little: which neighbours are of the same thing */
        for (int x = 0; x < w; x++)
            for (int c = 0; c < 3; c++) {
                static const float f[5] = {0.061f, 0.242f, 0.394f, 0.242f, 0.061f};
                float v = 0;
                for (int j = -2; j <= 2; j++)
                    for (int i = -2; i <= 2; i++) {
                        int yy = y + j < 0 ? 0 : y + j >= h ? h - 1 : y + j, xx = x + i < 0 ? 0 : x + i >= w ? w - 1 : x + i;
                        v += f[j + 2] * f[i + 2] * (float)(o[yy * w + xx] >> (8 * c) & 255);
                    }
                g[((size_t)y * (size_t)w + (size_t)x) * 3 + (size_t)c] = v;
            }
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            const float *a = g + ((size_t)y * (size_t)w + (size_t)x) * 3;
            float sum[3] = {0, 0, 0}, all = 0;
            for (int j = -R; j <= R; j++)
                for (int i = -R; i <= R; i++) {
                    int yy = y + j, xx = x + i;
                    if (yy < 0 || yy >= h || xx < 0 || xx >= w) continue;
                    const float *b = g + ((size_t)yy * (size_t)w + (size_t)xx) * 3;
                    float d = (a[0] - b[0]) * (a[0] - b[0]) + (a[1] - b[1]) * (a[1] - b[1]) + (a[2] - b[2]) * (a[2] - b[2]);
                    if (d > 4000) continue;
                    float k = expf(-(float)(i * i + j * j) / 5.1f - d / 968.0f);
                    uint32_t q = o[yy * w + xx];
                    all += k;
                    for (int c = 0; c < 3; c++) sum[c] += k * (float)(q >> (8 * c) & 255);
                }
            uint32_t q = o[y * w + x] & 0xFF000000u;
            for (int c = 0; c < 3; c++) q |= (uint32_t)(sum[c] / all + 0.5f) << (8 * c);
            px[y * w + x] = q;
        }
    free(o);
    free(g);
    return 1;
}

static uint32_t color(const uint8_t *p) {   /* the PS2's alpha: 128 is solid */
    uint32_t a = p[3] >= 128 ? 255 : (uint32_t)p[3] * 255 / 128;
    return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | a << 24;
}
Img *art_decode(const uint8_t *b, uint32_t n, uint32_t index) {
    if (n < 0x20 || memcmp(b, "#AMT", 4)) return NULL;
    uint32_t cnt = u32(b + 16), tab = u32(b + 20);
    if (index >= cnt || tab > n || (uint64_t)tab + 4ull * cnt > n) return NULL;
    uint32_t p = u32(b + tab + 4 * index);
    if (p > n - 0x30) return NULL;
    uint32_t psm = u32(b + p + 8), w = u16(b + p + 16), h = u16(b + p + 18);
    uint64_t d = (uint64_t)u32(b + p + 20) + 32, c = (uint64_t)u32(b + p + 36) + 32;
    uint64_t bytes = psm == 0x14 ? (uint64_t)w * h / 2 : psm == 0x13 ? (uint64_t)w * h : psm == 0 ? (uint64_t)w * h * 4 : 0;
    uint32_t colors = psm == 0x14 ? 16 : psm == 0x13 ? 256 : 0;
    if (!bytes || w > 1024 || h > 1024 || d + bytes > n || (colors && c + 4ull * colors > n)) return NULL;
    uint32_t pal[256];
    int odd = colors == 256;
    for (uint32_t i = 0; i < colors; i++) {
        uint32_t k = colors == 256 ? (i & ~0x18u) | (i & 8) << 1 | (i & 16) >> 1 : i;   /* (the PS2 keeps 256 colours in 8 x 2 blocks) */
        pal[i] = color(b + c + 4 * k);
        if (b[c + 4 * k + 3] != 255) odd = 0;
    }
    Img *o = img((int)w, (int)h);
    if (!o) return NULL;
    for (uint32_t i = 0; i < w * h; i++)
        o->px[i] = !colors ? color(b + d + 4 * i) : colors == 256 ? pal[b[d + i]] : pal[(b[d + i / 2] >> (i % 2 * 4)) & 15];
    if (odd) art_restore(o->px, pal, (int)w, (int)h);
    return o;
}
uint8_t *art_file(int afs, int file, uint32_t *n) {
    uint8_t e[8];
    if (s_fd < 0 || !rd(e, 8, s_afs[afs]) || memcmp(e, "AFS", 4) || (uint32_t)file >= u32(e + 4) || !rd(e, 8, s_afs[afs] + 8 + 8 * (uint64_t)file)) return NULL;
    *n = u32(e + 4);
    uint8_t *b = *n >= 32 && *n <= 8u << 20 ? malloc(*n) : NULL;
    if (b && !rd(b, *n, s_afs[afs] + u32(e))) { free(b); b = NULL; }
    return b;
}
Img *art_load(int afs, int file, int sub, int index) {
    uint8_t e[8];
    if (s_fd < 0 || !rd(e, 8, s_afs[afs]) || memcmp(e, "AFS", 4) || (uint32_t)file >= u32(e + 4) || !rd(e, 8, s_afs[afs] + 8 + 8 * (uint64_t)file)) return NULL;
    uint64_t at = s_afs[afs] + u32(e);
    uint32_t n = u32(e + 4);
    if (n < 32) return NULL;
    if (sub >= 0) {   /* a part of an #AMB */
        uint8_t h[32];
        if (!rd(h, 32, at) || memcmp(h, "#AMB", 4) || (uint32_t)sub >= u32(h + 16) || !rd(e, 8, at + u32(h + 20) + 16 * (uint64_t)sub)) return NULL;
        at += u32(e);
        n = u32(e + 4);
    }
    if (n < 0x60 || n > 8u << 20) return NULL;
    uint8_t *b = malloc(n);
    Img *o = b && rd(b, n, at) ? art_decode(b, n, (uint32_t)index) : NULL;
    free(b);
    return o;
}

Img *art_crop(const Img *s, int x, int y, int w, int h) {
    if (!s || x < 0 || y < 0 || w < 1 || h < 1 || x + w > s->w || y + h > s->h) return NULL;
    Img *o = img(w, h);
    for (int j = 0; o && j < h; j++) memcpy(o->px + j * w, s->px + (y + j) * s->w + x, (size_t)w * 4);
    return o;
}
/* Catmull-Rom going up, an average going down; colours weighted by their alpha, so that edges keep no halo */
static float kernel(float x) {
    x = fabsf(x);
    return x < 1 ? (1.5f * x - 2.5f) * x * x + 1 : x < 2 ? ((-0.5f * x + 2.5f) * x - 4) * x + 2 : 0;
}
static void pass(const float *src, int sn, float *dst, int dn, int lines, int ss, int ls, int ds, int dls) {
    float r = (float)sn / (float)dn, f = r > 1 ? r : 1;
    for (int i = 0; i < dn; i++) {
        float c = ((float)i + 0.5f) * r - 0.5f;
        int a = (int)ceilf(c - 2 * f), z = (int)floorf(c + 2 * f);
        float sum = 0;
        for (int k = a; k <= z; k++) sum += kernel(((float)k - c) / f);
        for (int l = 0; l < lines; l++)
            for (int q = 0; q < 4; q++) {
                float v = 0;
                for (int k = a; k <= z; k++) v += src[(l * ls + (k < 0 ? 0 : k >= sn ? sn - 1 : k) * ss) * 4 + q] * kernel(((float)k - c) / f);
                dst[(l * dls + i * ds) * 4 + q] = v / sum;
            }
    }
}
Img *art_scale(const Img *s, int w, int h, int flip) {
    if (!s || w < 1 || h < 1) return NULL;
    Img *o = img(w, h);
    float *a = malloc((size_t)s->w * (size_t)s->h * 16), *b = malloc((size_t)w * (size_t)s->h * 16), *c = malloc((size_t)w * (size_t)h * 16);
    if (o && a && b && c) {
        for (int i = 0; i < s->w * s->h; i++) {
            uint32_t p = s->px[i];
            float al = (float)(p >> 24) / 255.0f;
            for (int q = 0; q < 3; q++) a[i * 4 + q] = (float)(p >> (8 * q) & 255) * al;
            a[i * 4 + 3] = al;
        }
        pass(a, s->w, b, w, s->h, 1, s->w, 1, w);
        pass(b, s->h, c, h, w, w, 1, w, 1);
        for (int y = 0; y < h; y++)
            for (int x = 0; x < w; x++) {
                const float *v = c + (y * w + x) * 4;
                float al = v[3] < 0 ? 0 : v[3] > 1 ? 1 : v[3];
                uint32_t p = (uint32_t)(al * 255 + 0.5f) << 24;
                for (int q = 0; q < 3 && al > 0.002f; q++) {
                    float k = v[q] / al;
                    p |= (uint32_t)(k < 0 ? 0 : k > 255 ? 255 : k + 0.5f) << (8 * q);
                }
                o->px[y * w + (flip ? w - 1 - x : x)] = p;
            }
    }
    free(a); free(b); free(c);
    return o;
}
