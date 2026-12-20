/* Pieces of ours on the fighters (skins.c): the astronaut's helmet, backpack and the rest, drawn by the game's own programs.
   The draw thread's VIF words pass through skin_vif. A fighter is a list of meshes, each its material's GIF data and then
   its strips (UNPACK V4-32 to TOPS: a header (1 for a strip, 0 for a list of triangles; the count), then position, normal, s t q of each vertex; MSCNT or
   MSCAL 8), already skinned by the game, and the whole list comes once for each pass (the two of the toon shading, the
   shadow, the silhouettes). Strips put after a mesh's own are drawn with its material, outline and shadow, in every pass.
   A mesh is known by the s t of its first strip. His transformed body is another model: the same clothes, most of their
   strips the same too, in another order and with another hair. So:
   - the face, the arms, the trousers, the shirt and the one under it tell where the bones are in this very picture: three
     vertices that move with the bone as one piece, for each, their strips known by their s t;
   - the pieces go after the last of these five, with the material of the shirt under, kept as it went by, and colours
     painted in a part of its texture nothing uses; then the visor's glass, over what is behind it;
   - the hair (known by its first strip, and by his own place in the world) and its loose tufts (which come later,
     without normals) are gathered at one point, so nothing of them shows.
   Only the picture changes. Nothing here runs without the skin. */
#include <math.h>
#include <stdint.h>
#include <string.h>
#include "rt.h"

int skin_chosen(void);
typedef void (*Emit)(const uint32_t *w, uint32_t n);
typedef struct { float x, y, z; } V3;
static V3 add(V3 a, V3 b) { return (V3){a.x + b.x, a.y + b.y, a.z + b.z}; }
static V3 sub(V3 a, V3 b) { return (V3){a.x - b.x, a.y - b.y, a.z - b.z}; }
static V3 mul(V3 a, float k) { return (V3){a.x * k, a.y * k, a.z * k}; }
static float dot(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
static V3 cross(V3 a, V3 b) { return (V3){a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
static V3 unit(V3 a) { float l = sqrtf(dot(a, a)); return l > 0 ? mul(a, 1 / l) : a; }

/* ---- the pieces, made once, each in the space of the bone it is fixed to: the head, the chest (x to his left, y up,
   z ahead), the shoulders, forearms and shins (y along the bone, to the hand or the foot) */
enum { WHITE, GOLD, DARK, GREY, RED, BLUE, ORANGE, SILVER, SKY };   /* skins.c paints them, in this order */
enum { HEAD, CHEST, ARM_R, ARM_L, WRIST_R, WRIST_L, SHIN_R, SHIN_L, BONES };
#define SEG 20
#define PER (2 * (SEG + 1))
typedef struct { V3 p[PER], n[PER]; int color, bone, glass; } Strip;   /* glass: how much of it shows, of 128; 0 solid */
static Strip s_strip[240];
static int s_nstrip, s_bone, s_glass;
static struct { float x, y, pow; } s_shape = {1, 1, 1};   /* a band's section: its half sizes, 1 an ellipse, under 1 nearer a box */
static float spow(float v, float e) { return v < 0 ? -powf(-v, e) : powf(v, e); }
static void wind(Strip *s) {
    float way = 0;   /* (the game's winding: the first triangle's cross product along the normal) */
    for (int k = 0; k + 2 < PER; k += 2)
        way += dot(cross(sub(s->p[k + 1], s->p[k]), sub(s->p[k + 2], s->p[k])), add(s->n[k], s->n[k + 1]));
    if (way < 0)
        for (int k = 0; k <= SEG; k++) {
            V3 t = s->p[2 * k]; s->p[2 * k] = s->p[2 * k + 1]; s->p[2 * k + 1] = t;
            t = s->n[2 * k]; s->n[2 * k] = s->n[2 * k + 1]; s->n[2 * k + 1] = t;
        }
}
/* a band around axis ax through o, from a (along the axis, radius) to b, its normals na and nb (along, outwards) */
static void band(V3 o, V3 ax, const float a[2], const float b[2], const float na[2], const float nb[2], int color) {
    if (s_nstrip >= (int)(sizeof s_strip / sizeof *s_strip)) return;
    ax = unit(ax);
    V3 u = unit(cross(fabsf(ax.y) > .9f ? (V3){0, 0, 1} : (V3){0, 1, 0}, ax)), v = cross(ax, u);
    Strip *s = &s_strip[s_nstrip++];
    s->color = color;
    s->bone = s_bone;
    s->glass = s_glass;
    for (int k = 0; k <= SEG; k++) {
        float t = 2 * 3.14159265f * ((float)k + .5f) / SEG, c = cosf(t), w = sinf(t), e = s_shape.pow;
        V3 d = add(mul(u, spow(c, e) * s_shape.x), mul(v, spow(w, e) * s_shape.y));
        V3 m = unit(add(mul(u, spow(c, 2 - e) / s_shape.x), mul(v, spow(w, 2 - e) / s_shape.y)));
        s->p[2 * k] = add(o, add(mul(ax, a[0]), mul(d, a[1])));
        s->p[2 * k + 1] = add(o, add(mul(ax, b[0]), mul(d, b[1])));
        s->n[2 * k] = unit(add(mul(ax, na[0]), mul(m, na[1])));
        s->n[2 * k + 1] = unit(add(mul(ax, nb[0]), mul(m, nb[1])));
    }
    wind(s);
}
#define PI 3.14159265f
/* part of a sphere around axis ax, from angle a0 to a1 in n bands; in: seen from inside */
static void ball(V3 o, V3 ax, float r, float a0, float a1, int n, int color, int in) {
    for (int k = 0; k < n; k++) {
        float a = a0 + (a1 - a0) * (float)k / (float)n, b = a0 + (a1 - a0) * (float)(k + 1) / (float)n, s = in ? -1.f : 1.f;
        band(o, ax, (float[]){r * cosf(a), r * sinf(a)}, (float[]){r * cosf(b), r * sinf(b)}, (float[]){s * cosf(a), s * sinf(a)},
             (float[]){s * cosf(b), s * sinf(b)}, color);
    }
}
/* a gleam on that sphere: along the circle at angle a, from turn t0 to t1, w wide in the middle and pointed at the ends */
static void gleam(V3 o, V3 ax, float r, float a, float w, float t0, float t1) {
    if (s_nstrip >= (int)(sizeof s_strip / sizeof *s_strip)) return;
    ax = unit(ax);
    V3 u = unit(cross((V3){0, 1, 0}, ax)), v = cross(ax, u);
    Strip *s = &s_strip[s_nstrip++];
    s->color = WHITE;
    s->bone = s_bone;
    s->glass = s_glass;
    for (int k = 0; k <= SEG; k++) {
        const float q = (float)k / SEG, t = t0 + (t1 - t0) * q, h = w / 2 * sinf(PI * q);
        for (int i = 0; i < 2; i++) {
            const float e = a + (i ? h : -h);
            V3 n = add(mul(ax, cosf(e)), add(mul(u, sinf(e) * cosf(t)), mul(v, sinf(e) * sinf(t))));
            s->n[2 * k + i] = n;
            s->p[2 * k + i] = add(o, mul(n, r));
        }
    }
    wind(s);
}
/* a solid of ax from o: h long, radii r0 and r1, its end closed */
static void disc(V3 o, V3 ax, float r0, float r1, float h, int side, int top) {
    float k = (r0 - r1) / h;
    band(o, ax, (float[]){0, r0}, (float[]){h, r1}, (float[]){k, 1}, (float[]){k, 1}, side);
    band(o, ax, (float[]){h, r1}, (float[]){h, 0}, (float[]){1, 0}, (float[]){1, 0}, top);
}
/* a block of rounded corners, ahead of o along ax: half sizes x and y, h deep, its front edge bevelled */
static void block(V3 o, V3 ax, float x, float y, float h, int side, int top) {
    const float b = .12f / (x < y ? x : y);
    s_shape.x = x; s_shape.y = y; s_shape.pow = .35f;
    band(o, ax, (float[]){0, 1}, (float[]){h - .1f, 1}, (float[]){0, 1}, (float[]){0, 1}, side);
    band(o, ax, (float[]){h - .1f, 1}, (float[]){h, 1 - b}, (float[]){.6f, 1}, (float[]){1, .6f}, side);
    band(o, ax, (float[]){h, 1 - b}, (float[]){h, 0}, (float[]){1, 0}, (float[]){1, 0}, top);
    s_shape.x = s_shape.y = s_shape.pow = 1;
}
/* a thick ring around ax: from y0 to y1, radius r, t thick */
static void ring(V3 o, V3 ax, float y0, float y1, float r, float t, int color) {
    const float m = (y0 + y1) / 2;
    band(o, ax, (float[]){y0, r - t}, (float[]){y0, r}, (float[]){-1, 0}, (float[]){-.6f, 1}, color);
    band(o, ax, (float[]){y0, r}, (float[]){m, r + t * .5f}, (float[]){-.6f, 1}, (float[]){0, 1}, color);
    band(o, ax, (float[]){m, r + t * .5f}, (float[]){y1, r}, (float[]){0, 1}, (float[]){.6f, 1}, color);
    band(o, ax, (float[]){y1, r}, (float[]){y1, r - t}, (float[]){.6f, 1}, (float[]){1, 0}, color);
}
static void make(void) {
    const V3 c = {0, .95f, -.45f}, face = {0, 0, 1}, up = {0, 1, 0}, back = {0, 0, -1};
    const float r = 1.8f, open = 1.14f, ri = r - .22f;
    s_bone = HEAD;
    ball(c, face, r, open, PI, 8, WHITE, 0);
    /* the opening's rim: from the shell out, ahead and in */
    const float s = sinf(open), k = cosf(open);
    const float q0[2] = {r * k, r * s}, q1[2] = {(r + .12f) * k, (r + .12f) * s}, q2[2] = {(r + .12f) * k + .16f, (r + .12f) * s - .1f}, q3[2] = {ri * k, ri * s};
    band(c, face, q0, q1, (float[]){-1, .3f}, (float[]){-.3f, 1}, GOLD);
    band(c, face, q1, q2, (float[]){0, 1}, (float[]){1, .4f}, GOLD);
    band(c, face, q2, q3, (float[]){1, -.2f}, (float[]){.2f, -1}, GOLD);
    ball(c, face, ri, open, 2.6f, 4, DARK, 1);
    /* a cap around the face, where the hair was */
    ball((V3){0, .95f, -.5f}, (V3){0, -.45f, 1}, 1.2f, .95f, 2.9f, 5, GREY, 0);
    for (int d = -1; d <= 1; d += 2)
        disc((V3){(float)d * (r - .12f), .9f, -.6f}, (V3){(float)d, 0, 0}, .55f, .55f, .3f, GREY, RED);
    /* an antenna */
    disc((V3){r + .05f, 1.2f, -.6f}, (V3){.15f, 1, 0}, .06f, .06f, 1.5f, GREY, GREY);
    ball((V3){r + .28f, 2.75f, -.6f}, up, .16f, 0, PI, 4, RED, 0);

    s_glass = 0x26;                                  /* the visor: the rest of the sphere, and the light on it */
    ball(c, face, r - .02f, 0, open + .02f, 5, SKY, 0);
    s_glass = 0x60;
    gleam(c, face, r, .86f, .2f, 1.75f, 2.9f);
    gleam(c, face, r, .6f, .09f, 1.95f, 2.6f);
    gleam(c, face, r, .9f, .1f, 5.1f, 5.75f);
    s_glass = 0;

    s_bone = CHEST;
    ring((V3){0, 1.2f, .15f}, (V3){0, 1, .12f}, 0, .3f, 1.3f, .22f, SILVER);             /* the collar the helmet sits in */
    block((V3){0, -.15f, -1.1f}, back, 1.3f, 1.55f, 1.25f, WHITE, WHITE);                 /* the backpack, its sides' tanks */
    block((V3){0, .55f, -2.3f}, back, .85f, .42f, .16f, GREY, BLUE);
    block((V3){0, -.75f, -2.3f}, back, .85f, .3f, .14f, GREY, SILVER);
    for (int d = -1; d <= 1; d += 2) {
        const V3 t = {(float)d * 1.42f, -1.25f, -1.75f};
        ball(t, (V3){0, -1, 0}, .42f, 0, PI / 2, 3, SILVER, 0);
        band(t, up, (float[]){0, .42f}, (float[]){1.9f, .42f}, (float[]){0, 1}, (float[]){0, 1}, SILVER);
        ball((V3){t.x, t.y + 1.9f, t.z}, up, .42f, 0, PI / 2, 3, ORANGE, 0);
    }
    block((V3){0, -.75f, 1.6f}, face, .8f, .5f, .5f, WHITE, SILVER);                      /* the panel, its lights and dial */
    disc((V3){.42f, -.6f, 2.05f}, face, .2f, .2f, .12f, GREY, BLUE);
    disc((V3){-.1f, -.6f, 2.05f}, face, .13f, .13f, .12f, GREY, RED);
    disc((V3){-.48f, -.6f, 2.05f}, face, .13f, .13f, .12f, GREY, GOLD);
    block((V3){0, -1.02f, 2.05f}, face, .55f, .11f, .12f, DARK, DARK);

    for (int b = ARM_R; b <= ARM_L; b++) {       /* the shoulders */
        s_bone = b;
        ball((V3){0, .2f, 0}, (V3){0, -1, 0}, 1.3f, 0, 1.45f, 5, WHITE, 0);
        ring((V3){0, 0, 0}, up, -.02f, .24f, 1.36f, .2f, ORANGE);
    }
    for (int b = WRIST_R; b <= WRIST_L; b++) {   /* the gloves' cuffs */
        s_bone = b;
        const V3 o = {0, 0, .05f};
        band(o, up, (float[]){-.55f, .86f}, (float[]){.6f, .74f}, (float[]){.1f, 1}, (float[]){.1f, 1}, WHITE);
        ring(o, up, -.75f, -.5f, .92f, .25f, BLUE);
        ring(o, up, .55f, .8f, .8f, .25f, SILVER);
    }
    for (int b = SHIN_R; b <= SHIN_L; b++) {     /* the boots' tops */
        s_bone = b;
        ring((V3){0, 0, .25f}, up, .95f, 1.35f, 1.05f, .35f, SILVER);
    }
}

/* ---- the stream */
#define HAIR_0 0xe35a63e9ca515bf2ull   /* the hair's first strip, 13 vertices: in all his costumes */
#define HAIR_1 0x86352471a762bbedull   /* and its second one, 7: in this one */
enum { FACE, ARMS, LEGS, SHIRT, GI, KNOWN_ALL, CLOTH = KNOWN_ALL };   /* (SHIRT: the one under the GI) */
static const struct { uint32_t n; uint64_t hash; int which; } k_mesh[] = {
    {39, 0xbaf98b13d2831bd4ull, FACE}, {27, 0xb5f22acc60b68a2aull, ARMS}, {41, 0x9f5492bfc55d1ac8ull, LEGS},
    {19, 0x21cd5f3f79c4a0caull, SHIRT}, {19, 0xf638998621cb0288ull, GI},
    {14, 0x11149d87c90b6832ull, CLOTH}, {12, 0xd876d8bb65f95ddcull, CLOTH},      /* the belt, the wrist bands */
    {15, 0xe674ef112cffbd8cull, CLOTH}, {11, 0x21d33f7c6cac44dbull, CLOTH},      /* the boots, their soles */
};
typedef struct { V3 o, x, y, z; int got; } Place;       /* where a bone's space is, in the fighter's (got: 7, known) */
/* a bone's place: three vertices that move with it as one piece, in any of his forms (the mesh; the strip by its s t, and
   the vertex, of each), and the bone's space from theirs, measured on the fighter standing */
typedef struct { uint8_t mesh; struct { uint32_t strip, v; } at[3]; float k[3][3], t[3]; } Bone;
static const Bone k_bones[BONES] = {
    {FACE, {{0x4ef138ee, 5}, {0x73e9acd9, 9}, {0x9199d10c, 7}}, {{0.61062f, 0.78425f, -0.11001f}, {-0.21161f, 0.29544f, 0.93164f}, {0.76314f, -0.54559f, 0.34635f}}, {-1.14425f, 0.42987f, -0.86843f}},   /* the head */
    {GI, {{0x6bd94d90, 4}, {0x21cb0288, 9}, {0xf4166a15, 1}}, {{0.32648f, 0.28121f, 0.90240f}, {0.89007f, -0.41276f, -0.19340f}, {0.31809f, 0.86635f, -0.38505f}}, {-0.79654f, -0.72751f, -1.29130f}},   /* the chest */
    {ARMS, {{0x60b68a2a, 14}, {0x1d0ba375, 17}, {0x92ccce6c, 1}}, {{-0.39964f, 0.85335f, -0.33479f}, {0.24929f, -0.25028f, -0.93553f}, {-0.88212f, -0.45734f, -0.11271f}}, {-0.15683f, -0.18623f, 0.80450f}},   /* the right shoulder */
    {ARMS, {{0xcb08e51b, 4}, {0x8d41bd27, 8}, {0xd363e4dc, 14}}, {{0.79882f, 0.60156f, 0.00415f}, {0.01000f, -0.02018f, 0.99975f}, {0.60149f, -0.79857f, -0.02214f}}, {-0.87611f, -0.13696f, -0.20364f}},   /* the left one */
    {ARMS, {{0x1ce2189c, 14}, {0x66b28dc8, 4}, {0x1d0ba375, 7}}, {{0.45234f, 0.09508f, 0.88676f}, {0.88164f, -0.19765f, -0.42854f}, {0.13452f, 0.97565f, -0.17324f}}, {-0.23141f, -1.05527f, -0.46330f}},   /* the right forearm */
    {ARMS, {{0x99d24bfe, 9}, {0xe02f24dd, 14}, {0xd363e4dc, 3}}, {{0.62259f, 0.78227f, -0.02108f}, {0.64598f, -0.52896f, -0.55037f}, {-0.44169f, 0.32903f, -0.83465f}}, {-0.84135f, -0.84806f, 0.11237f}},   /* the left one */
    {LEGS, {{0x8f84be5f, 4}, {0x4a45c993, 3}, {0xc586890d, 2}}, {{-0.92150f, 0.31813f, 0.22280f}, {0.26397f, 0.09221f, 0.96011f}, {0.28490f, 0.94355f, -0.16895f}}, {1.10191f, -0.47753f, -1.38334f}},   /* the right shin */
    {LEGS, {{0xae17c560, 2}, {0xae17c560, 7}, {0xa22e11f8, 3}}, {{-0.76926f, 0.59944f, 0.22116f}, {-0.29529f, -0.02657f, -0.95504f}, {-0.56661f, -0.79998f, 0.19745f}}, {0.30388f, 0.05816f, 1.61358f}},   /* the left one */
};
static enum { OUT, OTHER, HAIR_MAYBE, HAIR, KNOWN } s_mesh;
static int s_which;                                     /* (KNOWN) */
/* what went by in a pass. The toon shading's two come mixed, a mesh in one and then in the other: kept apart */
typedef struct {
    uint32_t passed;                                    /* the meshes of k_mesh, a bit each */
    Place place[BONES];
    V3 seen[BONES][3];
    uint32_t shirt[400], nshirt;                        /* the shirt's material */
    uint32_t arm[48][3 + 5 + 12 * 60 + 4], narm;        /* the arms, kept to be drawn with it, as sleeves: in their own they can only be skin */
} Pass;
static Pass s_passes[2] __attribute__((aligned(64))), *s_p = s_passes;
static uint32_t s_con[16], s_his[16];                   /* the place in the world of the mesh at hand; his */
static uint32_t s_set[400];                            /* the material of the mesh at hand (its constants, its GIF data but for */
static uint32_t s_nset, s_rec;                          /* the textures'); more of it to come */
static uint32_t s_held[3 + 1 + 1024] __attribute__((aligned(64)));   /* a strip cut by the end of the words, after three NOPs */
static uint32_t s_nheld, s_want, s_skip;
static uint32_t s_wait[1200] __attribute__((aligned(64)));           /* the hair's first strip, until the second tells whose it is */
static uint32_t s_nwait;

static uint64_t st_hash(const uint32_t *d, uint32_t n, uint32_t per) {
    uint64_t h = 1469598103934665603ull;
    for (uint32_t v = 0; v < n; v++) {
        const uint8_t *p = (const uint8_t *)&d[4 + per * v + per - 4];
        for (int i = 0; i < 8; i++) h = (h ^ p[i]) * 1099511628211ull;
    }
    return h;
}
static V3 at3(const uint32_t *d) { V3 v; memcpy(&v, d, 12); return v; }
static void find(int b) {
    const Bone *q = &k_bones[b];
    Place *w = &s_p->place[b];
    V3 a = s_p->seen[b][0], x = unit(sub(s_p->seen[b][1], a)), z = unit(cross(x, sub(s_p->seen[b][2], a))), y = cross(z, x), e[3];
    for (int i = 0; i < 3; i++) e[i] = add(add(mul(x, q->k[i][0]), mul(y, q->k[i][1])), mul(z, q->k[i][2]));
    w->x = e[0]; w->y = e[1]; w->z = e[2];
    w->o = sub(a, add(add(mul(e[0], q->t[0]), mul(e[1], q->t[1])), mul(e[2], q->t[2])));
}
/* a strip of one of the five meshes: the bones' vertices in it */
static void look(int mesh, uint32_t hash, const uint32_t *d, uint32_t n) {
    for (int b = 0; b < BONES; b++) {
        const Bone *q = &k_bones[b];
        if (q->mesh != mesh) continue;
        for (int i = 0; i < 3; i++)
            if (q->at[i].strip == hash && q->at[i].v < n && s_p->place[b].got != 7) {
                s_p->seen[b][i] = at3(&d[4 + 12 * q->at[i].v]);
                if ((s_p->place[b].got |= 1 << i) == 7) find(b);
            }
    }
}
static V3 turn(const Place *w, V3 v) { return add(add(mul(w->x, v.x), mul(w->y, v.y)), mul(w->z, v.z)); }
static void colour_at(float *st, int color) { st[0] = (148.f + 24.f * (float)(color % 5)) / 256.f; st[1] = .25f + .5f * (float)(color / 5); }
static void sleeve(const uint32_t *c, uint32_t words, uint32_t n) {
    if (s_p->narm >= 48 || n > 60) return;
    uint32_t *b = s_p->arm[s_p->narm++];
    b[0] = b[1] = b[2] = 0;
    memcpy(&b[3], c, words * 4);
    for (uint32_t v = 0; v < n; v++) {
        float st[2];
        colour_at(st, WHITE);
        memcpy(&b[8 + 12 * v + 8], st, 8);
    }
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
static uint32_t prim(const uint32_t *w, uint32_t n) {
    uint32_t v = 0;
    for (uint32_t i = 0; i + 2 < n; i += 1 + data_words(w[i]))
        if (w[i] == HEADER) v = w[i + 2];
    return v;
}
/* the shirt's material again; glass: mixed with what is there, and leaving no depth (what comes later, as the eyes of his
   other forms, still shows) */
static void material(int glass, Emit emit) {
    static uint32_t b[400] __attribute__((aligned(64)));
    memcpy(b, s_p->shirt, s_p->nshirt * 4);
    for (uint32_t i = 0; glass && i < s_p->nshirt;) {
        const uint32_t code = b[i++];
        if (code == HEADER)
            for (int k = 0; k < 3; k++) b[i + 4 * k + 1] |= 1u << 21;                /* PRIM: ABE */
        for (uint32_t k = i; (code >> 24) == 0x50 && k < i + data_words(code); k += 4) {
            if (b[k + 2] == 0x42) { b[k] = 0x64; b[k + 1] = (uint32_t)glass; }       /* ALPHA_1: (ours - there) * glass + there */
            if (b[k + 2] == 0x47) b[k] = 0x51001;                                    /* TEST_1: never passes, then only the colour */
        }
        i += data_words(code);
    }
    emit(b, s_p->nshirt);
}
static void strips(int glass, Emit emit) {
    static uint32_t b[4 + 4 + 12 * PER + 4] __attribute__((aligned(64)));
    uint32_t sent = 0;
    for (int i = 0; i < s_nstrip; i++) {
        const Strip *s = &s_strip[i];
        const Place *w = &s_p->place[s->bone];
        if (w->got != 7 || !s->glass != !glass) continue;
        if (s->glass != glass) {
            glass = s->glass;
            material(glass, emit);
            sent = 0;
        }
        b[0] = b[1] = b[2] = 0;
        b[3] = 0x6C00C000u | (1u + 3u * PER) << 16;
        b[4] = 1; b[5] = PER; b[6] = b[7] = 0;
        for (int v = 0; v < PER; v++) {
            V3 p = add(w->o, turn(w, s->p[v])), q = turn(w, s->n[v]);
            float f[12] = {p.x, p.y, p.z, 1, q.x, q.y, q.z, 1, 0, 0, 1, 0};
            colour_at(&f[8], s->color);
            memcpy(&b[8 + 12 * v], f, 48);
        }
        uint32_t n = 8 + 12 * PER;
        b[n] = sent++ ? 0x17000000u : 0x14000008u;   /* (the program goes over to strips: a mesh's last batches are lists) */
        b[n + 1] = b[n + 2] = b[n + 3] = 0;
        emit(b, n + 4);
    }
}
/* all his meshes have gone by */
static void pieces(Emit emit) {
    if (!s_nstrip) make();
    if (s_p->nshirt) {
        material(0, emit);
        sleeves(emit);
        strips(0, emit);
        /* (the glass in the first pass alone: the next ones add shade, outline and shadow) */
        if (prim(s_p->shirt, s_p->nshirt) == 0x300DC018u) strips(1, emit);
    }
    s_p->passed = 0;
    for (int i = 0; i < BONES; i++) s_p->place[i].got = 0;
}
static void gather(uint32_t *d, uint32_t n, uint32_t per) {
    for (uint32_t v = 1; v < n; v++) memcpy(&d[4 + per * v], &d[4], 12);
}
static void release(Emit emit) {   /* the words kept aside go on */
    uint32_t n = s_nwait;
    s_nwait = 0;
    if (n) emit(s_wait, n);
}
static void keep(const uint32_t *w, uint32_t n, Emit emit) {
    if (s_nwait + n > sizeof s_wait / 4) { s_mesh = OTHER; release(emit); emit(w, n); return; }
    memcpy(&s_wait[s_nwait], w, n * 4);
    s_nwait += n;
}
static int his(void) { return !memcmp(s_con, s_his, sizeof s_con); }
static void known(int which) {
    s_mesh = KNOWN;
    s_which = which;
    if (which >= KNOWN_ALL) return;
    s_p = &s_passes[prim(s_set, s_nset) >> 24 & 1];          /* (the second of the shading's draws with the context 2) */
    if ((s_p->passed && !his()) || (s_p->passed & 1u << which)) {   /* (a list cut short: from the start) */
        s_p->passed = 0;
        for (int i = 0; i < BONES; i++) s_p->place[i].got = 0;
    }
    memcpy(s_his, s_con, sizeof s_his);
    s_p->passed |= 1u << which;
    if (which == ARMS) s_p->narm = 0;
    if (which == SHIRT) memcpy(s_p->shirt, s_set, (s_p->nshirt = s_nset) * 4);
}
/* a strip whole: c its code, then its data. 1: it was sent on (or kept) here */
static int strip(const uint32_t *c, uint32_t words, Emit emit) {
    static uint32_t b[1060] __attribute__((aligned(64)));
    const uint32_t *d = c + 1;
    uint32_t n = d[1] & 0xFFFF, per = (words - 5) / n;
    if (per == 8) {
        if (s_mesh == OUT) s_mesh = n > 30 && his() ? HAIR : OTHER;   /* (the smaller ones are his brows) */
    } else if (s_mesh == OUT) {
        const uint64_t hash = st_hash(d, n, 12);
        s_mesh = OTHER;
        if (n == 13 && hash == HAIR_0) {
            s_mesh = HAIR_MAYBE;
            s_wait[0] = s_wait[1] = s_wait[2] = 0;
            s_nwait = 3;
            keep(c, words, emit);
            return 1;
        }
        for (uint32_t i = 0; i < sizeof k_mesh / sizeof *k_mesh; i++)
            if (n == k_mesh[i].n && hash == k_mesh[i].hash) known(k_mesh[i].which);
        /* (a Super Saiyan's hair, and one's of the second level: nothing else of his begins with nine) */
        if (s_mesh == OTHER && his() && ((n == 12 && hash == 0xc84da17f165bf954ull) || n == 9)) s_mesh = HAIR;
    } else if (s_mesh == HAIR_MAYBE) {
        if (n == 7 && st_hash(d, n, 12) == HAIR_1) {
            s_mesh = HAIR;
            gather(&s_wait[4], 13, 12);
        } else
            s_mesh = OTHER;
        release(emit);
    }
    const int arm = s_mesh == KNOWN && s_which == ARMS && per == 12;
    if (arm) sleeve(c, words, n);
    if (s_mesh == KNOWN && s_which < KNOWN_ALL && per == 12) look(s_which, (uint32_t)st_hash(d, n, 12), d, n);
    if ((s_mesh != HAIR && !arm) || words + 3 > sizeof b / 4) return 0;
    b[0] = b[1] = b[2] = 0;
    memcpy(&b[3], c, words * 4);
    gather(&b[4], n, per);
    emit(b, words + 3);
    return 1;
}
static void mesh_end(Emit emit) {
    if (s_mesh == HAIR_MAYBE) release(emit);
    if (s_mesh == KNOWN && s_p->passed == (1u << KNOWN_ALL) - 1) pieces(emit);
    s_mesh = OUT;
}
static void record(const uint32_t *w, uint32_t n) {
    if (s_nset + n > sizeof s_set / 4) return;
    memcpy(&s_set[s_nset], w, n * 4);
    s_nset += n;
    if (s_nset >= 2 + 17) memcpy(s_con, &s_set[3], sizeof s_con);
}
/* (the draw thread) VIF words on their way: 0, nothing to do with them; 1, sent on through emit, changed or not */
int skin_vif(const uint32_t *w, uint32_t count, Emit emit) {
    if (skin_chosen() != 2) return 0;
    uint32_t i = 0, from = 0;      /* from: the first word not sent on yet */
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
                if (at > from) { if (s_mesh == HAIR_MAYBE) keep(&w[from], at - from, emit); else emit(&w[from], at - from); }
                s_want = words;
                s_nheld = count - at;
                s_held[0] = s_held[1] = s_held[2] = 0;
                memcpy(&s_held[3], &w[at], s_nheld * 4);
                return 1;
            }
            const uint32_t nv = w[at + 2] & 0xFFFF;
            if (nv && (words == 5 + 12 * nv || words == 5 + 8 * nv)) {
                /* (what came before goes first: a strip may send words of its own) */
                if (at > from) { if (s_mesh == HAIR_MAYBE) keep(&w[from], at - from, emit); else emit(&w[from], at - from); }
                from = at;
                if (strip(&w[at], words, emit)) from = at + words;
            } else
                mesh_end(emit);
            i = at + words;
            continue;
        }
        if (cmd != 0x17 && code != 0x14000008u) {
            if (s_mesh > OTHER) {
                if (at > from) { if (s_mesh == HAIR_MAYBE) keep(&w[from], at - from, emit); else emit(&w[from], at - from); }
                from = at;
                mesh_end(emit);
            }
            s_mesh = OUT;
        }
        s_skip = data_words(code);
        /* the material: from the constants on, the GIF data of three quadwords and of seven (the rest loads textures) */
        if (code == 0x6C1C0000u) { s_set[0] = 0x13000000u; s_set[1] = 0x01000404u; s_nset = 2; }
        s_rec = code == 0x6C1C0000u || code == HEADER || code == 0x14000000u || code == 0x01000404u || code == 0x50000003u || code == 0x50000007u;
        if (s_rec) record(&code, 1);
    }
    if (count > from) { if (s_mesh == HAIR_MAYBE) keep(&w[from], count - from, emit); else emit(&w[from], count - from); }
    return 1;
}
int skin_vif_waits(void) { return s_nheld || s_nwait > 0; }   /* (words kept here: the VIF is not idle) */
