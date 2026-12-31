/* Pieces cut to each fighter's own body (demons.h includes it): body.h tells how thick he is, all the way round and along each limb, and what is
   made here goes round that and no wider. Then the small things of the epics' clothes, many kinds of each, and who wears which (k_kit): no two
   fighters of a collection side by side with the same. */
#include "body.h"
enum { H_CUFF, H_ARM, H_SHIN, H_THIGH, H_HIPS, H_CHEST };
static const struct { uint8_t joint, row, n; float from, step, most; } k_hug[6] = {{J_CUFF, 0, 6, 0, .35f, .80f}, {J_ARM, 6, 4, .9f, .3f, 1.05f}, {J_SHIN, 10, 7, 0, .5f, 1.04f}, {J_THIGH, 17, 4, 1.2f, .5f, 1.7f}, {J_HIPS, 21, 5, .3f, .5f, 2.4f}, {J_CHEST, 26, 10, -1.6f, .4f, 2.4f}};
static int s_form, s_kit, s_necked;                        /* s_kit: the collection whose pieces these are */
static int s_round;
static float s_tilt;                                        /* a band that goes round askew */
/* how far out he is, part, along it, a the way round (as body.h) */
static float hug_r(int part, float along, float a) {
    const uint8_t (*b)[8] = &k_body[k_fit_of[s_who][s_form < 0 ? 0 : s_form < 6 ? s_form : 5]][k_hug[part].row];
    float t = (along - k_hug[part].from) / k_hug[part].step, w = a * 8 / (2 * PI);
    const float last = (float)(k_hug[part].n - 1);
    t = t < 0 ? 0 : t > last ? last : t, w -= 8 * floorf(w / 8);
    const int i = t >= last ? k_hug[part].n - 2 : (int)t, k = (int)w & 7, m = (k + 1) & 7;
    const float f = t - (float)i, g = w - floorf(w), h = g * g * (3 - 2 * g);
    const float q = (((float)b[i][k] * (1 - h) + (float)b[i][m] * h) * (1 - f) + ((float)b[i + 1][k] * (1 - h) + (float)b[i + 1][m] * h) * f) / 50;
    float most = k_hug[part].most;
    if (part == H_CHEST && along > 1.0f) most = 2.2f - .9f * (along - 1.0f);      /* (over his shoulders, in to the neck) */
    if (s_round && part <= H_SHIN) { const float least = part == H_CUFF ? .88f * s_slim : part == H_ARM ? 1.04f * s_slim : (.99f + .06f * along) * (1 - .85f * (1 - s_slim)); return least; }      /* (over sleeves and boots) */
    return (q > most ? most : q) + (s_round ? part == H_CHEST ? .44f : .36f : 0);
}
static V3 hug_at(int part, int d, float along, float a, float ease) {
    along += s_tilt * cosf(a + .6f);
    const float r = hug_r(part, along, a) + ease, c = cosf(a) * r, s = sinf(a) * r, x = (float)d;
    if (part == H_CUFF) return (V3){-x * along, c, s};
    if (part == H_ARM) return (V3){x * along, c, s};
    if (part == H_THIGH) return (V3){x * s, -along, c};
    return (V3){part == H_SHIN ? x * s : s, along, c};
}
static void hug_bone(int part, int d) { if (part < H_HIPS) side_(k_hug[part].joint, d); else joint_(k_hug[part].joint); }
/* a wall round him from a0 to a1: its n rows, how far along each is and how far off him */
static void hug(int part, int d, int n, const float *along, const float *ease, float a0, float a1, int color) {
    hug_bone(part, d);
    const int whole = a1 - a0 > 6.28f, cols = whole ? 16 : 14;
    for (int i = 0; i + 1 < n; i++) {
        Strip *s = strip_new(color, 2 * (cols + 1));
        for (int k = 0; k <= cols; k++) {
            const float q = (float)k / (float)cols, a = a0 + (a1 - a0) * q;
            const V3 p = hug_at(part, d, along[i], a, ease[i]), z = hug_at(part, d, along[i + 1], a, ease[i + 1]);
            const V3 round = sub(hug_at(part, d, along[i], a + .12f, ease[i]), hug_at(part, d, along[i], a - .12f, ease[i]));
            const V3 in = hug_at(part, d, along[i], a, -.5f);
            V3 m = unit(cross(round, sub(z, p)));
            if (dot(m, sub(p, in)) < 0) m = mul(m, -1);
            const float slope = along[i + 1] - along[i];
            if (slope < .02f && slope > -.02f) m = unit(sub(p, in));
            s->p[2 * k] = p, s->p[2 * k + 1] = z, s->n[2 * k] = s->n[2 * k + 1] = m;
            const float g = whole ? q * 2 - (float)(int)(q * 2) : q;
            s->uv[2 * k][0] = s->uv[2 * k + 1][0] = whole && (q >= 1 || q == .5f) ? 1 : g;
            s->uv[2 * k][1] = 0, s->uv[2 * k + 1][1] = 1;
        }
        wind(s);
    }
}
#define ROUND 0, 2 * PI
static void hug_wall(int part, int d, float from, float to, float e0, float e1, float a0, float a1, int color) {      /* with its edges turned in */
    const float way = to > from ? .03f : -.03f, m = (from + to) / 2;
    hug(part, d, 5, (float[]){from - way, from, m, to, to + way}, (float[]){-.08f, e0, (e0 + e1) / 2 + .02f, e1, -.08f}, a0, a1, color);
}
static void hug_ring(int part, int d, float at, float wide, float t, int color) { hug(part, d, 4, (float[]){at - wide / 2, at - wide / 4, at + wide / 4, at + wide / 2}, (float[]){-.06f, t, t, -.06f}, ROUND, color); }
static void hug_edge(int part, int d, float at, float wide, float t, float a0, float a1, int color) { hug(part, d, 4, (float[]){at - wide / 2, at - wide / 4, at + wide / 4, at + wide / 2}, (float[]){-.06f, t, t, -.06f}, a0, a1, color); }
/* something set on him: a jewel in its ring */
static V3 hug_out(int part, int d, float along, float a) { return unit(sub(hug_at(part, d, along, a, .4f), hug_at(part, d, along, a, 0))); }
static void gem_on(int part, int d, float along, float a, float r, int rim, int gem) { hug_bone(part, d); const int was = s_seg; s_seg = 10; disc(hug_at(part, d, along, a, .02f), hug_out(part, d, along, a), r, r * .80f, .13f, rim, gem); s_seg = was; }
static void bead(V3 o, float r, int color) { const int was = s_seg; s_seg = 8; ball(o, UP, r, 0, PI, 3, color, 0); s_seg = was; }
static void frond(V3 o, V3 v, V3 u, float l, float w, float t, int color);
static void flower(V3 o, V3 ax, float r, int n, int petal, int core);

/* ---- round his neck: a way from the nape (a PI) to the breast (0), hanging to y */
static V3 neck_at(float a, float y, float off) {
    const float c = cosf(a), s = sinf(a), k = c > 0 ? powf(c, 1.4f) : 0, h = 1.66f - (1.66f - y) * k;
    const float z = c > 0 ? 1.02f + (hug_r(H_CHEST, h, 0) - 1.02f) * k : -1.02f * -c;
    return (V3){s * (1.18f + off), h - .10f * fabsf(s), c > 0 ? c * .98f + (z - .98f) * k + off + .04f : c * 1.0f - off};
}
static void strand(float y, int n, float r, int a, int b) { joint_(J_CHEST); for (int i = 0; i < n; i++) bead(neck_at(2 * PI * (float)i / (float)n, y, r * .5f), i & 1 ? r * .82f : r, i & 1 ? b : a); }
static void cord(float y, float r, int color) {
    joint_(J_CHEST);
    const int was = s_seg;
    V3 p = neck_at(0, y, r);
    s_seg = 6;
    for (int i = 1; i <= 18; i++) { const V3 q = neck_at(2 * PI * (float)i / 18, y, r), w = sub(q, p); band(p, w, (float[]){-.02f, r}, (float[]){sqrtf(dot(w, w)) + .02f, r}, (float[]){0, 1}, (float[]){0, 1}, color); p = q; }
    s_seg = was;
}
/* a collar of rows, flat on him, as the kings' of Egypt: wide before, narrower behind */
static V3 wide_at(const void *arg, float a, float b) {
    const float *w = arg, t = 2 * PI * a, c = cosf(t), s = sinf(t), q = w[0] + (w[1] - w[0]) * b, down = c > 0 ? .30f + .72f * c : .30f;
    const float y = 1.60f - down * q - .16f * fabsf(s) * q, r = 1.10f + .86f * q, out = hug_r(H_CHEST, y, t) + .09f;
    const float at = r < out ? r : out;
    return (V3){s * at, y, c * (c > 0 ? (at > out - .02f ? at : fmaxf(at, out * c + at * (1 - c))) : at * .86f)};
}
static void broad(int rows, float wide) {
    static const int k[4] = {SK_TRIM, SK_ACCENT, P_STRIPE, SK_TRIM};
    joint_(J_CHEST);
    for (int i = 0; i < rows; i++) leaf(wide_at, (float[]){wide * (float)i / (float)rows, wide * ((float)i + .94f) / (float)rows}, 1, k[i & 3]), leaf(wide_at, (float[]){wide * ((float)i + .90f) / (float)rows, wide * (float)(i + 1) / (float)rows}, 1, SK_DARK);
}
static void neckwear(char kind) {
    const V3 low = neck_at(0, .72f, .05f), mid = neck_at(0, 1.05f, .05f);
    joint_(J_CHEST);
    switch (kind) {
    case 'a': cord(1.42f, .10f, SK_ACCENT), joint_(J_CHEST), disc(neck_at(0, 1.42f, .06f), AHEAD, .22f, .16f, .14f, SK_TRIM, SK_LIGHT1); break;       /* a choker */
    case 'b': strand(.80f, 26, .15f, SK_TRIM, SK_ACCENT); break;                                       /* beads */
    case 'c': cord(.80f, .06f, SK_TRIM), joint_(J_CHEST), disc(low, unit((V3){0, .12f, 1}), .36f, .29f, .14f, SK_TRIM, P_CORE); break;    /* a medal */
    case 'd': {                                                                                      /* a torc: open ahead, a ball at each end */
        const int was = s_seg; s_seg = 8;
        V3 p = neck_at(.34f, 1.30f, .12f);
        for (int i = 1; i <= 16; i++) { const V3 q = neck_at(.34f + (2 * PI - .68f) * (float)i / 16, 1.30f, .12f), w = sub(q, p); band(p, w, (float[]){-.02f, .13f}, (float[]){sqrtf(dot(w, w)) + .02f, .13f}, (float[]){0, 1}, (float[]){0, 1}, i & 1 ? SK_TRIM : SK_METAL); p = q; }
        s_seg = was;
        for (int d = -1; d <= 1; d += 2) bead(neck_at((float)d * .34f, 1.30f, .12f), .22f, SK_TRIM);
        break; }
    case 'e': broad(4, 1.0f); break;                                                                  /* a broad collar */
    case 'f': cord(.90f, .05f, SK_METAL), joint_(J_CHEST); for (int i = -3; i <= 3; i++) { const V3 o = neck_at((float)i * .24f, .90f, .08f); horn(o, (V3){.12f * (float)i, -1, .1f}, BACK, .52f - .06f * (float)(i < 0 ? -i : i), .3f, .09f, .09f, 2, P_HORN); } break;      /* teeth */
    case 'g': cord(1.00f, .06f, SK_TRIM), joint_(J_CHEST); for (int i = -2; i <= 2; i++) { const V3 o = neck_at((float)i * .34f, 1.00f, .08f); s_seg = 8; disc(sub(o, (V3){0, .12f, .03f}), AHEAD, i ? .15f : .22f, i ? .11f : .16f, .12f, SK_TRIM, i & 1 ? SK_LIGHT2 : SK_LIGHT1); s_seg = SEG; } break;      /* jewels */
    case 'h': cord(1.50f, .15f, SK_DARK), joint_(J_CHEST); for (int i = 0; i < 10; i++) { const float a = 2 * PI * (float)i / 10; horn(neck_at(a, 1.50f, .22f), (V3){sinf(a), .1f, cosf(a)}, UP, .34f, 0, .09f, .09f, 1, SK_TRIM); } break;      /* spikes */
    case 'i': cord(1.05f, .05f, SK_TRIM), joint_(J_CHEST), block(sub(mid, (V3){0, .22f, .02f}), AHEAD, .17f, .26f, .12f, SK_TRIM, P_BOLT); break;      /* a plate on a chain */
    case 'j': cord(.72f, .06f, SK_METAL), joint_(J_CHEST), horn(sub(low, (V3){0, -.10f, .02f}), DOWN, BACK, .62f, 0, .17f, .13f, 2, P_RAY), bead(add(low, (V3){0, .10f, .02f}), .13f, SK_TRIM); break;      /* a crystal */
    case 'k': cord(1.25f, .05f, SK_METAL), joint_(J_CHEST); for (int i = -4; i <= 4; i++) { const float a = (float)i * .30f; frond(neck_at(a, 1.25f, .08f), (V3){sinf(a) * .5f, -1, .35f}, AHEAD, .70f, .16f, .3f, i & 1 ? SK_ACCENT : P_BLADE); } break;      /* leaves */
    default: break;
    }
}

/* ---- the arms */
static void hand_plate(int color, int gem) {               /* over the back of his hand, his fingers free */
    for (int d = -1; d <= 1; d += 2) {
        side_(J_WRIST, d);
        s_shape.x = 1.15f, s_shape.y = .85f;
        ball(vx(d, .42f, .02f, .03f), unit(vx(d, .15f, 1, 0)), .46f, 0, 1.25f, 3, color, 0);
        s_shape.x = s_shape.y = 1;
        if (gem) { const int was = s_seg; s_seg = 8; disc(vx(d, .42f, .42f, .03f), UP, .17f, .13f, .10f, SK_TRIM, gem); s_seg = was; }
    }
}
static void armwear(char kind, int color, int face, float blade) {
    for (int d = -1; d <= 1; d += 2) {
        char k = kind;
        if (k == 'g') k = d > 0 ? 'a' : 'd';                 /* (one arm not as the other) */
        if (k == 'n') { if (d < 0) continue; k = 'e'; }
        switch (k) {
        case 'a':                                           /* a bracer, close */
            hug_wall(H_CUFF, d, .22f, 1.42f, .05f, .08f, ROUND, color);
            hug_ring(H_CUFF, d, .26f, .20f, .10f, SK_TRIM), hug_ring(H_CUFF, d, 1.38f, .20f, .13f, SK_TRIM);
            if (face) gem_on(H_CUFF, d, .82f, 0, .24f, SK_METAL, face);
            break;
        case 'b':                                           /* a cuff, its jewel */
            hug_wall(H_CUFF, d, .10f, .62f, .06f, .08f, ROUND, SK_TRIM);
            gem_on(H_CUFF, d, .36f, 0, .20f, SK_METAL, face ? face : SK_LIGHT1);
            break;
        case 'c': for (int i = 0; i < 3; i++) hug_ring(H_CUFF, d, .18f + .26f * (float)i, .16f, .09f, i == 1 ? SK_ACCENT : SK_TRIM); break;      /* bangles */
        case 'd':                                           /* wound in cloth */
            for (int i = 0; i < 6; i++) { s_tilt = i & 1 ? .07f : -.07f; hug_edge(H_CUFF, d, .14f + .25f * (float)i, .32f, .045f + .012f * (float)(i % 3), ROUND, i % 3 == 1 ? P_STRIPE : SK_ACCENT); }
            s_tilt = 0;
            break;
        case 'e':                                           /* round the upper arm, and a thin one at the wrist */
            hug_wall(H_ARM, d, 1.22f, 1.55f, .05f, .05f, ROUND, SK_TRIM), gem_on(H_ARM, d, 1.38f, .5f, .20f, SK_METAL, face ? face : SK_LIGHT1);
            hug_ring(H_CUFF, d, .20f, .18f, .09f, SK_TRIM);
            break;
        case 'f':                                           /* a glove's cuff, flared a little; the hand's plate comes after */
            hug_wall(H_CUFF, d, .06f, 1.05f, .05f, .16f, ROUND, color), hug_ring(H_CUFF, d, 1.02f, .16f, .20f, SK_TRIM), hug_ring(H_CUFF, d, .10f, .16f, .09f, SK_ACCENT);
            break;
        case 'h': hug_bone(H_CUFF, d); for (int i = 0; i < 12; i++) bead(hug_at(H_CUFF, d, .22f, 2 * PI * (float)i / 12, .04f), .12f, i % 3 ? SK_ACCENT : SK_TRIM); break;      /* beads */
        case 'i':                                           /* a strap with a small screen: on the left alone */
            hug_ring(H_CUFF, d, .34f, .26f, .06f, SK_DARK);
            if (d > 0) hug_bone(H_CUFF, d), block(hug_at(H_CUFF, d, .34f, 0, .03f), hug_out(H_CUFF, d, .34f, 0), .26f, .22f, .13f, SK_METAL, face ? face : P_SCREEN);
            break;
        case 'j':                                           /* a serpent wound about the upper arm */
            hug_bone(H_ARM, d);
            for (int i = 0; i < 22; i++) { const float q = (float)i / 21; bead(hug_at(H_ARM, d, 1.05f + .72f * q, 4.4f * PI * q + 1, .05f), .11f + .05f * (q < .06f), i & 1 ? SK_TRIM : P_SCALE); }
            hug_ring(H_CUFF, d, .20f, .22f, .09f, SK_TRIM);
            break;
        case 'k':                                           /* in scales, a fin or two back from it */
            hug_wall(H_CUFF, d, .15f, 1.45f, .04f, .07f, ROUND, P_SCALE), hug_ring(H_CUFF, d, .16f, .16f, .09f, SK_TRIM);
            hug_bone(H_CUFF, d);
            for (int i = 0; i < 2; i++) horn(hug_at(H_CUFF, d, .55f + .50f * (float)i, 3.6f, -.05f), vx(-d, .8f, -.25f, -.75f), vx(-d, 1, 0, 0), .70f - .12f * (float)i, .5f, .06f, .20f, 3, SK_ACCENT);
            break;
        case 'l':                                           /* straps and buckles */
            hug_wall(H_CUFF, d, .20f, 1.20f, .04f, .06f, ROUND, SK_METAL);
            for (int i = 0; i < 3; i++) hug_ring(H_CUFF, d, .34f + .34f * (float)i, .13f, .10f, SK_DARK), gem_on(H_CUFF, d, .34f + .34f * (float)i, 1.1f, .10f, SK_TRIM, SK_TRIM);
            break;
        case 'm':                                           /* a vine, its leaves */
            hug_bone(H_CUFF, d);
            for (int i = 0; i < 16; i++) { const float q = (float)i / 15, a = 4.6f * PI * q; const V3 o = hug_at(H_CUFF, d, .12f + 1.30f * q, a, .04f); bead(o, .075f, SK_METAL); if (i % 3 == 1) frond(o, add(hug_out(H_CUFF, d, .7f, a), vx(-d, .9f, 0, 0)), vx(-d, 1, 0, 0), .55f, .17f, .5f, i & 1 ? SK_ACCENT : P_BLADE); }
            break;
        case 'o':                                           /* fur at the wrist, a leather one above */
            hug_wall(H_CUFF, d, .55f, 1.25f, .04f, .07f, ROUND, SK_METAL), hug_ring(H_CUFF, d, .30f, .48f, .17f, SK_SILVER);
            break;
        case 'p': hug_wall(H_CUFF, d, .10f, 1.30f, .04f, .05f, ROUND, color); for (int i = 0; i < 2; i++) hug_ring(H_CUFF, d, .40f + .45f * (float)i, .10f, .08f, SK_LIGHT1); break;      /* a sleeve with two lines of light */
        case 'q': for (int i = 0; i < 4; i++) hug_ring(H_CUFF, d, .20f + .30f * (float)i, .32f, .06f, i & 1 ? SK_SILVER : SK_METAL); break;      /* a pipe that bends, a robot's */
        default: break;
        }
        if (blade > 0 && (k == 'a' || k == 'k' || k == 'f' || k == 'p')) hug_bone(H_CUFF, d), horn(hug_at(H_CUFF, d, 1.0f, 5.6f, -.05f), vx(-d, .9f, .55f, -.35f), BACK, blade * .62f, .5f, .06f, .22f, 4, P_BLADE);
    }
    if (kind == 'f') hand_plate(color, face);
}

/* ---- the legs */
static float s_knee;
static void knee_cap(int d, float s, int color) {
    side_(J_KNEE, d);
    const float z = fminf(hug_r(H_THIGH, 2.7f, 0), 1.0f);     /* (on a big thigh it floated off his knee) */
    s_shape.y = 1.12f, ball((V3){0, -.02f, z - .46f * s}, AHEAD, .62f * s, 0, 1.25f, 3, color, 0), s_shape.y = 1;
}
static void legwear(char kind, int color, int face, float fin) {
    for (int d = -1; d <= 1; d += 2) {
        char k = kind;
        if (k == 'g') k = d > 0 ? 'f' : 'd';
        switch (k) {
        case 'a': hug_wall(H_SHIN, d, .35f, 2.30f, .05f, .10f, ROUND, color), hug_ring(H_SHIN, d, 2.26f, .30f, .14f, SK_TRIM), hug_ring(H_SHIN, d, .42f, .20f, .09f, SK_ACCENT); if (face) gem_on(H_SHIN, d, 1.85f, 0, .24f, SK_METAL, face); break;      /* a high boot */
        case 'b': hug_wall(H_SHIN, d, .55f, 2.45f, .06f, .10f, -1.75f, 1.75f, color), hug_edge(H_SHIN, d, 2.42f, .18f, .14f, -1.78f, 1.78f, SK_TRIM), hug_edge(H_SHIN, d, .60f, .16f, .10f, -1.78f, 1.78f, SK_TRIM); hug_ring(H_SHIN, d, 1.35f, .14f, .09f, SK_DARK); if (face) gem_on(H_SHIN, d, 2.0f, 0, .22f, SK_METAL, face); knee_cap(d, .82f, SK_ACCENT); break;      /* a greave */
        case 'c': for (int i = 0; i < 7; i++) { s_tilt = i & 1 ? .08f : -.08f; hug_edge(H_SHIN, d, .30f + .30f * (float)i, .38f, .045f + .012f * (float)(i % 3), ROUND, i % 3 == 1 ? P_STRIPE : SK_ACCENT); } s_tilt = 0; break;      /* wound in cloth */
        case 'd': hug_ring(H_SHIN, d, .55f, .22f, .09f, SK_TRIM), hug_ring(H_SHIN, d, .86f, .14f, .08f, SK_ACCENT); break;      /* anklets */
        case 'e':                                           /* a sandal's laces, crossed */
            for (int i = 0; i < 5; i++) for (int s = -1; s <= 1; s += 2) { s_tilt = .22f * (float)s; hug_edge(H_SHIN, d, .55f + .38f * (float)i, .13f, .07f + .01f * (float)(s > 0), ROUND, SK_METAL); }
            s_tilt = 0, hug_ring(H_SHIN, d, 2.42f, .20f, .10f, SK_TRIM);
            break;
        case 'f': knee_cap(d, .95f, SK_MAIN), hug_wall(H_SHIN, d, .35f, 1.15f, .05f, .10f, ROUND, color), hug_ring(H_SHIN, d, 1.14f, .22f, .14f, SK_TRIM); break;      /* a pad at the knee, a short boot */
        case 'h': hug_wall(H_SHIN, d, .35f, 1.55f, .05f, .08f, ROUND, color), hug_ring(H_SHIN, d, 1.62f, .46f, .19f, SK_SILVER); break;      /* a boot with fur */
        case 'i': hug_wall(H_SHIN, d, .35f, 1.75f, .05f, .08f, ROUND, color); for (int i = 0; i < 3; i++) hug_ring(H_SHIN, d, .60f + .45f * (float)i, .13f, .11f, SK_DARK), gem_on(H_SHIN, d, .60f + .45f * (float)i, 1.0f, .10f, SK_TRIM, SK_TRIM); break;      /* straps */
        case 'j': hug_wall(H_SHIN, d, .35f, 2.10f, .04f, .07f, ROUND, color); hug_edge(H_SHIN, d, .60f, .10f, .09f, ROUND, SK_LIGHT1), hug_edge(H_SHIN, d, 2.0f, .10f, .10f, ROUND, SK_LIGHT1); break;      /* a line of light at both ends */
        case 'k': hug_wall(H_SHIN, d, .45f, 2.30f, .04f, .08f, -1.9f, 1.9f, P_SCALE); hug_ring(H_SHIN, d, .55f, .18f, .09f, SK_TRIM); break;
        case 'm': hug_bone(H_SHIN, d); for (int i = 0; i < 20; i++) { const float q = (float)i / 19, a = 4.8f * PI * q; const V3 o = hug_at(H_SHIN, d, .45f + 1.8f * q, a, .04f); bead(o, .085f, SK_METAL); if (i % 4 == 1) frond(o, add(hug_out(H_SHIN, d, 1, a), UP), UP, .60f, .18f, .5f, i & 1 ? SK_ACCENT : P_BLADE); } break;
        case 'q': for (int i = 0; i < 5; i++) hug_ring(H_SHIN, d, .55f + .38f * (float)i, .40f, .10f, i & 1 ? SK_SILVER : SK_METAL); break;
        default: break;
        }
        if (fin > 0 && (k == 'a' || k == 'b')) hug_bone(H_SHIN, d), horn(hug_at(H_SHIN, d, 1.9f, 1.9f, -.05f), vx(d, .7f, .75f, -.55f), UP, fin * .65f, .5f, .06f, .24f, 3, P_BLADE);
    }
}

/* ---- the waist */
static void pouch(float a, float s, int color) { joint_(J_HIPS); const V3 o = hug_at(H_HIPS, 1, 1.42f, a, -.02f); block(o, hug_out(H_HIPS, 1, 1.42f, a), .30f * s, .32f * s, .30f * s, color, color), block(add(o, (V3){0, .20f * s, 0}), hug_out(H_HIPS, 1, 1.42f, a), .32f * s, .12f * s, .36f * s, SK_DARK, SK_TRIM); }
static V3 flap_at(const void *arg, float a, float b) {      /* a cloth from the belt down; arg: which way it hangs, its half width, how long, how it narrows */
    const float *k = arg, x = a * 2 - 1, th = k[0] + x * k[1] * (1 - k[3] * b), y = 1.60f - k[2] * b;
    const V3 o = hug_at(H_HIPS, 1, y < .3f ? .3f : y, th, .07f + .16f * b);
    return (V3){o.x, y - (b > .98f ? .0f : 0), o.z};
}
static void flap(float way, float wide, float down, float narrow, int color) { joint_(J_HIPS); leaf(flap_at, (float[]){way, wide, down, narrow}, 3, color); }
static void waistwear(char kind, int buckle, int cloth, float down) {
    joint_(J_HIPS);
    const int fat = s_who == 29;                             /* (the fat Buu has a belt, and trousers wider than any) */
    const V3 front = hug_at(H_HIPS, 1, 1.72f, 0, .04f);
    const float l = down > 0 ? (down > 2.4f ? 2.4f : down) * .92f : 0;
    switch (kind) {
    case 'b':                                               /* a sash, knotted at his side */
        if (!fat) for (int i = 0; i < 3; i++) { s_tilt = .05f * (float)(i - 1); hug_edge(H_HIPS, 1, 1.52f + .19f * (float)i, .30f, .09f, ROUND, i == 1 ? SK_MAIN : SK_ACCENT); }
        s_tilt = 0;
        { const V3 k = hug_at(H_HIPS, 1, 1.66f, 1.1f, .10f); joint_(J_HIPS); bead(k, .28f, SK_ACCENT); s_wave = SWAY; horn(k, (V3){.35f, -1, .15f}, BACK, 2.5f, .15f, .06f, .26f, 5, SK_ACCENT), horn(k, (V3){.10f, -1, .30f}, BACK, 1.9f, .15f, .06f, .22f, 4, cloth ? cloth : SK_MAIN); s_wave = 0; }
        break;
    case 'c':                                               /* a chain, low on one side */
        joint_(J_HIPS);
        for (int i = 0; i < 22; i++) { const float a = 2 * PI * (float)i / 22; const V3 o = hug_at(H_HIPS, 1, 1.62f - .16f * sinf(a), a, .06f), n = hug_out(H_HIPS, 1, 1.6f, a); const int was = s_seg; s_seg = 8; ring(o, i & 1 ? n : cross(n, UP), -.035f, .035f, .14f, .06f, SK_TRIM); s_seg = was; }
        disc(sub(front, (V3){0, .16f, 0}), AHEAD, .30f, .24f, .16f, SK_TRIM, buckle ? buckle : SK_LIGHT1);
        break;
    case 'd':                                               /* a rope, tied ahead */
        for (int i = 0; i < 2; i++) { s_tilt = i ? .06f : -.06f; hug_edge(H_HIPS, 1, 1.58f + .20f * (float)i, .20f, .11f, ROUND, P_STRIPE); }
        s_tilt = 0, joint_(J_HIPS), bead(front, .22f, P_STRIPE);
        s_wave = SWAY; for (int d = -1; d <= 1; d += 2) horn(add(front, vx(d, .10f, -.05f, .02f)), vx(d, .18f, -1, .10f), BACK, 1.6f + .3f * (float)(d > 0), .1f, .08f, .08f, 4, P_STRIPE), bead(add(front, vx(d, .36f, -1.55f - .3f * (float)(d > 0), .12f)), .13f, SK_TRIM); s_wave = 0;
        break;
    case 'e':                                               /* pouches */
        if (!fat) hug_edge(H_HIPS, 1, 1.66f, .36f, .08f, ROUND, SK_DARK);
        block(front, AHEAD, .30f, .22f, .14f, SK_TRIM, buckle ? buckle : SK_TRIM), pouch(.95f, 1, SK_METAL), pouch(-.95f, 1, SK_METAL), pouch(1.75f, .9f, SK_ACCENT);
        break;
    case 'f':                                               /* a cloth before him, one behind */
        if (!fat) hug_edge(H_HIPS, 1, 1.68f, .32f, .09f, ROUND, SK_DARK);
        flap(0, .36f, l > 0 ? l : 2.0f, -.15f, cloth ? cloth : SK_ACCENT), flap(PI, .50f, l > 0 ? l : 2.0f, -.1f, cloth ? cloth : SK_ACCENT);
        joint_(J_HIPS), disc(front, AHEAD, .36f, .29f, .16f, SK_TRIM, buckle ? buckle : P_CORE);
        break;
    case 'g':                                               /* plates at his hips */
        if (!fat) hug_edge(H_HIPS, 1, 1.70f, .30f, .09f, ROUND, SK_DARK);
        for (int d = -1; d <= 1; d += 2) for (int i = 0; i < 2; i++) { const float w = (float)d * (1.05f + .75f * (float)i); hug_wall(H_HIPS, 1, 1.52f, .62f - .12f * (float)i, .10f, .22f, w - .36f, w + .36f, i ? SK_MAIN : P_PANEL), hug_edge(H_HIPS, 1, .62f - .12f * (float)i, .14f, .27f, w - .37f, w + .37f, SK_TRIM); }
        joint_(J_HIPS), disc(front, AHEAD, .32f, .25f, .16f, SK_TRIM, buckle ? buckle : P_CORE);
        break;
    case 'h':                                               /* two belts, crossed */
        for (int i = 0; i < 2; i++) { s_tilt = i ? .20f : -.20f; hug_edge(H_HIPS, 1, 1.50f, .22f, .08f + .02f * (float)i, ROUND, i ? SK_ACCENT : SK_DARK); }
        s_tilt = 0, joint_(J_HIPS), disc(hug_at(H_HIPS, 1, 1.50f, 0, .05f), AHEAD, .26f, .21f, .16f, SK_TRIM, buckle ? buckle : SK_TRIM);
        break;
    case 'i':                                               /* a cloth at one side alone */
        if (!fat) hug_edge(H_HIPS, 1, 1.66f, .28f, .09f, ROUND, SK_METAL);
        flap(1.35f, .72f, 2.2f, .25f, cloth ? cloth : SK_ACCENT), joint_(J_HIPS), disc(hug_at(H_HIPS, 1, 1.64f, .8f, .06f), hug_out(H_HIPS, 1, 1.64f, .8f), .24f, .19f, .14f, SK_TRIM, buckle ? buckle : SK_LIGHT1);
        break;
    case '0': break;
    default:                                                /* a belt and its buckle */
        if (!fat) hug_edge(H_HIPS, 1, 1.68f, .34f, .08f, ROUND, SK_DARK);
        joint_(J_HIPS), disc(front, AHEAD, .33f, .27f, .16f, SK_TRIM, buckle ? buckle : SK_TRIM);
        break;
    }
}

/* ---- the shoulders: 1 it was done here; 0: as the look itself says, only smaller */
static int padwear(char kind, float big, int face, int only) {
    for (int d = -1; d <= 1; d += 2) {
        if ((only && only != d) || (kind == 'b' && d < 0)) continue;
        side_(J_SHOULDER_HALF, d);
        const V3 ax = unit(vx(d, .55f, 1, 0)), o = vx(d, .16f, .02f, 0);
        switch (kind) {
        case 'a': ball(o, ax, 1.10f * big, 0, 1.05f, 4, SK_MAIN, 0), ring(o, ax, .46f * big, .58f * big, .98f * big, .08f, SK_TRIM); break;
        case 'b': for (int i = 0; i < 3; i++) { const V3 a = unit(vx(d, .35f + .45f * (float)i, 1 - .22f * (float)i, 0)), q = add(o, vx(d, .20f * (float)i, -.20f * (float)i, 0)); ball(q, a, (1.24f - .05f * (float)i) * big, 0, .98f, 3, i & 1 ? SK_ACCENT : SK_MAIN, 0), ring(q, a, .62f * big, .73f * big, (1.05f - .05f * (float)i) * big, .07f, SK_TRIM); } if (face) disc(add(o, mul(ax, 1.20f * big)), ax, .28f, .22f, .16f, SK_METAL, face); break;
        case 'c': for (int i = 0; i < 2; i++) { const V3 a = unit(vx(d, .40f + .55f * (float)i, 1 - .28f * (float)i, 0)), q = add(o, vx(d, .22f * (float)i, -.20f * (float)i, 0)); ball(q, a, (1.14f - .04f * (float)i) * big, 0, 1.0f, 3, i ? P_SCALE : P_PANEL, 0), ring(q, a, .54f * big, .64f * big, (.98f - .04f * (float)i) * big, .07f, SK_TRIM); } break;
        case 'd': ball(o, ax, 1.08f * big, 0, 1.0f, 3, SK_DARK, 0); for (int i = 0; i < 5; i++) { const float a = 2 * PI * (float)i / 5; const V3 n = unit(add(ax, vx(d, .5f * cosf(a), -.2f * cosf(a), .6f * sinf(a)))); horn(add(o, mul(n, 1.0f * big)), n, UP, .42f, 0, .12f, .12f, 1, SK_TRIM); } break;
        case 'e': disc(add(o, mul(ax, .10f * big)), ax, .46f, .38f, .74f * big, SK_METAL, face ? face : P_CORE), ring(add(o, mul(ax, .66f * big)), ax, .02f, .14f, .46f, .08f, SK_TRIM); break;
        case 'f': s_shape.y = 1.18f, disc(add(o, mul(ax, .90f * big)), ax, .78f * big, .70f * big, .15f, SK_TRIM, SK_ACCENT), s_shape.y = 1; for (int i = 0; i < 7; i++) { const float a = -1.5f + .5f * (float)i; horn(add(add(o, mul(ax, .92f * big)), vx(d, .72f * cosf(a), -.38f * cosf(a), .82f * sinf(a))), vx(d, .25f, -1, 0), BACK, .52f, 0, .09f, .09f, 1, SK_TRIM); } break;
        case 'h': for (int i = 0; i < 9; i++) { const float a = 2 * PI * (float)i / 9; const V3 n = unit(add(ax, vx(d, .75f * cosf(a), -.35f * cosf(a), .85f * sinf(a)))); horn(add(o, mul(n, .92f * big)), add(n, (V3){0, -.75f, 0}), DOWN, .62f, .4f, .26f, .12f, 2, i & 1 ? SK_SILVER : P_SCALE); } ball(o, ax, 1.04f * big, 0, .85f, 3, P_SCALE, 0); break;
        case 'j': for (int i = 0; i < 7; i++) { const float a = -1.5f + .5f * (float)i; frond(add(o, mul(ax, .92f)), vx(d, cosf(a), .05f, sinf(a)), DOWN, 1.25f * big, .30f, .8f, i & 1 ? SK_ACCENT : P_BLADE); } break;
        default: return kind == '0';
        }
    }
    return 1;
}
/* a strap over his breast, from y0 at a0 to y1 at a1, w wide */
static void strap(float y0, float a0, float y1, float a1, float w, float off, int color) {
    enum { N = 20 };
    joint_(J_CHEST);
    const V3 way = unit((V3){sinf(a1) - sinf(a0), y1 - y0, 0}), side = {-way.y, way.x, 0};
    for (int e = 0; e < 3; e++) {                           /* its face, and an edge on each side turned in */
        Strip *s = strip_new(color, 2 * (N + 1));
        for (int i = 0; i <= N; i++) {
            const float q = (float)i / N, y = y0 + (y1 - y0) * q, a = a0 + (a1 - a0) * q;
            const float u0 = e == 0 ? -1.f : e == 1 ? -1.25f : 1.f, u1 = e == 0 ? 1.f : e == 1 ? -1.f : 1.25f;
            const V3 n = hug_out(H_CHEST, 1, y, a);
            for (int k = 0; k < 2; k++) {
                const float v = (k ? u1 : u0) * w, up = (k ? u1 : u0) > 1.1f || (k ? u1 : u0) < -1.1f ? -.05f : off, at = a + side.x * v / 1.6f;
                s->p[2 * i + k] = hug_at(H_CHEST, 1, y + side.y * v, at, up), s->n[2 * i + k] = n;
                s->uv[2 * i + k][0] = q, s->uv[2 * i + k][1] = (float)k;
            }
        }
        wind(s);
    }
}
/* a cuirass, straps or a badge on his breast */
static void chestwear(char kind, int face) {
    const V3 o = hug_at(H_CHEST, 1, .62f, 0, 0), n = unit((V3){0, .10f, 1});
    switch (kind) {
    case 'a':                                               /* breast plates, close */
        for (int d = -1; d <= 1; d += 2) hug(H_CHEST, 1, 5, (float[]){-.08f, -.05f, .5f, .98f, 1.12f}, (float[]){-.45f, .03f, .03f, -.14f, -.60f}, d > 0 ? .06f : -1.02f, d > 0 ? 1.02f : -.06f, SK_MAIN), hug_edge(H_CHEST, 1, -.05f, .13f, .10f, d > 0 ? .05f : -1.04f, d > 0 ? 1.04f : -.05f, SK_TRIM);
        for (int i = 0; i < 3; i++) if (hug_r(H_CHEST, -.42f - .40f * (float)i, 0) < hug_r(H_CHEST, -.10f - .40f * (float)i, 0) + .04f) hug_wall(H_CHEST, 1, -.42f - .40f * (float)i, -.10f - .40f * (float)i, .04f, .04f, -.62f + .06f * (float)i, .62f - .06f * (float)i, i & 1 ? SK_DARK : SK_METAL);
        break;
    case 'b':                                               /* two straps, crossed, a badge where they meet */
        strap(1.30f, -.66f, -1.05f, .60f, .15f, .06f, SK_ACCENT), strap(1.30f, .66f, -1.05f, -.60f, .15f, .09f, SK_ACCENT);
        break;
    case 'c':                                               /* a box with its lamps, a pipe to each side */
        joint_(J_CHEST), block(hug_at(H_CHEST, 1, .35f, 0, -.05f), AHEAD, .52f, .34f, .30f, SK_MAIN, face), block(hug_at(H_CHEST, 1, -.12f, 0, -.05f), AHEAD, .42f, .08f, .22f, SK_DARK, P_STRIPE);
        for (int d = -1; d <= 1; d += 2) horn(add(hug_at(H_CHEST, 1, .35f, 0, .05f), vx(d, .5f, .05f, 0)), vx(d, 1, .3f, .1f), BACK, 1.6f, 1.2f, .09f, .09f, 5, SK_SILVER);
        return;
    case 'd':                                               /* a band across, from one shoulder */
        strap(1.40f, -.78f, -1.20f, .85f, .20f, .07f, SK_ACCENT);
        joint_(J_CHEST), disc(add(hug_at(H_CHEST, 1, .75f, -.35f, 0), (V3){0, 0, .02f}), hug_out(H_CHEST, 1, .75f, -.35f), .26f, .20f, .18f, SK_TRIM, face);
        return;
    default: break;
    }
    joint_(J_CHEST);
    disc(o, n, .34f, .27f, .20f, SK_TRIM, face);
}
/* who has which: a letter a fighter, the 42 in their order. 0: none; o: as the look itself has it, but smaller */
static const struct { const char *neck, *pad, *arm, *waist, *leg, *breast; } k_kit[5] = {
    /*                 0         1         2         3         4  */
    {/* demon   */ "hfifcbfhidghbbfchahhbadfiahcfccgfajhkfgdcbb", "ooodob0oboooodoooo0odoooooooooooooodoooooo", "dakgakcpfpjcdhlbjchlafkkqldlkbjckkgokmjldh", "dhfibaichgbdfdbghbbchggaeahegbhcfgcgcdfafb", "cfkibbdaibibcedbiadifakbbijbkdihkbicfcdibe", "00000000000000000000000000000000000000000000"},
    {/* espaco  */ "0i00j00ii0ibgci0a0000hc00i0i0gjhgchi0j0ihc", "oeaebeaafbefcbea0ecboc0eaeceaea0ccbo0eabee", "0ipifpfpaigfbqlfpbilqkafqiibkhicakgldmpqjc", "ahegbeeagcegfaebcheeacgabhiadbceghheacefhg", "0jfbijhaibjhdqafjabiqafabjjiadhfbbiifdaqkd", "0dcbdacadcbcaabdbdcbacabacdcaadcadbaabcada"},
    {/* deserto */ "0bfgj0d0g0bfee0c0ga0h00ch0b0bbg0ebfcj0cgbe", "0ab0eaeabcaeac0fea0ddcabaabacea0caeoab0bce", "djkelckejfghcbdajhdlohjkeghdklcjbkgogmbfjc", "bifdhgbfebidfgbcfiedgfhcdhfbgbfiffebcdfhfb", "ecdekbedibcecbeiddeciaekcgdckdbdkbeidmaibe", "00000000000000000000000000000000000000000000"},
    {/* neon    */ "iahjiahcjiahibhcagahhjiaigaijhacjahiigjhai", "eab0ceaebce0aebfae0bdcdeaebcaecebcbdceaecb", "pfihgpiaflcpkgdbcjifqpfkqibpkifcakglpmfqjh", "eghcaebghecfigebcheagcegabieghcbfgehgaebci", "jfibgjajifbajcfadjfibjabqgjakfjdbjifjmaqkc", "0dcbdacadcbcaabdbdcbacabacdcaadcadbaabcada"},
    {/* druida  */ "kdfgkjbdfckdjbfcgbkfdchjddgbjkgfhdfhcfgdjb", "j0hjehjbhcjaehhfj0jhohhcjb0ecj0jhchohejbce", "mdogmkhalgmdjhobcemlqfokmgcdkhbmkaoloemgkh", "dbeihgdgbhdebfbchibeghcfdhibaicfgfehgdfaib", "mchecdmbhigceidhadmhqahkmichkdemkbhikmabce", "00000000000000000000000000000000000000000000"}};
static char kit(const char *s) { return s[s_who]; }
static int s_kitted(void) { return s_kit >= 0 && s_kit < 5; }
static void jewels(void) { if (s_kitted() && !s_necked) neckwear(kit(k_kit[s_kit].neck)); s_necked = 1; }
static void dressed(void) { s_necked = 0; }                  /* (a new one begins) */
