/* Pieces of ours on the fighters (skins.c): the astronaut's helmet, backpack and the rest, drawn by the game's own programs.
   Two halves:
   - the game's thread (hle_skin.c) leaves here each fighter's pose as its bones are worked out: where every bone is, the
     form he is in, and where his vertices went;
   - the draw thread's VIF words pass through skin_vif. A fighter is a list of meshes, each its material's constants and GIF
     data and then its strips (UNPACK V4-32 to TOPS: a header (1 for a strip, 0 for a list of triangles; the count), then
     position, normal, s t q of each vertex; MSCNT or MSCAL 8), already skinned by the game, and the whole list comes once for
     each pass (the two of the toon shading, the shadow, the silhouettes). Strips put after a mesh's own are drawn with its
     material, outline and shadow, in every pass.
   Whose a mesh is, its place in the world tells: the constants' first matrix stands where the fighter does. Which of his last
   poses it was made with, the vertices do: some of each bone's are known by their very bits. So:
   - the textures are read for the skin and the form of their owner (the register 0x7D of gs_core.c);
   - one cloth mesh of each form (known by the s t of its first strip) lends its material to the pieces, which go after it,
     each fixed to a bone, coloured by a picture of their own;
   - under the closed helmet the hair is gathered at one point, so nothing of it shows; the arms are drawn again as sleeves;
   - the visor's glass goes last, over what is behind it;
   - and where he stands an aura can be put (aura.h).
   Only the picture changes. Nothing here runs when neither wears anything. */
#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include "rt.h"
#include "skins.h"

AuraShot g_aura_shot[32];
typedef void (*Emit)(const uint32_t *w, uint32_t n);
typedef struct { float x, y, z; } V3;
static V3 add(V3 a, V3 b) { return (V3){a.x + b.x, a.y + b.y, a.z + b.z}; }
static V3 sub(V3 a, V3 b) { return (V3){a.x - b.x, a.y - b.y, a.z - b.z}; }
static V3 mul(V3 a, float k) { return (V3){a.x * k, a.y * k, a.z * k}; }
static float dot(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
static V3 cross(V3 a, V3 b) { return (V3){a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
static V3 unit(V3 a) { float l = sqrtf(dot(a, a)); return l > 0 ? mul(a, 1 / l) : a; }

/* ---- the poses. A bone's space: the head's and the chest's, the belt's: x to his left, y up, z ahead; the shoulder
   plates': x outwards, y up, z ahead; a limb's: y along the bone, to the hand or the foot, z out of the elbow or the knee */
enum { HEAD, CHEST, HIPS, PAD_R, PAD_L, ARM_R, ARM_L, WRIST_R, WRIST_L, THIGH_R, THIGH_L, SHIN_R, SHIN_L, BONES };
typedef struct { V3 o, x, y, z; } Place;
#define NODES 80
#define POSES 16
typedef struct {
    uint32_t seq;                       /* (odd while being written) */
    int side, chr, costume, form, whole;
    V3 root, mid;                       /* where he stands; his hips from there */
    Place bone[BONES];
    uint32_t seen[512];                 /* the hashes of some of his vertices' places */
} Pose;
static Pose s_pose[POSES];
static uint32_t s_posed;
static struct { float m[NODES][16]; int up[NODES], n, nout; uint32_t out[384]; } s_now;   /* the one being made */

static int wants(int side) { return skin_worn(side) || aura_worn(side); }
static uint32_t rd32(const uint8_t *m, uint32_t a) { uint32_t v; memcpy(&v, m + (a & (IW_RAM_SIZE - 4u)), 4); return v; }
static uint32_t place_hash(const void *p) {
    uint32_t v[3];
    memcpy(v, p, 12);
    return (v[0] * 0x9E3779B1u ^ v[1] * 0x85EBCA77u ^ v[2] * 0xC2B2AE3Du) | 1;
}
int np_look(int side);              /* (netplay.c) */
int pose_begin(const uint8_t *m, uint32_t gp, uint32_t who) {
    for (int i = 0; i < 2; i++) skin_wear(i, np_look(i) & 15, np_look(i) >> 4);
    const uint32_t b = rd32(m, gp - 0x7380u) + 0x800u;
    if ((who != b && who != b + 0x20d0u) || !wants(who != b)) return 0;
    Pose *p = &s_pose[s_posed % POSES];
    __atomic_store_n(&p->seq, 2 * s_posed + 1, __ATOMIC_RELEASE);
    p->side = who != b;
    p->chr = m[0x5d7f84 + 2 * p->side];
    p->costume = (int)rd32(m, who + 0xb90);
    p->form = (int)rd32(m, who + 0xb94);
    const uint32_t r[3] = {rd32(m, who + 0x30), rd32(m, who + 0x34), rd32(m, who + 0x38)};
    memcpy(&p->root, r, 12);
    s_now.n = s_now.nout = 0;
    return 1;
}
void pose_node(int at, int up, const float M[16]) {
    if (at >= NODES) return;
    memcpy(s_now.m[at], M, 64);
    s_now.up[at] = up;
    s_now.n = at + 1;
}
void pose_probe(uint32_t out) { if (s_now.nout < 384) s_now.out[s_now.nout++] = out; }
static V3 axis(int n, int k) { return (V3){s_now.m[n][4 * k], s_now.m[n][4 * k + 1], s_now.m[n][4 * k + 2]}; }
static Place place(int n, V3 o, V3 x, V3 y, V3 z) {     /* from the node's axes */
    const V3 a = axis(n, 0), b = axis(n, 1), c = axis(n, 2);
#define OF(v) add(add(mul(a, (v).x), mul(b, (v).y)), mul(c, (v).z))
    return (Place){add(axis(n, 3), OF(o)), OF(x), OF(y), OF(z)};
#undef OF
}
/* y along the limb n (its children along its x), z the way the limb before it (up) goes on past the joint */
static Place limb(int n, int up, float along, V3 still) {
    const V3 y = unit(axis(n, 0)), d = unit(axis(up, 0));
    V3 z = sub(d, mul(y, dot(d, y)));
    /* (nearly straight, the joint says little: the node's own axis then, which way measured when bent) */
    V3 s = add(mul(unit(axis(n, 1)), still.y), mul(unit(axis(n, 2)), still.z));
    z = unit(add(z, mul(s, .35f)));
    z = unit(sub(z, mul(y, dot(z, y))));
    return (Place){add(axis(n, 3), mul(y, along)), cross(y, z), y, z};
}
static int child(int up, int after) {
    for (int i = after + 1; i < s_now.n; i++) if (s_now.up[i] == up) return i;
    return -1;
}
void pose_end(const uint8_t *m) {
    Pose *p = &s_pose[s_posed % POSES];
    memset(p->seen, 0, sizeof p->seen);
    for (int i = 0; i < s_now.nout; i++) {
        const uint32_t h = place_hash(m + (s_now.out[i] & (IW_RAM_SIZE - 16u)));
        for (uint32_t k = h >> 9;; k++) {
            uint32_t *e = &p->seen[k & 511];
            if (*e == h) break;
            if (!*e) { *e = h; break; }
        }
    }
    /* his bones: hips 1, right leg 2-5, chest 9, right arm 10-14, neck 17, head 18 in all his forms; the hair's nodes
       come then, as many as it has, and after them the left arm (the chest's) and the left leg (the hips') */
    p->whole = 0;
    p->mid = s_now.n > 1 ? axis(1, 3) : (V3){0, 7, 0};
    const int la = child(9, 17), x = la > 0 ? child(1, la) : -1, ll = x > 0 && s_now.up[x + 1] != x ? child(1, x) : x;
    if (p->chr == 0 && s_now.n > 40 && la > 0 && ll > 0 && la + 4 < s_now.n && ll + 3 < s_now.n && s_now.up[18] == 17 && s_now.up[17] == 9) {
        const V3 X = {1, 0, 0}, Y = {0, 1, 0}, Z = {0, 0, 1}, O = {0, 0, 0};
        Place *b = p->bone;
        b[HEAD] = place(18, (V3){0, .034f, .67f}, X, (V3){0, .987f, .164f}, (V3){0, -.164f, .987f});
        b[CHEST] = place(9, (V3){0, 1.155f, -.301f}, X, (V3){0, .993f, -.122f}, (V3){0, .122f, .993f});
        b[HIPS] = place(1, O, X, Y, Z);
        for (int s = 0; s < 2; s++) {
            const int a = s ? la + 2 : 12, l = s ? ll + 1 : 3;
            const V3 up = b[CHEST].y, side = mul(b[CHEST].x, s ? 1.f : -1.f);
            const V3 out = unit(add(mul(side, .8f), mul(unit(axis(a, 0)), .45f)));
            Place q = {axis(a, 3), out, O, O};
            q.y = unit(sub(up, mul(out, dot(up, out))));
            q.z = s ? cross(q.x, q.y) : cross(q.y, q.x);
            b[PAD_R + s] = q;
            b[ARM_R + s] = limb(a, a, 0, Z);
            b[WRIST_R + s] = limb(a + 1, a, 1.5f, (V3){0, 0, s ? 1.f : -1.f});
            b[THIGH_R + s] = limb(l, l, 0, Z);
            b[SHIN_R + s] = limb(l + 1, l, 0, Z);
        }
        p->whole = 1;
    }
    __atomic_store_n(&p->seq, 2 * s_posed + 2, __ATOMIC_RELEASE);
    __atomic_store_n(&s_posed, s_posed + 1, __ATOMIC_RELEASE);
#ifdef IW_PC_DEBUG
    if (getenv("IW_POSE_LOG")) {
        static unsigned n;
        if (n++ % 60 < 2 && p->whole)
            for (int s = 0; s < 2; s++) {
                const int a = s ? la + 2 : 12, l = s ? ll + 1 : 3;
                const V3 d = unit(axis(a, 0)), e = unit(axis(l, 0));
                rt_log("pose: side %d form %d nodes %d limb %d: elbow %.2f %.2f %.2f, knee %.2f %.2f %.2f", p->side, p->form, s_now.n, s,
                       dot(d, axis(a + 1, 0)), dot(d, axis(a + 1, 1)), dot(d, axis(a + 1, 2)), dot(e, axis(l + 1, 0)), dot(e, axis(l + 1, 1)), dot(e, axis(l + 1, 2)));
            }
    }
#endif
}

#include "suit.h"

/* ---- the stream */
enum { OUT, OTHER, HAIR, ARMS, MATERIAL };
/* his meshes that matter, by their first strip: its vertices, its s t */
static const struct { uint32_t n; uint64_t hash; uint8_t kind; } k_mesh[] = {
    {13, 0xe35a63e9ca515bf2ull, HAIR}, {12, 0xc84da17f165bf954ull, HAIR}, {9, 0x04810b771e3a90daull, HAIR},
    {51, 0xce6c6573e78592bdull, HAIR}, {17, 0xb4beb556a1d5ead9ull, HAIR}, {7, 0x3cb0d67a68b41bf1ull, HAIR},   /* Kaioken's, the third's, the fourth's */
    {27, 0xb5f22acc60b68a2aull, ARMS}, {50, 0x63f44612ae45a961ull, ARMS},
    {19, 0x21cd5f3f79c4a0caull, MATERIAL},      /* the shirt under the other: all forms but the fourth */
    {35, 0xd1aa1ed1a2f381d8ull, MATERIAL},      /* the fourth's trousers */
};
typedef struct { uint32_t w[400], n; } Material;
/* what went by of a fighter's list in a pass. The toon shading's two come mixed, a mesh in one and then in the other: kept
   apart (the second draws with the context 2) */
typedef struct {
    Material cloth;
    uint32_t arm[48][3 + 5 + 12 * 60 + 4], narm;    /* the arms, until the cloth they are drawn again with is seen */
} Pass;
static Pass s_passes[2] __attribute__((aligned(64))), *s_p = s_passes;
static int s_mesh, s_hairless;
static float s_con[28][4];                              /* the mesh at hand's constants: its place, the light's, the picture's */
static Material s_set;                                  /* and its GIF data but for the textures' */
static uint32_t s_rec, s_fresh;
static int s_side = -1, s_matched;                      /* whose it is (-1: nobody's) */
static Pose s_at;                                       /* his pose */
static uint32_t s_look;                                 /* what the textures are being read for */
static uint32_t s_held[3 + 1 + 1024] __attribute__((aligned(64)));   /* a strip cut by the end of the words, after three NOPs */
static uint32_t s_nheld, s_want, s_skip;

static uint64_t st_hash(const uint32_t *d, uint32_t n, uint32_t per) {
    uint64_t h = 1469598103934665603ull;
    for (uint32_t v = 0; v < n; v++) {
        const uint8_t *p = (const uint8_t *)&d[4 + per * v + per - 4];
        for (int i = 0; i < 8; i++) h = (h ^ p[i]) * 1099511628211ull;
    }
    return h;
}
static uint32_t data_words(uint32_t code) {
    uint32_t cmd = code >> 24 & 0x7F, num = code >> 16 & 0xFF, imm = code & 0xFFFF;
    if (!num) num = 256;
    if (cmd >= 0x60) return ((32u >> (cmd & 3)) * ((cmd >> 2 & 3) + 1) * num + 31) / 32;
    switch (cmd) {
    case 0x50: case 0x51: return (imm ? imm : 65536) * 4;
    case 0x4A: return num * 2;
    case 0x20: return 1;
    case 0x30: case 0x31: return 4;
    }
    return 0;
}
#define HEADER 0x6C0B4030u     /* UNPACK of a mesh's eleven quadwords: its GIF tags first */
/* the last header of a material: its first tag's PRIM and so */
static uint32_t prim(const Material *q) {
    uint32_t v = 0;
    for (uint32_t i = 0; i + 2 < q->n; i += 1 + data_words(q->w[i]))
        if (q->w[i] == HEADER) v = q->w[i + 2];
    return v;
}
/* a register of ours in the GS's stream */
static void reg(uint32_t r, uint32_t v, Emit emit) {
    const uint32_t b[12] __attribute__((aligned(64))) = {0, 0, 0, 0x50000002u, 0x8001u, 0x10000000u, 0xE, 0, v, 0, r, 0};
    emit(b, 12);
}
static void look_at(uint32_t v, Emit emit) {
    if (v == s_look) return;
    s_look = v;
    reg(0x7D, v, emit);
}
/* one of his poses, whole (the game's thread may be writing the oldest) */
static int take(uint32_t i) {
    const Pose *p = &s_pose[i % POSES];
    const uint32_t q = __atomic_load_n(&p->seq, __ATOMIC_ACQUIRE);
    if (q & 1 || !q) return 0;
    Pose t = *p;
    __atomic_thread_fence(__ATOMIC_ACQUIRE);
    if (__atomic_load_n(&p->seq, __ATOMIC_RELAXED) != q) return 0;
    s_at = t;
    return 1;
}
/* the aura of one whose meshes are going by: put once a picture, when the first pass of them is over, so that what it covers
   is there already */
static struct { int on; unsigned frame; float w[4][4], m[4][4]; } s_due[2];
static void aura_put(int side, Emit emit) {
    static uint32_t n;
    s_due[side].on = 0;
    AuraShot *a = &g_aura_shot[n & 31];
    const float (*m)[4] = (const float (*)[4])s_due[side].m;
    const Pose *p = &s_at;
    /* (the matrix is the world's: he is put there first) across: level, and no nearer at one end than at the other */
    const float (*w)[4] = (const float (*)[4])s_due[side].w;
    V3 r = unit(cross((V3){0, 1, 0}, (V3){m[0][3], m[1][3], m[2][3]})), back = unit((V3){m[0][3], 0, m[2][3]});
    const V3 h = p->mid, at = {h.x * w[0][0] + h.y * w[1][0] + h.z * w[2][0] + w[3][0], h.x * w[0][1] + h.y * w[1][1] + h.z * w[2][1] + w[3][1],
                               h.x * w[0][2] + h.y * w[1][2] + h.z * w[2][2] + w[3][2]};
    const V3 c = add(at, mul(back, 1.2f));
    const float low = h.y < 7.2f ? -h.y - .2f : -7.4f;      /* (from his feet, not from under the floor) */
    for (int k = 0; k < 4; k++) {
        const V3 q = add(add(c, mul(r, k & 1 ? 12.5f : -12.5f)), (V3){0, k & 2 ? low + 27.5f : low, 0});
        for (int i = 0; i < 4; i++) a->v[k][i] = q.x * m[0][i] + q.y * m[1][i] + q.z * m[2][i] + m[3][i];
    }
    static uint64_t t0;
    if (!t0) t0 = rt_now_us();
    a->kind = aura_worn(side);
    a->time = (float)((rt_now_us() - t0) % 600000000ull) * 1e-6f;
    a->seed = side ? 37.f : 11.f;
    a->power = 1.1f + .06f * (float)(p->form > 5 ? 5 : p->form < 0 ? 0 : p->form);
    __atomic_thread_fence(__ATOMIC_RELEASE);
    reg(0x7C, n++ & 31, emit);
}
static void aura_near(int side, Emit emit) {
    extern unsigned gGsFrame;
    for (int i = 0; i < 2; i++)
        if (s_due[i].on && (i != side || memcmp(s_due[i].m, s_con[8], 64))) {
            const Pose keep = s_at;
            const uint32_t last = __atomic_load_n(&s_posed, __ATOMIC_ACQUIRE);
            int got = side == i;
            for (uint32_t k = last; !got && k-- && last - k <= 12;)
                got = s_pose[k % POSES].side == i && take(k);
            if (got) aura_put(i, emit);
            s_due[i].on = 0;
            s_at = keep;
        }
    if (side >= 0 && aura_worn(side) && s_due[side].frame != gGsFrame) {
        s_due[side].frame = gGsFrame;
        s_due[side].on = 1;
        memcpy(s_due[side].m, s_con[8], 64);
        memcpy(s_due[side].w, s_con[0], 64);
    }
}
/* the constants of a mesh have gone by: whose is it, which of his poses, the latest until the vertices tell */
static void whose(Emit emit) {
    const uint32_t last = __atomic_load_n(&s_posed, __ATOMIC_ACQUIRE);
    const V3 at = {s_con[3][0], s_con[3][1], s_con[3][2]};
    static V3 was;
    const int same = s_side >= 0 && !memcmp(&was, &at, 12);
    int side = same ? s_side : -1;
    if (!same && s_con[3][3] == 1) {
        for (uint32_t i = last; i-- && last - i <= 12 && side < 0;) {
            const V3 d = sub(s_pose[i % POSES].root, at);
            if (dot(d, d) < 1e-4f && take(i)) side = s_at.side;
        }
        s_matched = 0;
    }
    was = at;
    s_side = side;
    const int skin = side >= 0 ? skin_worn(side) : 0;
    look_at(skin && s_at.chr == 0 ? SK_LOOK(skin, s_at.form) : 0, emit);
    aura_near(side, emit);
    s_p = &s_passes[prim(&s_set) >> 24 & 1];
}
static void match(const uint32_t *d, uint32_t n) {
    const uint32_t last = __atomic_load_n(&s_posed, __ATOMIC_ACQUIRE);
    for (uint32_t v = 0; v < n && !s_matched; v++) {
        const uint32_t h = place_hash(&d[4 + 12 * v]);
        for (uint32_t i = last; i-- && last - i <= 12 && !s_matched;) {
            const Pose *p = &s_pose[i % POSES];
            if (p->side != s_side) continue;
            for (uint32_t k = h >> 9, t = 0; t < 512 && p->seen[k & 511]; k++, t++)
                if (p->seen[k & 511] == h) { s_matched = take(i); break; }
        }
    }
}
static int astronaut(void) { return s_side >= 0 && s_at.whole && skin_worn(s_side) >= SKIN_ASTRONAUT; }

static V3 turn(const Place *w, V3 v) { return add(add(mul(w->x, v.x), mul(w->y, v.y)), mul(w->z, v.z)); }
static void colour_at(float *st, int c, float u, float v) {
    if (c < P_FIRST) { st[0] = ((float)(c & 7) + .5f) / 8; st[1] = ((float)(c >> 3) + .5f) / 8; return; }
    c -= P_FIRST;
    st[0] = ((float)(c & 3) + .03f + .94f * u) / 4;
    st[1] = .25f + ((float)(c >> 2) + .03f + .94f * v) / 4;
}
static void sleeve(const uint32_t *c, uint32_t words, uint32_t n) {
    if (s_p->narm >= 48 || n > 60) return;
    uint32_t *b = s_p->arm[s_p->narm++];
    b[0] = b[1] = b[2] = 0;
    memcpy(&b[3], c, words * 4);
    for (uint32_t v = 0; v < n; v++) colour_at((float *)&b[8 + 12 * v + 8], skin_worn(s_side) == SKIN_DEMON && s_at.form == 4 ? SK_DARK : SK_MAIN, 0, 0);
}
static void sleeves(Emit emit) {
    uint32_t mode = ~0u;
    for (uint32_t i = 0; i < s_p->narm; i++) {
        uint32_t *b = s_p->arm[i], n = 8 + 12 * (b[5] & 0xFFFF);
        b[n] = b[4] != mode ? 0x14000008u : 0x17000000u;
        b[n + 1] = b[n + 2] = b[n + 3] = 0;
        mode = b[4];
        emit(b, n + 4);
    }
    s_p->narm = 0;
}
/* the cloth's material again; glass: mixed with what is there, and leaving no depth (what comes later, as the eyes of his
   other forms, still shows) */
static void material(int glass, Emit emit) {
    static uint32_t b[400] __attribute__((aligned(64)));
    const uint32_t n = s_p->cloth.n;
    memcpy(b, s_p->cloth.w, n * 4);
    for (uint32_t i = 0; glass && i < n;) {
        const uint32_t code = b[i++];
        if (code == HEADER)
            for (int k = 0; k < 3; k++) b[i + 4 * k + 1] |= 1u << 21;                /* PRIM: ABE */
        for (uint32_t k = i; (code >> 24) == 0x50 && k < i + data_words(code); k += 4) {
            if (b[k + 2] == 0x42) { b[k] = 0x64; b[k + 1] = (uint32_t)glass; }       /* ALPHA_1: (ours - there) * glass + there */
            if (b[k + 2] == 0x47) b[k] = 0x51001;                                    /* TEST_1: never passes, then only the colour */
        }
        i += data_words(code);
    }
    emit(b, n);
}
static void strips(int set, int glass, Emit emit) {
    static uint32_t b[4 + 4 + 12 * PER + 4] __attribute__((aligned(64)));
    uint32_t sent = 0;
    const float now = (float)(rt_now_us() % 628318531ull) * 1e-6f;
    for (int i = s_suit[set].first; i < s_suit[set].first + s_suit[set].n; i++) {
        const Strip *s = &s_strip[i];
        const Place *w = &s_at.bone[s->bone];
        if (!s->glass != !glass) continue;
        if (s->glass != glass) {
            glass = s->glass;
            material(glass, emit);
            sent = 0;
        }
        const uint32_t nv = (uint32_t)s->nv;
        b[0] = b[1] = b[2] = 0;
        b[3] = 0x6C00C000u | (1u + 3u * nv) << 16;
        b[4] = 1; b[5] = nv; b[6] = b[7] = 0;
        for (uint32_t v = 0; v < nv; v++) {
            const uint32_t i = v ^ (s->bone == PAD_R);      /* (his right shoulder's space is the left one's in a mirror) */
            V3 at = s->p[i];
            if (s->wave) {                                  /* (a flame streams: the further along, the more) */
                const float l = s->uv[i][1], k = l * (.25f + .75f * l), g = (float)s->wave * 2.1f;
                at.x += k * (.85f * sinf(9 * l - now * 8 + g) + .22f * sinf(21 * l - now * 17 + g));
                at.y += k * (.95f * sinf(8 * l - now * 7 + g * 1.7f) + .32f * sinf(19 * l - now * 15));
            }
            const V3 p = add(w->o, turn(w, at)), q = turn(w, s->n[i]);
            float f[12] = {p.x, p.y, p.z, 1, q.x, q.y, q.z, 1, 0, 0, 1, 0};
            colour_at(&f[8], s->color, s->uv[i][0], s->uv[i][1]);
            memcpy(&b[8 + 12 * v], f, 48);
        }
        const uint32_t n = 8 + 12 * nv;
        b[n] = sent++ ? 0x17000000u : 0x14000008u;   /* (the program goes over to strips: a mesh's last batches are lists) */
        b[n + 1] = b[n + 2] = b[n + 3] = 0;
        emit(b, n + 4);
    }
}
static int suit_now(void) {
    const int d = skin_worn(s_side) == SKIN_DEMON ? SUIT_SUN - SUIT_STATION : 0;
    return s_at.form == 4 ? SUIT_STATION + d : s_at.form == 5 ? SUIT_TITAN + d : SUIT_SPACE;
}
static int closed(void) { const int k = suit_now(); return k != SUIT_SUN && k != SUIT_BEAST; }       /* the helmet: no hair out of it */
static void mesh_end(Emit emit) {
    if (s_mesh == MATERIAL && astronaut()) {
        s_p->cloth = s_set;
        suits();
        const int set = suit_now();
        look_at(SK_LOOK(skin_worn(s_side), s_at.form) | SK_PALETTE, emit);
        material(0, emit);
        sleeves(emit);
        strips(set, 0, emit);
        /* (the glass in the first pass alone: the next ones add shade, outline and shadow) */
        if (prim(&s_p->cloth) == 0x300DC018u) strips(set, 1, emit);
        look_at(SK_LOOK(skin_worn(s_side), s_at.form), emit);
    } else if (s_mesh == ARMS && s_p->narm && s_p->cloth.n && !memcmp(&s_p->cloth.w[3], s_con, 64)) {
        look_at(SK_LOOK(skin_worn(s_side), s_at.form) | SK_PALETTE, emit);      /* (the cloth went by before them) */
        material(0, emit);
        sleeves(emit);
        look_at(SK_LOOK(skin_worn(s_side), s_at.form), emit);
    }
    s_mesh = OUT;
}
static void gather(uint32_t *d, uint32_t n, uint32_t per) {   /* (inside the helmet: its outline would be seen) */
    const Place *h = &s_at.bone[HEAD];
    const V3 at = add(h->o, sub(mul(h->y, .9f), mul(h->z, .4f)));
    for (uint32_t v = 0; v < n; v++) memcpy(&d[4 + per * v], &at, 12);
}
/* a strip whole: c its code, then its data. 1: it was sent on (or kept) here */
static int strip(const uint32_t *c, uint32_t words, Emit emit) {
    static uint32_t b[1060] __attribute__((aligned(64)));
    const uint32_t *d = c + 1;
    const uint32_t n = d[1] & 0xFFFF, per = (words - 5) / n;
    if (s_side < 0) return 0;
    if (per == 12 && !s_matched) match(d, n);
    if (!astronaut()) return 0;
    if (s_mesh == OUT) {
        s_mesh = OTHER;
        if (per == 8) {
            if (n >= 30 && closed()) s_mesh = HAIR;   /* (its loose tufts, without normals; the smaller ones are his brows) */
        } else {
            const uint64_t hash = st_hash(d, n, 12);
            for (uint32_t i = 0; i < sizeof k_mesh / sizeof *k_mesh; i++)
                if (n == k_mesh[i].n && hash == k_mesh[i].hash) s_mesh = k_mesh[i].kind;
            if (s_mesh == HAIR && !closed()) s_mesh = OTHER;
            if (s_mesh == ARMS) s_p->narm = 0;
        }
    }
    const int arm = s_mesh == ARMS && per == 12;
    if (arm) sleeve(c, words, n);
    if ((s_mesh != HAIR && !arm) || words + 3 > sizeof b / 4) return 0;
    b[0] = b[1] = b[2] = 0;
    memcpy(&b[3], c, words * 4);
    gather(&b[4], n, per);
    emit(b, words + 3);
    return 1;
}
static void record(const uint32_t *w, uint32_t n) {
    if (s_set.n + n > sizeof s_set.w / 4) return;
    memcpy(&s_set.w[s_set.n], w, n * 4);
    s_set.n += n;
}
/* (the draw thread) VIF words on their way: 0, nothing to do with them; 1, sent on through emit, changed or not */
int skin_vif(const uint32_t *w, uint32_t count, Emit emit) {
    static int on;
    if (!on) {
        extern int gs_vif_clean(void);
        if ((!wants(0) && !wants(1)) || !gs_vif_clean()) return 0;   /* (from a command on, not from the middle of one's data) */
        on = 1;
    } else if (!wants(0) && !wants(1) && !s_nheld && !s_look && !s_skip) {
        s_mesh = OUT;
        s_side = -1;
        return on = 0;
    }
    uint32_t i = 0, from = 0;      /* from: the first word not sent on yet */
#define SEND(to) do { if ((to) > from) emit(&w[from], (to) - from); from = (to); } while (0)
    if (s_nheld) {
        uint32_t n = s_want - s_nheld < count ? s_want - s_nheld : count;
        memcpy(&s_held[3 + s_nheld], w, n * 4);
        s_nheld += n;
        i = from = n;
        if (s_nheld < s_want) return 1;
        s_nheld = 0;
        n = s_held[3 + 2] & 0xFFFF;
        if (!n || (s_want != 5 + 12 * n && s_want != 5 + 8 * n)) { mesh_end(emit); emit(s_held, s_want + 3); }
        else if (!strip(&s_held[3], s_want, emit)) emit(s_held, s_want + 3);
    }
    while (i < count) {
        if (s_skip) {
            uint32_t n = s_skip < count - i ? s_skip : count - i;
            if (s_rec) record(&w[i], n);
            i += n;
            s_skip -= n;
            continue;
        }
        const uint32_t at = i, code = w[i++], cmd = code >> 24 & 0x7F;
        if (!cmd) continue;
        if (cmd == 0x6C && (code & 0xBFFF) == 0x8000) {
            uint32_t words = 1 + data_words(code);
            if (count - at < words) {
                SEND(at);
                s_want = words;
                s_nheld = count - at;
                s_held[0] = s_held[1] = s_held[2] = 0;
                memcpy(&s_held[3], &w[at], s_nheld * 4);
                return 1;
            }
            const uint32_t nv = w[at + 2] & 0xFFFF;
            if (nv && (words == 5 + 12 * nv || words == 5 + 8 * nv)) {
                SEND(at);          /* (what came before goes first: a strip may send words of its own) */
                if (strip(&w[at], words, emit)) from = at + words;
            } else
                mesh_end(emit);
            i = at + words;
            continue;
        }
        if (cmd != 0x17 && code != 0x14000008u) {
            if (s_mesh > OTHER) {
                SEND(at);
                mesh_end(emit);
            }
            s_mesh = OUT;
        }
        s_skip = data_words(code);
        /* the material: from the constants on, the GIF data of three quadwords and of seven (the rest loads textures) */
        if (code == 0x6C1C0000u) { s_set.w[0] = 0x13000000u; s_set.w[1] = 0x01000404u; s_set.n = 2; s_fresh = 1; }
        else if (s_fresh && s_set.n >= 3 + 112) {
            s_fresh = 0;
            memcpy(s_con, &s_set.w[3], sizeof s_con);
            SEND(at);
            whose(emit);
        }
        if (s_side >= 0 && cmd == 0x50 && code == 0x50000003u) s_p = &s_passes[prim(&s_set) >> 24 & 1];
        s_rec = code == 0x6C1C0000u || code == HEADER || code == 0x14000000u || code == 0x01000404u || code == 0x50000003u || code == 0x50000007u;
        if (s_rec) record(&code, 1);
    }
    SEND(count);
    return 1;
}
int skin_vif_waits(void) { return s_nheld != 0; }   /* (words kept here: the VIF is not idle) */
