/* The shop's fighters in three dimensions: the game's own model of him, read from the player's disc, in the clothes on
   sale (painted by skins.c, the pieces by skins3d.c: what is seen here is what is worn in a fight), turning slowly.
   Nothing here is shared with the fight: skins3d.c is compiled in once more, with its own state, for this thread alone.

   A model is an #AMO, its pictures the #AMT after it. Its first #AMG: the bones (80 bytes each: a quaternion, a
   translation, a scale, flags, its mesh, its child, sibling and parent), and the meshes, groups of VIF packets as the
   fight sends them (skins3d.c) after the numbers of the picture and of the toon ramp. The skin is a list for each bone:
   its vertices in the bone's space, how far they follow it, and where in those packets each goes.

   A thread of its own reads, dresses and draws, only while somebody looks (preview_get). */
#include <math.h>
#include <pthread.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#define g_aura_shot preview_aura_shot
#define pose_begin preview_pose_begin
#define pose_begin_wheel preview_pose_begin_wheel
#define pose_node preview_pose_node
#define pose_probe preview_pose_probe
#define pose_end preview_pose_end
#define skin_vif preview_skin_vif
#define skin_vif_waits preview_skin_vif_waits
#define skin_worn preview_worn
#define aura_worn preview_aura
#define skin_wear preview_wear
#undef IW_PC_DEBUG
#include "rt.h"
static int s_wears;
int preview_worn(int side) { return side ? 0 : s_wears; }
int preview_aura(int side) { (void)side; return 0; }
void preview_wear(int side, int skin, int aura) { (void)side, (void)skin, (void)aura; }
#include "skins3d.c"
#undef OUT
#include "art.h"
#include "preview.h"
void skin_texture(uint64_t hash, uint32_t v, uint32_t *px, uint32_t w, uint32_t h);
uint32_t skin_variant(uint64_t hash, uint32_t v);
uint64_t Gs_BytesHash(const uint8_t *p, uint32_t n);

typedef struct { float p[3], n[3], u, v; int loose; } Vtx;
static int s_none_loose, *s_is_loose = &s_none_loose;       /* (skins3d.c's s_loose, once it is there) */
typedef struct { uint32_t *px; int w, h; } Tex;
enum { TONES = 32 };
typedef struct { int first, n; uint8_t list, both; int16_t tex, glass; uint32_t tint; uint8_t dim[TONES][3]; } Run;     /* tex -1: the tint alone; glass: 0 to 128; dim: what each light, from the shade on, takes from the colour */
typedef struct { Vtx *v; Run *r; Tex tex[40]; int nv, nr, ntex, capv, capr; float foot, top, wide; } Model;

static uint32_t w32(const uint8_t *p) { uint32_t v; memcpy(&v, p, 4); return v; }
static float f32(const uint8_t *p) { float v; memcpy(&v, p, 4); return v; }

/* ---- turns: x y z w */
typedef struct { float x, y, z, w; } Quat;
static Quat qmul(Quat a, Quat b) {
    return (Quat){a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y, a.w * b.y - a.x * b.z + a.y * b.w + a.z * b.x,
                  a.w * b.z + a.x * b.y - a.y * b.x + a.z * b.w, a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z};
}
static V3 qrot(Quat q, V3 v) {
    const V3 u = {q.x, q.y, q.z}, t = mul(cross(u, v), 2);
    return add(add(v, mul(t, q.w)), cross(u, t));
}
static Quat about(V3 a, float deg) { const float h = deg * .00872665f, s = sinf(h); a = unit(a); return (Quat){a.x * s, a.y * s, a.z * s, cosf(h)}; }
static Quat towards(Quat a, Quat b, float k) {             /* (as the game mixes them) */
    if (a.x * b.x + a.y * b.y + a.z * b.z + a.w * b.w < 0) k = -k;
    const float j = 1 - fabsf(k);
    Quat q = {a.x * j + b.x * k, a.y * j + b.y * k, a.z * j + b.z * k, a.w * j + b.w * k};
    const float l = 1 / sqrtf(q.x * q.x + q.y * q.y + q.z * q.z + q.w * q.w);
    return (Quat){q.x * l, q.y * l, q.z * l, q.w * l};
}
typedef struct { Quat q; V3 o; } Bone;
static Bone on(Bone up, Quat q, V3 t) { return (Bone){qmul(up.q, q), add(up.o, qrot(up.q, t))}; }

/* ---- the model */
static Model *s_m;                                         /* the one being made */
static int s_tex;                                          /* what the strips that come are painted with */
static int s_glassy;
static uint32_t s_tint;
static uint8_t s_dim[TONES][3];
static void put(const float *v, int n, int per, int list) {
    Model *m = s_m;
    if (n < 3 || !m) return;
    if (m->nv + n > m->capv) {
        const int c = m->capv * 2 + 4096 + n;
        Vtx *q = realloc(m->v, (size_t)c * sizeof *q);
        if (!q) return;
        m->v = q, m->capv = c;
    }
    if (m->nr == m->capr) {
        const int c = m->capr * 2 + 512;
        Run *q = realloc(m->r, (size_t)c * sizeof *q);
        if (!q) return;
        m->r = q, m->capr = c;
    }
    m->r[m->nr] = (Run){m->nv, n, (uint8_t)list, per != 12, (int16_t)s_tex, (int16_t)s_glassy, s_tint, {{0}}};
    if (per == 12) memcpy(m->r[m->nr].dim, s_dim, sizeof s_dim);
    m->nr++;
    for (int i = 0; i < n; i++, v += per) {
        Vtx *o = &m->v[m->nv++];
        o->loose = *s_is_loose;
        memcpy(o->p, v, 12);
        if (per == 12) memcpy(o->n, v + 4, 12);
        else o->n[0] = o->n[1] = o->n[2] = 0;
        if (per == 4) { o->u = o->v = 0; continue; }
        o->u = v[per - 4], o->v = v[per - 3];
    }
}
static int add_tex(Model *m, uint32_t *px, int w, int h) { /* (half its size: he is small here) */
    if (m->ntex == 40) { free(px); return -1; }
    while (w > 64 && h > 32) {
        for (int y = 0; y < h / 2; y++)
            for (int x = 0; x < w / 2; x++) {
                const uint32_t a = px[2 * y * w + 2 * x], b = px[2 * y * w + 2 * x + 1], c = px[(2 * y + 1) * w + 2 * x], d = px[(2 * y + 1) * w + 2 * x + 1];
                const uint32_t lo = (a & 0xFF00FF) + (b & 0xFF00FF) + (c & 0xFF00FF) + (d & 0xFF00FF), hi = (a >> 8 & 0xFF00FF) + (b >> 8 & 0xFF00FF) + (c >> 8 & 0xFF00FF) + (d >> 8 & 0xFF00FF);
                px[y * (w / 2) + x] = (lo >> 2 & 0xFF00FF) | (hi >> 2 & 0xFF00FF) << 8;
            }
        w /= 2, h /= 2;
        if (w <= 128) break;
    }
    m->tex[m->ntex] = (Tex){px, w, h};
    return m->ntex++;
}
static int s_palette;
static uint32_t s_skin_look;
/* what skins3d.c sends: a register (the pieces' picture, or the clothes' again), a material (glass or not), a strip */
static void took(const uint32_t *w, uint32_t n) {
    static int was;
    static uint32_t tint;
    static uint8_t dim[TONES][3];
    if (n == 12 && w[3] == 0x50000002u) {
        if (w[10] != 0x7D) return;
        if (w[8] & SK_PALETTE) {
            if (s_palette < 0) {
                enum { FINE = 512 };
                uint32_t *px = s_m->ntex < 40 ? calloc(FINE * FINE, 4) : NULL;
                if (px) {
                    skin_texture(0, w[8], px, FINE, FINE);
                    for (int i = 0; i < FINE * FINE; i++) px[i] |= 0xFF000000u;
                    s_m->tex[s_palette = s_m->ntex++] = (Tex){px, FINE, FINE};
                }
            }
            was = s_tex, tint = s_tint, s_tex = s_palette, s_tint = 0xFFFFFFFFu;       /* (the pieces have colours of their own: of the cloth's, how dark its shade is and not its hue) */
            memcpy(dim, s_dim, sizeof dim);
            for (int k = 0; k < TONES; k++) {
                int less = 0;
                for (int j = 0; j < 3; j++) less += dim[k][j] > dim[TONES - 1][j] ? dim[k][j] - dim[TONES - 1][j] : 0;
                memset(s_dim[k], less / 3, 3);
            }
        } else if (s_tex == s_palette) s_tex = was, s_tint = tint, memcpy(s_dim, dim, sizeof dim);
        return;
    }
    if (n > 8 && (w[3] >> 24 & 0x7F) == 0x6C && (w[3] & 0xBFFF) == 0x8000) {
        const uint32_t nv = w[5] & 0xFFFF;
        if (nv && n >= 8 + 12 * nv) put((const float *)&w[8], (int)nv, 12, w[4] == 0);
        return;
    }
    s_glassy = 0;
    for (uint32_t i = 0; i < n;) {
        const uint32_t code = w[i++], end = i + data_words(code);
        if (code >> 24 == 0x50) for (uint32_t k = i; k + 3 < end; k += 4) if (w[k + 2] == 0x42 && w[k] == 0x64) s_glassy = (int)w[k + 1];
        i = end;
    }
}
static const uint8_t *s_file; static uint32_t s_size;
static int s_round;                                        /* hair of its own, under a hat */
static int in(uint64_t at, uint64_t n) { return at + n <= s_size; }
/* the meshes of a bone, whole from m on; b: where its vertices are not in the model's own space yet */
static void meshes(uint8_t *d, uint32_t o, const Bone *b, const int *pic, const uint8_t (*ramp)[TONES][3], int npic) {
    if (!in(o, 8)) return;
    const uint32_t ng = w32(d + o), t = w32(d + o + 4);
    for (uint32_t g = 0; g < ng && in(o + t + 4 * g, 4); g++) {
        const uint32_t p = o + w32(d + o + t + 4 * g);
        if (!in(p, 0xa0)) return;
        const int32_t base = (int32_t)w32(d + p + 8), toon = (int32_t)w32(d + p + 12);
        const uint32_t n = 4 * (w32(d + p + 0x90) & 0xFFFF);
        if (!in(p + 0xa0, 4ull * n)) return;
        const uint32_t *w = (const uint32_t *)(const void *)(d + p + 0xa0);
        uint32_t c = 0xFF000000u;
        for (int k = 0; k < 3; k++) { const float f = f32(d + p + 0x30 + 4 * (uint32_t)k); c |= (uint32_t)(f < 0 ? 0 : f > 1 ? 255 : f * 255) << (8 * k); }
        s_tex = base >= 0 && base < npic ? pic[base] : -1, s_glassy = 0, s_tint = c;
        if (toon >= 0 && toon < npic) memcpy(s_dim, ramp[toon], sizeof s_dim);
        else memset(s_dim, 0, sizeof s_dim);
        s_mesh = 0 /* OUT */;
        memset(&s_set, 0, sizeof s_set);
        s_set.w[0] = HEADER, s_set.w[2] = 0x300DC018u, s_set.w[45] = 0x50000002u, s_set.w[48] = 0x42, s_set.w[52] = 0x47, s_set.n = 54;
        memcpy(s_con, &s_set.w[3], sizeof s_con);
        s_p = &s_passes[0], s_look = s_skin_look;
        for (uint32_t i = 0; i < n;) {
            const uint32_t at = i, code = w[i++], cmd = code >> 24 & 0x7F, words = data_words(code);
            if (i + words > n) break;
            if (cmd == 0x6C && (code & 0xBFFF) == 0x8000) {
                const uint32_t nv = w[at + 2] & 0xFFFF, per = nv ? (words - 4) / nv : 0;
                float *v = (float *)(void *)(d + p + 0xa0 + 4 * (at + 5));
                if ((per == 12 || per == 8 || per == 4) && words == 4 + per * nv) {        /* (4: places alone, the black under some hair) */
                    for (uint32_t k = 0; b && k < nv; k++) {
                        float *q = v + per * k;
                        const V3 a = add(b->o, qrot(b->q, s_round ? round_in_hat((V3){q[0], q[1], q[2]}) : (V3){q[0], q[1], q[2]}));
                        memcpy(q, &a, 12);
                        if (per == 12) { const V3 e = qrot(b->q, (V3){q[4], q[5], q[6]}); memcpy(q + 4, &e, 12); }
                    }
                    if (per == 4) s_tex = -1;
                    if (per == 4 ? !natal_black(&w[at], 1 + words, took) : !strip(&w[at], 1 + words, took)) put(v, (int)nv, (int)per, w[at + 1] == 0);
                }
            }
            i += words;
        }
        mesh_end(took);
    }
}
/* how he stands: each bone turned from the way the model was made (his arms straight out), about an axis of the model's */
typedef struct { int bone; V3 axis; float deg; int own; } Turn;     /* own: the axis is the bone's */
static int kid(const int *up, int n, int of, int after) { for (int i = after + 1; i < n; i++) if (up[i] == of) return i; return -1; }
static void model_free(Model *m) {
    if (!m) return;
    for (int i = 0; i < m->ntex; i++) free(m->tex[i].px);
    free(m->v), free(m->r), free(m);
}
/* one of them read, to be put in a pose: d his model's file (raw: the same, whole, when he moves: each picture starts from
   it), m what is made of it; move: the game's own stance for a fight, each channel's bone in chan's place (-1: it stays) */
typedef struct {
    uint8_t *d, *raw, *move, *hair;                      /* hair: what is worn on the head from a file of its own (Hercule's) */
    uint32_t nhair;
    int hairtex;
    uint32_t n;
    Model *m;
    int chr, form, skin, other, pic, npic, palette, frames, tex[32], chan[NODES];
    uint32_t look, tracks, each, nmove;
    uint8_t ramp[32][TONES][3];
} Rig;
static void rig_free(Rig *r) { if (r) free(r->d), free(r->raw), free(r->move), free(r->hair), model_free(r->m), memset(r, 0, sizeof *r); }
/* USR/DATA_CMN.AFS: the files of their fighting moves, (#BSK, #AMM, #AMM, #AMM); the first move of the first #AMM is the
   stance. An #AMM: how many moves at +16, its channels at +24, their names (32 bytes each) at +28; a move is 16 bytes at
   +32: ?, flags, frames, where two tracks for each channel are, turns and places. A track: 0, 1, how many keys; a key: its
   frame, and x y z, for a turn 16 bits each, 180 degrees 32768, about x first, then y, then z. Of the ?, bit 16: a third track for each, of sizes (kept as they are) */
static const uint16_t k_stance[DEMONS] = {477, 363, 336, 327, 310, 204, 510, 742, 699, 663, 643, 204, 582, 670, 204, 628, 677, 492, 572, 597, 565, 204, 605, 260, 80, 87, 96, 114, 203, 166, 176, 183, 227, 220, 128, 159, 107, 619, 684, 612, 547, 589};
static void rig_stance(Rig *r) {
    uint32_t n;                                            /* (those with none of their own stand as the game's own moves have it, file 204; Frieza's is his fourth) */
    const int all = r->chr < DEMONS && k_stance[r->chr] == 204;
    uint8_t *b = r->chr < DEMONS ? art_file(ART_CMN, k_stance[r->chr], &n) : NULL;
    if (!b || n < 64 || memcmp(b, "#AMB", 4) || w32(b + 16) < 2) { free(b); return; }
    uint32_t mv = r->chr == 23 ? 3 : 0;
#ifdef PREVIEW_TEST
    if (getenv("IW_TRY")) mv = (uint32_t)atoi(getenv("IW_TRY"));
#endif
    const uint32_t at = w32(b + w32(b + 20) + (all ? 0 : 16)), size = w32(b + w32(b + 20) + (all ? 4 : 20)), names = w32(r->raw + 0x24), nb = w32(r->raw + 0x10);
    const uint8_t *a = b + at;
    if ((uint64_t)at + size <= n && size > 64 && !memcmp(a, "#AMM", 4) && w32(a + 16) > mv + 1 && nb <= NODES && (uint64_t)names + 32 * nb <= r->n) {
        const uint32_t nc = w32(a + 24), na = w32(a + 28), end = w32(a + 32 + 16 * mv + 28);
        r->tracks = w32(a + 32 + 16 * mv + 12), r->each = w32(a + 32 + 16 * mv) & 16 ? 12 : 8, r->frames = (int)w32(a + 32 + 16 * mv + 8);
        if ((uint64_t)na + 32 * nc <= size && end <= size && r->tracks + r->each * nc <= end && r->frames > 1 && (r->move = malloc(end))) {
            memcpy(r->move, a, end), r->nmove = end;
            for (uint32_t i = 0; i < nb; i++) {            /* (XGOK_BODY and XGKG_BODY are one: what is after the first _) */
                char u[33] = {0}, v[33] = {0};
                memcpy(u, r->raw + names + 32 * i, 32);
                const char *x = strchr(u, '_');
                r->chan[i] = -1;
                for (uint32_t c = 0; x && c < nc && r->chan[i] < 0; c++) {
                    memcpy(v, a + na + 32 * c, 32);
                    const char *y = strchr(v, '_');
                    if (y && !strcmp(x, y)) r->chan[i] = (int)c;
                }
            }
        }
    }
    free(b);
}
static Quat euler(const uint8_t *k) {
    int16_t a[3];
    memcpy(a, k, 6);
    const float u = 180 / 32768.f;
    return qmul(qmul(about((V3){0, 0, 1}, (float)a[2] * u), about((V3){0, 1, 0}, (float)a[1] * u)), about((V3){1, 0, 0}, (float)a[0] * u));
}
/* what a bone does at a frame: 1 its turn is q, 2 its place is t */
static int moved(const Rig *r, int bone, float frame, Quat *q, V3 *t) {
    int did = 0;
    if (!r->move || r->chan[bone] < 0) return 0;
    for (int place = 0; place < (bone == 1 ? 2 : 1); place++) {   /* (the hips alone go anywhere: the rest keep their length) */
        const uint32_t o = w32(r->move + r->tracks + r->each * (uint32_t)r->chan[bone] + 4 * (uint32_t)place), size = place ? 16 : 8;
        if (!o || (uint64_t)o + 12 > r->nmove) continue;
        const uint32_t nk = w32(r->move + o + 8);
        if (!nk || nk > 4096 || (uint64_t)o + 12 + size * nk > r->nmove) continue;
        const uint8_t *k = r->move + o + 12;
#define KEY_AT(i) (place ? (float)w32(k + 16 * (i)) : (float)(k[8 * (i)] | k[8 * (i) + 1] << 8))
        uint32_t i = 0;
        while (i + 1 < nk && KEY_AT(i + 1) <= frame) i++;
        const uint32_t j = i + 1 < nk ? i + 1 : i;
        const float a = KEY_AT(i), z = KEY_AT(j), f = z > a && frame > a ? fminf((frame - a) / (z - a), 1) : 0;
#undef KEY_AT
        if (place) {
            float u[3], v[3];
            memcpy(u, k + 16 * i + 4, 12), memcpy(v, k + 16 * j + 4, 12);
            *t = (V3){u[0] + (v[0] - u[0]) * f, u[1] + (v[1] - u[1]) * f, u[2] + (v[2] - u[2]) * f};
        } else *q = towards(euler(k + 8 * i + 2), euler(k + 8 * j + 2), f);
        did |= 1 << place;
    }
    return did;
}
static int rig_load(Rig *r, int skin, int form, int moves) {
    static const uint16_t goku[6] = {373, 375, 377, 379, 381, 383};        /* USR/DATA_CMN.AFS: his first costume, each of his forms */
    static const uint16_t trunks[2] = {644, 646}, vegeta[4] = {701, 703, 707, 705};      /* (and as Super Saiyans) */
    /* (a pack's: the fighter * 16 + his form) */
    const int who = moves || pack_of(skin) >= 0 || skin_all(skin) ? form >> 4 : -1;
    if (who >= DEMONS) return 0;
    form &= 15;
    const int chr = who >= 0 ? who : skin ? skin_chr(skin) : CHR_GOKU, pic = chr == CHR_PICCOLO, other = chr != CHR_GOKU && !pic, file = who >= 0 ? k_fit[k_fit_of[who][form < 6 ? form : 5]].file : pic ? 573 : chr == CHR_TRUNKS ? trunks[form & 1] : chr == CHR_VEGETA ? vegeta[form & 3] : chr == CHR_KRILLIN ? 548 : goku[form];
    uint32_t n, tn;
    uint8_t *d = art_file(ART_CMN, file, &n), *t = art_file(ART_CMN, file + 1, &tn);
    Model *m = calloc(1, sizeof *m);
    uint8_t (*ramp)[TONES][3] = r->ramp;
    int *tex = r->tex, nt = 0;
    r->d = d, r->n = n, r->m = m, r->chr = chr, r->form = form, r->skin = skin, r->other = other, r->pic = pic, r->palette = -1;
    for (int i = 0; i < NODES; i++) r->chan[i] = -1;
    if (!d || !t || !m || n < 0x40 || memcmp(d, "#AMO", 4) || tn < 0x40 || memcmp(t, "#AMT", 4)) { free(t); return 0; }
    s_wears = skin;
    r->look = s_skin_look = skin ? sk_wear(skin, chr, form) : 0;
    nt = (int)w32(t + 16);
    if (nt > 32) nt = 32;
    for (int i = 0; i < nt; i++) {
        tex[i] = -1;
        const uint32_t p = w32(t + w32(t + 20) + 4 * (uint32_t)i);
        if (p > tn - 0x30) continue;
        const uint32_t psm = w32(t + p + 8), w = w32(t + p + 16) & 0xFFFF, h = w32(t + p + 16) >> 16, at = w32(t + p + 20) + 32, bytes = psm == 0x14 ? w * h / 2 : w * h;
        Img *q = art_decode(t, tn, (uint32_t)i);
        if (!q) continue;
        uint32_t seen = 0;                                 /* (his black hair's says 0 all over: the game does not look at it) */
        for (int k = 0; k < q->w * q->h; k++) seen |= q->px[k];
        for (int k = 0; !(seen >> 24) && k < q->w * q->h; k++) q->px[k] |= 0xFF000000u;
        if (q->w == 64 && q->h == 64)                      /* (a toon ramp, it may be: from the shade on the left to the light) */
            for (int k = 0; k < TONES; k++) for (int j = 0; j < 3; j++) ramp[i][k][j] = (uint8_t)(q->px[32 * 64 + 2 * k] >> (8 * j));
        const uint64_t hash = (uint64_t)at + bytes <= tn ? Gs_BytesHash(t + at, bytes) : 0;
        if (skin && skin_variant(hash, s_skin_look)) skin_texture(hash, s_skin_look, q->px, (uint32_t)q->w, (uint32_t)q->h);
        tex[i] = add_tex(m, q->px, q->w, q->h);
        q->px = NULL;
        art_free(q);
    }
    r->npic = nt;
    free(t);
    if (chr == 15) {                                       /* (#AMB: the hair's #AMO, its #AMT) */
        uint32_t hn;
        uint8_t *b = art_file(ART_CMN, 620, &hn);
        if (b && hn > 64 && !memcmp(b, "#AMB", 4) && w32(b + 16) == 2 && (uint64_t)w32(b + 20) + 32 <= hn) {
            const uint8_t *e = b + w32(b + 20);
            const uint32_t at = w32(e), len = w32(e + 4), ta = w32(e + 16), tl = w32(e + 20);
            if ((uint64_t)at + len <= hn && (uint64_t)ta + tl <= hn && len > 0x40 && !memcmp(b + at, "#AMO", 4) && (r->hair = malloc(len))) {
                memcpy(r->hair, b + at, len), r->nhair = len, r->hairtex = -1;
                Img *q = art_decode(b + ta, tl, 0);
                if (q) {
                    uint32_t seen = 0;
                    for (int k = 0; k < q->w * q->h; k++) seen |= q->px[k];
                    for (int k = 0; !(seen >> 24) && k < q->w * q->h; k++) q->px[k] |= 0xFF000000u;
                    r->hairtex = add_tex(m, q->px, q->w, q->h);
                    q->px = NULL, art_free(q);
                }
            }
        }
        free(b);
    }
    if (moves) {
        if (!(r->raw = malloc(n))) return 0;
        memcpy(r->raw, d, n);
        rig_stance(r);
    }
    return 1;
}
/* frame: of his stance; below 0 as the shop shows him */
static int rig_pose(Rig *r, float frame) {
    uint8_t *d = r->d;
    Model *m = r->m;
    const int chr = r->chr, form = r->form, other = r->other, pic = r->pic, nt = r->npic, *tex = r->tex;
    const uint32_t n = r->n;
    int ok = 0;
    if (r->raw) memcpy(d, r->raw, n);
    s_is_loose = &s_loose;
    m->nv = m->nr = 0;
    s_m = m, s_file = d, s_size = n, s_palette = r->palette, s_wears = r->skin, s_skin_look = r->look;
    const uint32_t g = w32(d + (w32(d + 0x1c) & 0xFFFFFF));
    if (!in(g, 32) || memcmp(d + g, "#AMG", 4)) goto out;
    const uint32_t nb = w32(d + g + 16), bt = w32(d + g + 20);
    if (nb > NODES || nb < 40 || !in(g + bt, 80ull * nb)) goto out;
    int up[NODES];
    Bone rest[NODES], now[NODES];
    Quat q0[NODES], turn[NODES];
    V3 t0[NODES];
    for (uint32_t i = 0; i < nb; i++) {
        const uint8_t *b = d + g + bt + 80 * i;
        const uint32_t pa = w32(b + 64);
        memcpy(&q0[i], b, 16), memcpy(&t0[i], b + 16, 12);
        up[i] = pa ? (int)((pa - bt) / 80) : -1;
        if (up[i] >= (int)i) goto out;
        rest[i] = up[i] < 0 ? (Bone){q0[i], t0[i]} : on(rest[up[i]], q0[i], t0[i]);
        turn[i] = (Quat){0, 0, 0, 1};
    }
    int node[2][J_SHOULDER_HALF], head;
    if (other) {
        if (!skeleton(up, (int)nb, left_first(chr, form), node, &head)) goto out;
        const V3 X = {1, 0, 0}, Y = {0, 1, 0}, Z = {0, 0, 1};
        for (int s = 0; s < 2; s++) {
            const int *j = node[s];
            const float w = s ? -1.f : 1.f;
            const Turn k[] = {{j[J_BLADE], Z, 7 * w, 0}, {j[J_SHOULDER], Z, 56 * w, 0}, {j[J_ARM], X, 14 * w, 1}, {j[J_ELBOW], Z, 30, 1}, {j[J_THIGH] - 1, Z, -7 * w, 0}, {j[J_THIGH], Y, -14 * w, 0}, {j[J_ANKLE], Z, 7 * w, 0}};
            for (unsigned i = 0; i < sizeof k / sizeof *k; i++) {
                const Quat r = rest[k[i].bone].q, back = {-r.x, -r.y, -r.z, r.w};
                turn[k[i].bone] = about(k[i].own ? k[i].axis : qrot(back, k[i].axis), k[i].deg);
            }
        }
    } else {
        const int la = kid(up, (int)nb, 9, 17), x = la > 0 ? kid(up, (int)nb, 1, la) : -1, ll = x > 0 && up[x + 1] != x ? kid(up, (int)nb, 1, x) : x;
        const int e = la > 0 ? (pic ? kid(up, (int)nb, la + 2, la + 3) : la + 3) : -1;
        if (la < 0 || ll < 0 || e < 0 || ll + 3 >= (int)nb) goto out;
        const V3 X = {1, 0, 0}, Y = {0, 1, 0}, Z = {0, 0, 1};
        const Turn k[] = {{10, Z, 7, 0}, {la, Z, -7, 0}, {11, Z, 58, 0}, {la + 1, Z, -58, 0}, {12, X, 14, 1}, {la + 2, X, -14, 1}, {13, Z, 30, 1}, {e, Z, 30, 1},
                          {2, Z, -7, 0}, {ll, Z, 7, 0}, {3, Y, -14, 0}, {ll + 1, Y, 14, 0}, {5, Z, 7, 0}, {ll + 3, Z, -7, 0}, {9, X, -3, 0}, {17, X, 3, 0}};
        for (unsigned i = 0; i < sizeof k / sizeof *k; i++) {
            const Quat r = rest[k[i].bone].q, back = {-r.x, -r.y, -r.z, r.w};
            turn[k[i].bone] = about(k[i].own ? k[i].axis : qrot(back, k[i].axis), k[i].deg);
        }
    }
    int live = 0;
    Quat turned[NODES];
    for (uint32_t i = 0; frame >= 0 && i < nb; i++) live |= moved(r, (int)i, frame, &turned[i], &t0[i]) & 1;
    for (uint32_t i = 0; live && i < nb; i++) turn[i] = (Quat){0, 0, 0, 1};
    for (uint32_t i = 2; i + 4 < nb; i++) {                /* a tail, straight out behind him in the file: hanging, its end curled up */
        static const float bend[4] = {-24, -34, 48, 56};
        if (up[i] != 1 || rest[i].o.z > -.8f || rest[i].o.x > .1f || rest[i].o.x < -.1f || up[i + 1] != (int)i || up[i + 2] != (int)i + 1 || up[i + 3] != (int)i + 2) continue;
        for (int j = 0; j < 4; j++) {
            const Quat r = rest[i + j].q, back = {-r.x, -r.y, -r.z, r.w};
            turn[i + j] = about(qrot(back, (V3){1, 0, 0}), bend[j]);
        }
        break;
    }
    for (uint32_t i = 2; other && i + 2 < nb; i++) {       /* a sash's ends, straight out in the file: hanging */
        const int hips = node[0][J_SPINE], root = up[i] == hips ? (int)i : up[i];
        if (root < 2 || up[root] != hips || up[i + 1] != (int)i || up[i + 2] != (int)i + 1) continue;
        int no = turn[root].w < .999f;                     /* (not what carries his chest, nor what hangs already) */
        for (int q = node[0][J_CHEST]; q > 0; q = up[q]) no |= q == root;
        const V3 d = unit(sub(rest[i + 2].o, rest[i + 1].o));
        if (no || fabsf(d.y) > .6f) continue;
        const Quat r = rest[i].q, back = {-r.x, -r.y, -r.z, r.w};
        turn[i] = about(qrot(back, unit(cross(d, (V3){0, -1, 0}))), 78);
    }
    for (uint32_t i = 0; i < nb; i++) {                    /* (from here on the way each bone is turned, whole) */
        V3 same;
        turn[i] = !live || !(moved(r, (int)i, frame, &turned[i], &same) & 1) ? qmul(q0[i], turn[i]) : turned[i];
    }
    s_now.n = s_now.nout = 0;
    for (uint32_t i = 0; i < nb; i++) {
        now[i] = up[i] < 0 ? (Bone){turn[i], t0[i]} : on(now[up[i]], turn[i], t0[i]);
        const V3 a = qrot(now[i].q, (V3){1, 0, 0}), b = qrot(now[i].q, (V3){0, 1, 0}), c = qrot(now[i].q, (V3){0, 0, 1}), o = now[i].o;
        const float M[16] = {a.x, a.y, a.z, 0, b.x, b.y, b.z, 0, c.x, c.y, c.z, 0, o.x, o.y, o.z, 1};
        pose_node((int)i, up[i], M);
    }
    Pose *p = &s_pose[0];
    s_posed = 0;
    p->side = 0, p->chr = chr, p->costume = 0, p->form = form, p->seq = 1;
    pose_end(d);
    if (!take(0)) goto out;
    s_side = 0, s_matched = 1, s_passes[0].cloth.n = 0;
    for (uint32_t i = 0; i < nb; i++) {                    /* the skin, into the packets */
        const uint32_t ms = w32(d + g + bt + 80 * i + 52);
        if (!ms || !in(g + ms, 16) || !w32(d + g + ms + 8)) continue;
        const uint32_t s = g + w32(d + g + ms + 8);
        for (uint32_t k = 0, c = w32(d + s + 12); k < c && in(s + 16 + 32 * k, 32); k++) {
            const uint8_t *e = d + s + 16 + 32 * k;
            const Quat q = towards(q0[i], turn[i], f32(e));
            const Bone b = up[i] < 0 ? (Bone){q, t0[i]} : on(now[up[i]], q, t0[i]);
            for (int kind = 0; kind < 2; kind++) {
                const uint32_t many = w32(e + 4 + 8 * kind), size = kind ? 16 : 32;
                uint32_t from = g + w32(e + 8 + 8 * kind);
                for (uint32_t v = 0; v < many && in(from, size); v++, from += size) {
                    float f[8];
                    memcpy(f, d + from, size);
                    const uint32_t to = g + (w32(d + from + 12) & ~15u);
                    if (!in(to, size)) continue;
                    const V3 a = add(b.o, qrot(b.q, (V3){f[0], f[1], f[2]}));
                    memcpy(d + to, &a, 12);
                    if (!kind) { const V3 r = qrot(b.q, (V3){f[4], f[5], f[6]}); memcpy(d + to + 16, &r, 12); }
                }
            }
        }
    }
    for (uint32_t i = 0; i < nb; i++) {
        const uint32_t ms = w32(d + g + bt + 80 * i + 52), st = ms && in(g + ms, 16) ? w32(d + g + ms + 4) : 0;
        if (chr == 15 && (i == 47 || i == 48)) continue;   /* (what Hercule flies with: only then) */
        if (st) meshes(d, g + st, i ? &now[i] : NULL, tex, (const uint8_t (*)[TONES][3])r->ramp, nt);
    }
    if (r->hair) {
        uint8_t *h = malloc(r->nhair);
        if (h) {
            memcpy(h, r->hair, r->nhair);
            s_file = h, s_size = r->nhair;
            const uint32_t a = w32(h + (w32(h + 0x1c) & 0xFFFFFF)), t = in(a, 32) ? a + w32(h + a + 20) : s_size, ms = in(t, 80) ? w32(h + t + 52) : 0;
            const uint32_t st = ms && in(a + ms, 16) ? w32(h + a + ms + 4) : 0;
            if (st) s_round = r->skin && pack_of(r->skin) == PACK_NATAL && tier_of(r->skin) < 3, meshes(h, a + st, &now[18], &r->hairtex, NULL, 1), s_round = 0;
            free(h);
            s_file = d, s_size = n;
        }
    }
    m->foot = 99, m->top = -99;
    for (int i = 0; i < m->nv; i++) if (!m->v[i].loose) m->foot = fminf(m->foot, m->v[i].p[1]), m->top = fmaxf(m->top, m->v[i].p[1]);
    ok = m->nv > 1000;
out:
    r->palette = s_palette;
    return ok;
}
static Model *model(int skin, int form) {
    Rig r = {0};
    Model *m = NULL;
    if (rig_load(&r, skin, form, 0) && rig_pose(&r, -1)) m = r.m, r.m = NULL;
    rig_free(&r);
    return m;
}

/* ---- the picture: twice as large, then averaged */
enum { MOST = 4 * (PREVIEW_W * PREVIEW_H > FIGHTER_W * FIGHTER_H ? PREVIEW_W * PREVIEW_H : FIGHTER_W * FIGHTER_H) };
static int s_wide = PREVIEW_W * 2, s_high = PREVIEW_H * 2;
static uint32_t s_px[MOST];
static float s_z[MOST];
static uint8_t s_a[MOST];                           /* how much of what is behind him glass alone hides */
typedef struct { float x, y, z, l, r, u, v; } Seen;
static Seen *s_seen; static int s_nseen;
static void tri(const Seen *a, const Seen *b, const Seen *c, const Run *r, const Tex *t) {
    const int WIDE = s_wide, HIGH = s_high;
    const float A = (b->x - a->x) * (c->y - a->y) - (c->x - a->x) * (b->y - a->y);
    if (fabsf(A) < 1e-4f) return;
    int x0 = (int)ceilf(fminf(a->x, fminf(b->x, c->x))), x1 = (int)floorf(fmaxf(a->x, fmaxf(b->x, c->x))), y0 = (int)ceilf(fminf(a->y, fminf(b->y, c->y))), y1 = (int)floorf(fmaxf(a->y, fmaxf(b->y, c->y)));
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 >= WIDE) x1 = WIDE - 1;
    if (y1 >= HIGH) y1 = HIGH - 1;
    const float k = 1 / A, ax = (b->y - c->y) * k, bx = (c->y - a->y) * k;
    for (int y = y0; y <= y1; y++) {
        const float fy = (float)y;
        for (int x = x0; x <= x1; x++) {
            const float fx = (float)x, wa = ((b->x - fx) * (c->y - fy) - (c->x - fx) * (b->y - fy)) * k, wb = ((c->x - fx) * (a->y - fy) - (a->x - fx) * (c->y - fy)) * k, wc = 1 - wa - wb;
            if (wa < 0 || wb < 0 || wc < 0) {
                if ((wa < 0 && ax <= 0) || (wb < 0 && bx <= 0) || (wc < 0 && ax + bx >= 0)) break;      /* (past its edge) */
                continue;
            }
            const float z = wa * a->z + wb * b->z + wc * c->z;
            const int at = y * WIDE + x;
            if (z <= s_z[at]) continue;
            uint32_t q = 0xFFFFFFFFu;
            if (t) {
                const int tx = (int)floorf((wa * a->u + wb * b->u + wc * c->u) * (float)t->w) & (t->w - 1), ty = (int)floorf((wa * a->v + wb * b->v + wc * c->v) * (float)t->h) & (t->h - 1);
                q = t->px[ty * t->w + tx];
                if (r->both && q >> 24 < 90) continue;
            }
            const float l = wa * a->l + wb * b->l + wc * c->l, rim = wa * a->r + wb * b->r + wc * c->r;
            const int tone = l <= -1 ? 0 : l >= 1 ? TONES - 1 : (int)((l * .5f + .5f) * (TONES - .01f));
            const float add_ = r->both || rim < .74f ? 0 : (rim - .74f) * 110;
            uint32_t o = 0xFF000000u;
            for (int i = 0; i < 3; i++) {
                float v = (float)(q >> (8 * i) & 255) * (float)(r->tint >> (8 * i) & 255) / 255 - (float)r->dim[tone][i];
                v = (v < 0 ? 0 : v) + add_;
                if (r->glass) v = v * (float)r->glass / 128 + (float)(s_px[at] >> (8 * i) & 255) * (1 - (float)r->glass / 128);
                o |= (uint32_t)(v > 255 ? 255 : v) << (8 * i);
            }
            s_px[at] = o;
            if (!r->glass) s_z[at] = z;
            else if (s_z[at] < -1e8f) s_a[at] = (uint8_t)(s_a[at] + (255 - s_a[at]) * (r->glass > 128 ? 128 : r->glass) / 128);
        }
    }
}
/* turn: once around is 1; near: 0 all of him, 1 from the belt up; flash: 0 to 1 */
static void draw(const Model *m, float turn, float near_, float flash, uint32_t *out) {
    const int WIDE = s_wide, HIGH = s_high;
    const float a = turn * 6.2831853f, ca = cosf(a), sa = sinf(a), tall = m->top - m->foot;
    const float most = m->wide > 0 ? (float)WIDE * .485f / m->wide : 1e9f, k = fminf((float)HIGH * ((m->wide > 0 ? .84f : .93f) / tall) * (1 + near_ * .72f), most), mid = m->foot + tall * (m->wide > 0 ? .47f : .5f + .22f * near_), tilt = .10f;
    if (m->nv > s_nseen) { free(s_seen); s_seen = malloc((size_t)m->nv * sizeof *s_seen); s_nseen = s_seen ? m->nv : 0; if (!s_seen) return; }
    const V3 L = unit((V3){-.55f, .62f, .75f});
    for (int i = 0; i < m->nv; i++) {
        const Vtx *v = &m->v[i];
        const float x = v->p[0] * ca + v->p[2] * sa, z = v->p[2] * ca - v->p[0] * sa, y = v->p[1] - mid, s = k * 60 / (60 - z);
        const float nx = v->n[0] * ca + v->n[2] * sa, nz = v->n[2] * ca - v->n[0] * sa;
        s_seen[i] = (Seen){WIDE / 2 + x * s, HIGH / 2 - (y - z * tilt) * s, z + y * tilt, nx * L.x + v->n[1] * L.y + nz * L.z, 1 - fabsf(nz), v->u, v->v};
    }
    memset(s_px, 0, sizeof s_px), memset(s_a, 0, sizeof s_a);
    for (int i = 0; i < WIDE * HIGH; i++) s_z[i] = -1e9f;
    for (int i = 0; i < 2 * m->nr; i++) {                  /* (glass after all that is not) */
        const Run *r = &m->r[i % m->nr];
        if (!r->glass != (i < m->nr)) continue;
        const Tex *t = r->tex >= 0 ? &m->tex[r->tex] : NULL;
        for (int j = 0; j + 2 < r->n; j += r->list ? 3 : 1) {
            const Seen *v = &s_seen[r->first + j];
            const float A = (v[1].x - v[0].x) * (v[2].y - v[0].y) - (v[2].x - v[0].x) * (v[1].y - v[0].y);
            if (!r->both && (!r->list && j & 1 ? A < 0 : A > 0)) continue;                             /* its back */
            tri(v, v + 1, v + 2, r, t);
        }
    }
    const float gx = WIDE / 2, gy = HIGH / 2 - (m->foot + .15f - mid) * k, rx = 3.4f * k, ry = rx * .24f;      /* the shadow he stands on */
    for (int y = 0; y < HIGH / 2; y++)
        for (int x = 0; x < WIDE / 2; x++) {
            uint32_t sum[3] = {0, 0, 0}, n = 0;            /* (n: of 4 * 255) */
            for (int q = 0; q < 4; q++) {
                const int X = 2 * x + (q & 1), Y = 2 * y + (q >> 1), at = Y * WIDE + X;
                const float z = s_z[at];
                float far = z;                             /* the line around him, and between what is near and what is far */
                if (X) far = fminf(far, s_z[at - 1]);
                if (X < WIDE - 1) far = fminf(far, s_z[at + 1]);
                if (Y) far = fminf(far, s_z[at - WIDE]);
                if (Y < HIGH - 1) far = fminf(far, s_z[at + WIDE]);
                if (z < -1e8f) {
                    n += s_a[at];
                    for (int i = 0; s_a[at] && i < 3; i++) sum[i] += s_px[at] >> (8 * i) & 255;
                    continue;
                }
                n += 255;
                const uint32_t c = z - far > .45f ? 0x201418u : s_px[at];
                for (int i = 0; i < 3; i++) sum[i] += c >> (8 * i) & 255;
            }
            const float ex = ((float)(2 * x) - gx) / rx, ey = ((float)(2 * y) - gy) / ry, e = 1 - ex * ex - ey * ey;
            const uint32_t sh = e > 0 ? (uint32_t)(e * 170 > 120 ? 120 : e * 170) : 0;
            uint32_t o = sh << 24;
            if (n) {
                const uint32_t al = n / 4 + (4 * 255 - n) * sh / (4 * 255);
                o = al << 24;
                for (int i = 0; i < 3; i++) {
                    float v = (float)sum[i] * 255 / 4 / (float)al;
                    v += (255 - v) * flash;
                    o |= (uint32_t)(v > 255 ? 255 : v) << (8 * i);
                }
            }
            out[y * (WIDE / 2) + x] = o;
        }
}

/* ---- the thread */
#define ITEMS (SKINS + 1)
static struct { uint32_t px[PREVIEW_W * PREVIEW_H]; uint32_t asked; int ready, focus; float near_; } s_item[ITEMS];
/* a pack's turns when nobody is asked for: some of them all */
static const uint16_t k_turns[12] = {CHR_VEGETA << 4 | 3, 23 << 4 | 5, CHR_PICCOLO << 4 | 2, 26 << 4, CHR_BROLY << 4 | 1, 14 << 4, CHR_GOHAN << 4 | 3, 40 << 4, CHR_TRUNKS << 4 | 2, 29 << 4, CHR_CELL << 4 | 3, 18 << 4};
static volatile int s_of = -1;                          /* the demon shown: one fighter's number and his forms, or each of them */
void preview_of(int chr) { s_of = chr < 0 ? -1 : demon_of(chr); }
/* the chests': one picture of each, made when first asked for */
enum { THUMBS = 64 };
static struct { uint32_t px[PREVIEW_W * PREVIEW_H]; uint32_t asked; int what, ready; } s_thumb[THUMBS];     /* what: the skin and the fighter, + 1; ready -1: it cannot be read */
static Model *s_models[ITEMS][12]; static uint8_t s_bad[ITEMS][12];
static pthread_mutex_t s_pv_mx = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t s_pv_cv = PTHREAD_COND_INITIALIZER;
static int s_sleeps;
static uint32_t ms_now(void) { return (uint32_t)(rt_now_us() / 1000u) | 1; }
static int forms(int skin) { return skin == SKIN_BASALT ? 4 : tier_of(skin) == 3 && s_of < 0 ? 3 : skin_all(skin) ? (s_of < 0 ? 12 : k_demon_forms[s_of]) : k_demon_forms[skin_chr(skin)]; }
#define TURN_MS 5200u
/* the profile's: one fighter, large, in his stance, going round. want: the fighter + 1, and his skin from bit 8 on */
static struct { uint32_t px[FIGHTER_W * FIGHTER_H]; uint32_t asked; int want, have, bad; } s_shown;
static Rig s_rig;
static void big_draw(uint32_t t) {
    static uint32_t out[FIGHTER_W * FIGHTER_H], since;
    static int is;
    static float foot, top, wide;
    pthread_mutex_lock(&s_pv_mx);
    const int want = s_shown.want, bad = s_shown.bad;
    pthread_mutex_unlock(&s_pv_mx);
    if (want == bad) return;
    if (is != want || !s_rig.m) {
        rig_free(&s_rig);
        is = want, since = t, foot = 0, top = 0, wide = 0;
        int ok = rig_load(&s_rig, want >> 8, ((want & 255) - 1) << 4, 1) && s_rig.move != NULL;
        for (int i = 0; ok && i < 8; i++) {                /* (all he takes up as he moves: the picture stands still) */
            ok = rig_pose(&s_rig, (float)(s_rig.frames - 1) * (float)i / 8);
            const Model *m = s_rig.m;
            foot = i ? fminf(foot, m->foot) : m->foot, top = i ? fmaxf(top, m->top) : m->top;
            for (int k = 0; k < m->nv; k++) if (!m->v[k].loose) wide = fmaxf(wide, m->v[k].p[0] * m->v[k].p[0] + m->v[k].p[2] * m->v[k].p[2]);
        }
        wide = sqrtf(wide);
        if (!ok) {
            rt_log("preview: fighter %d skin %d: no model", (want & 255) - 1, want >> 8);
            rig_free(&s_rig);
            pthread_mutex_lock(&s_pv_mx);
            s_shown.bad = want;
            pthread_mutex_unlock(&s_pv_mx);
            return;
        }
    }
    const float at = (float)(t - since), turn = at / 9000, frame = fmodf(at * .06f, (float)(s_rig.frames - 1));
    if (!rig_pose(&s_rig, frame)) return;
    s_rig.m->foot = foot, s_rig.m->top = top, s_rig.m->wide = wide;
    s_wide = FIGHTER_W * 2, s_high = FIGHTER_H * 2;
    draw(s_rig.m, turn - floorf(turn) - .09f, 0, at < 260 ? 1 - at / 260 : 0, out);
    s_wide = PREVIEW_W * 2, s_high = PREVIEW_H * 2;
    pthread_mutex_lock(&s_pv_mx);
    memcpy(s_shown.px, out, sizeof out);
    s_shown.have = want;
    pthread_mutex_unlock(&s_pv_mx);
}
static void *drawer(void *arg) {
    static uint32_t out[PREVIEW_W * PREVIEW_H];
    uint32_t last = ms_now();
    (void)arg;
    for (;;) {
        const uint32_t t = ms_now();
        pthread_mutex_lock(&s_pv_mx);
        const int big = s_shown.asked && t - s_shown.asked < 600;
        pthread_mutex_unlock(&s_pv_mx);
        int any = big;
        if (big) big_draw(t);
        static int was = -1;
        const int of = s_of;
        if (of != was) { was = of; for (int i = 0; i < ITEMS; i++) for (int f = 0; skin_all(i) && f < 12; f++) model_free(s_models[i][f]), s_models[i][f] = NULL, s_bad[i][f] = 0; }
        for (int i = 0; i < ITEMS; i++) {
            pthread_mutex_lock(&s_pv_mx);
            const int look = s_item[i].asked && t - s_item[i].asked < 600, focus = s_item[i].focus;
            pthread_mutex_unlock(&s_pv_mx);
            if (!look) continue;
            any = 1;
            const uint32_t c = t % (TURN_MS * 12), form = c / TURN_MS % (uint32_t)forms(i) % 12, in_ = c % TURN_MS;
            if (!s_models[i][form] && !s_bad[i][form]) {
                s_models[i][form] = model(i, i == SKIN_BASALT ? (int)(CHR_SBUU << 4 | form) : skin_all(i) ? (of < 0 ? tier_of(i) == 3 ? k_legend[i - SKIN_SUPREME][form] << 4 : k_turns[form] : (int)(of << 4 | form)) : (int)form);
                s_bad[i][form] = !s_models[i][form];
                if (s_bad[i][form]) rt_log("preview: skin %d form %d: no model", i, (int)form);
            }
            const Model *m = s_models[i][form] ? s_models[i][form] : s_models[i][0];
            if (!m) continue;
            s_item[i].near_ += ((focus ? 1.f : 0.f) - s_item[i].near_) * .22f;
            draw(m, (float)in_ / (float)TURN_MS - .07f, s_item[i].near_, forms(i) > 1 && in_ < 260 ? 1 - (float)in_ / 260 : 0, out);
            pthread_mutex_lock(&s_pv_mx);
            memcpy(s_item[i].px, out, sizeof out);
            s_item[i].ready = 1;
            pthread_mutex_unlock(&s_pv_mx);
        }
        int left = 0;
        for (int pass = 0; pass < 2; pass++) {                 /* the pictures that stand still: two a turn */
            int at = -1, what = 0;
            pthread_mutex_lock(&s_pv_mx);
            for (int i = 0; i < THUMBS; i++) if (s_thumb[i].what && !s_thumb[i].ready && t - s_thumb[i].asked < 1500 && (at < 0 || (int)(s_thumb[i].asked - s_thumb[at].asked) > 0)) at = i, left++;
            if (at >= 0) what = s_thumb[at].what;
            pthread_mutex_unlock(&s_pv_mx);
            if (at < 0) { left = 0; break; }
            const int skin = (what - 1) >> 8, chr = (what - 1) & 255;
            Model *m = model(skin, skin_all(skin) || skin == SKIN_BASALT ? chr << 4 : 0);
            if (m) draw(m, .93f, .22f, 0, out);
            pthread_mutex_lock(&s_pv_mx);
            if (s_thumb[at].what == what) {
                if (m) memcpy(s_thumb[at].px, out, sizeof out);
                s_thumb[at].ready = m ? 1 : -1;
            }
            pthread_mutex_unlock(&s_pv_mx);
            model_free(m);
            any = 1;
        }
        if (any) {
            last = ms_now();
            const uint32_t took_ = last - t;
            if (left) plat_sleep_us(4000);
            else if (big && took_ < 28) plat_sleep_us((33 - took_) * 1000);
            else plat_sleep_us(took_ < 55 && !big ? (60 - took_) * 1000 : 5000 + took_ * 300);     /* (a slow phone: never all of a core) */
        } else if (ms_now() - last < 15000) plat_sleep_us(60000);
        else {                                             /* nobody looks any more: all of it given back */
            for (int i = 0; i < ITEMS; i++) for (int f = 0; f < 12; f++) model_free(s_models[i][f]), s_models[i][f] = NULL, s_bad[i][f] = 0;
            rig_free(&s_rig);
            pthread_mutex_lock(&s_pv_mx);
            s_shown.have = 0;
            for (int i = 0; i < ITEMS; i++) s_item[i].ready = 0;
            s_sleeps = 1;
            while (s_sleeps) pthread_cond_wait(&s_pv_cv, &s_pv_mx);
            pthread_mutex_unlock(&s_pv_mx);
            last = ms_now();
        }
    }
    return NULL;
}
static void wake(void) {
    static int on;
    if (on) return;
    pthread_t th;
    on = pthread_create(&th, NULL, drawer, NULL) ? -1 : 1;
    if (on > 0) pthread_detach(th);
}
int preview_thumb(int skin, int chr, uint32_t *px) {
    if (skin < 0 || skin > SKINS || demon_of(chr) < 0) return -1;
    const int want = (skin << 8 | chr) + 1;
    const uint32_t t = ms_now();
    int at = -1, old = 0;
    wake();
    pthread_mutex_lock(&s_pv_mx);
    for (int i = 0; i < THUMBS && at < 0; i++) {
        if (s_thumb[i].what == want) at = i;
        if (t - s_thumb[i].asked > t - s_thumb[old].asked) old = i;
    }
    if (at < 0) at = old, s_thumb[at].what = want, s_thumb[at].ready = 0;
    s_thumb[at].asked = t;
    const int ok = s_thumb[at].ready;
    if (ok > 0) memcpy(px, s_thumb[at].px, sizeof s_thumb[at].px);
    if (s_sleeps) s_sleeps = 0, pthread_cond_signal(&s_pv_cv);
    pthread_mutex_unlock(&s_pv_mx);
    return ok;
}
int preview_fighter(int chr, int skin, uint32_t *px) {
    if (demon_of(chr) < 0) return -1;
    if (skin < 0 || skin > SKINS || !skin_fits(skin, chr)) skin = 0;
    const int want = (chr + 1) | skin << 8;
    wake();
    pthread_mutex_lock(&s_pv_mx);
    s_shown.asked = ms_now(), s_shown.want = want;
    const int ok = s_shown.bad == want ? -1 : s_shown.have == want;
    if (ok > 0) memcpy(px, s_shown.px, sizeof s_shown.px);
    if (s_sleeps) s_sleeps = 0, pthread_cond_signal(&s_pv_cv);
    pthread_mutex_unlock(&s_pv_mx);
    return ok;
}
int preview_get(int skin, int focus, uint32_t *px) {
    if (skin < 0 || skin >= ITEMS) return 0;
    wake();
    pthread_mutex_lock(&s_pv_mx);
    s_item[skin].asked = ms_now(), s_item[skin].focus = focus;
    const int ok = s_item[skin].ready;
    if (ok) memcpy(px, s_item[skin].px, sizeof s_item[skin].px);
    if (s_sleeps) s_sleeps = 0, pthread_cond_signal(&s_pv_cv);
    pthread_mutex_unlock(&s_pv_mx);
    return ok;
}
#ifdef PREVIEW_TEST
#include <stdio.h>
int preview_stance(int chr, int skin, float at, float turn, uint32_t *px) {
    Rig r = {0};
    if (!rig_load(&r, skin_fits(skin, chr) ? skin : 0, chr << 4, 1) || !r.move || !rig_pose(&r, at * (float)(r.frames - 1))) { rig_free(&r); return 0; }
    for (int k = 0; k < r.m->nv; k++) if (!r.m->v[k].loose) r.m->wide = fmaxf(r.m->wide, r.m->v[k].p[0] * r.m->v[k].p[0] + r.m->v[k].p[2] * r.m->v[k].p[2]);
    r.m->wide = sqrtf(r.m->wide);
    s_wide = FIGHTER_W * 2, s_high = FIGHTER_H * 2;
    draw(r.m, turn, 0, 0, px);
    s_wide = PREVIEW_W * 2, s_high = PREVIEW_H * 2;
    const int n = r.frames;
    rig_free(&r);
    return n;
}
/* how thick each fighter is, in the pieces' measure (corpo.h is made from it): each limb by stations, eight ways round */
void preview_body(void) {
    enum { WAYS = 8, ROWS = 36 };
    static const struct { int joint, limb, n; float from, step; } part[6] = {{J_CUFF, 1, 6, 0, .35f}, {J_ARM, 2, 4, .9f, .3f}, {J_SHIN, 3, 7, 0, .5f}, {J_THIGH, 4, 4, 1.2f, .5f}, {J_HIPS, 5, 5, .3f, .5f}, {J_CHEST, 6, 10, -1.6f, .4f}};
    const int fits = (int)(sizeof k_fit / sizeof *k_fit);
    static float got[128][ROWS][WAYS];
    for (int who = 0; who < DEMONS; who++) for (int form = 0; form < k_demon_forms[who]; form++) {
        Rig r = {0};
        if (!rig_load(&r, 0, who << 4 | form, 1) || !rig_pose(&r, -1)) { printf("? %d %d\n", who, form); rig_free(&r); continue; }
        float (*g)[WAYS] = got[k_fit_of[who][form]];
        const Model *m = r.m;
        const Place *j = s_at.joint;
        for (int i = 0; i < m->nr; i++) {
            const Run *u = &m->r[i];
            for (int k = 0; k + 2 < u->n; k += u->list ? 3 : 1) {
                V3 c[3];
                for (int q = 0; q < 3; q++) memcpy(&c[q], m->v[u->first + k + q].p, 12);
                for (int a = 0; a <= 5; a++) for (int b = 0; a + b <= 5; b++) {
                    const V3 p = add(add(mul(c[0], a / 5.f), mul(c[1], b / 5.f)), mul(c[2], (5 - a - b) / 5.f));
                    float best = 1e9f; int in_ = 0, side = 0;
                    for (int s = 0; s < 2; s++) {
                        const Place *w = &j[s * SIDE];
                        const float d[4] = {tuck_far(p, w[J_ELBOW].o, w[J_CUFF].o), tuck_far(p, w[J_ARM].o, w[J_ELBOW].o), tuck_far(p, w[J_KNEE].o, w[J_ANKLE].o), tuck_far(p, w[J_THIGH].o, w[J_KNEE].o)};
                        for (int q = 0; q < 4; q++) if (d[q] < best) best = d[q], in_ = q + 1, side = s;
                    }
                    for (int q = 0; q < 6; q++) {
                        const int pair = q < 4;
                        if (pair && in_ != part[q].limb) continue;
                        const Place *w = &j[part[q].joint + (pair ? side * SIDE : 0)];
                        const V3 z = demon_size(who, form, JOINTED + part[q].joint), e = sub(p, w->o);
                        const V3 l = {dot(e, w->x) / z.x, dot(e, w->y) / z.y, dot(e, w->z) / z.z};
                        const float d = side ? 1.f : -1.f, along = q == 0 ? -d * l.x : q == 1 ? d * l.x : q == 3 ? -l.y : l.y;
                        const float x = q < 2 ? l.z : pair ? d * l.x : l.x, y = q < 2 ? l.y : l.z, far = sqrtf(x * x + y * y);
                        if (far > (pair ? 1.9f : 2.8f)) continue;
                        if (!pair) { const float k1 = best / demon_size(who, form, JOINTED + J_CUFF).y; if (in_ < 3 ? k1 < 1.0f : k1 < .9f && q == 4 && l.y < .9f) continue; if (l.y > 1.5f && far > 1.35f) continue; }
                        const float row = (along - part[q].from) / part[q].step;
                        const int at = (int)floorf(row + .5f);
                        if (at < 0 || at >= part[q].n) continue;
                        int o = at; for (int h = 0; h < q; h++) o += part[h].n;
                        const float way = atan2f(x, y) * WAYS / 6.2831853f;
                        const int v = ((int)floorf(way + .5f) + WAYS) % WAYS;
                        if (far > g[o][v]) g[o][v] = far;
                    }
                }
            }
        }
        rig_free(&r);
    }
    for (int i = 0; i < fits; i++) for (int o = 0; o < ROWS; o++) {     /* (what is his body's beside an arm, or his arm's beside his body, is not the limb's) */
        float *v = got[i][o], s[WAYS]; int n = 0;
        for (int k = 0; k < WAYS; k++) if (v[k] > 0) s[n++] = v[k];
        for (int a = 0; a < n; a++) for (int b = a + 1; b < n; b++) if (s[b] < s[a]) { const float q = s[a]; s[a] = s[b], s[b] = q; }
        const float mid = n ? s[o >= 6 && o < 10 ? (n > 2 ? 2 : n - 1) : n / 2] : .5f, most = mid * (o < 10 ? 1.3f : o < 21 ? 1.25f : 1.45f);
        for (int k = 0; k < WAYS; k++) if (v[k] > most) v[k] = most;
        for (int k = 0; k < WAYS; k++) if (v[k] <= 0) { const float a = v[(k + 1) % WAYS], b = v[(k + WAYS - 1) % WAYS]; v[k] = a > 0 && b > 0 ? (a + b) / 2 * 1.06f : a + b > 0 ? a + b : mid; }
    }
    FILE *f = fopen("corpo.h", "w");
    fprintf(f, "/* Made by preview_body() (preview.c) from the models: how thick each fighter of k_fit is, in the pieces' measure, in 1/50: his forearm from the wrist\n   back (6 rows, .35 apart), his upper arm from .9 on (4, .3), his shin from the ankle up (7, .5), his thigh down from 1.2 (4, .5), his hips from .3 up (5, .5), his chest from -1.6 up (10, .4);\n   eight ways round: for the arms from above to ahead, for the rest from ahead to the outside (his left) */\nstatic const uint8_t k_body[%d][36][8] = {\n", fits);
    for (int i = 0; i < fits; i++) {
        fprintf(f, "    {");
        for (int o = 0; o < ROWS; o++) { fprintf(f, "{"); for (int v = 0; v < WAYS; v++) fprintf(f, "%d%s", (int)(got[i][o][v] * 50 + .5f), v < WAYS - 1 ? "," : ""); fprintf(f, o < ROWS - 1 ? "}, " : "}"); }
        fprintf(f, "},\n");
    }
    fprintf(f, "};\n"); fclose(f);
}
int preview_test(int skin, int form, float turn, float near_, uint32_t *px) { Model *m = model(skin, form); if (!m) return 0; draw(m, turn, near_, 0, px); const int n = m->nv; model_free(m); return n; }
#endif
