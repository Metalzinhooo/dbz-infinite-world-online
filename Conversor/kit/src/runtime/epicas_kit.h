/* Lendas do Olimpo, the epics (legend_wear.h includes it): what the eleven are made of. Everything but heads and feet is made
   round him as he stands at rest, arms straight out (garment.h's measure), laid on his body by its own surface, so that no
   piece can hang in the air; then it goes with his joints as cloth does. */
#include "epicas_pintura.h"
typedef struct { float pec, abs, lat, breast, waist, big; } EpBuild;
static EpBuild s_eb;
static float s_ea = 1, s_el = 1;                             /* how thick his arms and legs are */
#define PUT(hang, ...) do { const int f_ = s_nstrip; s_bone = 0; __VA_ARGS__; for (int i_ = f_; i_ < s_nstrip; i_++) if (s_strip[i_].bone < SEWN) sew(&s_strip[i_], hang); } while (0)
static void h_hips(V3 p, float w[JOINTS]) { (void)p; w[J_HIPS] = 1; }
static void h_fore(V3 p, float w[JOINTS]) { w[J_ELBOW + (p.x > 0 ? SIDE : 0)] = 1; }
static int s_leg;                                            /* which leg it is on (0: as p.x says; what stands out within would go with the other) */
static void h_shin(V3 p, float w[JOINTS]) { w[J_KNEE + ((s_leg ? (float)s_leg : p.x) > 0 ? SIDE : 0)] = 1; }
static void h_leg(V3 p, float w[JOINTS]) { if (s_leg && p.x * (float)s_leg < .01f) p.x = .01f * (float)s_leg; jeans_hang(p, w); }
static void h_shoulder(V3 p, float w[JOINTS]) { const int l = p.x > 0 ? SIDE : 0; w[J_CHEST] = .15f, w[J_BLADE + l] = .35f, w[J_SHOULDER_HALF + l] = .50f; }
/* his body: th from ahead to his left, t in rings (0 the hips, 2.4 the waist, 5 the chest, 8 the shoulders, 12 the neck) */
static int s_zeus_own;                                           /* (his own breast shows, and what he wears lies on that: zeus.h) */
static V3 own_at(float th, float t, float out);
static float s_nape, s_nape_y = 1, s_tucked; static int s_thighs;              /* (tucked: how far in he is where a skirt hides him) */
                          /* (he is bare to the neck) */
static V3 ep_at(float th, float t, float out) {
    if (s_zeus_own) return own_at(th, t, out);
    th = atan2f(sinf(th), cosf(th));
    t = t < 0 ? 0 : t > RINGS - 1 ? RINGS - 1 : t;
    V3 p = body_at(th, t);
    const V3 n = body_out(th, t);
    const float u = fabsf(th), y = p.y, v = PI - u, in = 1 - s_eb.waist * hump(y, .8f, 1.2f);
    const float pec = s_eb.pec * smooth(.02f, .24f, u) * smooth(1.25f, .70f, u) * smooth(1.85f, 2.25f, y) * smooth(4.0f, 2.8f, y);
    const float abs_ = s_eb.abs * powf(fabsf(sinf((y - .1f) * PI / .72f)), .6f) * smooth(.03f, .14f, u) * smooth(.52f, .36f, u) * smooth(-.6f, -.2f, y) * smooth(2.0f, 1.75f, y);
    const float lat = s_eb.lat * (hump(u, 1.65f, .45f) * hump(y, 2.6f, 1.1f) + .55f * hump(v, .55f, .35f) * hump(y, 3.2f, .9f));
    const float br = s_eb.breast * expf(-(u - .50f) * (u - .50f) / .085f - (y - 2.45f) * (y - 2.45f) / .55f);
    p.x *= in, p.z *= in;
    out -= s_tucked * smooth(2.0f, .8f, t);
    if (s_nape > 0 && t > 8.6f) {                             /* bare: his shoulders rise into his neck, and close within it */
        const float q = (t - 8.6f) / (RINGS - 1 - 8.6f), k = 1 - .88f * powf(q, 1.5f), h = 1 - k;
        p.x *= k, p.z = p.z * k - .12f * h, p.y += (4.62f * s_nape_y - p.y) * h * h * .9f + .10f * h * (1 - h);
        return add(p, mul(unit(add(mul(n, 1 - q), mul(UP, q))), out + s_eb.big * smooth(4.6f, 3.6f, y)));
    }
    return add(p, mul(n, out + pec + abs_ + lat + br + s_eb.big * smooth(.2f, 1.6f, y) * smooth(4.6f, 3.6f, y)));
}
static V3 ep_n(float th, float t) { const V3 a = sub(ep_at(th + .04f, t, 0), ep_at(th - .04f, t, 0)), b = sub(ep_at(th, t + .08f, 0), ep_at(th, t - .08f, 0)); return unit(cross(a, b)); }
/* a garment on it, from one edge to the other, each of them level, dipping ahead, or askew; its edges turned in */
static struct { float lo, hi, lo_dip, hi_dip, lo_tilt, hi_tilt, out, a0, a1; int rows; } s_ez;
static float ep_edge(float th, int hi) { const float t = hi ? s_ez.hi + s_ez.hi_dip * cosf(th) + s_ez.hi_tilt * sinf(th) : s_ez.lo + s_ez.lo_dip * cosf(th) + s_ez.lo_tilt * sinf(th); return t < 0 ? 0 : t > RINGS - 1 ? RINGS - 1 : t; }
static Spot ep_zone(float a, float b) {
    const float th = s_ez.a0 + (s_ez.a1 - s_ez.a0) * a, n = (float)s_ez.rows, r = b * n, lo = ep_edge(th, 0), hi = ep_edge(th, 1);
    float q = (r - 1) / (n - 2), e = s_ez.out;
    if (r < 1) e = -.06f + (e + .06f) * r; else if (r > n - 1) e = -.06f + (e + .06f) * (n - r);
    q = q < 0 ? 0 : q > 1 ? 1 : q;
    return (Spot){ep_at(th, lo + (hi - lo) * q, e), a, 1 - b};
}
static Rail ep_rim_lo(float a) { const float th = s_ez.a0 + (s_ez.a1 - s_ez.a0) * a, t = ep_edge(th, 0); return (Rail){ep_at(th, t, s_ez.out), ep_n(th, t)}; }
static Rail ep_rim_hi(float a) { const float th = s_ez.a0 + (s_ez.a1 - s_ez.a0) * a, t = ep_edge(th, 1); return (Rail){ep_at(th, t, s_ez.out), ep_n(th, t)}; }
static void ep_wear_(float lo, float hi, float out, int color, float lo_dip, float hi_dip, float lo_tilt, float hi_tilt, float a0, float a1) {
    s_ez.lo = lo, s_ez.hi = hi, s_ez.out = out, s_ez.lo_dip = lo_dip, s_ez.hi_dip = hi_dip, s_ez.lo_tilt = lo_tilt, s_ez.hi_tilt = hi_tilt, s_ez.a0 = a0, s_ez.a1 = a1;
    s_ez.rows = 3 + (int)((hi - lo) * 1.7f + .5f * fabsf(hi_tilt));
    s_ease = 0, s_neck = 0;
    sheets(ep_zone, a1 - a0 > 3.2f ? 3 : 1, s_ez.rows, color, 1, body_hang);
}
static void ep_wear(float lo, float hi, float out, int color) { ep_wear_(lo, hi, out, color, 0, 0, 0, 0, -PI, PI); }
static void ep_trim(int hi, float fat, int color) { fur(hi ? ep_rim_hi : ep_rim_lo, s_ez.a1 - s_ez.a0 > 3.2f ? 3 : 1, fat, 0, color, body_hang); }
/* ---- arms: a from above it to ahead, u how far out; legs: a from ahead, out, behind; y down */
static V3 ep_arm(int d, float a, float u, float out) {
    static const Cuff c[11] = {{1.10f, .80f, 1.00f, .92f}, {1.70f, 1.04f, 1.00f, 1.04f}, {2.30f, 1.02f, .92f, 1.02f}, {2.90f, .90f, .88f, .92f}, {3.50f, .84f, .86f, .84f}, {4.15f, .70f, .76f, .72f}, {4.80f, .76f, .78f, .82f}, {5.40f, .70f, .72f, .74f}, {5.95f, .58f, .60f, .56f}, {6.50f, .52f, .54f, .48f}, {7.10f, .46f, .48f, .42f}};
    int i = 0;
    while (i < 9 && u > c[i + 1].out) i++;
    float q = (u - c[i].out) / (c[i + 1].out - c[i].out);
    q = q < 0 ? 0 : q > 1 ? 1 : q, q = q * q * (3 - 2 * q);
    const float s = sinf(a), k = cosf(a), g = s_ea + (1 - s_ea) * .45f * smooth(2.0f, 1.2f, u), y = k > 0 ? c[i].up + (c[i + 1].up - c[i].up) * q : c[i].down + (c[i + 1].down - c[i].down) * q, z = c[i].wide + (c[i + 1].wide - c[i].wide) * q;
    return (V3){(float)d * u, 3.95f + k * (y * g + out), s * (z * g + out)};
}
static V3 ep_leg(int d, float a, float y, float out) {
    const float c = cosf(a), s = sinf(a), top = smooth(-1.5f, -2.4f, y);
    int i = 0;
    while (i < LEGS - 2 && y < k_leg[i + 1].y) i++;
    const Leg *g = &k_leg[i], *h = g + 1;
    float q = (g->y - y) / (g->y - h->y);
    q = q < 0 ? 0 : q > 1 ? 1 : q;
    const float e = q * q * (3 - 2 * q);
#define L(f) (g->f + (h->f - g->f) * e)
    const float k = s_el * (1.06f + .08f * hump(y, -3.0f, 1.0f) - .10f * hump(y, -5.0f, .5f) + (y < -5 ? .04f * hump(y, -6.4f, 1.0f) - .38f * smooth(-6.6f, -8.8f, y) : 0));
    const float r = .08f * hump(y, -3.4f, .9f) * hump(c, 1, .4f) + .07f * hump(y, -4.85f, .3f) * hump(c, 1, .3f) + .10f * hump(y, -6.3f, .8f) * hump(c, -1, .5f);
    const float x = L(mid) + (s > 0 ? L(out) * (y > -1.4f ? 1 + (k - 1) * top : k) + r + out : (L(in) * (1 - (1 - k) * top) + (r + out) * top)) * s, z = ((c > 0 ? L(ahead) : L(behind)) * k + r + out) * c;
#undef L
    return (V3){(float)d * (x < .004f ? .004f : x), y, z};
}
static struct { int d, rows, legs; float from, to, e0, e1; } s_em;
static V3 ep_limb(float a, float at, float out) { return s_em.legs ? ep_leg(s_em.d, a, at, out) : ep_arm(s_em.d, a, at, out); }
static Spot ep_tube(float a, float b) {                      /* a sleeve, a stocking, a bracer: its ends turned in */
    const float n = (float)s_em.rows, r = b * n;
    float q = (r - 1) / (n - 2), e;
    q = q < 0 ? 0 : q > 1 ? 1 : q, e = s_em.e0 + (s_em.e1 - s_em.e0) * q;
    if (r < 1) e = -.08f + (e + .08f) * r; else if (r > n - 1) e = -.08f + (e + .08f) * (n - r);
    return (Spot){ep_limb(2 * PI * a, s_em.from + (s_em.to - s_em.from) * q, e), a, b};
}
static void ep_on(int legs, int d, float from, float to, float e0, float e1, int color) {
    s_em.d = d, s_em.legs = legs, s_em.from = from, s_em.to = to, s_em.e0 = e0, s_em.e1 = e1, s_em.rows = 3 + (int)(fabsf(to - from) * 1.6f), s_leg = legs ? d : 0;
    sheets(ep_tube, 1, s_em.rows, color, (float)(legs ? -d : d), legs ? h_leg : sleeve_hang), s_leg = 0;
}
static void ep_arms(float from, float to, float e0, float e1, int color) { BOTH ep_on(0, d, from, to, e0, e1, color); }
static void ep_legs(float from, float to, float e0, float e1, int color) { BOTH ep_on(1, d, from, to, e0, e1, color); }
/* a cord about a limb, at one place or winding along it */
static struct { float from, to, turns, at, out; } s_ew;
static Rail ep_wind(float a) {
    const float g = s_ew.at + 2 * PI * s_ew.turns * a, u = s_ew.from + (s_ew.to - s_ew.from) * a;
    const V3 p = ep_limb(g, u, s_ew.out);
    return (Rail){p, unit(sub(ep_limb(g, u, s_ew.out + .3f), p))};
}
static void ep_cord(int legs, int d, float from, float to, float turns, float at, float out, float fat, int color) {
    s_em.d = d, s_em.legs = legs, s_ew.from = from, s_ew.to = to, s_ew.turns = turns, s_ew.at = at, s_ew.out = out;
    s_leg = legs ? d : 0, fur(ep_wind, 1 + (int)(turns * .8f), fat, 0, color, legs ? h_leg : sleeve_hang), s_leg = 0;
}
static void ep_band_on(int legs, int d, float at, float out, float fat, int color) { ep_cord(legs, d, at, at, 1, 0, out, fat, color); }
/* a ribbon on his body through points (th, t), or on a limb (a, along) */
static const float (*s_er)[2];
static struct { int n, on, d; float w, out, taper; } s_eq;
static V3 ep_on_him(float x, float y, float out) { return s_eq.on == 1 ? ep_arm(s_eq.d, x, y, out) : s_eq.on == 2 ? ep_leg(s_eq.d, x, y, out) : ep_at(x * (float)s_eq.d, y, out); }
static Spot ep_rib(float a, float b) {
    float f = a * (float)(s_eq.n - 1);
    int i = (int)f;
    i = i > s_eq.n - 2 ? s_eq.n - 2 : i, f -= (float)i;
    const float *p = s_er[i], *q = s_er[i + 1], k = s_eq.on ? .9f : 1.75f, ky = s_eq.on ? 1 : .75f, dx = (q[0] - p[0]) * k, dy = (q[1] - p[1]) * ky, l = sqrtf(dx * dx + dy * dy) + 1e-4f;
    const float e = (b - .5f) * s_eq.w * (s_eq.taper > 0 ? powf(sinf(PI * (.04f + .92f * a)), s_eq.taper) : 1);
    return (Spot){ep_on_him(p[0] + (q[0] - p[0]) * f - dy / l * e / k, p[1] + (q[1] - p[1]) * f + dx / l * e / ky, s_eq.out + (s_eq.taper > 0 ? 0 : .05f * sinf(PI * b))), a, b};
}
static void ep_ribbon_(const float (*p)[2], int n, int on, int d, float w, float out, float taper, int color) {
    s_er = p, s_eq.n = n, s_eq.on = on, s_eq.d = d, s_eq.w = w, s_eq.out = out, s_eq.taper = taper;
    const Hang h = on == 1 ? sleeve_hang : on == 2 ? h_leg : body_hang;
    s_leg = on == 2 ? d : 0;
    sheets(ep_rib, 1, 1, color, 1, h), s_lining = .03f, sheets(ep_rib, 1, 1, color, -1, h), s_lining = 0;
    s_leg = 0;
}
#define RIBBON(on, d, w, out, taper, color, ...) do { static const float p_[][2] = {__VA_ARGS__}; ep_ribbon_(p_, (int)(sizeof p_ / sizeof *p_), on, d, w, out, taper, color); } while (0)
/* a short skirt lies on his thighs: ahead it goes with them as shorts would, behind less */
static void thigh_hang(V3 p, float w[JOINTS]) {
    const float ahead = smooth(-.9f, .5f, p.z), k = .97f * smooth(.0f, -1.15f, p.y), t = k * smooth(-.75f, -2.1f, p.y) * (.45f + .50f * ahead), left = smooth(-.75f, .75f, p.x);
    w[J_HIPS] += 1 - k;
    w[J_THIGH_HALF] += (k - t) * (1 - left), w[J_THIGH_HALF + SIDE] += (k - t) * left;
    w[J_THIGH] += t * (1 - left), w[J_THIGH + SIDE] += t * left;
}
/* a panel of cloth ahead of him: between his thighs, with them both */
static int s_apron;
static void apron_hang(V3 p, float w[JOINTS]) {
    const float k = .92f * smooth(.0f, -1.3f, p.y), t = k * .80f * smooth(-.75f, -2.4f, p.y), left = smooth(-2.0f, 2.0f, p.x);
    w[J_HIPS] += 1 - k, w[J_THIGH_HALF] += (k - t) * (1 - left), w[J_THIGH_HALF + SIDE] += (k - t) * left, w[J_THIGH] += t * (1 - left), w[J_THIGH + SIDE] += t * left;
}
/* ---- a skirt of folds, from a0 to a1 (.5 ahead), its hem straight or in points */
static struct { float a0, a1, n, deep, zig, in; } s_es;
static Spot ep_fold(float a, float b) {
    const float g = s_es.a0 + (s_es.a1 - s_es.a0) * a, th = 2 * PI * (g - .5f), p = fabsf(2 * fr1(g * s_es.n) - 1), wave = (p * p * (3 - 2 * p) - .5f) * s_es.deep * smooth(0, .35f, b);
    Spot s = ringed(s_hemmed, s_nhem, th, (b * (1 - s_es.zig * p)) * (float)(s_nhem - 1) * .9999f);
    const float k = s_es.in * (1 - (1 - s_slim) * (.80f - .20f * b));
    s.p.x = (s.p.x + sinf(th) * wave) * k, s.p.z = (s.p.z + cosf(th) * wave) * k;
    return (Spot){s.p, a, 1 - b};
}
static Rail ep_hem(float a) { const V3 p = ep_fold(a, 1).p; return (Rail){p, unit((V3){p.x, -.3f, p.z})}; }
static void ep_skirt(const Ring *r, int n, float a0, float a1, float folds, float deep, float zig, int color, int inside, int trim) {
    s_hemmed = r, s_nhem = n, s_es.a0 = a0, s_es.a1 = a1, s_es.n = folds, s_es.deep = deep, s_es.zig = zig;
    const Hang hang = s_thighs ? thigh_hang : s_apron ? apron_hang : long_hang;
    s_es.in = .965f, s_lining = .05f, sheets(ep_fold, 3, 4 + n, inside, 1, hang), s_lining = 0;
    s_es.in = 1, sheets(ep_fold, 3, 4 + n, color, -1, hang);
    if (trim >= 0) fur(ep_hem, 3, .07f, 0, trim, hang);
}
/* straps side by side, as of leather, on the same rings */
static struct { float at, wide, to, in; } s_et;
static Spot ep_strap(float a, float b) {
    const float g = s_et.at + (a - .5f) * s_et.wide, th = 2 * PI * (g - .5f), e = b > .85f ? sqrtf(fmaxf(0, 1 - (b - .85f) * (b - .85f) / .0225f)) : 1;
    const Spot s = ringed(s_hemmed, s_nhem, 2 * PI * (s_et.at + (a - .5f) * s_et.wide * (.35f + .65f * e) - .5f), b * s_et.to * (float)(s_nhem - 1) * .9999f);
    const float k = s_et.in * (1 - (1 - s_slim) * (.80f - .20f * b)) * (1 + .022f * sinf(PI * a));
    (void)th;
    return (Spot){{s.p.x * k, s.p.y, s.p.z * k}, a, 1 - b};
}
static void ep_straps(const Ring *r, int n, int many, float phase, float to, float in, int color, int stud) {
    s_hemmed = r, s_nhem = n, s_et.wide = .90f / (float)many, s_et.to = to, s_et.in = in;
    const Hang hang = s_thighs ? thigh_hang : long_hang;
    for (int i = 0; i < many; i++) {
        s_et.at = ((float)i + phase) / (float)many;
        sheets(ep_strap, 1, 4, color, -1, hang), s_lining = .07f, sheets(ep_strap, 1, 4, SK_DARK, 1, hang), s_lining = 0;
        if (stud >= 0) PUT(hang, const V3 p = ep_strap(.5f, .80f).p; ball(p, unit((V3){p.x, 0, p.z}), .13f, 0, PI / 2, 3, stud, 0));
    }
}
/* ---- a cloak from his shoulders: how wide above and below, how long, what is cut out of its hem */
static struct { float w0, w1, l, off, tear, side; } s_ec;
static Spot ep_cloak(float a, float b) {
    const float s = a * 2 - 1, t = s * 1.22f, f = (.03f + .20f * b) * sinf(s * 10.5f + .8f) + .07f * b * sinf(s * 19 + 1);
    const float tear = s_ec.tear * powf(b, 3) * (.5f + .5f * sinf(s * 17 + 2 * sinf(s * 7)));
    const float w = s_ec.w0 + (s_ec.w1 - s_ec.w0) * smooth(0, 1, b), d = 1.50f + s_ec.off + .75f * smooth(0, .6f, b) + .35f * b * b;
    return (Spot){{sinf(t) / sinf(1.22f) * w + s_ec.side * (1 - .3f * b), 4.62f - s_ec.l * b + tear - .22f * s * s * (1 - b), -cosf(t * .96f) * d * (1 - .22f * s * s * (1 - b)) - f}, a, b};
}
static Spot ep_cloak_in(float a, float b) { Spot s = ep_cloak(a, b); s.p.z += s_zeus_own ? .20f : .11f; return s; }
static void ep_cape(float w0, float w1, float l, float off, float tear, float side, int color, int inside) {
    s_ec.w0 = w0, s_ec.w1 = w1, s_ec.l = l, s_ec.off = off, s_ec.tear = tear, s_ec.side = side;
    sheets(ep_cloak, 2, 9, color, 1, cape_hang), sheets(ep_cloak_in, 2, 9, inside, -1, cape_hang);
}
/* ---- a body through points, thick as r says at each: a snake, a horn, a crest. s_wax: which way its width goes, s_tall its height by it */
static V3 s_wax;
static float s_tall = 1;
static V3 ep_spline(const V3 *p, int n, float q) {
    int i = (int)q;
    i = i < 0 ? 0 : i > n - 2 ? n - 2 : i;
    const float t = q - (float)i;
    const V3 a = p[i ? i - 1 : 0], b = p[i], c = p[i + 1], d = p[i + 2 < n ? i + 2 : n - 1];
    return add(b, mul(add(sub(c, a), mul(add(sub(add(mul(a, 2), mul(c, 4)), add(mul(b, 5), d)), mul(add(mul(sub(b, c), 3), sub(d, a)), t)), t)), .5f * t));
}
static void worm(const V3 *p, const float *r, int n, int sub_, int color, int under) {
    V3 w = s_wax, was_c = {0, 0, 0}, was_w = {0, 0, 0}, was_h = {0, 0, 0};
    const int free_ = dot(w, w) < .5f, all = (n - 1) * sub_;
    float was_r = 0;
    for (int k = 0; k <= all; k++) {
        const float q = (float)k / (float)sub_, i = floorf(q), f = q - i;
        const V3 c = ep_spline(p, n, q), t = unit(sub(ep_spline(p, n, q + .05f > (float)(n - 1) ? (float)(n - 1) : q + .05f), ep_spline(p, n, q - .05f < 0 ? 0 : q - .05f)));
        const int j = (int)i > n - 2 ? n - 2 : (int)i;
        const float g = (int)i > n - 2 ? 1 : f, rr = r[j] + (r[j + 1] - r[j]) * g * g * (3 - 2 * g);
        if (free_ && !k) w = cross(fabsf(t.y) > .8f ? AHEAD : UP, t);
        w = unit(sub(w, mul(t, dot(w, t))));
        const V3 h = cross(t, w);
        if (k) for (int half_ = 0; half_ < (under >= 0 ? 2 : 1); half_++) {
            const int m = under >= 0 ? 5 : 8;
            const float g0 = under >= 0 ? half_ ? -.86f * PI : -.14f * PI : 0, g1 = under >= 0 ? half_ ? -.14f * PI : 1.14f * PI : 2 * PI;
            Strip *s = strip_new(half_ ? under : color, 2 * (m + 1));
            for (int e = 0; e <= m; e++) {
                const float o = g0 + (g1 - g0) * (float)e / (float)m, x = cosf(o), y = sinf(o);
                s->p[2 * e] = add(was_c, add(mul(was_w, x * was_r), mul(was_h, y * was_r * s_tall))), s->p[2 * e + 1] = add(c, add(mul(w, x * rr), mul(h, y * rr * s_tall)));
                s->n[2 * e] = unit(add(mul(was_w, x), mul(was_h, y / s_tall))), s->n[2 * e + 1] = unit(add(mul(w, x), mul(h, y / s_tall)));
                s->uv[2 * e][0] = s->uv[2 * e + 1][0] = (float)e / (float)m, s->uv[2 * e][1] = 0, s->uv[2 * e + 1][1] = 1;
            }
            wind(s);
        }
        was_c = c, was_w = w, was_h = h, was_r = rr;
    }
}
/* a snake: out of o along v, turning to `to`, waving from side to side; its head raised at the end */
static int s_rows_of = 1;
static void snake(V3 o, V3 v, V3 to, float l, float turn, float wave, float r, float phase, int color, int under, int eye) {
    v = unit(v), to = unit(sub(to, mul(v, dot(to, v))));
    const V3 side = cross(v, to);
    V3 p[11], c = o, way = v;
    float q[11];
    for (int i = 0; i < 8; i++) {
        const float f = (float)i / 7, a = turn * f;
        way = add(mul(v, cosf(a)), mul(to, sinf(a)));
        p[i] = add(c, mul(side, wave * sinf(phase + f * 6.5f) * smooth(0, .35f, f))), q[i] = r * (i ? 1.05f - .45f * f : 1.0f);
        c = add(c, mul(way, l / 7));
    }
    const V3 up = sub(mul(to, cosf(turn)), mul(v, sinf(turn))), head = unit(add(sub(p[7], p[6]), mul(up, -.15f)));
    for (int i = 0; i < 3; i++) p[8 + i] = add(p[7], mul(head, r * (1.0f + 1.25f * (float)i)));
    q[7] = r * .62f, q[8] = r * 1.15f, q[9] = r * 1.0f, q[10] = r * .38f;
    const V3 keep = s_wax;
    s_wax = side, worm(p, q, 11, s_rows_of, color, under), s_wax = keep;
    const int seg = s_seg;
    s_seg = 6;
    ball(p[10], head, r * .38f, 0, PI / 2, 2, color, 0);
    if (eye >= 0) for (int d = -1; d <= 1; d += 2) ball(add(p[8], add(mul(side, (float)d * r * .82f), add(mul(up, -r * .55f), mul(head, r * .35f)))), UP, r * .30f, 0, PI, 3, eye, 0);
    s_seg = seg;
}
/* a wing of feathers: from o, the first along v, the last along down, all lying flat to out */
static void ep_wing(V3 o, V3 v, V3 down, V3 out, float size, int n, int color, int over) {
    v = unit(v), down = unit(sub(down, mul(v, dot(down, v))));
    for (int row = 0; row < 2; row++)
        for (int i = 0; i < n; i++) {
            const float f = (float)i / (float)(n - 1), a = 1.35f * f, l = size * (1 - .55f * f) * (row ? .55f : 1);
            const V3 w = add(mul(v, cosf(a)), mul(down, sinf(a)));
            frond(add(o, add(mul(w, .06f * size), mul(out, (row ? .07f : .03f) * size))), w, mul(out, -1), l, size * .125f, .35f, row ? over : color);
        }
    ball(o, out, size * .13f, 0, PI, 4, over, 0);
}
/* ---- a head's covering, in the skull's place: its rim ahead, at the ears, behind; how far off it stands */
static struct { float ahead, side, behind, out, high; } s_eh;
static float ep_brim(float t) { const float c = cosf(t); return c > 0 ? s_eh.side + (s_eh.ahead - s_eh.side) * smooth(0, .8f, c) : s_eh.side + (s_eh.behind - s_eh.side) * smooth(0, .8f, -c); }
static V3 ep_dome(float t, float y, float out) {             /* y over 1: up to its top at 2 */
    const float g = y > 1 ? (y - 1) * PI / 2 : 0, r = cosf(g), low = y < 1 ? .06f * (1 - y) : 0;
    const float o = 1.22f + s_eh.out + out, z = (cosf(t) > 0 ? 1.34f : 1.38f) + s_eh.out + out;
    return (V3){sinf(t) * r * (o - low), y > 1 ? 1 + (1.28f + s_eh.high + s_eh.out + out) * sinf(g) : y, -.10f + cosf(t) * r * (z - low)};
}
static Spot ep_cap_out(float a, float b) { const float t = 2 * PI * a, y = ep_brim(t); return (Spot){ep_dome(t, y + (2 - y) * b, 0), a, b}; }
static Spot ep_cap_in(float a, float b) { const float t = 2 * PI * a, y = ep_brim(t); return (Spot){ep_dome(t, y + .5f * b, -.07f), a, b}; }
static Rail ep_cap_rim(float a) { const float t = 2 * PI * a, y = ep_brim(t); return (Rail){ep_dome(t, y, 0), {sinf(t), 0, cosf(t)}}; }
static void ep_cap(float ahead, float side, float behind, float out, float high, int color, int trim) {
    s_bone = SKULL, s_eh.ahead = ahead, s_eh.side = side, s_eh.behind = behind, s_eh.out = out, s_eh.high = high;
    sheets(ep_cap_out, 2, 9, color, 1, NULL), sheets(ep_cap_in, 2, 2, SK_DARK, -1, NULL);
    if (trim >= 0) fur(ep_cap_rim, 2, .07f, 0, trim, NULL);
}
/* a crest of hair along the top of it, from ahead to behind (or from ear to ear), in its holder */
static void ep_crest(float from, float to, float high, float wide, int across, int color, int holder) {
    V3 p[9], q[9];
    float r[9], h[9];
    for (int i = 0; i < 9; i++) {
        const float a = from + (to - from) * (float)i / 8, o = high * (.62f + .38f * sinf(PI * (float)i / 8));
        const V3 n = across ? (V3){sinf(a), cosf(a), 0} : (V3){0, cosf(a), -sinf(a)}, b = across ? (V3){sinf(a) * (1.22f + s_eh.out), 1 + (1.28f + s_eh.high + s_eh.out) * cosf(a), -.1f} : (V3){0, 1 + (1.28f + s_eh.high + s_eh.out) * cosf(a), -.10f - (1.38f + s_eh.out) * sinf(a)};
        p[i] = add(b, mul(n, .16f + o)), q[i] = add(b, mul(n, .08f)), r[i] = wide * (i && i < 8 ? 1 : .7f), h[i] = .11f;
    }
    s_wax = across ? AHEAD : (V3){1, 0, 0};
    { V3 e[11]; float re[11];                             /* (its two ends drawn to) */
        for (int i = 0; i < 9; i++) e[i + 1] = p[i], re[i + 1] = r[i];
        e[0] = add(p[0], mul(unit(sub(p[0], p[1])), .10f)), e[10] = add(p[8], mul(unit(sub(p[8], p[7])), .10f)), re[0] = re[10] = .01f;
        s_tall = high / wide * .95f, worm(e, re, 11, 1, color, -1); }
    s_tall = 1.5f, worm(q, h, 9, 1, holder, -1);
    s_tall = 1, s_wax = (V3){0, 0, 0};
}
/* ---- a bare foot in a sandal; or a boot of plates */
static void ep_onto(int from, int color, int part);
static float s_foot = 1;
static Spot ep_foot_at(float a, float b) { Spot s = n_foot(a, b); s.p.x *= .90f * s_foot, s.p.y *= .97f; return s; }
static float s_lace;
static Rail ep_lace(float a) { const V3 p = ep_foot_at(.02f + .46f * a, s_lace).p; return (Rail){p, unit((V3){p.x, p.y + .5f, 0})}; }
static Rail ep_sole(float a) { const float g = 2 * PI * a, z = -cosf(g); return (Rail){{sinf(g) * .90f * BOOT * s_foot, -1.05f, .58f + z * 1.78f}, {sinf(g), 0, z}}; }
static void ep_feet(int skin, int sole, int laces) {
    BOTH {
        side_(J_ANKLE, d);
        const int from = s_nstrip;
        sheets(ep_foot_at, 1, 9, skin, 1, NULL);
        if (s_nape > 0 && skin == SK_SILVER) ep_onto(from, skin, EA_T4);
        s_shape.y = .62f, ball((V3){0, -.50f, -.20f}, UP, .88f * BOOT * s_foot, 0, PI, 5, skin, 0), s_shape.y = 1;
        s_rail = ep_sole, s_fat = .13f, s_tufts = 0, sheets(fur_at, 1, 4, sole, 1, NULL);
        for (int i = 0; laces >= 0 && i < 3; i++) s_lace = .30f + .20f * (float)i, s_rail = ep_lace, s_fat = .075f, sheets(fur_at, 1, 4, laces, 1, NULL);
    }
}
static void ep_lacing(float to, int color) { BOTH ep_cord(1, d, -9.0f, to, 1.5f, 0, .03f, .065f, color), ep_cord(1, d, -9.0f, to, -1.5f, 0, .03f, .065f, color), ep_band_on(1, d, to, .03f, .085f, color); }
/* a round shield, a little hollow, face out along ax */
static void ep_shield(V3 o, V3 ax, float r, int face, int rim, int back) {
    ax = unit(ax);
    band(o, ax, (float[]){.30f, .02f}, (float[]){.24f, r * .55f}, (float[]){1, .1f}, (float[]){1, .25f}, face), band(o, ax, (float[]){.24f, r * .55f}, (float[]){.02f, r * .92f}, (float[]){1, .25f}, (float[]){1, .5f}, face);
    band(o, ax, (float[]){-.08f, r * .95f}, (float[]){.14f, .02f}, (float[]){-1, .3f}, (float[]){-1, 0}, back);
    ring(o, ax, -.10f, .10f, r, .12f, rim);
}
/* his bare skin, whole: feet apart */
static void ep_neck(float r, int color) {                   /* his neck, on the skull: its foot deep between his shoulders (r .6 to a head of the common size) */
    const float l = r / .6f;
    const V3 p[5] = {{0, .15f, -.28f}, {0, -.45f * l, -.27f}, {0, -.95f * l, -.30f}, {0, -1.45f * l, -.34f}, {0, -2.0f * l, -.38f}};
    const float q[5] = {r * .9f, r * .96f, r, r * 1.16f, r * 1.5f};
    const int was = s_bone;
    s_bone = SKULL, worm(p, q, 5, 2, color, -1), s_bone = was;
}
/* his skin; the legs below a gown or in scales take its colour, that no knee shows through */
static float s_enk = .60f;
static void ep_skin_(int color, int legs) { s_ease = 0, s_neck = 0; ep_wear(0, RINGS - 1, 0, color); ep_arms(1.10f, 6.90f, 0, 0, color); ep_legs(.6f, -9.5f, 0, 0, legs); ep_neck(s_enk, color); s_wave = 0; PUT(chest_hang, ball((V3){0, 3.95f, -.05f}, UP, 1.0f, 0, PI / 2, 4, color, 0)); }
static void ep_skin(int color) { ep_skin_(color, color); }
/* the strips made since from, of this colour (NONE_: of any): on that part of the picture painted for him */
static void ep_onto(int from, int color, int part) { for (int i = from; i < s_nstrip; i++) if (s_strip[i].color < P_PART && (color < 0 || s_strip[i].color == color)) s_strip[i].color = P_PART + part; }
#define PIC(part, color, ...) do { const int pic_ = s_nstrip; __VA_ARGS__; ep_onto(pic_, color, part); } while (0)
/* a neck that comes up out of his shoulders, no edge of it on his breast: thick the same nearly all its way, leaning ahead to the jaw */
static void ep_nape(float r, float foot) {
    const V3 p[6] = {{0, .20f, -.22f}, {0, -.35f, -.24f}, {0, -.80f, -.30f}, {0, -1.20f, -.38f}, {0, -1.60f, -.50f}, {0, -2.05f, -.66f}};
    const float q[6] = {r * .92f, r * .94f, r * .95f, r * (.96f + .3f * foot), r * (1 + .7f * foot), r * (1 + foot)};
    const int was = s_bone;
    s_bone = SKULL;
    const int from = s_nstrip;
    worm(p, q, 6, 2, P_PART + EA_T1, -1), s_bone = was;
    for (int i = from; i < s_nstrip; i++) for (int e = 0; e < s_strip[i].nv; e++) s_strip[i].uv[e][1] = ((float)(i - from) + s_strip[i].uv[e][1]) / (float)(s_nstrip - from);
}
static void ep_skin_pic(int color, float neck, float foot) {      /* his skin, painted */
    s_ease = 0, s_neck = 0, s_nape = neck;
    PIC(EA_TORSO, color, ep_wear(0, RINGS - 1, 0, color)); PIC(EA_ARM, color, ep_arms(1.10f, 6.90f, 0, 0, color)); PIC(EA_LEG, color, ep_legs(.6f, -9.5f, 0, 0, color));
    ep_nape(neck, foot);
    s_wave = 0;
}
/* what he wears under a short skirt: close drawers, a hem on each thigh */
static void ep_drawers(int color, int hem) {
    ep_wear(0, 1.9f, .06f, color), ep_legs(.6f, -3.0f, .07f, .10f, color);
    BOTH ep_band_on(1, d, -2.95f, .11f, .06f, hem);
}
static void ep_scale(int on, int d, float x, float y, float w, float h, float out, int color) {      /* one, lying on her: 0 body, 1 arm, 2 leg */
    s_eq.on = on, s_eq.d = d;
    const float in[4][2] = {{-w, 0}, {0, h * .55f}, {0, -h}, {w, 0}};
    Strip *s = strip_new(color, 4);
    for (int i = 0; i < 4; i++) {
        const int tip = i == 2;                              /* (its point a little off, over the next) */
        s->p[i] = ep_on_him(x + in[i][0], y + (on == 1 ? -in[i][1] : in[i][1]), out + (tip ? .05f : 0));
        s->n[i] = unit(sub(ep_on_him(x + in[i][0], y + (on == 1 ? -in[i][1] : in[i][1]), out + .4f), ep_on_him(x + in[i][0], y + (on == 1 ? -in[i][1] : in[i][1]), out)));
        s->uv[i][0] = (float)(i & 1), s->uv[i][1] = (float)(i >> 1);
    }
    wind(s);
    s_leg = on == 2 ? d : 0, sew(s, on == 1 ? sleeve_hang : on == 2 ? h_leg : body_hang), s_leg = 0;
}
static void ep_globe(V3 o, float r, float a0, int n, int color) {      /* a ball, its picture once about it, one side as the other (no seam) */
    const int from = s_nstrip;
    ball(o, UP, r, a0, PI, n, color, 0);
    for (int i = from; i < s_nstrip; i++) for (int e = 0; e < s_strip[i].nv; e++) {
        const V3 v = unit(sub(s_strip[i].p[e], o));
        s_strip[i].uv[e][0] = fabsf(atan2f(v.z, v.x)) / PI, s_strip[i].uv[e][1] = acosf(v.y > 1 ? 1 : v.y < -1 ? -1 : v.y) / PI;
    }
}
static V3 mid(V3 a, V3 b, float q) { return add(a, mul(sub(b, a), q)); }
static const Ring k_ep_short[3] = {{1.80f, 1.46f, 1.54f, -.10f, -.10f, -.10f}, {2.14f, 1.72f, 1.84f, -1.30f, -1.35f, -1.35f}, {2.46f, 1.98f, 2.12f, -2.75f, -2.85f, -2.95f}};
static const Ring k_ep_long[5] = {{1.78f, 1.44f, 1.52f, -.10f, -.10f, -.10f}, {2.12f, 1.70f, 1.84f, -1.55f, -1.55f, -1.55f}, {2.36f, 1.90f, 2.08f, -3.30f, -3.30f, -3.35f}, {2.58f, 2.06f, 2.30f, -5.20f, -5.20f, -5.30f}, {2.84f, 2.26f, 2.60f, -7.30f, -7.25f, -7.50f}};
