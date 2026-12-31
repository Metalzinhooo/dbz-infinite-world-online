/* Nappa as Polyphemus, Poseidon's son: a giant drawn as the game draws its own, each thing one flat colour with a few thin
   lines of ink, its forms large and plain. One eye, a horn, tusks, Nappa's own moustache over a beard; stone grown out of
   his right shoulder and arm, a pelt on the left, a man's skull for a buckle, a tree for a club */
#define CYC_FLESH SK_SILVER
#define CYC_STONE SK_MAIN
#define CYC_WOOL SK_METAL
#define CYC_WOOD SK_ACCENT
#define CYC_HAIR SK_DARK
#include "ciclope_paint.h"
static float s_cyc_d;
static float len(V3 a) { return sqrtf(dot(a, a)); }
static const float k_cyc_at[CY_PARTS][4] = {{0, .25f, .5f, .375f}, {.5f, .25f, .25f, .375f}, {.75f, .25f, .25f, .375f}, {0, .625f, .375f, .375f}, {.375f, .625f, .1875f, .1875f}, {.5625f, .625f, .1875f, .1875f},
    {.75f, .625f, .125f, .1875f}, {.875f, .625f, .125f, .1875f}, {.375f, .8125f, .21875f, .1875f}, {.6875f, .8125f, .125f, .1875f}, {.8125f, .8125f, .1875f, .1875f}, {.59375f, .8125f, .09375f, .1875f}, {.375f, .125f, .625f, .125f}};
/* the strips made since from: on that part of his picture */
static void cyc_onto(int from, int part) {
    for (int i = from; i < s_nstrip; i++) {
        Strip *s = &s_strip[i];
        for (int k = 0; k < s->nv; k++)
            for (int j = 0; j < 2; j++) { const float t = s->uv[k][j], q = t < .012f ? .012f : t > .988f ? .988f : t; s->uv[k][j] = k_cyc_at[part][j] + k_cyc_at[part][2 + j] * q; }
        s->color = P_WHOLE;
    }
}
#define ON(part, ...) do { const int from_ = s_nstrip; __VA_ARGS__; cyc_onto(from_, part); } while (0)
/* a stone cut in facets: rings of points about its axis, each facet with a light of its own. n its sides, pts: how high, how wide */
static void cyc_cut(V3 o, V3 d, V3 to, const float (*pts)[2], int rings, int n, float bend, float q, int color) {
    V3 at[7][10];
    Strip *s = NULL;
    d = unit(d);
    const V3 x = unit(cross(fabsf(d.y) > .9f ? (V3){0, 0, 1} : (V3){0, 1, 0}, d)), y = cross(d, x);
    for (int r = 0; r < rings; r++)
        for (int i = 0; i < n; i++) {
            const float j = fr1(sinf((float)(i * 7 + r * 13) + q * 97) * 43.7f), g = 2 * PI * ((float)i + .28f * j + .5f * (float)(r & 1) * (rings > 3)) / (float)n + q * 9, w = pts[r][1] * (.84f + .32f * j);
            at[r][i] = add(o, add(mul(d, pts[r][0] * (.95f + .1f * j)), add(mul(add(mul(x, cosf(g)), mul(y, sinf(g))), w), mul(to, bend * pts[r][0] * pts[r][0]))));
        }
    for (int r = 0; r + 1 < rings; r++) {
        V3 mid = o; for (int i = 0; i < n; i++) mid = add(mid, mul(sub(add(mul(at[r][i], .5f), mul(at[r + 1][i], .5f)), o), 1 / (float)n));
        for (int i = 0; i < n; i++)
            for (int h = 0; h < 2; h++) {
                const V3 a = at[r][i], b = at[r][(i + 1) % n], c = at[r + 1][i], e = at[r + 1][(i + 1) % n];
                const V3 t[3] = {h ? b : a, h ? e : b, c};
                V3 m = cross(sub(t[1], t[0]), sub(t[2], t[0]));
                if (dot(m, m) < 1e-9f) continue;
                m = unit(m);
                V3 p[4] = {t[0], t[1], t[2], t[2]};
                if (dot(m, sub(t[0], mid)) < 0) m = mul(m, -1), p[0] = t[1], p[1] = t[0];
                if (!s || s->nv + 6 > PER) s = strip_new(color, 0);
                for (int k = s->nv ? 0 : 2; k < 6; k++) {    /* (the first two only lead there from the facet before) */
                    const V3 c_ = p[k < 3 ? 0 : k - 2 > 3 ? 3 : k - 2];
                    const int v = s->nv++;
                    s->p[v] = c_, s->n[v] = unit(add(m, mul(unit(sub(c_, mid)), .22f)));
                    s->uv[v][0] = s->uv[v][1] = 0;
                    if (k < 2 && v) s->p[v] = k ? p[0] : s->p[v - 1], s->n[v] = k ? s->n[v] : s->n[v - 1];
                }
            }
    }
}

/* and one drawn out to a point */
static void cyc_spike(V3 o, V3 d, V3 to, float h, float r, float bend, float q) {
    const float t[5][2] = {{-.12f * h, r}, {.18f * h, .92f * r}, {.52f * h, .60f * r}, {.80f * h, .28f * r}, {h, 0}};
    cyc_cut(o, d, to, t, 5, 5, bend, q, CYC_STONE);
}

/* ---- his head: th from ahead to his left, y from his jaw to his crown */
static V3 cyc_head(float th, float y, float out) {
    static const float k[11][4] = {{-.88f, .54f, 1.02f, .20f}, {-.68f, .96f, 1.38f, .50f}, {-.32f, 1.17f, 1.40f, .86f}, {.10f, 1.20f, 1.26f, 1.06f}, {.55f, 1.20f, 1.20f, 1.18f}, {1.00f, 1.21f, 1.22f, 1.24f}, {1.45f, 1.16f, 1.20f, 1.24f}, {1.85f, .98f, .99f, 1.10f}, {2.15f, .70f, .68f, .82f}, {2.32f, .38f, .36f, .45f}, {2.38f, .01f, .01f, .01f}};
    int i = 0;
    while (i < 9 && y > k[i + 1][0]) i++;
    float q = (y - k[i][0]) / (k[i + 1][0] - k[i][0]);
    q = q < 0 ? 0 : q > 1 ? 1 : q;
    th = atan2f(sinf(th), cosf(th));
    const float c = cosf(th), s = sinf(th), u = fabsf(th), x = k[i][1] + (k[i + 1][1] - k[i][1]) * q, z = c > 0 ? k[i][2] + (k[i + 1][2] - k[i][2]) * q : k[i][3] + (k[i + 1][3] - k[i][3]) * q;
    const float ex = s * x / .70f, ey = (y - .82f) / .54f, e = sqrtf(ex * ex + ey * ey);
    const float brow = .30f * hump(y, 1.34f + .24f * smooth(.05f, .75f, u), .20f) * smooth(1.20f, .75f, u), cheek = .17f * hump(u, .80f, .28f) * hump(y, .20f, .24f), hollow = -.12f * hump(u, .95f, .24f) * hump(y, -.18f, .24f);
    const float d = brow - .30f * (c > 0) * smooth(1.10f, .70f, e) + cheek + hollow + .10f * hump(u, .0f, .40f) * hump(y, -.72f, .20f) - .06f * hump(u, 1.2f, .25f) * hump(y, 1.45f, .35f);
    return (V3){s * (x + d + out), y, c * (z + d + out) - .08f};
}
static Spot cyc_skull(float a, float b) { const float th = 2 * PI * (a - .5f), y = -.88f + 3.26f * b; return (Spot){cyc_head(th, y, 0), a, 1 - (y + .90f) / 3.30f}; }
static Spot cyc_teeth(float a, float b) {                    /* clenched, his lips drawn back */
    const float t = (a * 2 - 1) * .62f, w = .19f * powf(cosf(t / .62f * PI / 2 * .97f), .45f);
    return (Spot){cyc_head(t, -.38f + .10f * t * t / .38f + (b - .5f) * 2 * w, .05f), a, 1 - b};
}
static Rail cyc_lip(float a) {
    const float t = (a * 2 - 1) * .66f, w = .20f * powf(cosf(t / .66f * PI / 2 * .97f), .45f);
    return (Rail){cyc_head(t, -.38f + .10f * t * t / .38f + s_cyc_d * w, .03f), {sinf(t), 0, cosf(t)}};
}
/* a lock of hair or of a pelt: thick, flat, bent once, to a point; its own picture on it */
static void cyc_lock(V3 o, V3 d, V3 to, float h, float bend, float wide, int part) { ON(part, horn(o, d, to, h, bend, wide, wide * .55f, 6, CYC_HAIR)); }
static Spot cyc_neck(float a, float b) {                     /* on the head's bone, its foot deep between his shoulders: it turns with him and never parts */
    const float th = 2 * PI * (a - .5f), u = fabsf(th), r = .90f + .42f * smooth(.22f, .75f, b) + .09f * hump(u, .55f + .5f * (1 - b), .24f) + .10f * smooth(2.0f, 2.8f, u);
    return (Spot){{sinf(th) * r * 1.06f, -.35f - 2.0f * b, cosf(th) * r - .12f}, a, b};
}
static void cyc_face(void) {
    const int first = s_nstrip;
    s_bone = SKULL, s_hat = 3;
    ON(CY_HEAD, sheets(cyc_skull, 3, 28, CYC_FLESH, 1, NULL));
    const V3 e = {0, .82f, .54f}, look = unit((V3){0, -.05f, 1});
    int was = s_nstrip;
    s_seg = SEG, ball(e, look, .74f, 0, 1.12f, 8, SK_LIGHT2, 0);
    for (int i = was; i < s_nstrip; i++) { Strip *s = &s_strip[i]; for (int k = 0; k < s->nv; k++) { const V3 d = sub(s->p[k], e); s->uv[k][0] = .5f + .5f * d.x / .68f, s->uv[k][1] = .5f - .5f * (d.y + .05f * d.z) / .68f; } }
    cyc_onto(was, CY_EYE);
    const V3 up = unit((V3){0, 1, .16f}), low = unit((V3){0, -1, .05f});
    ball(e, up, .82f, 0, 1.06f, 6, CYC_FLESH, 0), ring(e, up, .36f, .42f, .725f, .06f, SK_DARK);              /* lids, and the line of ink along the upper one */
    ball(e, low, .80f, 0, .92f, 6, CYC_FLESH, 0), ring(e, low, .46f, .50f, .64f, .03f, SK_DARK);
    /* the one brow, a black V */
    BOTH {
        cyc_lock((V3){0, 1.22f, 1.40f}, unit(vx(d, 1, .30f, -.10f)), unit(vx(d, .2f, .5f, -1)), 1.42f, .95f, .24f, CY_HAIR);
        cyc_lock(vx(d, .30f, 1.36f, 1.36f), unit(vx(d, 1, .62f, -.05f)), unit(vx(d, .2f, .2f, -1)), .95f, .75f, .20f, CY_HAIR);
    }
    /* his nose: a wedge, its two wings */
    horn((V3){0, .42f, 1.08f}, unit((V3){0, -1, .52f}), AHEAD, .56f, -.2f, .20f, .17f, 4, CYC_FLESH);
    s_seg = 12, s_shape.x = 1.35f, s_shape.y = .85f, ball((V3){0, .07f, 1.36f}, AHEAD, .20f, 0, PI, 6, CYC_FLESH, 0), s_shape.x = s_shape.y = 1;
    BOTH ball(vx(d, .24f, .05f, 1.26f), AHEAD, .15f, 0, PI, 5, CYC_FLESH, 0);
    s_seg = SEG;
    ON(CY_TEETH, sheets(cyc_teeth, 1, 3, SK_TRIM, 1, NULL));
    for (int i = 0; i < 2; i++) s_cyc_d = i ? 1.f : -1.f, fur(cyc_lip, 1, .055f, 0, CYC_FLESH, NULL);
    BOTH ON(CY_BONE, horn(cyc_head((float)d * .50f, -.58f, .06f), unit(vx(d, .42f, 1, .34f)), unit(vx(-d, .3f, .6f, -.2f)), 1.05f, .55f, .16f, .15f, 7, SK_TRIM));
    BOTH {                                                   /* ears, long and pointed */
        horn(vx(d, 1.10f, .60f, -.10f), unit(vx(d, 1, .42f, -.50f)), UP, 1.45f, .30f, .13f, .38f, 6, CYC_FLESH);
        horn(vx(d, 1.20f, .60f, .0f), unit(vx(d, 1, .42f, -.50f)), UP, 1.05f, .30f, .06f, .20f, 5, SK_GLASS);
    }
    ON(CY_BONE, horn((V3){0, 1.62f, .92f}, unit((V3){0, .52f, 1}), UP, 1.75f, 1.0f, .36f, .36f, 10, SK_TRIM));
    ring((V3){0, 1.68f, 1.02f}, unit((V3){0, .55f, 1}), -.08f, .08f, .40f, .10f, CYC_FLESH);
    /* hair behind a bald crown, a beard, his moustache: a few thick locks */
    for (int r = 0; r < 2; r++)
        for (int i = 0; i < 8 - r; i++) {
            const float t = 1.42f + (2 * PI - 2.84f) * ((float)i + .5f * (float)r) / 7, f = fr1((float)(i + 5 * r) * .618f);
            cyc_lock(cyc_head(t, 1.10f - .50f * (float)r, -.16f), unit((V3){sinf(t), .10f - .35f * (float)r, cosf(t) - .1f}), DOWN, 1.35f + .55f * f + .30f * (float)r, 1.05f, .40f, CY_HAIR);
        }
    for (int r = 0; r < 2; r++)
        for (int i = 0; i < 9 - 2 * r; i++) {
            const float q = ((float)i + (float)r) / 8, t = -1.50f + 3.0f * q, mid = 1 - fabsf(2 * q - 1);
            cyc_lock(cyc_head(t, -.66f - .10f * (float)r + .62f * (1 - mid) * (1 - mid), -.10f), unit((V3){sinf(t) * .75f, -.75f, cosf(t) * (r ? .35f : .80f)}), unit((V3){-.25f * sinf(t), -1, -.15f}), .60f + .62f * mid + .16f * (float)(i & 1), .45f, .32f, CY_HAIR);
        }
    BOTH {
        cyc_lock(vx(d, .06f, -.10f, 1.42f), unit(vx(d, 1, -.12f, .10f)), unit(vx(d, .1f, -1, -.4f)), 1.10f, 1.25f, .19f, CY_HAIR);
        cyc_lock(vx(d, .04f, -.04f, 1.40f), unit(vx(d, 1, .16f, .02f)), unit(vx(d, .1f, -1, -.5f)), .80f, 1.0f, .15f, CY_HAIR);
    }
    for (int i = first; i < s_nstrip; i++) for (int k = 0; k < s_strip[i].nv; k++) s_strip[i].p[k].y += .40f;      /* (his head up off the shoulders) */
    sheets(cyc_neck, 2, 8, CYC_FLESH, 1, NULL);
}
/* ---- his body, from the game's rings: plates of muscle */
static V3 cyc_body(float th, float t, float out) {
    th = atan2f(sinf(th), cosf(th));
    const float c = cosf(th), s = sinf(th), u = fabsf(th), v = PI - u, nk = .12f * smooth(8, 11.2f, t), yy = ring_at(3, t) * s * s + ring_at(c > 0 ? 4 : 5, t) * c * c, y = yy - .20f * smooth(3.7f, 4.7f, yy) * (.35f + .65f * s * s);      /* (his shoulders fall away from the neck) */
    const float pec = .05f * smooth(.02f, .10f, u) * smooth(1.10f, .95f, u) * smooth(1.95f, 2.10f, y) * smooth(4.0f, 3.4f, y);      /* (flat: two square plates, drawn more than raised) */
    const float row = fabsf(sinf((y + .32f) * PI / .64f)), abs_ = .15f * powf(row, .35f) * smooth(.03f, .10f, u) * smooth(.62f, .50f, u) * smooth(-.70f, -.4f, y) * smooth(1.95f, 1.75f, y);
    const float lat = .50f * hump(u, 1.72f, .46f) * hump(y, 3.0f, 1.05f) - .10f * hump(u, .82f, .13f) * smooth(1.9f, 1.4f, y), trap = .22f * smooth(.35f, 1.1f, u) * smooth(3.8f, 4.7f, y);
    const float back = smooth(1.85f, 2.3f, u) * (.28f * hump(y, 3.4f, 1.5f) + .10f * hump(v, .42f, .30f) * hump(y, 1.6f, .9f)) - .11f * hump(v, 0, .13f) * smooth(4.4f, 3.4f, y) + .16f * hump(v, .75f, .28f) * hump(y, 3.3f, .7f);
    const float r = .20f * smooth(.9f, 2.6f, y) - .05f * hump(y, .85f, .80f) + .18f * hump(y, 1.15f, 1.35f) * smooth(1.8f, 2.5f, u) + .02f - .34f * smooth(9.6f, 12, t) + out + pec + abs_ + lat + trap + back;
    /* before him one straight wall from the belt to the collar bones, not the shirt's own round chest */
    const float wall = 1.50f + .10f * smooth(.4f, 2.4f, y) - .22f * smooth(3.2f, 4.6f, y), own = ring_at(c > 0 ? 1 : 2, t) + (c > 0 ? 0 : nk) + r, front = wall + pec + abs_ + out + .3f * trap, on = c > 0 ? smooth(.0f, .35f, c) * smooth(-.6f, .2f, y) * smooth(5.0f, 4.4f, y) * smooth(11.4f, 9.6f, t) : 0, in = 1 - .55f * smooth(10.2f, 12, t);      /* (the top closes in on the neck, inside it) */
    return (V3){spow(s, .88f) * (ring_at(0, t) + nk + r) * in, y, spow(c, .74f) * (own + (front - own) * on) * in};
}
static Spot cyc_torso(float a, float b) { return (Spot){cyc_body(2 * PI * (a - .5f), (RINGS - 1) * b, 0), a, 1 - b}; }
/* arms: u out along them, a around (0 above); shoulder, biceps, forearm each a mass of its own */
static V3 cyc_arm(float a, float u, float out) {
    static const float k[13][4] = {{1.0f, 1.05f, 1.05f, 1.05f}, {1.5f, 1.46f, 1.12f, 1.36f}, {2.05f, 1.54f, 1.14f, 1.46f}, {2.6f, 1.26f, 1.12f, 1.22f}, {2.95f, 1.06f, 1.16f, 1.04f}, {3.4f, 1.16f, 1.34f, 1.12f}, {3.9f, 1.00f, 1.10f, 1.00f}, {4.3f, .90f, .92f, .96f}, {4.8f, 1.02f, .98f, 1.08f}, {5.35f, 1.00f, .94f, 1.04f}, {6.0f, .84f, .80f, .88f}, {6.6f, .70f, .68f, .74f}, {7.45f, .62f, .60f, .68f}};
    const float w = u < 0 ? -1.f : 1.f, s = sinf(a), c = cosf(a);
    u = fabsf(u);
    int i = 0;
    while (i < 11 && u > k[i + 1][0]) i++;
    float q = (u - k[i][0]) / (k[i + 1][0] - k[i][0]);
    q = q < 0 ? 0 : q > 1 ? 1 : q, q = q * q * (3 - 2 * q);
    const float y = c > 0 ? k[i][1] + (k[i + 1][1] - k[i][1]) * q : k[i][2] + (k[i + 1][2] - k[i][2]) * q, z = k[i][3] + (k[i + 1][3] - k[i][3]) * q, g = -.09f * hump(fabsf(atan2f(s, c)), 1.62f, .14f) * hump(u, 3.4f, .6f);
    return (V3){w * u, 3.95f + c * (y * .82f + out + g), s * (z * .82f + out + g)};
}
static Spot cyc_arms(float a, float b) { return (Spot){cyc_arm(2 * PI * a, s_cyc_d * (1.0f + 6.45f * b), 0), a, b}; }
/* legs: a from ahead, out, behind; y down them; thigh, knee, calf, a thin ankle */
static V3 cyc_leg(float a, float y, float out) {
    const float c = cosf(a), s = sinf(a);
    int i = 0;
    while (i < LEGS - 2 && y < k_leg[i + 1].y) i++;
    const Leg *g = &k_leg[i], *h = g + 1;
    float q = (g->y - y) / (g->y - h->y);
    q = q < 0 ? 0 : q > 1 ? 1 : q, q = q * q * (3 - 2 * q);
#define L(f) (g->f + (h->f - g->f) * q)
    const float k = 1.17f + .13f * hump(y, -2.6f, 1.1f) - .10f * hump(y, -3.95f, .35f) - .14f * hump(y, -5.05f, .30f) - .08f * smooth(-6.5f, -7.3f, y) - .16f * smooth(-7.2f, -8.6f, y), top = smooth(-1.6f, -2.6f, y);
    const float r = .26f * hump(y, -4.42f, .34f) * smooth(.3f, .8f, c) + .14f * hump(y, -3.45f, .45f) * hump(fabsf(s), .75f, .3f) * (c > 0) + .34f * hump(y, -5.95f, .75f) * smooth(.2f, -.7f, c) + .20f * hump(y, -5.95f, .75f) * hump(fabsf(s), 1, .4f);
    const float x = L(mid) + (s > 0 ? L(out) * k + r + out : (L(in) * (1 - (1 - k) * top * .5f) + (r + out) * top)) * s, z = ((c > 0 ? L(ahead) : L(behind)) * k + r + out) * c;
#undef L
    return (V3){s_cyc_d * (x < .004f + (.24f - .9f * out) * top ? .004f + (.24f - .9f * out) * top : x), y, z};
}
static Spot cyc_legs(float a, float b) { return (Spot){cyc_leg(2 * PI * a, .6f - 10.25f * b, 0), a, b}; }
static void cyc_flesh(void) {
    s_ease = 0, s_neck = .10f;
    ON(CY_TORSO, sheets(cyc_torso, 3, 34, CYC_FLESH, 1, body_hang));
    BOTH { s_cyc_d = (float)d; ON(CY_ARM, sheets(cyc_arms, 2, 24, CYC_FLESH, (float)d, sleeve_hang)); ON(CY_LEG, sheets(cyc_legs, 2, 30, CYC_FLESH, (float)-d, jeans_hang)); }
}
/* ---- stone: a mountain on his right shoulder, plates down that arm */
static void cyc_stone(void) {
    side_(J_SHOULDER_HALF, -1);
    static const float cap[5][2] = {{-.55f, 1.28f}, {.10f, 1.42f}, {.60f, 1.18f}, {.95f, .70f}, {1.05f, 0}};
    cyc_cut(vx(-1, .38f, .42f, 0), vx(-1, .55f, 1, 0), UP, cap, 5, 8, 0, .37f, CYC_STONE);
    static const struct { float o[3], d[3], h, r; } k[5] = {{{.45f, 1.15f, .0f}, {.30f, 1, 0}, 2.7f, .60f}, {{1.20f, .80f, .10f}, {1, .75f, .05f}, 2.0f, .50f}, {{.55f, .85f, .90f}, {.35f, .75f, .90f}, 1.35f, .44f}, {{.55f, .85f, -.90f}, {.35f, .80f, -.95f}, 1.6f, .46f}, {{-.35f, 1.15f, -.45f}, {-.25f, 1, -.35f}, 1.5f, .42f}};
    for (int i = 0; i < 5; i++) cyc_spike(vx(-1, k[i].o[0], k[i].o[1], k[i].o[2]), vx(-1, k[i].d[0], k[i].d[1], k[i].d[2]), UP, k[i].h, k[i].r, .03f, (float)i * .29f + .21f);
    for (int i = 0; i < 3; i++) {
        const int was = s_nstrip;
        cyc_spike(cyc_arm(0, -(6.35f - .55f * (float)i), .02f), (V3){.45f, 1, 0}, UP, 1.20f + .15f * (float)i, .36f, .0f, (float)i * .31f + .19f);
        for (int j = was; j < s_nstrip; j++) sew(&s_strip[j], sleeve_hang);
    }
}
/* ---- the pelt on his left shoulder, held by a broad strap */
static float cyc_under(float t) { return smooth(2.6f, 3.25f, t); }        /* (the strap ends inside him, behind the belt) */
static Spot cyc_strap(float a, float b) {
    const float th = 2 * PI * (a - .5f), t = 5.6f + 3.4f * sinf(th) + (b - .5f) * 1.10f;
    return (Spot){cyc_body(th, t, -.16f + (.22f + .06f * sinf(PI * b)) * cyc_under(t)), a, b};
}
static Rail cyc_strap_edge(float a) { const float th = 2 * PI * (a - .5f), t = 5.6f + 3.4f * sinf(th) + s_cyc_d * .55f; return (Rail){cyc_body(th, t, -.18f + .25f * cyc_under(t)), {sinf(th), 0, cosf(th)}}; }
static Spot cyc_mantle(float a, float b) {
    const float g = -2.0f + 4.0f * a, r = 1.42f - .06f * b, u = .95f + 1.35f * b;
    return (Spot){{u, 3.95f + .55f * smooth(.35f, -.2f, b) + cosf(g) * r, sinf(g) * r}, a, b};
}
static void cyc_fleece(void) {
    sheets(cyc_strap, 3, 3, CYC_WOOD, 1, body_hang);
    for (int i = 0; i < 2; i++) s_cyc_d = i ? 1.f : -1.f, fur(cyc_strap_edge, 4, .075f, 0, SK_TRIM, body_hang);
    sheets(cyc_mantle, 3, 6, CYC_WOOL, 1, sleeve_hang);
    for (int r = 0; r < 2; r++)                              /* its edge about his neck and over the chest: tufts too */
        for (int i = 0; i < 9 - r; i++) {
            const float g = -2.05f + 4.1f * ((float)i + .5f * (float)r) / 8, f = fr1((float)(i + 4 * r) * .618f);
            const Spot p = cyc_mantle((g + 2.0f) / 4.0f, .10f + .22f * (float)r);
            const V3 n = {0, cosf(g), sinf(g)};
            const int was = s_nstrip;
            cyc_lock(sub(p.p, mul(n, .16f)), unit(add(mul(n, .55f), (V3){r ? .5f : -.55f, 0, 0})), unit(add(mul(n, -.8f), (V3){r ? .4f : -.2f, -.8f, 0})), (r ? 1.05f : .72f) + .30f * f, 1.0f, .44f, CY_FUR);
            for (int j = was; j < s_nstrip; j++) sew(&s_strip[j], sleeve_hang);
        }
    side_(J_SHOULDER_HALF, 1);
    for (int r = 0; r < 3; r++)
        for (int i = 0; i < 8; i++) {
            const float g = -2.15f + 4.3f * ((float)i + .5f * (float)(r & 1)) / 7.5f, x = 1.05f - .62f * (float)r, f = fr1((float)(i + 3 * r) * .618f);
            const V3 n = vx(1, .0f, cosf(g), sinf(g));
            cyc_lock(add(vx(1, x, 0, 0), mul(n, 1.20f + .06f * (float)r)), unit(add(mul(n, .62f), vx(1, .85f, 0, 0))), unit(add(mul(n, -.6f), (V3){.25f, -1, 0})), 1.35f + .35f * f, .95f, .52f, CY_FUR);
        }
}
/* ---- about his hips: a belt, a man's skull for its buckle, a hide cut in points */
enum { HIDE_ROWS = 9, HIDE = 102, HIDE_IN };               /* (Strip.wave: ciclope_skirt.h moves it, a cloth) */
static const Ring k_cyc_hide[4] = {{1.86f, 1.68f, 1.52f, .42f, .10f, .42f}, {1.95f, 1.75f, 1.68f, -.70f, -.85f, -.70f}, {2.00f, 1.81f, 1.77f, -1.95f, -2.05f, -1.95f}, {2.03f, 1.84f, 1.81f, -3.25f, -3.35f, -3.30f}};
static V3 cyc_hung(float a, float b) {                       /* without folds or tears; its head under the belt */
    const float th = 2 * PI * (a - .5f), q = smooth(.42f, .20f, b);
    return add(mul(ringed(k_cyc_hide, 4, th, b * 3).p, 1 - q), mul(cyc_body(th, 2.40f - 1.6f * b, -.14f + .62f * b), q));
}
static float cyc_down(float a, float b) { return b * (1 - .27f * fabsf(2 * fr1(a * 9 + .5f) - 1) - .06f * fabsf(2 * fr1(a * 4 + .2f) - 1)); }
static float cyc_fold(float a, float b) { return .07f * b * sinf(2 * PI * a * 10) + .03f * b * sinf(2 * PI * a * 19 + 1); }
static Spot cyc_hide(float a, float b) { return (Spot){cyc_hung(a, cyc_down(a, b)), a, b}; }
static void cyc_cloth(int wave, float side) {                /* each point keeps which it is of the net, and has its third of the picture */
    const int from = s_nstrip;
    s_wave = wave, sheets(cyc_hide, 3, HIDE_ROWS, wave == HIDE ? CYC_WOOD : SK_DARK, side, long_hang), s_wave = 0;
    for (int i = from; i < s_nstrip; i++) {
        Strip *s = &s_strip[i];
        float least = 1;
        for (int k = 0; k < s->nv; k++) least = fminf(least, s->uv[k][0]);
        const float third = floorf(least * 3 + .01f);
        for (int k = 0; k < s->nv; k++) s->n[k] = (V3){s->uv[k][0], s->uv[k][1], 0}, s->uv[k][0] = s->uv[k][0] * 3 - third;
    }
    if (wave == HIDE) cyc_onto(from, CY_HIDE);
}
static Spot cyc_belt(float a, float b) { return (Spot){cyc_body(2 * PI * (a - .5f), 3.35f - (1.25f + .30f * smooth(1.4f, 2.6f, 2 * PI * fabsf(a - .5f))) * b, .19f + .03f * b + .03f * smooth(2.2f, 2.8f, 2 * PI * fabsf(a - .5f))), a, b}; }      /* (on his own waist, and bent as it is) */
static Rail cyc_belt_edge(float a) { const float th = 2 * PI * (a - .5f); return (Rail){cyc_body(th, 3.35f - (1.25f + .30f * smooth(1.4f, 2.6f, fabsf(th))) * s_cyc_d, .20f + .03f * s_cyc_d + .03f * smooth(2.2f, 2.8f, fabsf(th))), {sinf(th), 0, cosf(th)}}; }
static void cyc_waist(void) {
    cyc_cloth(HIDE, -1), cyc_cloth(HIDE_IN, 1);
    sheets(cyc_belt, 3, 3, SK_DARK, -1, body_hang);
    for (int i = 0; i < 2; i++) s_cyc_d = (float)i, fur(cyc_belt_edge, 4, .09f, 0, CYC_WOOL, body_hang);
    joint_(J_HIPS);                                          /* (this bone's own space is a unit higher) */
    const V3 o = {0, 1.38f, 1.52f};
    ON(CY_SKULL, s_shape.x = 1.0f, ball(o, unit((V3){0, .10f, 1}), .64f, 0, PI / 2, 7, SK_TRIM, 0));
    for (int i = s_nstrip - 7; i < s_nstrip; i++) for (int k = 0; k < s_strip[i].nv; k++) { const V3 d = sub(s_strip[i].p[k], o); const float *r = k_cyc_at[CY_SKULL]; s_strip[i].uv[k][0] = r[0] + r[2] * (.5f + .48f * d.x / .66f), s_strip[i].uv[k][1] = r[1] + r[3] * (.5f - .48f * (d.y - .08f) / .66f); }
    BOTH ON(CY_BONE, horn(vx(d, .43f, 1.64f, 1.48f), unit(vx(d, 1, .25f, .15f)), UP, .98f, .9f, .17f, .17f, 6, SK_TRIM));
}
/* ---- wrists, shins, feet */
static Spot cyc_shin(float a, float b) { const float y = -6.75f - 2.75f * b; return (Spot){cyc_leg(2 * PI * a, y, .10f + .05f * hump(b, .5f, .4f)), a, b}; }
static Spot cyc_foot(float a, float b) {                     /* from the heel ahead */
    const float g = 2 * PI * a, c = cosf(g), s = sinf(g), z = -1.00f + 3.0f * b, shut = b > .90f ? sqrtf(fabsf(1 - (b - .90f) * (b - .90f) * 100)) : b < .16f ? sqrtf(fabsf(1 - (.16f - b) * (.16f - b) * 39)) : 1;
    const float w = (.76f + .20f * smooth(.35f, .85f, b) - .06f * hump(b, .45f, .2f)) * (.15f + .85f * shut), top = -.42f + 1.05f * hump(b, .30f, .26f) - .06f * smooth(.6f, 1, b);
    return (Spot){{spow(c, .75f) * w, s > 0 ? -1.02f + (top + 1.02f) * spow(s, .7f) * (.2f + .8f * shut) : -1.02f + .06f * s, z}, a, b};
}
static float s_cyc_e;
static Spot cyc_brace(float a, float b) { return (Spot){cyc_arm(2 * PI * a, s_cyc_d * (4.95f + 1.70f * b), .09f), a, b}; }
static Rail cyc_brace_edge(float a) { const float g = 2 * PI * a; return (Rail){cyc_arm(g, s_cyc_d * (4.95f + 1.70f * s_cyc_e), .10f), {0, cosf(g), sinf(g)}}; }
static void cyc_limbs(void) {
    BOTH {                                                   /* bracers, as his arm is, thinner to the wrist */
        s_cyc_d = (float)d;
        sheets(cyc_brace, 2, 5, d > 0 ? CYC_WOOD : SK_GLASS, (float)d, sleeve_hang);
        for (int i = 0; i < 2; i++) s_cyc_e = (float)i, fur(cyc_brace_edge, 4, .085f, 0, SK_TRIM, sleeve_hang);
    }
    for (int i = 0; i < 3; i++) {
        const float u = 5.20f + .48f * (float)i;
        const int was = s_nstrip;
        ON(CY_BONE, horn(cyc_arm(0, u, .04f), (V3){.12f, 1, 0}, UP, .85f, .1f, .17f, .17f, 4, SK_TRIM));
        for (int j = was; j < s_nstrip; j++) sew(&s_strip[j], sleeve_hang);
    }
    BOTH {
        s_cyc_d = (float)d;
        ON(CY_WRAP, sheets(cyc_shin, 2, 10, SK_TRIM, (float)-d, jeans_hang));
        side_(J_KNEE, d);                                    /* fur over the top of the wraps */
        for (int i = 0; i < 10; i++) { const float g = 2 * PI * ((float)i + .5f) / 10; const V3 p = cyc_leg(g, -6.72f, .0f), n = {(float)d * sinf(g), 0, cosf(g)}; const int was = s_nstrip; const float in = smooth(.1f, -.6f, sinf(g)); cyc_lock(p, unit(add(mul(n, 1 - .75f * in), (V3){0, .15f - .7f * in, 0})), DOWN, (.95f + .15f * (float)(i & 1)) * (1 - .35f * in), 1.15f * (1 - .8f * in), .42f - .14f * in, CY_FUR); for (int j = was; j < s_nstrip; j++) sew(&s_strip[j], jeans_hang); }
        side_(J_ANKLE, d);
        sheets(cyc_foot, 1, 14, CYC_FLESH, 1, NULL);
        for (int i = 0; i < 3; i++) {                        /* three toes, thick, their claws */
            const float x = -.58f + .58f * (float)i, z = 1.95f - .10f * (float)(i != 1);
            s_shape.y = .85f, ball((V3){x, -.74f, z}, AHEAD, .33f, 0, PI, 6, CYC_FLESH, 0), s_shape.y = 1;
            ON(CY_BONE, horn((V3){x, -.70f, z + .20f}, unit((V3){0, -.10f, 1}), DOWN, .62f, .45f, .22f, .16f, 4, SK_TRIM));
        }
    }
}
/* ---- the club: his grip up over the right shoulder, its head low at his left */
static const V3 k_club_a = {-2.40f, 6.0f, -2.02f}, k_club_b = {2.25f, -4.7f, -2.94f};
static float cyc_club_r(float b) { return .31f + .76f * smooth(.38f, .82f, b) - .22f * smooth(.93f, 1, b); }
static Spot cyc_trunk(float a, float b) {
    const V3 v = unit(sub(k_club_b, k_club_a)), x = unit(cross(v, BACK)), y = cross(x, v);
    const float g = 2 * PI * a, r = cyc_club_r(b) * (1 + .05f * sinf(3 * g + 5 * b)) * (b > .999f || b < .001f ? .02f : 1);
    return (Spot){add(add(k_club_a, mul(sub(k_club_b, k_club_a), b)), mul(add(mul(x, cosf(g)), mul(y, sinf(g))), r)), a, b};
}
static void cyc_club(void) {
    chest_();
    ON(CY_WOOD, sheets(cyc_trunk, 2, 26, CYC_WOOD, 1, NULL));
    const V3 v = unit(sub(k_club_b, k_club_a)), x = unit(cross(v, BACK)), y = cross(x, v);
    const float l = len(sub(k_club_b, k_club_a));
#define CLUB(b) add(k_club_a, mul(v, l * (b)))
    ball(CLUB(.012f), mul(v, -1), .52f, 0, PI, 7, SK_TRIM, 0);
    disc(CLUB(.06f), v, .42f, .42f, l * .20f, SK_TRIM, SK_TRIM);
    for (int i = 0; i < 6; i++) ring(CLUB(.075f + .034f * (float)i), v, -.12f, .12f, .43f, .09f, i & 1 ? CYC_WOOL : SK_TRIM);
    for (int i = 0; i < 2; i++) { const float b = i ? .955f : .645f; disc(CLUB(b - .014f), v, cyc_club_r(b - .014f) * 1.07f, cyc_club_r(b + .014f) * 1.07f, l * .028f, SK_GLASS, SK_GLASS); }
    for (int r = 0; r < 2; r++) for (int i = 0; i < 5; i++) {
        const float g = 2 * PI * ((float)i + .5f * (float)r) / 5, b = .75f + .11f * (float)r;
        const V3 n = add(mul(x, cosf(g)), mul(y, sinf(g)));
        if (n.z > .55f) continue;                            /* (none into his back) */
        cyc_spike(add(CLUB(b), mul(n, cyc_club_r(b) * .85f)), n, v, 1.25f, .36f, 0, (float)(i + 5 * r) * .23f + .31f);
    }
#undef CLUB
}
static void w_polyphemus(int k) {
    (void)k;
    cyc_flesh(), cyc_waist(), cyc_fleece(), cyc_limbs(), cyc_stone(), cyc_club(), cyc_face();
}
