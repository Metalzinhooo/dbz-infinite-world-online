/* Four more whole suits (suit.h includes it), of the pieces of garment.h and wild.h: two jackets for the snow (Goku's and
   Vegeta's); the star nomad's tunic and mantle (Goku's); the monk of the waves' robe, his beads and his straw hat, hung
   behind him (Krillin's). What is drawn on them: robes_paint.h */
static const Ring *s_hemmed; static int s_nhem;
static Spot long_skirt(float a, float b) {
    const float th = 2 * PI * (a - .5f);
    Spot s = ringed(s_hemmed, s_nhem, th, b * (float)(s_nhem - 1));
    const float f = .09f * b * sinf(6 * th + .8f) + .035f * b * sinf(15 * th), slit = .30f * b * b * expf(-th * th * 40);       /* (open ahead, from the thighs down) */
    s.p.x += sinf(th) * f, s.p.z += cosf(th) * f - slit;
    s.p.y += slit * .8f;
    s.u = a, s.v = s_skirt_v[0] + (s_skirt_v[1] - s_skirt_v[0]) * b;
    return s;
}
static Spot long_inside(float a, float b) { Spot s = long_skirt(a, 1 - .7f * b); s.p.x *= .97f, s.p.z *= .965f; s.u = s.v = 0; return s; }
static void long_hang(V3 p, float w[JOINTS]) {
    const float k = .94f * smooth(-.4f, -2.4f, p.y), t = k * .62f * smooth(-1.6f, -4.2f, p.y), left = smooth(-.9f, .9f, p.x);
    w[J_HIPS] += 1 - k;
    w[J_THIGH_HALF] += (k - t) * (1 - left);
    w[J_THIGH_HALF + SIDE] += (k - t) * left;
    w[J_THIGH] += t * (1 - left);
    w[J_THIGH + SIDE] += t * left;
}
static void robe(float hem, float ease) {
    s_hem = hem, s_open = 0, s_ease = ease, s_neck = 0;
    s_body_v[0] = .252f, s_body_v[1] = .50f;
    s_skirt_v[0] = .605f, s_skirt_v[1] = .672f, s_cape_v[0] = .755f, s_cape_v[1] = .996f;
    sheets(shirt_body, 2, 20, P_WHOLE, 1, body_hang);
    sheets(neck_inside, 2, 2, SK_DARK, 1, body_hang);
}
/* ---- the snow jackets: Goku's short, over his own trousers, its hood down; Vegeta's long, closed at one side, with tails */
static const Cuff k_jacket[11] = {
    {1.80f, .98f, .86f, 1.00f}, {2.50f, 1.00f, .92f, 1.02f}, {3.10f, .92f, .92f, 1.00f}, {3.70f, .86f, .92f, .97f}, {4.30f, .82f, .92f, .93f}, {4.80f, .82f, .88f, .90f}, {5.30f, .80f, .87f, .87f}, {5.70f, .80f, .86f, .86f}, {6.00f, .78f, .84f, .83f}, {6.10f, .66f, .68f, .68f}, {6.46f, .63f, .64f, .64f}};
static const Cuff k_gauntlet[5] = {{5.10f, .90f, .98f, .98f}, {5.30f, .94f, 1.02f, 1.02f}, {5.80f, .90f, .96f, .96f}, {6.20f, .84f, .88f, .88f}, {6.50f, .72f, .74f, .74f}};
static Spot hem_band(float a, float b) {
    const float th = 2 * PI * (a - .5f), t = -.02f + 1.0f * b;
    return (Spot){add(body_at(th, t < 0 ? 0 : t), mul(body_out(th, .5f), -.06f + .13f * sinf(PI * b))), 0, 0};
}
static Spot stand(float a, float b) {                        /* a high collar, open ahead, wider upwards */
    const float th = (a * 2 - 1) * 2.72f + PI, c = cosf(th), s = sinf(th), tall = .98f - .22f * smooth(.2f, 1, c), out = .10f + .16f * b;
    return (Spot){{s * (1.10f + out), (5.02f * s * s + (c > 0 ? 4.50f : 5.00f) * c * c) + tall * b, c * ((c > 0 ? 1.20f : .96f) + out)}, 0, 0};
}
static Spot stand_in(float a, float b) { Spot s = stand(a, b); s.p.x *= .95f, s.p.z *= .95f; return s; }
static Spot stand_edge(float a, float b) { const V3 o = stand(a, .98f).p, i = stand_in(a, .98f).p; return (Spot){{o.x + (i.x - o.x) * b, o.y + .05f * sinf(PI * b), o.z + (i.z - o.z) * b}, 0, 0}; }
static const Ring k_tails[5] = {{1.90f, 1.50f, 1.60f, -.35f, -.35f, -.35f}, {2.12f, 1.64f, 1.78f, -1.35f, -1.45f, -1.55f}, {2.28f, 1.80f, 1.96f, -2.20f, -2.55f, -2.80f}, {2.40f, 1.92f, 2.10f, -2.85f, -3.60f, -4.05f}, {2.48f, 2.00f, 2.24f, -3.35f, -4.55f, -5.25f}};
static void suit_coat_goku(void) {
    robe(0, -.17f);
    sheets(shirt_inside, 2, 2, SK_LIGHT1, -1, body_hang);
    sheets(hem_band, 2, 3, SK_DARK, 1, body_hang);
    sheets(hood_at, 2, 10, P_WHOLE, 1, chest_hang);
    sleeves_of(k_jacket, 11, 18, P_WHOLE, SK_DARK, .003f, .997f, .505f, .598f);
}
static void suit_coat_vegeta(void) {
    robe(.8f, -.10f);
    s_hemmed = k_tails, s_nhem = 5;
    sheets(girdle, 2, 2, SK_DARK, 1, body_hang);
    sheets(long_skirt, 2, 12, P_WHOLE, -1, long_hang);
    sheets(long_inside, 2, 4, SK_ACCENT, -1, long_hang);
    sheets(stand, 2, 4, SK_MAIN, 1, chest_hang);
    sheets(stand_in, 2, 4, SK_ACCENT, -1, chest_hang);
    sheets(stand_edge, 2, 1, SK_METAL, -1, chest_hang);
    sleeves_of(k_jacket, 11, 18, P_WHOLE, SK_DARK, .003f, .997f, .505f, .598f);
    sleeves_of(k_gauntlet, 5, 5, P_WHOLE, SK_DARK, .003f, .997f, .678f, .748f);
    const V3 at = body_at(.35f, 1.78f), n = body_out(.35f, 1.78f);
    boss(add(at, mul(n, .20f)), n, unit(sub((V3){0, 1, 0}, mul(n, n.y))), .32f, .09f, 4, SK_ACCENT, SK_METAL, body_hang);
}
/* ---- the nomad */
static const Ring k_tunic[4] = {{1.90f, 1.48f, 1.58f, -.40f, -.40f, -.40f}, {2.12f, 1.62f, 1.72f, -1.35f, -1.40f, -1.40f}, {2.28f, 1.76f, 1.88f, -2.15f, -2.55f, -2.55f}, {2.36f, 1.84f, 2.00f, -2.70f, -3.90f, -3.80f}};      /* (longer ahead and behind than at his sides) */
static Spot stole(float a, float b) {                        /* a strip of cloth from his left shoulder to the belt */
    const float t = 11.2f - 9.3f * b, th = .62f - .30f * b, w = (a - .5f) * .52f;
    const V3 p = body_at(th + w, t);
    return (Spot){add(p, mul(body_out(th + w, t), .10f)), 0, 0};
}
static void suit_nomad(void) {
    robe(.8f, -.06f);
    s_hemmed = k_tunic, s_nhem = 4;
    sheets(high_neck, 2, 3, SK_LIGHT2, 1, body_hang);
    sheets(girdle, 2, 2, SK_ACCENT, 1, body_hang);
    sheets(long_skirt, 2, 10, P_WHOLE, -1, long_hang);
    sheets(long_inside, 2, 3, SK_LIGHT1, -1, long_hang);
    sleeves_of(k_linen, 11, 18, P_WHOLE, SK_LIGHT2, .003f, .997f, .505f, .598f);
    sleeves_of(k_bracer, 5, 6, P_WHOLE, SK_DARK, .003f, .997f, .678f, .748f);
    sheets(stole, 1, 14, SK_TRIM, -1, body_hang);
    s_cape_v[0] = .7985f;                                    /* (the mantle's picture, by itself: .92 to .996) */
    sheets(mantle_at, 2, 8, P_WHOLE, -1, mantle_hang);
    sheets(mantle_inside, 2, 2, SK_LIGHT1, -1, mantle_hang);
    jeans_of(.757f, .870f);
    const V3 at = body_at(0, 1.78f), n = body_out(0, 1.78f), c = {.92f, 4.10f, 1.62f}, cn = unit((V3){.35f, .45f, 1}), Y = {0, 1, 0};
    boss(add(at, mul(n, .20f)), n, unit(cross(n, (V3){1, 0, 0})), .34f, .08f, 8, SK_GLASS, SK_METAL, body_hang);
    boss(c, cn, unit(sub(Y, mul(cn, dot(Y, cn)))), .24f, .12f, 5, SK_GLASS, SK_METAL, chest_hang);
}
/* ---- the monk */
static const Cuff k_wide[7] = {{1.45f, .92f, .80f, .92f}, {1.95f, 1.06f, .94f, 1.02f}, {2.45f, 1.04f, 1.06f, 1.06f}, {2.95f, .98f, 1.22f, 1.10f}, {3.40f, .96f, 1.38f, 1.14f}, {3.80f, .97f, 1.52f, 1.18f}, {4.10f, .98f, 1.60f, 1.20f}};
static const Ring k_short_skirt[3] = {{2.06f, 1.66f, 1.72f, -.40f, -.40f, -.40f}, {2.66f, 2.14f, 2.16f, -1.50f, -1.50f, -1.50f}, {2.96f, 2.44f, 2.44f, -3.00f, -3.00f, -3.05f}};     /* (over trousers as wide as his) */
static void short_hang(V3 p, float w[JOINTS]) {              /* these go with the thighs from the belt down */
    const float k = .97f * smooth(.1f, -1.3f, p.y), t = k * .85f * smooth(-.6f, -2.2f, p.y), left = smooth(-.7f, .7f, p.x);
    w[J_HIPS] += 1 - k;
    w[J_THIGH_HALF] += (k - t) * (1 - left), w[J_THIGH_HALF + SIDE] += (k - t) * left;
    w[J_THIGH] += t * (1 - left), w[J_THIGH + SIDE] += t * left;
}
static Spot hat(float a, float b) {                          /* a wide cone of straw, flat on his back */
    const float th = 2 * PI * a, r = 2.45f * b, h = .95f * powf(1 - b, 1.15f) + .05f * sinf(th * 16) * b * .3f;
    return (Spot){{cosf(th) * r, 2.75f + sinf(th) * r, -1.62f - h - .10f * b * sinf(th)}, a, .757f + .235f * b};
}
static Spot hat_under(float a, float b) { Spot s = hat(a, b); s.p.z += .07f; s.u = s.v = 0; return s; }
static void suit_monk(void) {
    robe(.8f, -.08f);
    s_hemmed = k_short_skirt, s_nhem = 3;
    sheets(girdle, 2, 2, SK_ACCENT, 1, body_hang);
    sheets(long_skirt, 2, 8, P_WHOLE, -1, short_hang);
    sheets(long_inside, 2, 3, SK_LIGHT1, -1, short_hang);
    sleeves_of(k_wide, 7, 10, P_WHOLE, SK_LIGHT1, .003f, .997f, .505f, .598f);
    sheets(hat, 2, 6, P_WHOLE, -1, chest_hang);
    sheets(hat_under, 2, 3, SK_TRIM, 1, chest_hang);
    for (int i = 0; i < 17; i++) {                           /* his beads: down to the chest */
        const float th = ((float)i / 16 - .5f) * 3.9f, low = .5f + .5f * cosf(th * PI / 1.95f), t = 11.2f - 4.1f * powf(low, .8f);
        const V3 n = body_out(th * (1 - .55f * low), t), p = add(body_at(th * (1 - .55f * low), t), mul(n, .06f));
        boss(p, n, unit(sub((V3){0, 1, 0}, mul(n, n.y))), i == 8 ? .25f : .165f, .15f, 6, i == 8 ? SK_GLASS : SK_METAL, i == 8 ? SK_GLASS : SK_METAL, body_hang);
    }
}