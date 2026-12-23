/* The desert fox (suit.h includes it), Trunks' second whole suit: a hood with a fox's ears that he wears up, a short poncho
   that comes to a point, a sand tunic, a sash with loose ends and a brush of a tail. A Super Saiyan's hair needs more room:
   his hood is another one, open further up, the hair out of it (s_big). The hood is in the head's own space, unscaled. */
static int s_big;
static float s_hood_v[2], s_tail_v[2], s_poncho_v[2];
static float hood_rim(float th) {                           /* how far ahead its edge is; th from the top */
    const float c = cosf(th), s = sinf(th);
    return s_big ? (c > 0 ? .55f - 1.15f * c * c : .55f + .25f * c * c) : (c > 0 ? .62f + .50f * c * c : .62f + .22f * c * c) - .06f * s * s;
}
static V3 cowl(float th, float b, float more) {             /* b from the edge to behind */
    const float c = cosf(th), s = sinf(th), rim = hood_rim(th), end = s_big ? -2.62f : -1.98f, q = b * PI / 2;
    const float z = rim + (end - rim) * sinf(q), k = b >= 1 ? 0 : powf(cosf(q), .62f), fold = .035f * sinf(5 * th + 6 * b) * sinf(PI * b);
    const float wide = (s_big ? 2.36f : 1.76f) - (c < 0 ? .38f * c * c : 0), up = s_big ? 2.72f : 2.08f, down = 1.62f, mid = s_big ? .98f : .95f;
    const float back = .22f * b * b;
    return (V3){s * (wide * k + fold + more), mid + c * ((c > 0 ? up : down) * k + fold + more) - back, z - more * sinf(q)};
}
static Spot hood_up(float a, float b) { return (Spot){cowl(2 * PI * (a - .5f), b, 0), a, s_hood_v[0] + (s_hood_v[1] - s_hood_v[0]) * b}; }
static Spot hood_lining(float a, float b) { return (Spot){cowl(2 * PI * (a - .5f), b * .97f, -.055f), 0, 0}; }
static Spot hood_edge(float a, float b) {                   /* a roll of pale fur */
    const float th = 2 * PI * (a - .5f), g = 2 * PI * b, r = .135f + .025f * sinf(19 * th + 2 * g);
    V3 p = cowl(th, .02f, cosf(g) * r);
    p.z += sinf(g) * r;
    return (Spot){p, 0, 0};
}
static float s_ear;                                         /* 1 his left, -1 his right */
static V3 ear_at(float a, float b, float in) {
    const float x = a * 2 - 1, w = .62f * powf(1 - b, .70f) * (1 + .35f * b), tall = s_big ? 1.75f : 1.65f, dish = .40f * (1 - x * x) * (1 - .8f * b);
    const V3 foot = s_big ? (V3){1.24f, 3.02f, -1.00f} : (V3){1.00f, 2.50f, -.30f};
    const float px = x * w * (1 - in * .28f), py = tall * b * (1 - in * .10f) + in * .10f;
    /* it leans out and turns a little to the side */
    const float lean = .34f, X = px * cosf(lean) + py * sinf(lean), Y = py * cosf(lean) - px * sinf(lean) - .22f * (1 - b);
    return (V3){s_ear * (foot.x + X), foot.y + Y, foot.z - dish * (1 - .55f * in) + .10f * in - .22f * b - .20f * x};
}
static Spot ear_out(float a, float b) { return (Spot){ear_at(a, b * .985f, 0), 0, 0}; }
static Spot ear_in(float a, float b) { return (Spot){ear_at(a, b * .93f, 1), 0, 0}; }
static Spot ear_side(float a, float b) {                    /* its edge, all around */
    const float q = a < .5f ? a * 2 : 2 - a * 2, x = a < .5f ? 0 : 1;
    const V3 o = ear_at(x, q * .985f, 0), i = ear_at(x, q * .93f, 1);
    return (Spot){add(o, mul(sub(i, o), b)), 0, 0};
}
static void hood_of(int big) {
    s_big = big, s_bone = HEAD;
    sheets(hood_up, 2, 14, P_WHOLE, 1, NULL);
    sheets(hood_lining, 2, 8, SK_LIGHT1, -1, NULL);
    sheets(hood_edge, 2, 6, SK_LIGHT2, 1, NULL);
    for (int d = -1; d <= 1; d += 2) {
        s_ear = (float)d;
        sheets(ear_out, 1, 5, SK_MAIN, (float)-d, NULL);
        sheets(ear_in, 1, 4, SK_LIGHT2, (float)d, NULL);
        sheets(ear_side, 1, 1, SK_DARK, (float)d, NULL);
    }
}
/* ---- the poncho */
static const Ring k_poncho[6] = {
    {.92f, 1.24f, .92f, 5.16f, 4.72f, 5.14f}, {1.62f, 1.66f, 1.40f, 5.08f, 4.24f, 4.70f}, {2.34f, 1.92f, 1.70f, 4.92f, 3.60f, 4.05f}, {2.84f, 2.04f, 1.88f, 4.46f, 2.92f, 3.40f}, {3.04f, 2.10f, 1.98f, 3.90f, 2.20f, 2.75f}, {3.10f, 2.12f, 2.04f, 3.42f, 1.45f, 2.15f}};
static Spot poncho_at(float a, float b) {
    const float th = 2 * PI * (a - .5f);
    Spot s = ringed(k_poncho, 6, th, b * 5);
    const float f = (.02f + .07f * b) * sinf(8 * th + 1.2f * b) + .03f * b * sinf(15 * th);
    s.p.x += sinf(th) * f, s.p.z += cosf(th) * f;
    s.u = a, s.v = s_poncho_v[0] + (s_poncho_v[1] - s_poncho_v[0]) * b;
    return s;
}
static Spot poncho_inside(float a, float b) { Spot s = poncho_at(a, 1 - .35f * b); s.p.x *= .97f, s.p.z *= .96f, s.p.y -= .02f; s.u = s.v = 0; return s; }
static Spot scarf(float a, float b) {                       /* where the hood ends: a soft roll over the poncho's neck */
    const float th = 2 * PI * (a - .5f), g = 2 * PI * b, c = cosf(th), s = sinf(th), r = .25f + .035f * sinf(5 * th + 2 * g);
    return (Spot){{s * (1.06f + cosf(g) * r), 5.16f * s * s + (c > 0 ? 4.80f : 5.12f) * c * c + sinf(g) * r, c * ((c > 0 ? 1.26f : 1.02f) + cosf(g) * r)}, 0, 0};
}
/* ---- the sash's loose ends, on his left hip */
static float s_end;
static Spot sash_end(float a, float b) {
    const float x = (a - .5f) * (.44f + .20f * b), y = 1.25f - (s_end > 0 ? 3.9f : 3.0f) * b + (b > .9f ? (b - .9f) * 3 * (a - .5f) : 0), th = .92f + s_end * .19f;
    const float r = 1.86f + .62f * smooth(0, .8f, b) + .07f * sinf(b * 9 + s_end);
    return (Spot){{sinf(th) * r * 1.03f + cosf(th) * x, y, cosf(th) * r - sinf(th) * x}, 0, 0};
}
static Spot sash_back(float a, float b) { Spot s = sash_end(a, b); s.p.x -= .04f, s.p.z -= .04f; return s; }
/* ---- the tail */
static Spot tail_at(float a, float b) {
    const float g = 2 * PI * a, q = b * 1.0f, fat = b < .62f ? .17f + .50f * smooth(0, .62f, q) : .67f * powf((1 - q) / .38f, .62f), tuft = 1 + .07f * sinf(7 * g + 5 * b) * (b > .15f);
    const float down = 1.35f - 5.6f * q + 1.5f * q * q * q, out = -1.62f - 1.75f * sinf(q * 2.1f) - .35f * q * q, r = fat * tuft;
    return (Spot){{sinf(g) * r + .35f * sinf(q * 2.6f), down + cosf(g) * r * .62f, out - cosf(g) * r * .80f}, a, s_tail_v[0] + (s_tail_v[1] - s_tail_v[0]) * b};
}
static void tail_hang(V3 p, float w[JOINTS]) { const float l = .16f * smooth(0, -3.5f, p.y); w[J_HIPS] = 1 - 2 * l; w[J_THIGH_HALF] = w[J_THIGH_HALF + SIDE] = l; }
static void suit_fox_as(int big) {
    s_hem = .75f, s_open = 0, s_ease = -.07f, s_neck = 0;
    s_body_v[0] = .252f, s_body_v[1] = .50f, s_skirt_v[0] = .605f, s_skirt_v[1] = .672f;
    s_hood_v[0] = .757f, s_hood_v[1] = .840f, s_tail_v[0] = .846f, s_tail_v[1] = .888f, s_poncho_v[0] = .894f, s_poncho_v[1] = .994f;
    sheets(shirt_body, 2, 20, P_WHOLE, 1, body_hang);
    sheets(girdle, 2, 3, SK_TRIM, 1, body_hang);
    sheets(skirt_at, 2, 8, P_WHOLE, -1, skirt_hang);
    sheets(skirt_inside, 2, 2, SK_DARK, -1, skirt_hang);
    for (int i = -1; i <= 1; i += 2) {
        s_end = (float)i;
        sheets(sash_end, 1, 8, SK_TRIM, -1, skirt_hang);
        sheets(sash_back, 1, 8, SK_TRIM, 1, skirt_hang);
    }
    sleeves_of(k_linen, 11, 18, P_WHOLE, SK_LIGHT2, .003f, .997f, .505f, .598f);
    sleeves_of(k_bracer, 5, 6, P_WHOLE, SK_DARK, .003f, .997f, .678f, .748f);
    sheets(poncho_at, 2, 10, P_WHOLE, -1, mantle_hang);
    sheets(poncho_inside, 2, 3, SK_LIGHT1, -1, mantle_hang);
    sheets(scarf, 2, 6, SK_MAIN, 1, chest_hang);
    sheets(tail_at, 1, 14, P_WHOLE, -1, tail_hang);
    for (int d = -1; d <= 1; d += 2) {
        s_way = (float)d;
        sheets(boot_cuff, 1, 4, SK_LIGHT2, (float)-d, jeans_hang);
    }
    const V3 Y = {0, 1, 0}, n = unit((V3){.62f, .10f, .78f}), at = {1.50f, 1.42f, 1.36f}, c = {0, 4.30f, 1.78f}, cn = unit((V3){0, .45f, 1});
    boss(at, n, unit(sub(Y, mul(n, dot(Y, n)))), .30f, .12f, 6, SK_METAL, SK_METAL, body_hang);      /* the sash's ring */
    boss(c, cn, unit(sub(Y, mul(cn, dot(Y, cn)))), .21f, .12f, 5, SK_GLASS, SK_METAL, chest_hang);
    hood_of(big);
}
static void suit_ranger(void) { suit_fox_as(0); }
static void suit_ranger_super(void) { suit_fox_as(1); }