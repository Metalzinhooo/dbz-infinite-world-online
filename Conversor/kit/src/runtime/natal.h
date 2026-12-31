/* Christmas (suit.h includes it, after basalt.h): whole clothes of their own, cut as those of garment.h and fitted to each
   fighter (skins3d.c: sewn), with nothing of the game's own clothes under them (natal_mesh.h). A coat or a tunic, sleeves,
   trousers, boots, all with fur; then what each is: Santa, an elf, a reindeer, a soldier of wood, a king, a snowman, a tree...
   k his form: with every one the night has more lights. */

static float fr1(float v) { return v - floorf(v); }
/* ---- fur: a tube along a line; the line tells its place and which way is out */
typedef struct { V3 o, u; } Rail;
static Rail (*s_rail)(float a);
static float s_fat, s_tufts, s_rail_way;
static Spot fur_at(float a, float b) {
    const float e = .006f, g = 2 * PI * b, a0 = a;
    const Rail r = s_rail(a);
    const V3 t = unit(sub(s_rail(a0 + e).o, s_rail(a0 - e).o)), u = unit(sub(r.u, mul(t, dot(r.u, t)))), v = cross(u, t);
    const float f = s_fat * (1 + .13f * sinf(2 * PI * a * s_tufts + 2 * sinf(g)) + .07f * sinf(2 * PI * a * s_tufts * 2 + 3 * g));
    return (Spot){add(r.o, add(mul(u, cosf(g) * f), mul(v, sinf(g) * f))), a, b};
}
static void fur(Rail (*line)(float), int n, float fat, float tufts, int color, Hang hang) {
    s_rail = line, s_fat = fat, s_tufts = tufts;
    sheets(fur_at, n, 5, color, 1, hang);
}

/* ---- the body, its skirt, the trousers */
static float s_bottom, s_zig;                               /* where the coat begins, in rings; how deep its hem is cut in points */
static void bodice(float hem, float ease, int color) {
    s_hem = s_bottom = hem, s_open = 0, s_ease = ease, s_neck = 0, s_body_v[0] = 0, s_body_v[1] = 1;
    sheets(shirt_body, 2, 14, color, 1, body_hang);
    sheets(shirt_inside, 2, 1, SK_DARK, -1, body_hang);
    sheets(neck_inside, 2, 2, SK_DARK, 1, body_hang);
}
static float points(float a, float n) { return fabsf(2 * fr1(a * n) - 1); }
static Spot slim_skirt(float a, float b) { Spot s = long_skirt(a, b); const float k = 1 - (1 - s_slim) * (.80f - .20f * b); s.p.x *= k, s.p.z *= 1 - (1 - s_slim) * (.50f - .05f * b); return s; }
static Spot n_skirt(float a, float b) { return slim_skirt(a, b * (1 - s_zig * points(a, 9))); }
static Spot n_lining(float a, float b) { Spot s = slim_skirt(a, (1 - .8f * b) * (1 - s_zig * points(a, 9))); s.p.x *= .93f, s.p.z *= .92f; return s; }
static const Ring k_coat[5] = {{1.98f, 1.56f, 1.66f, -.35f, -.35f, -.35f}, {2.22f, 1.74f, 1.86f, -1.35f, -1.40f, -1.45f}, {2.44f, 1.94f, 2.08f, -2.30f, -2.45f, -2.55f}, {2.62f, 2.10f, 2.26f, -3.20f, -3.40f, -3.55f}, {2.76f, 2.22f, 2.40f, -4.00f, -4.25f, -4.45f}};
static const Ring k_brief[3] = {{1.98f, 1.56f, 1.66f, -.35f, -.35f, -.35f}, {2.26f, 1.78f, 1.90f, -1.30f, -1.35f, -1.35f}, {2.52f, 2.02f, 2.14f, -2.30f, -2.40f, -2.45f}};
static const Ring k_gown[6] = {{1.98f, 1.56f, 1.66f, -.35f, -.35f, -.35f}, {2.24f, 1.76f, 1.88f, -1.50f, -1.50f, -1.50f}, {2.50f, 1.98f, 2.12f, -3.00f, -3.00f, -3.05f}, {2.76f, 2.18f, 2.36f, -4.60f, -4.60f, -4.70f}, {3.00f, 2.36f, 2.58f, -6.20f, -6.10f, -6.30f}, {3.20f, 2.50f, 2.78f, -7.70f, -7.40f, -7.90f}};
static const Ring k_bell[4] = {{1.98f, 1.56f, 1.66f, -.35f, -.35f, -.35f}, {2.50f, 2.02f, 2.12f, -1.15f, -1.20f, -1.20f}, {2.96f, 2.46f, 2.54f, -2.10f, -2.15f, -2.20f}, {3.26f, 2.76f, 2.84f, -3.00f, -3.05f, -3.10f}};      /* (a girl's: wide) */
static void skirt_of(const Ring *r, int n, float zig, int color, int inside, Hang hang) {
    s_hemmed = r, s_nhem = n, s_zig = zig, s_skirt_v[0] = 0, s_skirt_v[1] = 1;
    sheets(n_skirt, 2, 4 + 2 * (n > 3), color, -1, hang);
    sheets(n_lining, 2, 2 + 2 * (n > 3), inside, -1, hang);
}
static Spot n_band(float a, float b) { Spot s = slim_skirt(a, .66f + .24f * b); s.p.x *= 1.018f, s.p.z *= 1.018f, s.u = fr1(a * 4), s.v = b; return s; }      /* (a border woven above the hem) */
static Rail hem_line(float a) { const float th = 2 * PI * (a - .5f); return (Rail){slim_skirt(a, 1).p, {sinf(th), 0, cosf(th)}}; }
static Rail waist_line(float a) { const float th = 2 * PI * (a - .5f); return (Rail){body_at(th, s_bottom + .1f), body_out(th, s_bottom + .1f)}; }
static Rail neck_line(float a) { const float th = 2 * PI * (a - .5f); return (Rail){add(body_at(th, RINGS - 1.3f), mul(body_out(th, RINGS - 1.3f), .05f)), body_out(th, RINGS - 1.3f)}; }
static Rail front_line(float a) { const float t = RINGS - 1.4f - (RINGS - 1.6f - s_bottom) * a; return (Rail){body_at(0, t), body_out(0, t)}; }
static Rail skirt_line(float a) { return (Rail){slim_skirt(.5f, a).p, {0, .15f, 1}}; }
static void front_fur(float fat, int down) { fur(front_line, 1, fat, 9, SK_SILVER, body_hang); if (down) fur(skirt_line, 1, fat, 5, SK_SILVER, long_hang); }
static Spot n_belt(float a, float b) {
    const float th = 2 * PI * (a - .5f), t = s_bottom + .62f + .95f * b, e = .17f + .05f * sinf(PI * b) + .05f * (cosf(th) < 0);
    return (Spot){add(body_at(th, t), mul(body_out(th, t), e)), a, b};
}
static void belted(int color, int buckle) {
    sheets(n_belt, 2, 3, color, 1, body_hang);
    const V3 n = body_out(0, s_bottom + 1.1f), o = add(body_at(0, s_bottom + 1.1f), mul(n, .26f)), up = unit(sub((V3){0, 1, 0}, mul(n, n.y)));
    if (buckle) boss(o, n, up, .62f, .10f, 4, SK_TRIM, SK_TRIM, body_hang), boss(add(o, mul(n, .11f)), n, up, .36f, .03f, 4, SK_DARK, SK_DARK, body_hang), boss(add(o, mul(n, .16f)), unit(add(n, (V3){0, 0, 0})), up, .13f, .04f, 4, SK_TRIM, SK_TRIM, body_hang);
}
static void studs(int n, int color) { for (int i = 0; i < n; i++) { const float t = s_bottom + 2.2f + 7.6f * (float)i / (float)(n > 1 ? n - 1 : 1); const V3 o = body_out(0, t); boss(add(body_at(0, t), mul(o, .06f)), o, unit(sub((V3){0, 1, 0}, mul(o, o.y))), .20f, .12f, 8, color, color, body_hang); } }
/* a soldier's braid across his chest */
static float s_braid;
static Spot braid_at(float a, float b) {
    const float s = a * 2 - 1, th = s * (.62f + .02f * s_braid), t = s_braid + .55f * fabsf(s) + (b - .5f) * .34f;
    return (Spot){add(body_at(th, t), mul(body_out(th, t), .07f)), a, b};
}
static void braids(int n, int color) {
    for (int i = 0; i < n; i++) {
        s_braid = s_bottom + 2.2f + 1.75f * (float)i;
        sheets(braid_at, 1, 1, color, 1, body_hang);
        for (int s = -1; s <= 1; s++) { const float th = (float)s * (.62f + .02f * s_braid), t = s_braid + .55f * fabsf((float)s); const V3 n_ = body_out(th, t); boss(add(body_at(th, t), mul(n_, .09f)), n_, unit(sub((V3){0, 1, 0}, mul(n_, n_.y))), .19f, .11f, 8, SK_TRIM, SK_TRIM, body_hang); }
    }
}
static Rail cuff_line(float a) {
    const float g = 2 * PI * a, c = cosf(g), s = sinf(g);
    return (Rail){{s_rail_way * 5.85f, 3.92f + c * .84f * s_slim, s * .86f * s_slim}, {0, c, s}};
}
static Spot n_glove(float a, float b) {                     /* the sleeve's own end, inside the fur */
    const float g = 2 * PI * a, r = (.80f - .20f * b) * (s_slim < 1 ? s_slim + .02f : 1);
    return (Spot){{s_rail_way * (5.82f + .70f * b), 3.92f + cosf(g) * r, sinf(g) * r}, a, b};
}
static const Cuff k_warm[12] = {
    {1.15f, .72f, 1.02f, .95f}, {1.80f, 1.00f, 1.06f, 1.08f}, {2.50f, 1.06f, .98f, 1.08f}, {3.10f, .96f, .94f, 1.02f}, {3.70f, .88f, .92f, .97f}, {4.30f, .84f, .92f, .93f}, {4.80f, .84f, .88f, .90f}, {5.30f, .80f, .87f, .87f}, {5.70f, .80f, .86f, .86f}, {5.85f, .79f, .85f, .85f}, {5.95f, .76f, .80f, .80f}, {6.00f, .70f, .72f, .72f}};
static void armed(int color, int cuff) {
    Cuff c[12];
    for (int i = 0; i < 12; i++) { const float k = 1 - (1 - s_slim) * smooth(1.6f, 3.4f, k_warm[i].out); c[i] = k_warm[i], c[i].up *= k, c[i].down *= k, c[i].wide *= k; }      /* (the shoulder stays) */
    sleeves_of(c, 12, 14, color, SK_DARK, 0, 1, 0, 1);
    for (int d = -1; d <= 1; d += 2) {
        s_rail_way = (float)d;
        if (cuff) fur(cuff_line, 1, .27f, 7, cuff, sleeve_hang);
        sheets(n_glove, 1, 2, SK_DARK, (float)d, sleeve_hang);
    }
}
static int s_gowned;                                          /* under a gown: thin legs, for it to fall over them */
static float s_leg_v[2] = {0, 1};                           /* what part of the leg is made */
static Spot n_leg(float a, float b) {
    b = s_leg_v[0] + (s_leg_v[1] - s_leg_v[0]) * b;
    if (s_gowned) b = .06f + .94f * b;
    Spot s = jeans_at(a, b * .65f);
    if (s_gowned) {
        const V3 c = mul(add(add(jeans_at(0, b * .65f).p, jeans_at(.25f, b * .65f).p), add(jeans_at(.5f, b * .65f).p, jeans_at(.75f, b * .65f).p)), .25f);
        const float k = .66f + .30f * smooth(.60f, .85f, b);
        s.p.x = c.x + (s.p.x - c.x) * k, s.p.z = c.z + (s.p.z - c.z) * k;
    }
    if (s_slim < 1 && !s_gowned) {
        const V3 c = mul(add(add(jeans_at(0, b * .65f).p, jeans_at(.25f, b * .65f).p), add(jeans_at(.5f, b * .65f).p, jeans_at(.75f, b * .65f).p)), .25f);
        const float k = 1 - (1 - s_slim) * .75f * smooth(.28f, .55f, b);
        s.p.x = c.x + (s.p.x - c.x) * k, s.p.z = c.z + (s.p.z - c.z) * k;
    }
    s.p.x += s_way * .07f * sinf(2 * PI * a) * (b > .28f); s.p.z += .09f * cosf(2 * PI * a); const float u = s.u; s.u = a, s.v = u; return s; }
static void trousers(int color) {
    s_jeans_v[0] = 0, s_jeans_v[1] = 1;
    for (int d = -1; d <= 1; d += 2) s_way = (float)d, sheets(n_leg, 1, 14 - 6 * (s_leg_v[1] - s_leg_v[0] < .9f), color, (float)-d, jeans_hang);
}
/* boots: the shaft goes with the shin, the foot with the ankle */
#define BOOT (1 - .85f * (1 - s_slim))
static Spot n_shaft(float a, float b) { const float g = 2 * PI * a, r = (1.00f - .10f * sinf(PI * b) + .19f * b) * BOOT; return (Spot){{sinf(g) * r * .94f, -.35f + 3.35f * b, cosf(g) * r * 1.04f - .02f}, a, 1 - b}; }
static Rail shaft_line(float a) { const float g = 2 * PI * a; return (Rail){{sinf(g) * 1.12f * BOOT, 3.0f, cosf(g) * 1.22f * BOOT - .02f}, {sinf(g), 0, cosf(g)}}; }
static Spot n_foot(float a, float b) {
    const float g = 2 * PI * a, c = cosf(g), s = sinf(g), w = .98f * powf(fabsf(sinf(PI * b)), .45f), z = -1.18f + 3.55f * b;
    const float top = .10f + .50f * hump(b, .30f, .25f) - .62f * smooth(.42f, 1, b), y = s > 0 ? -.62f + spow(s, .8f) * (top + .62f) * (w > .3f ? 1 : w / .3f) : -.62f + spow(s, .35f) * .58f * (b > .97f || b < .03f ? .5f : 1);
    const float shut = b > .86f ? sqrtf(fabsf(1 - (b - .86f) * (b - .86f) / .0196f)) : b < .12f ? sqrtf(fabsf(1 - (.12f - b) * (.12f - b) / .0144f)) : 1;
    return (Spot){{spow(c, .75f) * w * BOOT, -.36f + (y + .36f) * shut, z}, a, b};
}
static Rail sole_line(float a) { const float g = 2 * PI * a, z = -cosf(g), w = .98f; return (Rail){{sinf(g) * w * BOOT * (z > 0 ? 1 : .92f), -1.12f, .58f + z * 1.74f}, {sinf(g), 0, z}}; }
static void boots_of(int color, int fluff, int curl) {
    for (int d = -1; d <= 1; d += 2) {
        side_(J_SHIN, d);
        sheets(n_shaft, 1, 5, color, 1, NULL);
        if (fluff) fur(shaft_line, 1, .30f, 8, fluff, NULL);
        side_(J_ANKLE, d);
        sheets(n_foot, 1, 9, color, 1, NULL);
        s_shape.y = .60f, ball((V3){0, -.53f, -.18f}, UP, .97f * BOOT, 0, PI, 6, color, 0), s_shape.y = 1;       /* (his heel) */
        s_rail = sole_line, s_fat = .11f, s_tufts = 0;
        sheets(fur_at, 1, 4, curl ? SK_TRIM : SK_METAL, 1, NULL);
        if (curl) horn((V3){0, -.75f, 2.0f}, (V3){0, .15f, 1}, UP, 1.9f, 2.5f, .42f, .36f, 7, color), ball((V3){0, .25f, 2.35f}, UP, .24f, 0, PI, 4, SK_TRIM, 0);
    }
}
/* a short cape on his shoulders, fur along it */
static Rail mantle_line(float a) { const float th = 2 * PI * (a - .5f); return (Rail){mantle_at(a, 1).p, {sinf(th), -.3f, cosf(th)}}; }
static void capelet(int color, int edge) {
    s_cape_v[0] = -1.63f, s_cape_v[1] = 1;
    sheets(mantle_at, 2, 5, color, -1, mantle_hang);
    sheets(mantle_inside, 2, 1, SK_DARK, -1, mantle_hang);
    if (edge) fur(mantle_line, 2, .24f, 12, edge, mantle_hang);
}
/* an elf's collar, cut in points, a bell on each */
static Spot jag_at(float a, float b) { return mantle_at(a, b * (.98f - .42f * points(a, 9))); }
static Spot jag_in(float a, float b) { Spot s = jag_at(a, 1 - .5f * b); s.p.x *= .97f, s.p.z *= .96f, s.p.y -= .02f; return s; }
static void jagged(int color, int bells) {
    s_cape_v[0] = -1.63f, s_cape_v[1] = 1;
    sheets(jag_at, 2, 5, color, -1, mantle_hang);
    sheets(jag_in, 2, 1, SK_DARK, -1, mantle_hang);
    for (int i = 0; bells && i < 9; i++) { const float a = ((float)i + .5f) / 9; const V3 o = jag_at(a, 1).p, n = unit((V3){sinf(2 * PI * (a - .5f)), -.4f, cosf(2 * PI * (a - .5f))}); boss(add(o, mul(n, .02f)), n, unit(sub((V3){0, 1, 0}, mul(n, n.y))), .19f, .22f, 8, bells, bells, mantle_hang); }
}
static void bigcape(int color, int inside) {
    s_cape_v[0] = 0, s_cape_v[1] = 1;
    sheets(cape_at, 2, 9, color, 1, cape_hang);
    sheets(cape_inside, 2, 9, inside, -1, cape_hang);
}
static Rail cape_line(float a) { const Spot s = cape_at(a, 1); return (Rail){s.p, {s.p.x * .3f, -.2f, -1}}; }

/* ---- the head. hat: what is worn there, for the hair to go in (1), or be held by, as by a crown (2) */
static float s_hat_up;                                      /* (one whose head goes higher) */
static int s_hat, s_form;
static void scalp(void) {                                   /* the hair behind, under a hat, of who has too little of his own there */
    static const uint8_t k_has[DEMONS] = {[0] = 1, [1] = 1, [6] = 1, [7] = 1, [8] = 1, [14] = 1, [16] = 1, [18] = 1, [22] = 1, [25] = 1, [27] = 1, [34] = 1, [35] = 1, [39] = 1};
    if (!k_has[s_who]) return;
    s_bone = SKULL;
    ball((V3){0, .85f, -.22f}, unit((V3){0, -.12f, -1}), 1.17f, 0, 1.50f, 6, SK_GLASS, 0);
    for (int i = 0; i < 9; i++) { const float a = -1.35f + 2.7f * (float)i / 8, up = i & 1 ? .15f : 0; horn((V3){sinf(a) * .98f, .42f + up, -.22f - cosf(a) * .92f}, (V3){sinf(a) * .75f, -.75f, -cosf(a) * .75f}, DOWN, (i & 1 ? .85f : 1.15f) - .2f * fabsf(a), .5f, .36f, .24f, 3, SK_GLASS); }
    for (int d = -1; d <= 1; d += 2) for (int i = 0; i < 3; i++) horn(vx(d, 1.04f + .04f * (float)(i & 1), 1.34f, .62f - .34f * (float)i), vx(d, .22f, -1, -.10f - .12f * (float)i), vx(d, .3f, 0, -1), .72f + .22f * (float)i, .4f, .20f, .13f, 3, SK_GLASS);      /* (before and over his ears) */
}
static uint8_t s_hats[DEMONS][6];
static void whiskers(float l) {          /* a beard as white as the fur */
    s_bone = SKULL;
    for (int i = 0; i < 5; i++) { const float a = -.8f + .4f * (float)i; frond((V3){sinf(a) * .95f, -.10f, cosf(a) * 1.42f}, (V3){sinf(a) * .35f, -1, .75f}, BACK, l * (1 - .28f * fabsf(a)), .28f, .5f, SK_SILVER); }
}
/* his hair with a hat on: what stood up over the brim comes out under it, combed down and back, as long as it was; the face stays free */
static V3 in_hat(int hat, V3 p) {
    const V3 c = {0, .95f, -.10f}, e = sub(p, c);
    if (hat == 3) { const float far = sqrtf(dot(e, e)); return far > 1.05f ? add(c, mul(e, 1.05f / far)) : p; }     /* (a closed helm: none of it out) */
    if (hat == 5 && ((p.y < .25f && fabsf(p.x) > .66f) || (p.y < .05f && fabsf(p.x) > .50f) || p.y < -.60f)) return (V3){p.x * .3f, .1f, -.3f};      /* (serpents for hair: no lock of hers down her cheeks) */
    if (hat == 9) return p.y < 1.5f && fabsf(p.x) > 2.10f ? (V3){p.x < 0 ? -2.2f : 2.2f, -2.2f, -.1f} : p;      /* (Frieza: his shoulders' domes go under the robe) */
    if (hat == 6) return p.y > 2.28f || (p.y > 1.15f && fabsf(p.x) > 1.20f) ? (V3){p.x < 0 ? -.9f : .9f, 1.2f, .3f} : p;      /* (her own helm, without its aerials) */
    if (hat >= 4) { const float far = sqrtf(dot(e, e)), up = smooth(.80f, 1.20f, p.y), back = hat == 5 ? smooth(.80f, .50f, p.z) : smooth(.20f, -.20f, p.z), side = smooth(1.12f, 1.45f, fabsf(p.x)), w0 = up > back ? up : back, w = w0 > side ? w0 : side; return far > 1.05f ? add(c, mul(e, 1 + (1.05f / far - 1) * w)) : p; }      /* (one open ahead: his face is left as it is) */
    if (hat == 1) {
        const float flat = sqrtf(e.x * e.x + e.z * e.z), far = sqrtf(dot(e, e));
        if (p.y <= 1.22f) return p;
        const float over = far > 1.22f ? far - 1.22f : 0, ax = flat > .05f ? e.x / flat : (e.x < 0 ? -.7f : .7f), az = flat > .05f ? e.z / flat : -.7f;
        if (over <= 0) { const float r = flat > 1.12f ? 1.12f : flat; return (V3){ax * r, 1.22f + .12f * smooth(1.22f, 2.1f, p.y), az * r - .10f}; }
        float x = ax, z = az - .55f * smooth(.15f, .9f, over);      /* (combed back) */
        const float l = sqrtf(x * x + z * z), ahead = smooth(.35f, .85f, z / (l > .01f ? l : 1));
        x /= l > .01f ? l : 1, z /= l > .01f ? l : 1;
        const float out = over * (1 - .72f * ahead), r = 1.12f + .62f * out;
        const float y = 1.22f - .16f * out - (1 - ahead) * (.16f + .42f * (over < 1 ? over : 1));
        return (V3){x * r, y, z * r - .10f};
    }
    const float r = sqrtf(p.x * p.x + (p.z + .1f) * (p.z + .1f)), most = 1.16f + fabsf(p.y - 1.56f) * 2.2f;      /* (a crown only holds it at its band) */
    if (r > most) { const float k = (most + .75f * (r - most)) / r; p.x *= k, p.z = (p.z + .1f) * k - .1f; }
    return p;
}
/* the same for hair that is a model of its own, round and wide (Hercule's): the hat pressed down on it, what is under the brim as wide as ever */
static V3 round_in_hat(V3 p) {
    const float up = smooth(1.05f, 1.40f, p.y), r = sqrtf(p.x * p.x + (p.z + .1f) * (p.z + .1f)), k = r > 1.12f ? 1 + (1.12f / r - 1) * up : 1;
    return (V3){p.x * k, p.y > 1.30f ? 1.30f + .08f * (p.y - 1.30f) : p.y, (p.z + .1f) * k - .1f};
}
static struct { V3 o, v, to; float h, t, r; } s_cone;
static Spot cone_at(float a, float b) {
    const float g = 2 * PI * a, q = s_cone.t * b, r = s_cone.r * powf(1 - b, .80f) + .13f;
    const V3 c = bough(s_cone.o, s_cone.v, s_cone.to, s_cone.h, s_cone.t, b < .001f ? .001f : b), T = add(mul(s_cone.v, cosf(q)), mul(s_cone.to, sinf(q)));
    const V3 e1 = sub(mul(s_cone.to, cosf(q)), mul(s_cone.v, sinf(q))), e2 = cross(T, e1);
    const float fold = 1 + .05f * sinf(3 * g + 9 * b) * sinf(PI * b);
    return (Spot){add(c, mul(add(mul(e1, cosf(g)), mul(e2, sinf(g))), r * fold)), a, 1 - b};
}
static Rail brim_line(float a) { const float g = 2 * PI * a; return (Rail){{sinf(g) * 1.30f, 1.42f + .10f * cosf(g), cosf(g) * 1.38f - .10f}, {sinf(g), .1f, cosf(g)}}; }
static void cap_of(V3 v, V3 to, float h, float t, int color, int brim, int tip) {
    scalp();
    s_bone = SKULL, s_hat = 1;
    s_cone.o = (V3){0, 1.40f, -.10f}, s_cone.v = unit(v), s_cone.to = unit(sub(to, mul(s_cone.v, dot(to, s_cone.v)))), s_cone.h = h, s_cone.t = t, s_cone.r = 1.20f;
    sheets(cone_at, 1, 9, color, 1, NULL);
    if (brim) fur(brim_line, 1, .34f, 11, brim, NULL);
    const V3 e = bough(s_cone.o, s_cone.v, s_cone.to, h, t, 1);
    if (tip) ball(e, UP, .46f, 0, PI, 6, tip, 0);
}
static void santa(int color, int side) { cap_of((V3){(float)side * .16f, 1, -.12f}, (V3){(float)side, -.15f, -.55f}, 4.0f, 2.3f, color, SK_SILVER, SK_SILVER); }
static void elf(int color, float l) { cap_of((V3){0, 1, .05f}, (V3){.25f, 0, -1}, l, 1.75f, color, SK_ACCENT, SK_TRIM); }
static void deer(float h, int tines, int nose, int band_) {  /* antlers and ears on a band; a red nose */
    s_bone = SKULL;
    if (band_) ring((V3){0, 1.36f, -.04f}, UP, 0, .24f, 1.26f, .16f, band_);
    antlers(h, tines, P_HORN);
    s_bone = SKULL;
    BOTH frond(vx(d, 1.02f, 1.35f, -.15f), vx(d, 1, .35f, -.1f), AHEAD, 1.35f, .34f, .3f, SK_METAL);
    if (nose) ball((V3){0, .62f, 1.42f}, AHEAD, .27f, 0, PI, 5, SK_LIGHT1, 0);
}
static void star5(V3 o, V3 ax, float r, int color) {         /* a star of five points, both its faces */
    ax = unit(ax);
    const V3 u = unit(cross(fabsf(ax.y) > .9f ? AHEAD : UP, ax)), v = cross(ax, u);
    for (int i = 0; i < 5; i++) { const float a = 2 * PI * (float)i / 5 + PI / 2; horn(o, add(mul(u, cosf(a)), mul(v, sinf(a))), ax, r, 0, r * .33f, r * .17f, 2, color); }
}
static void crowned(int n, float h, int gem) {
    s_bone = SKULL;                                          /* (his hair stands up through it, as it is) */
    ring((V3){0, 1.34f, -.06f}, UP, 0, .46f, 1.28f, .14f, SK_TRIM);
    for (int i = 0; i < n; i++) { const float a = 2 * PI * (float)i / (float)n; const V3 o = {sinf(a) * 1.26f, 1.76f, cosf(a) * 1.30f - .06f}; horn(o, (V3){sinf(a) * .22f, 1, cosf(a) * .22f}, UP, h * (i & 1 ? .7f : 1), 0, .26f, .10f, 2, SK_TRIM), ball((V3){o.x * 1.03f, 1.56f, o.z * 1.04f}, UP, .15f, 0, PI, 3, i & 1 ? gem : SK_LIGHT2, 0); if (!(i & 1)) ball(add(o, (V3){sinf(a) * .22f * h, h, cosf(a) * .22f * h}), UP, .13f, 0, PI, 3, gem, 0); }
}
static void shako(float h, int body_, int plume) {           /* a soldier's tall hat */
    scalp();
    s_bone = SKULL, s_hat = 1;
    const V3 o = {0, 1.30f, -.08f};
    disc(o, UP, 1.32f, 1.46f, h, body_, body_);
    ring(o, UP, 0, .30f, 1.36f, .1f, SK_TRIM), ring(add(o, (V3){0, h - .30f, 0}), UP, 0, .32f, 1.47f, .1f, SK_TRIM);
    shell((V3){0, 0, -.08f}, -.95f, .95f, 1.22f, 1.62f, 1.95f, 1.42f, 1.36f, 1.42f, SK_DARK, SK_TRIM);
    star5((V3){0, 1.30f + h * .52f, 1.38f}, (V3){0, .06f, 1}, .52f, SK_TRIM);
    if (plume) horn(add(o, (V3){0, h * .8f, 1.40f}), (V3){0, 1, .1f}, BACK, 2.2f, .7f, .34f, .30f, 6, plume);
}
static void tophat(float h, int cloth, int band_, int holly) {
    scalp();
    s_bone = SKULL, s_hat = 1;
    const V3 o = {.05f, 1.42f + s_hat_up, -.10f}, up = {.10f, 1, -.08f};
    disc(o, up, 1.95f, 1.95f, .14f, cloth, cloth), disc(o, mul(up, -1), 1.95f, 1.90f, .04f, cloth, cloth);
    disc(o, up, 1.20f, 1.36f, h, cloth, cloth), ring(o, up, .14f, .62f, 1.24f, .1f, band_);
    if (holly) { const V3 e = {.62f, 1.82f + s_hat_up, 1.06f}; frond(e, (V3){.8f, .8f, .1f}, AHEAD, 1.0f, .26f, .3f, P_BLADE), frond(e, (V3){-.5f, 1, .2f}, AHEAD, 1.0f, .26f, .3f, P_BLADE); for (int i = 0; i < 3; i++) ball(add(e, (V3){.16f * (float)(i - 1), .13f * (float)(i & 1), .14f}), UP, .15f, 0, PI, 3, SK_LIGHT1, 0); }
}
static void firtree(float s, int tiers) {                    /* a tree on his head: rows of branches, balls, a star */
    s_bone = SKULL, s_hat = 1;
    for (int i = 0; i < tiers; i++) {
        const float y = 1.25f + .95f * s * (float)i, r = s * (1.95f - 1.35f * (float)i / (float)tiers);
        disc((V3){0, y, -.1f}, UP, r, r * .30f, 1.30f * s, P_SCALE, P_SCALE), disc((V3){0, y, -.1f}, DOWN, r, r * .5f, .05f, P_SCALE, SK_DARK);
        for (int j = 0; j < 7; j++) { const float a = 2 * PI * ((float)j + .5f * (float)(i & 1)) / 7; const V3 o = {sinf(a) * r * .97f, y - .03f, cosf(a) * r * .97f - .1f}; horn(add(o, (V3){-sinf(a) * .25f, .16f, -cosf(a) * .25f}), (V3){sinf(a), -.45f, cosf(a)}, DOWN, .62f * s, .2f, .22f, .14f, 2, P_SCALE); if (j != 3) ball(add(o, (V3){0, -.10f, 0}), UP, .20f * s, 0, PI, 3, (i + j) % 3 == 0 ? SK_LIGHT1 : (i + j) % 3 == 1 ? SK_TRIM : SK_LIGHT2, 0); }
    }
    star5((V3){0, 1.25f + .95f * s * (float)(tiers - 1) + 1.65f * s, -.1f}, AHEAD, .85f * s, SK_TRIM);
}
static void muffs(int color) { s_bone = SKULL; BOTH ball(vx(d, 1.12f, .55f, -.10f), vx(d, 1, 0, 0), .60f, 0, PI, 5, color, 0); for (int i = 0; i < 1; i++) { s_shape.x = 1; ring((V3){0, .95f, -.12f}, AHEAD, -.09f, .09f, 1.28f, .1f, SK_TRIM); } }
static void bigbow(V3 o, V3 ax, float s, int color) {        /* a ribbon tied in a bow */
    ax = unit(ax);
    const V3 u = unit(cross(fabsf(ax.y) > .9f ? AHEAD : UP, ax)), v = cross(ax, u);
    BOTH horn(o, add(mul(u, (float)d), mul(v, .45f)), ax, 1.35f * s, .9f, .42f * s, .16f * s, 4, color), ball(add(o, add(mul(u, (float)d * .72f * s), mul(v, .32f * s))), ax, .40f * s, 0, PI, 4, color, 0), horn(o, add(mul(u, (float)d * .5f), mul(v, -1)), ax, 1.5f * s, .3f, .26f * s, .07f * s, 3, color);
    ball(add(o, mul(ax, .08f)), ax, .26f * s, 0, PI, 4, color, 0);
}

/* ---- what he carries */
static void gift(V3 o, V3 ax, float s, int paper, int ribbon) {
    ax = unit(ax);
    const V3 u = unit(cross(fabsf(ax.y) > .9f ? AHEAD : UP, ax)), v = cross(ax, u);
    block(o, ax, s, s, 1.7f * s, paper, paper);
    s_shape.pow = .35f;
    s_shape.x = 1.05f, s_shape.y = .22f, band(o, ax, (float[]){0, s}, (float[]){1.74f * s, s}, (float[]){0, 1}, (float[]){0, 1}, ribbon);
    s_shape.x = .22f, s_shape.y = 1.05f, band(o, ax, (float[]){0, s}, (float[]){1.74f * s, s}, (float[]){0, 1}, (float[]){0, 1}, ribbon);
    s_shape.x = s_shape.y = s_shape.pow = 1;
    const V3 e = add(o, mul(ax, 1.72f * s));
    BOTH frond(e, add(mul(u, (float)d), mul(ax, .7f)), mul(ax, -1), 1.05f * s, .30f * s, 1.5f, ribbon);
    (void)v;
}
static void sack(float s, int cloth, int full) {             /* over his shoulder, on his back */
    chest_();
    const V3 o = {.15f, -.45f, -1.55f - 1.05f * s};
    s_shape.x = 1.10f, s_shape.y = .95f;
    ball(o, (V3){-.12f, 1, 0}, 1.75f * s, .42f, PI, 8, cloth, 0);
    s_shape.x = s_shape.y = 1;
    const V3 ax = unit((V3){-.12f, 1, 0}), n = add(o, mul(ax, 1.60f * s));
    ring(n, ax, -.10f, .16f, .76f * s, .16f, SK_TRIM);
    band(n, ax, (float[]){.10f, .70f * s}, (float[]){.75f * s, 1.05f * s}, (float[]){-.3f, 1}, (float[]){-.3f, 1}, cloth), band(n, ax, (float[]){.75f * s, 1.05f * s}, (float[]){.20f * s, .4f * s}, (float[]){1, 0}, (float[]){1, 0}, SK_DARK);
    if (full) gift(add(n, (V3){.35f * s, .35f * s, .1f}), (V3){.35f, 1, -.1f}, .46f * s, P_HEX, SK_TRIM), star5(add(n, (V3){-.45f * s, 1.15f * s, -.1f}), (V3){.2f, .1f, 1}, .75f * s, SK_TRIM), horn(add(n, (V3){-.1f, .2f, -.35f}), (V3){-.1f, 1, -.1f}, (V3){-1, 0, 0}, 2.6f * s, 0, .15f, .15f, 5, P_STRIPE);
    if (full > 1) gift(add(n, (V3){-.4f * s, .25f * s, -.45f * s}), (V3){-.5f, 1, -.4f}, .40f * s, P_STAR, SK_LIGHT2);
}
static void cane(float l, float r, int d) {                  /* a candy cane as long as a sword */
    chest_();
    const V3 o = vx(d, 1.55f, -2.6f, -1.75f), v = unit(vx(d, -.55f, 1, 0)), side = unit(vx(d, -1, -.55f, 0));
    band(o, v, (float[]){0, r}, (float[]){l * .5f, r}, (float[]){0, 1}, (float[]){0, 1}, P_STRIPE), band(o, v, (float[]){l * .5f, r}, (float[]){l, r}, (float[]){0, 1}, (float[]){0, 1}, P_STRIPE), ball(o, mul(v, -1), r, 0, PI / 2, 3, SK_SILVER, 0);
    V3 p = add(o, mul(v, l));
    const V3 c = add(p, mul(side, 1.05f));
    for (int i = 0; i < 9; i++) {
        const float a = PI * 1.05f * (float)(i + 1) / 9;
        const V3 q = add(c, add(mul(side, -1.05f * cosf(a)), mul(v, 1.05f * sinf(a)))), w = sub(q, p);
        band(p, w, (float[]){-.03f, r}, (float[]){sqrtf(dot(w, w)) + .03f, r}, (float[]){0, 1}, (float[]){0, 1}, i & 1 ? SK_LIGHT1 : SK_SILVER);
        p = q;
    }
    ball(p, UP, r, 0, PI, 3, SK_SILVER, 0);
    bigbow(add(add(o, mul(v, l * .78f)), (V3){0, 0, -.25f}), BACK, .75f, SK_TRIM);
}
static void baubles(float r, int a, int b) {                 /* a glass ball on each shoulder */
    BOTH { side_(J_SHOULDER_HALF, d); const V3 o = vx(d, .55f, .95f, 0); ball(o, UP, r, 0, PI, 7, d > 0 ? a : b, 0); ring(o, UP, -.12f, .12f, r * 1.01f, .1f, SK_TRIM); disc(add(o, (V3){0, r * .95f, 0}), UP, .24f, .20f, .22f, SK_TRIM, SK_TRIM); }
}
static void epaulets(float s) {
    s *= .86f;
    BOTH { side_(J_SHOULDER_HALF, d); const V3 o = vx(d, .55f, .78f, 0), ax = unit(vx(d, .45f, 1, 0)); s_shape.y = .95f; disc(o, ax, 1.12f * s, 1.02f * s, .26f, SK_TRIM, P_STAR); s_shape.y = 1; for (int i = 0; i < 9; i++) { const float a = -1.9f + 3.8f * (float)i / 8; horn(vx(d, .55f + cosf(a) * 1.08f * s, .82f - .45f * cosf(a), sinf(a) * 1.05f * s), vx(d, .25f * cosf(a), -1, .12f * sinf(a)), BACK, .95f * s, 0, .13f, .13f, 2, SK_TRIM); } }
}
static void furpads(float s) {                               /* a pelt on each shoulder, in tufts */
    s *= .84f;
    BOTH {
        side_(J_SHOULDER_HALF, d);
        const V3 o = vx(d, .35f, .10f, 0), ax = unit(vx(d, .55f, 1, 0)), u = unit(cross(AHEAD, ax)), v = cross(ax, u);
        ball(o, ax, 1.22f * s, 0, 1.15f, 4, SK_SILVER, 0);
        for (int r = 0; r < 2; r++)
            for (int i = 0; i < 11; i++) {
                const float a = 2 * PI * ((float)i + .5f * (float)r) / 11, e = r ? .62f : 1.05f;
                const V3 w = add(mul(u, cosf(a)), mul(v, sinf(a))), n = add(mul(ax, cosf(e)), mul(w, sinf(e)));
                horn(add(o, mul(n, 1.12f * s)), add(mul(w, .8f), mul(ax, r ? -.15f : -.75f)), mul(ax, -1), .78f * s, .5f, .34f * s, .17f * s, 2, SK_SILVER);
            }
    }
}
static void lights(int n, float r) {                         /* a string of lights wound about him, lying on his coat */
    joint_(J_CHEST);
    (void)r;
    V3 was = {0, 0, 0};
    const int m = n * 2;
    for (int i = 0; i <= m; i++) {
        const float q = (float)i / (float)m, a = PI + 4.4f * PI * (q - .5f), y = 1.05f - 2.1f * q;
        const V3 o = hug_at(H_CHEST, 1, y, a, .14f);
        if (i) rod(was, o, .05f, SK_ACCENT);
        if (!(i & 1)) horn(add(o, mul(hug_out(H_CHEST, 1, y, a), .04f)), DOWN, BACK, .50f, 0, .16f, .16f, 3, i % 6 == 0 ? SK_LIGHT1 : i % 6 == 2 ? SK_LIGHT2 : SK_GLOW);
        was = o;
    }
}
static void flake(V3 o, V3 ax, float r, int color) {         /* a snowflake: six arms, twigs on each */
    ax = unit(ax);
    const V3 u = unit(cross(fabsf(ax.y) > .9f ? AHEAD : UP, ax)), v = cross(ax, u);
    for (int i = 0; i < 6; i++) {
        const float a = PI / 3 * (float)i + PI / 6;
        const V3 t = add(mul(u, cosf(a)), mul(v, sinf(a)));
        horn(o, t, ax, r, 0, r * .07f + .03f, .07f, 3, color);
        for (int j = 1; j < 3; j++) for (int s = -1; s <= 1; s += 2) { const float b = a + .95f * (float)s; horn(add(o, mul(t, r * (.22f + .24f * (float)j))), add(mul(u, cosf(b)), mul(v, sinf(b))), ax, r * (.42f - .12f * (float)j), 0, r * .05f + .02f, .05f, 2, color); }
    }
    disc(o, ax, r * .20f, r * .12f, .12f, color, SK_LIGHT2);
}
static void bigflake(float r, int color) { chest_(); disc((V3){0, 1.0f, -1.0f}, BACK, .40f, .34f, 1.25f, SK_METAL, color); flake((V3){0, 1.0f, -2.25f}, BACK, r, color); s_wave = 0; }
static void snowing(int n, float r, float s) { joint_(J_CHEST); (void)r; for (int i = 0; i < 2 * n; i++) { const float a = PI * ((float)i + .5f) / (float)n, y = i & 1 ? .55f : -.55f; flake(hug_at(H_CHEST, 1, y, a, .18f), hug_out(H_CHEST, 1, y, a), s * .62f, SK_LIGHT2); } }      /* flakes of silver sewn on his coat */
static void garlanded(V3 o, V3 ax, float r, int n, int bow_) {    /* a wreath of holly */
    ax = unit(ax);
    const V3 u = unit(cross(fabsf(ax.y) > .9f ? AHEAD : UP, ax)), v = cross(ax, u);
    ring(o, ax, -.10f, .10f, r, .2f, P_SCALE);
    for (int i = 0; i < n; i++) {
        const float a = 2 * PI * (float)i / (float)n;
        const V3 d = add(mul(u, cosf(a)), mul(v, sinf(a))), t = sub(mul(v, cosf(a)), mul(u, sinf(a))), p = add(o, mul(d, r));
        frond(p, add(add(mul(t, .8f), mul(d, i & 1 ? .75f : -.45f)), mul(ax, .3f)), ax, r * .55f, r * .15f, .4f, P_BLADE), frond(p, add(add(mul(t, .8f), mul(d, i & 1 ? -.5f : .7f)), mul(ax, -.2f)), mul(ax, -1), r * .5f, r * .14f, .4f, P_SCALE);
        if (i % 2 == 0) ball(add(p, mul(ax, .20f)), ax, r * .10f + .03f, 0, PI, 3, i % 4 ? SK_TRIM : SK_LIGHT1, 0);
    }
    if (bow_) bigbow(add(o, add(mul(v, -r), mul(ax, .30f))), ax, r * .42f, bow_);
}
static void backwreath(float r) { chest_(); BOTH held(vx(d, r, 1.0f, -2.3f), .11f, SK_TRIM); garlanded((V3){0, 1.0f, -2.3f}, BACK, r, 14, SK_LIGHT1); s_wave = 0; }
static void icewings(float s, int n) { chest_(); BOTH blade_wing(d, vx(d, .5f, .85f, -1.35f), s, 1.15f, -.75f, n, P_RAY, SK_LIGHT2); }
static void angel(float s, int n) {                          /* wings of white feathers: long ones, short ones over them */
    chest_();
    BOTH {
        const V3 o = vx(d, .45f, .75f, -1.30f);
        s_wave = d > 0 ? FLAP_L : FLAP_R;
        for (int r = 0; r < 2; r++)
            for (int i = 0; i < n - r; i++) {
                const float q = ((float)i + .5f * (float)r) / (float)(n - 1), a = 1.15f - 1.75f * q;
                const V3 v = vx(d, cosf(a), sinf(a), -.38f + .10f * (float)r), root = add(o, mul(vx(d, .75f * q + .1f, .55f * (1 - q) + .1f, -.05f - .10f * (float)r), s));
                frond(root, v, BACK, s * (r ? 2.2f - .8f * q : 4.1f - 1.7f * q), s * (r ? .34f : .40f), .35f, r ? SK_GLASS : SK_SILVER);
            }
        horn(o, vx(d, .8f, .75f, -.3f), vx(d, 1, -1, 0), 2.0f * s, .9f, .24f * s, .24f * s, 5, SK_SILVER);
        s_wave = 0;
    }
}
static void scarfed(int color, float l) { neckcloth(color, l); }
static void bells(int n) { joint_(J_HIPS); for (int i = 0; i < n; i++) { const float a = -1.25f + 2.5f * (float)i / (float)(n - 1); if (fabsf(a) < .3f) continue; const V3 o = {sinf(a) * 2.00f, 1.28f, cosf(a) * 1.72f}; ball(o, UP, .27f, 0, PI, 4, SK_TRIM, 0); ring(o, UP, -.05f, .05f, .275f, .06f, SK_METAL); } }
static void toysword(float l) { chest_(); const V3 o = {1.7f, 2.9f, -1.6f}, v = unit((V3){-.62f, -1, 0}); horn(o, v, BACK, l, 0, .30f, .07f, 5, P_RAY), disc(sub(o, mul(v, .9f)), v, .15f, .15f, .9f, P_STRIPE, SK_TRIM), ball(sub(o, mul(v, 1.0f)), UP, .22f, 0, PI, 3, SK_TRIM, 0); s_shape.x = .3f; ring(o, v, -.09f, .09f, .75f, .5f, SK_TRIM); s_shape.x = 1; }

/* ---- whole clothes */
static void feet(int leg, int boot, int fluff, int curl) { trousers(leg), boots_of(boot, fluff, curl); }
static void suit_santa(int cloth, int cape) {                /* the coat, fur at every edge, a belt with its buckle */
    bodice(.8f, -.17f, cloth), skirt_of(k_brief, 3, 0, cloth, SK_DARK, long_hang);
    fur(hem_line, 2, .27f, 11, SK_SILVER, long_hang), front_fur(.21f, 1), belted(SK_DARK, 1), armed(cloth, SK_SILVER);
    if (cape) capelet(cloth, SK_SILVER); else fur(neck_line, 1, .30f, 10, SK_SILVER, body_hang);
    feet(cloth, SK_DARK, SK_SILVER, 0);
}
static void suit_long(int cloth, int inside, int legs) {      /* the same to the knees, open ahead */
    bodice(.8f, -.17f, cloth), skirt_of(k_coat, 5, 0, cloth, inside, long_hang);
    fur(hem_line, 2, .29f, 12, SK_SILVER, long_hang), front_fur(.22f, 1), belted(SK_DARK, 1), armed(cloth, SK_SILVER), fur(neck_line, 1, .32f, 10, SK_SILVER, body_hang);
    s_gowned = 1, s_leg_v[1] = .63f, trousers(cloth), s_leg_v[0] = .63f, s_leg_v[1] = 1;      /* (what the coat covers is of its cloth: a thigh lifted through it is not seen) */
    feet(legs, SK_DARK, SK_SILVER, 0), s_leg_v[0] = 0, s_gowned = 0;
}
static void suit_elf(int cloth, int collar_, int legs) {
    bodice(.8f, -.13f, cloth), skirt_of(k_brief, 3, .38f, cloth, SK_DARK, long_hang), belted(SK_DARK, 1), armed(cloth, collar_), jagged(collar_, SK_TRIM), studs(4, SK_TRIM);
    feet(legs, SK_ACCENT, collar_, 1);
}
static void suit_guard(int cloth, int legs, int facing) {     /* the soldier of wood */
    bodice(.8f, -.13f, cloth), skirt_of(k_brief, 3, 0, cloth, SK_DARK, long_hang), braids(4, facing), belted(SK_SILVER, 1), armed(cloth, 0), epaulets(1);
    BOTH { side_(J_CUFF, d); const V3 ax = vx(-d, 1, 0, 0); band((V3){0, 0, 0}, ax, (float[]){.0f, .80f}, (float[]){1.25f, .98f}, (float[]){-.12f, 1}, (float[]){-.12f, 1}, facing); ring((V3){0, 0, 0}, ax, 1.15f, 1.33f, 1.02f, .10f, SK_TRIM); }
    fur(neck_line, 1, .22f, 0, SK_TRIM, body_hang), feet(legs, SK_DARK, SK_TRIM, 0);
}
static void suit_robe(int cloth, int inside, int cape, int lining) {      /* to the ground: kings and angels */
    bodice(.8f, -.17f, cloth), skirt_of(k_gown, 6, 0, cloth, inside, long_hang), fur(hem_line, 2, .30f, 13, SK_SILVER, long_hang), belted(SK_TRIM, 0), armed(cloth, SK_SILVER);
    if (cape) bigcape(cape, lining), fur(cape_line, 2, .28f, 10, SK_SILVER, cape_hang), capelet(SK_SILVER, SK_SILVER); else fur(neck_line, 1, .30f, 10, SK_SILVER, body_hang);
    s_gowned = 1, feet(cloth, SK_DARK, 0, 0), s_gowned = 0;
}
static void suit_dress(int cloth, int legs) {                /* Mrs. Claus's */
    bodice(.8f, -.10f, cloth), skirt_of(k_bell, 4, 0, cloth, SK_SILVER, long_hang), fur(hem_line, 2, .30f, 13, SK_SILVER, long_hang), belted(SK_DARK, 1), armed(cloth, SK_SILVER), studs(4, SK_SILVER), capelet(cloth, SK_SILVER), feet(legs, SK_DARK, SK_SILVER, 0);
}
static void suit_knit(int cloth, int legs, int boot) {        /* a jumper with deer and snow on it */
    bodice(0, -.17f, cloth), fur(waist_line, 2, .24f, 0, SK_ACCENT, body_hang), armed(cloth, SK_ACCENT), fur(neck_line, 1, .30f, 0, SK_ACCENT, body_hang), feet(legs, boot, SK_SILVER, 0);
}
static void suit_plush(int cloth, int belly) {               /* a beast's: all of it fur */
    bodice(0, -.20f, cloth), armed(cloth, belly), fur(waist_line, 2, .30f, 12, belly, body_hang), fur(neck_line, 1, .42f, 12, belly, body_hang), feet(cloth, SK_DARK, belly, 0);
    chest_(); s_shape.x = 1.0f, s_shape.y = 1.25f; disc((V3){0, -.35f, 1.35f}, AHEAD, 1.02f, .85f, .42f, belly, belly); s_shape.y = 1;
}
static void suit_snow(void) {                                /* a snowman: balls of snow, coals */
    armed(SK_MAIN, SK_SILVER), feet(SK_MAIN, SK_DARK, SK_SILVER, 0);
    joint_(J_SPINE), s_shape.x = 1.03f, ball((V3){0, .10f, .0f}, UP, 2.52f, 0, PI, 8, SK_MAIN, 0), s_shape.x = 1;
    chest_(); ball((V3){0, -.15f, .05f}, UP, 2.02f, 0, PI, 9, SK_MAIN, 0);
    joint_(J_HIPS); s_shape.x = 1.02f; ball((V3){0, .75f, 0}, UP, 2.45f, 0, PI, 10, SK_MAIN, 0); s_shape.x = 1;
    ball((V3){0, 1.5f, 2.32f}, UP, .24f, 0, PI, 4, SK_DARK, 0), ball((V3){0, .55f, 2.45f}, UP, .24f, 0, PI, 4, SK_DARK, 0);
    chest_(); ball((V3){0, .0f, 2.10f}, UP, .24f, 0, PI, 4, SK_DARK, 0);
}
static void carrot(void) { s_bone = SKULL; horn((V3){0, .55f, 1.25f}, (V3){0, -.06f, 1}, DOWN, 1.5f, .15f, .22f, .22f, 5, SK_LIGHT1); }

static void snowgoggles(void) {                              /* of bone, a slit for each eye, a thong behind: the people's of the ice */
    s_bone = SKULL;
    shell((V3){0, 0, 0}, -1.05f, 1.05f, .60f, 1.14f, 1.31f, 1.16f, 1.16f, 1.33f, SK_SILVER, SK_SILVER);
    BOTH block(vx(d, .47f, .90f, 1.20f), unit(vx(d, .38f, 0, 1)), .30f, .055f, .11f, SK_DARK, SK_DARK);
    shell((V3){0, 0, 0}, 1.05f, 2 * PI - 1.05f, .80f, 1.16f, 1.22f, .98f, 1.16f, 1.22f, SK_METAL, SK_METAL);
}
static void fourwinds(void) {                                /* the four winds' hat: a band of ribbons, and four points of cloth */
    s_bone = SKULL, s_hat = 1;
    ring((V3){0, 1.28f, -.08f}, UP, 0, .52f, 1.34f, .12f, SK_ACCENT), ring((V3){0, 1.44f, -.08f}, UP, 0, .16f, 1.38f, .12f, P_STRIPE);
    ball((V3){0, 1.62f, -.08f}, UP, 1.26f, 0, PI / 2, 4, SK_MAIN, 0);
    for (int i = 0; i < 4; i++) { const float a = PI / 4 + PI / 2 * (float)i; horn((V3){sinf(a) * .55f, 2.45f, cosf(a) * .55f - .08f}, (V3){sinf(a) * .8f, 1, cosf(a) * .8f}, (V3){sinf(a), -.6f, cosf(a)}, 1.5f, .8f, .42f, .42f, 4, i & 1 ? SK_MAIN : SK_LIGHT1); }
}
static void suit_gakti(int cloth, int legs) {                /* a tunic with ribbons at every edge, a wide belt */
    bodice(.8f, -.17f, cloth), skirt_of(k_brief, 3, 0, cloth, SK_DARK, long_hang), fur(hem_line, 2, .20f, 0, P_STRIPE, long_hang), belted(SK_METAL, 1), armed(cloth, P_STRIPE), fur(neck_line, 1, .24f, 0, P_STRIPE, body_hang);
    braids(3, SK_TRIM), feet(legs, SK_METAL, SK_SILVER, 1);
}

/* ---- each of them */
LOOK(n_goku, if (k < 4) santa(SK_MAIN, 1); else if (k == 4) crowned(9, 1.1f, SK_LIGHT1); else santa(SK_MAIN, -1), deer(3.4f, 3, 0, 0); if (k == 4) suit_long(SK_MAIN, SK_ACCENT, SK_MAIN), bigcape(SK_MAIN, SK_SILVER), capelet(SK_SILVER, SK_SILVER); else suit_santa(SK_MAIN, k == 1 || k == 2);
     if (k < 4) sack(.82f + .09f * (float)k, SK_METAL, k ? 2 : 1); if (k == 1) bells(8); if (k == 2) lights(20, 3.0f); if (k == 3) furpads(1), lights(24, 3.2f), snowing(5, 4.0f, .55f); if (k == 4) backwreath(2.5f), baubles(.8f, SK_LIGHT1, SK_LIGHT2); if (k == 5) furpads(1.15f), backwreath(2.2f), bells(8), snowing(6, 4.2f, .6f);)
LOOK(n_ggt, if (k < 2) elf(SK_MAIN, 3.6f + .3f * (float)k); else crowned(9, 1.0f, SK_LIGHT1); suit_elf(SK_MAIN, SK_LIGHT1, P_STRIPE); if (k < 2) chest_(), gift((V3){0, -.2f, -1.2f}, BACK, .95f + .2f * (float)k, P_HEX, SK_TRIM); if (k) lights(16 + 4 * k, 2.9f); if (k == 2) backwreath(2.4f), bells(8);)
LOOK(n_kid, deer(k ? 3.0f : 2.0f, k ? 3 : 2, 1, SK_ACCENT); suit_plush(SK_MAIN, SK_METAL); scarfed(SK_ACCENT, k ? 4.6f : 3.4f); joint_(J_HIPS); ball((V3){0, 1.1f, -1.9f}, UP, .55f, 0, PI, 5, SK_METAL, 0); chest_(); ball((V3){0, 1.15f, 1.75f}, UP, .38f, 0, PI, 5, SK_TRIM, 0); if (k) lights(18, 3.0f), bells(8);)
LOOK(n_teen, if (!k) snowgoggles(); else muffs(SK_ACCENT); suit_knit(P_VENT, SK_ACCENT, SK_DARK); scarfed(P_STRIPE, 5.0f + (float)k); if (k) bigflake(1.9f + .6f * (float)k, SK_LIGHT2); if (k == 2) snowing(6, 4.0f, .55f), crowned(7, .9f, SK_LIGHT1);)
LOOK(n_gohan, s_bone = SKULL; s_wave = 0; halo((V3){0, 3.3f + .1f * (float)k, -.3f}, (V3){.08f, 1, -.18f}, 1.25f, 0, SK_TRIM); suit_guard(SK_MAIN, SK_SILVER, SK_TRIM); angel(.80f + .20f * (float)k, 7 + 2 * k); chest_(); star5((V3){0, 1.0f, 1.75f}, AHEAD, .55f, SK_TRIM); if (k) snowing(4 + k, 4.2f, .5f); if (k == 3) backwreath(2.4f);)
LOOK(n_saiya, s_bone = SKULL; bowl(2.05f, .85f); for (int i = 0; i < 12; i++) { const float a = 2.4f * (float)i, r = 1.35f + .3f * (float)(i % 2); ball((V3){sinf(a) * r, .1f + .19f * (float)i, cosf(a) * r - .1f}, UP, .10f, 0, PI, 3, SK_SILVER, 0); } suit_santa(SK_MAIN, 1); chest_(); gift((V3){0, -.2f, -1.2f}, BACK, 1.05f, P_HEX, SK_TRIM); bells(8);)
LOOK(n_goten, elf(SK_MAIN, k ? 4.0f : 3.4f); suit_elf(SK_MAIN, SK_ACCENT, P_STRIPE); if (k) lights(18, 2.9f); cane(k ? 5.6f : 4.8f, .22f, 1);)
LOOK(n_vegeta, if (k < 3) crowned(9, 1.0f + .25f * (float)k, SK_LIGHT1); else santa(SK_MAIN, 1); suit_long(SK_MAIN, SK_ACCENT, SK_DARK); bigcape(k ? SK_ACCENT : SK_MAIN, SK_SILVER); fur(cape_line, 2, .28f, 10, SK_SILVER, cape_hang); capelet(SK_SILVER, SK_SILVER); chest_(); star5((V3){0, 1.1f, 2.15f}, AHEAD, .55f, SK_TRIM); if (k == 1) baubles(.75f, SK_LIGHT1, SK_LIGHT1); if (k > 1) epaulets(1.1f), bigflake(2.2f + .3f * (float)k, SK_TRIM); if (k == 3) furpads(1.1f), lights(22, 3.1f);)
LOOK(n_vgt, cap_of((V3){-.15f, 1, -.1f}, (V3){-1, -.2f, -.5f}, 3.2f, 2.4f, SK_MAIN, SK_SILVER, SK_SILVER); s_bone = SKULL; suit_long(SK_MAIN, SK_ACCENT, SK_DARK); bandolier(SK_METAL); if (k) furpads(1.2f), sack(1.0f, SK_METAL, 2), bells(8), deer(3.2f, 3, 0, 0); else sack(.8f, SK_METAL, 1);)
LOOK(n_trunks, snowgoggles(); suit_plush(SK_MAIN, SK_SILVER); scarfed(P_STRIPE, 5.4f + .5f * (float)k); cane(6.2f + .4f * (float)k, .26f + .03f * (float)k, 1); if (k) lights(20, 3.0f); if (k == 2) cane(6.6f, .30f, -1), snowing(6, 4.2f, .55f);)
LOOK(n_ktr, elf(SK_MAIN, k ? 4.2f : 3.6f); suit_elf(SK_MAIN, SK_ACCENT, P_VENT); chest_(); gift((V3){0, -.2f, -1.2f}, BACK, k ? 1.15f : .9f, P_STAR, SK_LIGHT1); if (k) snowing(5, 3.8f, .5f), bells(8);)
LOOK(n_krillin, tophat(1.25f + .2f * (float)k, SK_DARK, SK_LIGHT1, 1); suit_knit(P_VENT, SK_DARK, SK_METAL); scarfed(SK_LIGHT1, 4.4f); if (k) { chest_(); flake((V3){0, .9f, -2.2f}, BACK, 2.6f, SK_LIGHT2); snowing(5, 3.9f, .5f); } BOTH { side_(J_CUFF, d); garlanded((V3){(float)-d * .55f, 0, 0}, vx(d, 1, 0, 0), .98f, 8, 0); })
LOOK(n_piccolo, firtree(.82f + .12f * (float)k, 3 + (k > 1)); suit_elf(P_SCALE, SK_TRIM, SK_DARK); mantle(2, 1.6f, P_SCALE); baubles(.62f + .14f * (float)k, SK_LIGHT1, SK_TRIM); lights(18 + 5 * k, 3.1f); joint_(J_HIPS); star5((V3){0, 1.95f, 1.95f}, AHEAD, .75f, SK_TRIM); if (k) backwreath(2.3f + .3f * (float)k); if (k == 2) snowing(7, 4.6f, .6f);)
LOOK(n_tien, fourwinds(); suit_gakti(SK_MAIN, SK_ACCENT); chest_(); star5((V3){0, 3.2f, -2.2f}, BACK, 1.5f, SK_TRIM); star5((V3){0, 1.0f, 2.1f}, AHEAD, .5f, SK_LIGHT2); bells(8);)
LOOK(n_yam, shako(2.3f, SK_MAIN, SK_LIGHT1); suit_guard(SK_MAIN, SK_ACCENT, SK_TRIM); toysword(6.4f);)
LOOK(n_hercule, santa(SK_MAIN, 1); suit_santa(SK_MAIN, 1); sack(k ? 1.15f : .9f, SK_METAL, 2); joint_(J_HIPS); disc((V3){0, 1.9f, 1.75f}, AHEAD, .95f, .84f, .34f, SK_TRIM, P_STAR); if (k) lights(22, 3.2f), backwreath(2.6f), bells(8);)
LOOK(n_videl, santa(SK_MAIN, -1); suit_dress(SK_MAIN, P_STRIPE); chest_(); bigbow((V3){0, .4f, -1.7f}, BACK, 1.5f, SK_ACCENT);)
LOOK(n_sa2, bowl(2.0f, .85f); s_bone = SKULL; for (int i = 0; i < 12; i++) { const float a = 2.4f * (float)i, r = 1.3f + .3f * (float)(i % 2); ball((V3){sinf(a) * r, .1f + .19f * (float)i, cosf(a) * r - .1f}, UP, .10f, 0, PI, 3, SK_SILVER, 0); } suit_dress(SK_MAIN, P_VENT); chest_(); if (k) flake((V3){0, .9f, -2.2f}, BACK, 2.7f, SK_LIGHT2), snowing(5, 3.8f, .5f); else gift((V3){0, -.2f, -1.2f}, BACK, 1.0f, P_HEX, SK_TRIM);)
LOOK(n_pan, elf(SK_MAIN, 3.4f); suit_elf(SK_MAIN, SK_ACCENT, P_STRIPE); chest_(); bigbow((V3){0, .5f, -1.6f}, BACK, 1.3f, SK_LIGHT1);)
LOOK(n_raditz, deer(4.4f, 4, 1, SK_ACCENT); suit_plush(SK_MAIN, SK_METAL); scarfed(SK_ACCENT, 5.0f); bandolier(SK_ACCENT); bells(9); lights(20, 3.0f);)
LOOK(n_nappa, s_bone = SKULL; cap_of((V3){.1f, 1, -.1f}, (V3){1, -.2f, -.5f}, 2.8f, 2.4f, SK_LIGHT1, SK_MAIN, SK_MAIN); BOTH ball(vx(d, 1.15f, 1.85f, -.15f), unit(vx(d, .25f, .2f, 1)), .46f, 0, PI, 5, SK_MAIN, 0), ball(vx(d, 1.17f, 1.87f, .12f), AHEAD, .28f, 0, PI, 4, SK_ACCENT, 0); suit_plush(SK_MAIN, SK_SILVER); scarfed(P_STRIPE, 4.8f); furpads(1.2f); sack(.95f, SK_METAL, 2);)
LOOK(n_ginyu, tophat(2.2f, SK_MAIN, SK_TRIM, 1); s_bone = SKULL; suit_guard(SK_MAIN, SK_SILVER, SK_TRIM); bigcape(SK_ACCENT, SK_LIGHT1); cane(6.4f, .28f, 1);)
LOOK(n_recoome, s_bone = SKULL; cap_of((V3){0, 1, -.05f}, (V3){-1, 0, -.4f}, 3.2f, 2.3f, SK_LIGHT1, SK_SILVER, SK_SILVER); suit_plush(SK_MAIN, SK_ACCENT); for (int i = 0; i < 3; i++) chest_(), ball((V3){0, 1.1f - .95f * (float)i, 1.95f}, UP, .28f, 0, PI, 4, i == 1 ? SK_LIGHT2 : SK_LIGHT1, 0); chest_(); bigbow((V3){0, 1.75f, 1.65f}, AHEAD, .95f, SK_LIGHT1);)
LOOK(n_frieza, if (k == 0) crowned(9, 1.2f, SK_LIGHT1); if (k == 1) deer(4.0f, 3, 1, SK_ACCENT); if (k == 2) temples(1, 3.0f, .28f, P_STRIPE); if (k > 2) crowned(9, .7f + .28f * (float)(k - 2), SK_LIGHT1); if (k == 0) suit_guard(SK_MAIN, SK_ACCENT, SK_TRIM), capelet(SK_SILVER, SK_SILVER); else if (k < 3) suit_santa(SK_MAIN, k == 2); else suit_long(SK_MAIN, SK_LIGHT2, SK_ACCENT); if (k == 1) furpads(1), bells(9); if (k == 2) lights(22, 3.1f), spine(4, 2.0f, P_RAY); if (k == 3 || k == 4) { joint_(J_SPINE); bigbow((V3){0, -.55f, -2.05f}, BACK, .85f, SK_TRIM); } if (k > 2) capelet(SK_ACCENT, SK_SILVER), bigflake(1.9f + .35f * (float)(k - 2), SK_LIGHT2); if (k == 4) icewings(1.0f, 5); if (k == 5) icewings(1.35f, 7), snowing(7, 4.6f, .6f), bigcape(SK_ACCENT, SK_LIGHT2);)
LOOK(n_a16, shako(2.0f, SK_ACCENT, SK_LIGHT1); suit_guard(SK_MAIN, SK_ACCENT, SK_TRIM); chest_(); disc((V3){0, -.2f, -1.2f}, BACK, .85f, .85f, .55f, SK_TRIM, P_STAR); BOTH horn((V3){0, -.2f, -2.0f}, vx(d, 1, 0, 0), UP, 1.5f, 0, .5f, .12f, 3, SK_TRIM); s_bone = CHEST; chest_(); disc((V3){0, -.2f, -1.7f}, BACK, .14f, .14f, .7f, SK_METAL, SK_TRIM);)
LOOK(n_a17, cap_of((V3){.12f, 1, -.1f}, (V3){1, -.3f, -.4f}, 2.6f, 2.5f, SK_ACCENT, SK_ACCENT, SK_LIGHT1); suit_knit(P_VENT, SK_DARK, SK_METAL); scarfed(P_STRIPE, 5.6f); BOTH { chest_(); disc(vx(d, .5f, -2.2f, -1.55f), (V3){(float)d * -.10f, 1, 0}, .30f, .26f, 5.4f, SK_LIGHT1, SK_TRIM); })
LOOK(n_a18, muffs(SK_SILVER); suit_dress(SK_MAIN, SK_DARK); chest_(); flake((V3){0, .9f, -2.2f}, BACK, 2.2f, SK_LIGHT2);)
LOOK(n_gero, s_hat_up = -.16f; santa(SK_MAIN, 1); s_hat_up = 0; suit_long(SK_MAIN, SK_ACCENT, SK_MAIN); whiskers(2.4f); sack(1.05f, SK_METAL, 2); cane(5.6f, .22f, -1);)
LOOK(n_cell, if (k < 3) shako(1.9f + .3f * (float)k, SK_ACCENT, SK_LIGHT1); else crowned(9, 1.4f, SK_LIGHT1); suit_guard(SK_MAIN, SK_DARK, SK_TRIM); if (k) bigcape(SK_ACCENT, SK_TRIM); if (k > 1) toysword(6.8f), baubles(.7f, SK_LIGHT1, SK_LIGHT2); if (k == 3) capelet(SK_SILVER, SK_SILVER), backwreath(2.9f), snowing(6, 4.6f, .6f);)
LOOK(n_buu, s_hat_up = .22f; tophat(1.6f, SK_DARK, SK_LIGHT1, 1); s_hat_up = 0; suit_snow(); carrot(); chest_(); ring((V3){0, .95f, .1f}, (V3){0, 1, .1f}, 0, .62f, 1.55f, .3f, SK_ACCENT); BOTH horn((V3){.9f, 1.15f, 1.55f}, vx(d, .25f, -1, .22f), AHEAD, 2.6f, -.2f, .42f, .13f, 4, SK_ACCENT);)
LOOK(n_sbuu, bodice(0, -.17f, SK_MAIN); armed(SK_MAIN, SK_SILVER); fur(waist_line, 2, .22f, 9, SK_SILVER, body_hang); fur(neck_line, 1, .26f, 9, SK_SILVER, body_hang); studs(4, SK_LIGHT1); s_bone = SKULL; santa(SK_LIGHT1, 1); feet(SK_MAIN, SK_METAL, SK_SILVER, 0); chest_(); bigbow((V3){0, 1.75f, 1.75f}, AHEAD, 1.0f, SK_LIGHT1); BOTH { side_(J_SHOULDER_HALF, d); s_shape.y = 1; ball(vx(d, .55f, .75f, 0), vx(d, .5f, 1, 0), .85f, 0, 1.6f, 4, d > 0 ? SK_LIGHT1 : SK_ACCENT, 0); ring(vx(d, .55f, .75f, 0), vx(d, .5f, 1, 0), -.10f, .12f, .86f, .14f, SK_SILVER); } cane(6.6f, .30f, 1); cane(6.6f, .30f, -1);)
LOOK(n_kbuu, elf(P_STRIPE, 4.4f); suit_elf(SK_MAIN, SK_LIGHT1, P_STRIPE); joint_(J_SPINE); bigbow((V3){0, .25f, -2.0f}, BACK, 1.1f, SK_TRIM); lights(18, 2.9f);)
LOOK(n_dabura, temples(2, k ? 5.4f : 4.4f, .34f, P_HORN); suit_plush(SK_MAIN, SK_DARK); bandolier(SK_METAL); bells(9); furpads(1.25f); bigcape(SK_ACCENT, SK_DARK); s_wave = SWAY; chest_(); BOTH for (int i = 0; i < 5; i++) ring(vx(d, 1.35f - .1f * (float)i, .9f - .62f * (float)i, 1.75f), i & 1 ? AHEAD : (V3){1, 0, 0}, -.07f, .07f, .30f, .13f, SK_METAL); s_wave = 0; if (k) temples(0, 3.0f, .24f, P_HORN), sack(1.1f, SK_DARK, 2), lights(20, 3.4f);)
LOOK(n_cooler, crowned(9, 1.0f + .45f * (float)k, SK_LIGHT2); suit_long(SK_MAIN, SK_LIGHT2, SK_ACCENT); if (!k) capelet(SK_SILVER, SK_SILVER); if (k < 2) { joint_(J_SPINE); bigbow((V3){0, -.55f, -2.05f}, BACK, .85f, SK_TRIM); } if (k) icewings(1.0f + .3f * (float)k, 4 + 2 * k), shoulders(3, .95f, 0); if (k == 2) bigflake(3.0f, SK_LIGHT2), snowing(7, 4.8f, .7f), bigcape(SK_ACCENT, SK_LIGHT2); BOTH { side_(J_CUFF, d); for (int i = 0; i < 3 + k; i++) { const float a = 1.2f * (float)i - 1.2f; horn((V3){(float)-d * .8f, .85f * cosf(a), .85f * sinf(a)}, vx(-d, .55f, cosf(a), sinf(a)), UP, .9f + .25f * (float)k, .1f, .18f, .18f, 2, P_RAY); } })
LOOK(n_bardock, santa(SK_MAIN, -1); s_bone = SKULL; BOTH disc(vx(d, .46f, 1.42f, 1.42f), unit(vx(d, .22f, .1f, 1)), .40f, .34f, .26f, SK_TRIM, SK_GLASS); suit_santa(SK_MAIN, 0); bandolier(SK_METAL); scarfed(SK_ACCENT, 6.4f); sack(1.0f, SK_METAL, 2);)
LOOK(n_broly, if (k) crowned(9, 1.3f, SK_LIGHT1), deer(4.8f, 4, 0, 0); else santa(SK_MAIN, 1); bodice(.8f, -.17f, SK_MAIN); skirt_of(k_brief, 3, 0, SK_MAIN, SK_DARK, long_hang); fur(hem_line, 2, .30f, 11, SK_SILVER, long_hang); front_fur(.24f, 1); belted(SK_DARK, 1); armed(SK_MAIN, SK_SILVER); fur(neck_line, 1, .36f, 10, SK_SILVER, body_hang); feet(SK_MAIN, SK_DARK, SK_SILVER, 0); furpads(k ? 1.35f : 1.15f); sack(k ? 1.35f : 1.1f, SK_METAL, 2); bells(9); if (k) lights(24, 3.4f), backwreath(3.0f);)
LOOK(n_syn, temples(3, 2.8f + .8f * (float)k, .26f, P_STRIPE); suit_long(SK_MAIN, SK_ACCENT, SK_DARK); if (!k) { joint_(J_SPINE); bigbow((V3){0, -.55f, -2.05f}, BACK, .85f, SK_TRIM); } chest_(); for (int i = 0; i < 7; i++) { const float a = -.5f + (PI + 1.0f) * (float)i / 6; const V3 o = {cosf(a) * 3.8f, 1 + sinf(a) * 3.3f, -2.0f}; if (!i) arch((V3){0, 1, -2.0f}, 3.8f, 3.3f, -.5f, PI + .5f, SK_ACCENT); ball(o, UP, .60f, 0, PI, 6, i % 3 == 0 ? SK_LIGHT1 : i % 3 == 1 ? SK_TRIM : SK_LIGHT2, 0), disc(add(o, (V3){0, .56f, 0}), UP, .18f, .15f, .20f, SK_TRIM, SK_TRIM); s_wave = 0; } furpads(1.1f); if (k) icewings(1.4f, 6), lights(24, 3.4f), bigcape(SK_ACCENT, SK_DARK);)
LOOK(n_saiba, firtree(.74f, 3); bodice(0, -.17f, P_SCALE); armed(P_SCALE, SK_SILVER); feet(P_SCALE, SK_METAL, SK_SILVER, 0); fur(waist_line, 2, .26f, 9, SK_SILVER, body_hang); mantle(2, 1.4f, P_SCALE); lights(16, 2.9f);)
LOOK(n_baby, crowned(9, 1.3f, SK_LIGHT2); suit_long(SK_MAIN, SK_ACCENT, SK_DARK); furpads(1.0f); bigflake(2.6f, SK_LIGHT2); baubles(.75f, SK_LIGHT1, SK_LIGHT1);)
LOOK(n_s17, shako(2.4f, SK_DARK, SK_LIGHT1); suit_guard(SK_MAIN, SK_DARK, SK_SILVER); chest_(); BOTH { const V3 o = vx(d, 1.35f, -1.6f, -1.65f); disc(o, UP, .55f, .55f, 3.6f, d > 0 ? SK_LIGHT1 : SK_ACCENT, SK_TRIM), horn(add(o, (V3){0, 3.6f, 0}), UP, BACK, 1.5f, 0, .55f, .55f, 4, SK_TRIM), ring(o, UP, .2f, .5f, .57f, .1f, SK_TRIM); } lights(20, 3.3f);)
LOOK(n_janemba, temples(1, 4.4f, .34f, P_STRIPE); suit_elf(SK_MAIN, SK_ACCENT, P_STRIPE); shoulders(1, 1.0f, 0); chest_(); sack(1.2f, SK_DARK, 2); lights(22, 3.3f);)
LOOK(n_pikkon, suit_gakti(SK_MAIN, SK_ACCENT); capelet(SK_ACCENT, SK_SILVER); chest_(); star5((V3){0, 1.1f, 2.1f}, AHEAD, .55f, SK_TRIM); gift((V3){0, -.2f, -1.9f}, BACK, 1.0f, P_STAR, SK_LIGHT1); bells(8);)
static void (*const k_natal_make[DEMONS])(int) = {n_goku, n_ggt, n_kid, n_teen, n_gohan, n_saiya, n_goten, n_vegeta, n_vgt, n_trunks, n_ktr, n_krillin, n_piccolo, n_tien, n_yam, n_hercule, n_videl, n_sa2, n_pan, n_raditz, n_nappa, n_ginyu, n_recoome, n_frieza, n_a16, n_a17, n_a18, n_gero, n_cell, n_buu, n_sbuu, n_kbuu, n_dabura, n_cooler, n_bardock, n_broly, n_syn, n_saiba, n_baby, n_s17, n_janemba, n_pikkon};
