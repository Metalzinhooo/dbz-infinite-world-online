/* Zeus, Broly's legend of Olympus (epicas.h includes it). First the king: a white himation on one shoulder, his right breast bare
   and marked by lightning, an eagle of gold on the left, a crown of laurel whose points are bolts, and behind him a wheel of them
   that hangs from his shoulders. Then the storm itself: skin as thunderclouds, clouds for a mantle, the wheel at its full size.
   MAIN his cloth, TRIM gold, DARK its lining, METAL hair and beard, LIGHT1 lightning, LIGHT2 its heart and the clouds' tops,
   ACCENT the storm's blue, SILVER his skin, GLASS clouds, GLOW what shines */
#include "zeus_body.h"
#define Z_ROW .20769f
static float z_far(int k, float row, float th) {
    float w = th * Z_WAYS / (2 * PI);
    w -= Z_WAYS * floorf(w / Z_WAYS), row = row < 0 ? 0 : row > Z_ROWS - 1.001f ? Z_ROWS - 1.001f : row;
    const int r = (int)row, i = (int)w % Z_WAYS, j = (i + 1) % Z_WAYS;
    const float a = w - floorf(w), b = row - (float)r;
    const uint8_t (*m)[Z_WAYS] = k_z_body[k];
    return (((float)m[r][i] * (1 - a) + (float)m[r][j] * a) * (1 - b) + ((float)m[r + 1][i] * (1 - a) + (float)m[r + 1][j] * a) * b) / 80;
}
/* the same place on him as he is: about his chest joint, level with it or up from there; below his waist the cloth's own measure */
static V3 own_at(float th, float t, float out) {
    s_zeus_own = 0;
    const V3 p = ep_at(th, t, out);
    s_zeus_own = 1;
    const float y = p.y - k_joint[J_CHEST].y;
    V3 q;
    if (y < 1) {
        const float r = z_far(s_form > 0, (y + 1.7f) / Z_ROW, th) + out;
        q = (V3){sinf(th) * r, p.y, cosf(th) * r};
    } else {
        const V3 v = {p.x, y - 1, p.z};
        const float flat = sqrtf(v.x * v.x + v.z * v.z), e = atan2f(v.y, flat), a = atan2f(v.x, v.z), r = z_far(s_form > 0, 13 + e * (180 / PI / 13), a) + out;
        q = (V3){sinf(a) * cosf(e) * r, k_joint[J_CHEST].y + 1 + sinf(e) * r, cosf(a) * cosf(e) * r};
    }
    const V3 hip = demon_size(s_who, s_form, JOINTED + J_HIPS), ch = demon_size(s_who, s_form, JOINTED + J_CHEST);      /* (the cloth goes with his hips below, which are of another measure) */
    const float up = smooth(-.6f, 1.6f, p.y);
    q.x /= (1 - up) * hip.x / ch.x + up, q.z /= (1 - up) * hip.z / ch.z + up;
    const float k = smooth(.10f, .65f, p.y);
    return add(mul(p, 1 - k), mul(q, k));
}
static void z_bolt(V3 o, V3 v, V3 side, float l, float w, float r, int color) {      /* out of o along v, zigzag towards side, flat */
    static const float t[7] = {0, .30f, .22f, .62f, .53f, 1.0f, 1.0f}, s[7] = {0, .75f, -.60f, .55f, -.50f, .10f, .10f}, f[7] = {.55f, 1, 1, .80f, .80f, .05f, .0f};
    V3 p[6];
    float q[6];
    v = unit(v), side = unit(sub(side, mul(v, dot(side, v))));
    for (int i = 0; i < 6; i++) p[i] = add(o, add(mul(v, l * t[i]), mul(side, w * s[i]))), q[i] = r * f[i];
    const V3 keep = s_wax;
    const float tall = s_tall;
    for (int i = 0; i < 5; i++) {                            /* each stroke by itself, or its corners would pinch it */
        const V3 a[2] = {p[i], p[i + 1]};
        const float b[2] = {q[i], q[i + 1]};
        s_wax = unit(cross(unit(sub(p[i + 1], p[i])), cross(v, side))), s_tall = .45f, worm(a, b, 2, 1, color, -1);
    }
    s_wax = keep, s_tall = tall;
}
static void z_lock(V3 o, V3 v, V3 to, float l, float turn, float wave, float r, float phase, int color) {      /* of hair or beard: thick, waving, drawn to a point */
    V3 p[8];
    float q[8];
    v = unit(v), to = unit(sub(to, mul(v, dot(to, v))));
    const V3 side = cross(v, to);
    V3 c = o;
    for (int i = 0; i < 8; i++) {
        const float f = (float)i / 7, a = turn * f;
        p[i] = add(c, mul(side, wave * sinf(phase + 5.2f * f) * smooth(0, .4f, f)));
        q[i] = r * (i == 7 ? .04f : (1.05f - .75f * f * f) * (i ? 1 : .8f));
        c = add(c, mul(add(mul(v, cosf(a)), mul(to, sinf(a))), l / 7));
    }
    const V3 keep = s_wax;
    const float tall = s_tall;
    s_wax = side, s_tall = .72f, worm(p, q, 8, 1, color, -1), s_wax = keep, s_tall = tall;
}
/* the himation: folds side by side from behind his left shoulder over it and across to his right hip */
static void z_drape(void) {
    static const float way[8][2] = {{2.75f, 5.6f}, {2.35f, 8.3f}, {1.75f, 10.0f}, {1.12f, 9.5f}, {.72f, 7.6f}, {.28f, 5.6f}, {-.18f, 4.1f}, {-.55f, 2.95f}};
    for (int i = 0; i < 6; i++) {
        float p[8][2];
        const float s = ((float)i - 2.5f) * .33f;
        for (int j = 0; j < 8; j++) { const float k = j < 4 ? .75f : 1; p[j][0] = way[j][0] + s * .46f * k, p[j][1] = way[j][1] - s * .80f * k * (j < 3 ? -1 : 1); }
        ep_ribbon_(p, 8, 0, 1, i == 0 || i == 5 ? .14f : .50f, .13f + .05f * (float)(i & 1) + (i == 0 || i == 5 ? .05f : 0), 0, i == 0 || i == 5 ? SK_TRIM : SK_MAIN);
    }
}
static void z_eagle(int d, float size, V3 at) {                     /* on his shoulder, its wings laid about it */
    const V3 o = vx(d, at.x, at.y, at.z);
    s_shape.y = .85f, ball(o, unit(vx(d, .45f, 1, 0)), 1.12f * size, 0, 1.45f, 5, SK_TRIM, 0), s_shape.y = 1;
    for (int w = -1; w <= 1; w += 2) for (int row = 0; row < 2; row++) for (int i = 0; i < 5; i++) {      /* one wing ahead, one behind */
        const float a = .25f + .30f * (float)i, l = size * (2.35f - .24f * (float)i) * (row ? .62f : 1);
        frond(add(o, vx(d, .10f + .13f * (float)i, .78f * size - .10f * (float)i + (row ? .10f : 0), (float)w * (.45f + .06f * (float)i))), vx(d, cosf(a) * .35f + sinf(a) * .75f, .62f - 1.05f * sinf(a), (float)w * (.85f * cosf(a) + .20f)), vx(d, -.7f, -.6f, 0), l, .30f * size, .45f, row ? SK_LIGHT1 : SK_TRIM);
    }
    const V3 n[5] = {add(o, vx(d, .15f, .55f * size, .30f)), add(o, vx(d, .25f, 1.15f * size, .55f)), add(o, vx(d, .30f, 1.55f * size, .85f)), add(o, vx(d, .32f, 1.62f * size, 1.18f)), add(o, vx(d, .33f, 1.50f * size, 1.50f))};
    const float r[5] = {.58f * size, .44f * size, .38f * size, .36f * size, .20f * size};
    worm(n, r, 5, 2, SK_TRIM, -1);
    horn(n[4], vx(d, 0, .05f, 1), DOWN, .62f * size, 1.35f, .20f * size, .17f * size, 5, SK_LIGHT2);
    BOTH ball(add(n[3], (V3){(float)d * .30f * size, .10f, .08f}), UP, .10f * size, 0, PI, 3, SK_LIGHT1, 0);
    for (int i = 0; i < 4; i++) horn(add(n[i > 2 ? 2 : i], (V3){0, .25f * size, -.18f - .08f * (float)i}), (V3){0, .55f, -1}, DOWN, .55f * size, .5f, .10f, .16f * size, 3, SK_TRIM);      /* its nape */
}
static void z_wheel(V3 o, float r, int many, float l) {      /* of lightning; it hangs from his back by three bars */
    ring(o, BACK, -.12f, .12f, r, .17f, SK_TRIM), ring(o, BACK, -.08f, .08f, r * .62f, .11f, SK_TRIM);
    for (int i = 0; i < many; i++) {
        const float a = 2 * PI * ((float)i + .5f) / (float)many;
        const V3 v = {sinf(a), cosf(a), 0}, s = {cosf(a), -sinf(a), 0};
        z_bolt(add(o, mul(v, r)), v, i & 1 ? s : mul(s, -1), i & 1 ? l : l * .68f, .26f, .20f, i & 1 ? SK_LIGHT1 : SK_TRIM);
        rod(add(o, mul(v, r * .62f)), add(o, mul(v, r)), .08f, i & 1 ? SK_LIGHT1 : SK_TRIM);
        ball(add(o, mul(v, r)), BACK, .20f, 0, PI, 3, SK_LIGHT2, 0);
    }
    rod((V3){0, 3.0f, -1.0f}, add(o, (V3){0, -r * .62f, 0}), .17f, SK_TRIM);
    BOTH rod(vx(d, .95f, 4.1f, -.6f), add(o, vx(d, r * .55f, -r * .30f, 0)), .15f, SK_TRIM);
}
static void z_cloud(V3 o, float r, float seed) {             /* heaped: dark below, its tops lit */
    ball(o, UP, r, 0, PI, 6, SK_GLASS, 0);
    for (int i = 0; i < 4; i++) { const float a = seed + 1.6f * (float)i; ball(add(o, (V3){cosf(a) * r * .72f, r * (.10f + .28f * sinf(a * 2 + seed)), sinf(a) * r * .72f}), UP, r * (.60f - .06f * (float)i), 0, PI, 5, i & 1 ? SK_LIGHT2 : SK_GLASS, 0); }
}
static void z_scar(int on, int d, const float (*p)[2], int n, float w) {
    ep_ribbon_(p, n, on, d, w, .035f, .45f, SK_LIGHT1);
}
static void z_scars(int k) {
    static const float a[7][2] = {{.95f, 9.4f}, {.62f, 8.6f}, {.74f, 7.8f}, {.36f, 7.0f}, {.50f, 6.1f}, {.18f, 5.2f}, {.30f, 4.2f}}, b[4][2] = {{.74f, 7.8f}, {1.02f, 7.1f}, {.92f, 6.3f}, {1.25f, 5.5f}}, c[4][2] = {{.50f, 6.1f}, {.78f, 5.4f}, {.66f, 4.7f}, {.92f, 4.0f}};
    static const float m[7][2] = {{-.9f, 1.5f}, {-.5f, 2.1f}, {-1.0f, 2.6f}, {-.4f, 3.2f}, {-.9f, 3.8f}, {-.5f, 4.3f}, {-.8f, 4.8f}}, e[4][2] = {{-1.0f, 2.6f}, {-1.7f, 2.9f}, {-1.4f, 3.4f}, {-2.0f, 3.8f}};
    static const float t[6][2] = {{.3f, -2.0f}, {-.2f, -2.8f}, {.3f, -3.3f}, {-.2f, -4.1f}, {.2f, -4.6f}, {-.1f, -5.3f}}, h[5][2] = {{2.9f, 9.0f}, {2.4f, 7.7f}, {2.8f, 6.8f}, {2.3f, 5.6f}, {2.6f, 4.4f}};
    BOTH if (k || d < 0) { z_scar(0, d, a, 7, .15f), z_scar(0, d, b, 4, .10f), z_scar(0, d, c, 4, .10f), z_scar(1, d, m, 7, .15f), z_scar(1, d, e, 4, .10f); if (k) z_scar(2, d, t, 6, .16f), z_scar(0, d, h, 5, .16f); }
}
static const Ring k_zeus_long[6] = {{1.80f, 1.50f, 1.40f, -.05f, -.05f, -.05f}, {2.22f, 2.10f, 1.62f, -1.25f, -1.25f, -1.25f}, {2.50f, 2.46f, 1.76f, -2.70f, -2.70f, -2.75f}, {2.70f, 2.66f, 1.88f, -4.20f, -4.20f, -4.30f}, {2.86f, 2.74f, 2.06f, -5.35f, -5.35f, -5.45f}, {3.06f, 2.80f, 2.24f, -6.45f, -6.40f, -6.55f}};
static const Ring k_zeus_under[4] = {{1.66f, 1.36f, 1.28f, -.05f, -.05f, -.05f}, {1.96f, 1.86f, 1.46f, -1.35f, -1.35f, -1.35f}, {2.18f, 2.14f, 1.60f, -2.80f, -2.80f, -2.85f}, {2.34f, 2.28f, 1.70f, -4.30f, -4.30f, -4.40f}};
static void e_zeus(int k) {
    const int storm = k > 0;
    ep_build(storm ? .14f : .06f, .20f, storm ? .30f : .20f, 0, .04f, storm ? .06f : 0, storm ? .96f : .84f, storm ? 1.06f : 1.0f);
    s_zeus_own = 1, s_el = storm ? .94f : .88f;
    ep_legs(.6f, -9.5f, 0, 0, SK_SILVER); s_el = storm ? 1.06f : 1;
    z_scars(storm);
    ep_skirt(k_zeus_under, 4, 0, 1, 13, .24f, storm ? .16f : .05f, SK_ACCENT, SK_DARK, SK_TRIM);
    if (!storm) z_drape();
    ep_skirt(k_zeus_long, 6, .60f, 1.44f, 17, .30f, storm ? .13f : 0, SK_MAIN, SK_DARK, SK_TRIM);      /* open ahead, over his right leg */
    ep_wear(2.0f, storm ? 3.9f : 3.35f, storm ? .12f : .26f, SK_TRIM), ep_trim(0, .10f, SK_ACCENT), ep_trim(1, .10f, SK_ACCENT);
    PUT(body_hang, for (int i = 1; i < 14; i++) { const float a = 2 * PI * (float)i / 14, t = storm ? 2.95f : 2.68f; ball(ep_at(a, t, storm ? .12f : .26f), ep_n(a, t), i & 1 ? .13f : .20f, 0, PI / 2, 3, i & 1 ? SK_LIGHT1 : SK_ACCENT, 0); });      /* (stones all round it) */
    PUT(body_hang, const V3 o = ep_at(0, 2.7f, storm ? .12f : .24f), n = ep_n(0, 2.7f); disc(o, n, .60f, .52f, .16f, SK_TRIM, SK_ACCENT); z_bolt(add(o, (V3){.08f, .46f, .22f}), (V3){-.15f, -1, 0}, (V3){1, 0, 0}, .92f, .20f, .13f, SK_LIGHT1););
    BOTH {
        ep_on(0, d, 4.55f, 6.25f, .13f, .08f, SK_TRIM), ep_band_on(0, d, 4.60f, .15f, .10f, SK_ACCENT), ep_band_on(0, d, 6.20f, .10f, .09f, SK_ACCENT);
        PUT(h_fore, z_bolt(ep_arm(d, 0, 4.75f, .17f), vx(d, 1, -.10f, 0), AHEAD, 1.35f, .24f, .13f, SK_LIGHT1));
        if (storm || d < 0) ep_on(0, d, 2.85f, 3.25f, storm ? .10f : -.02f, storm ? .08f : -.04f, SK_TRIM), ep_band_on(0, d, 3.05f, storm ? .13f : .0f, .07f, SK_LIGHT1);
        ep_on(1, d, -5.55f, -9.15f, .11f, .14f, SK_TRIM), ep_band_on(1, d, -5.6f, .13f, .11f, SK_ACCENT), ep_band_on(1, d, -9.0f, .16f, .10f, SK_ACCENT);
        PUT(h_shin, z_bolt(ep_leg(d, 0, -5.95f, .15f), (V3){0, -1, -.12f}, (V3){1, 0, 0}, 2.7f, .30f, .16f, SK_LIGHT1); const V3 o = ep_leg(d, 0, -5.2f, .06f); disc(o, (V3){0, .2f, 1}, .46f, .36f, .22f, SK_TRIM, SK_ACCENT); ball(add(o, (V3){0, .03f, .20f}), AHEAD, .20f, 0, PI / 2, 3, SK_LIGHT1, 0));
        side_(J_WRIST, d); const V3 p[3] = {vx(d, -1.3f, 0, 0), vx(d, -.35f, 0, 0), vx(d, .40f, 0, 0)}; const float r[3] = {.64f, .54f, .44f}; worm(p, r, 3, 2, SK_SILVER, -1);
    }
    ep_feet(SK_SILVER, SK_TRIM, SK_TRIM);
    ep_cape(storm ? 2.1f : 2.3f, storm ? 2.9f : 2.45f, storm ? 8.6f : 9.2f, .32f, storm ? 2.6f : .25f, 0, storm ? SK_DARK : SK_ACCENT, storm ? SK_ACCENT : SK_DARK);
    PUT(chest_hang, z_wheel((V3){0, 4.7f, -2.75f}, storm ? 2.35f : 1.95f, storm ? 16 : 12, storm ? 2.5f : 1.55f));
    PUT(h_shoulder, z_eagle(1, storm ? 1.0f : .86f, storm ? (V3){1.95f, 4.35f, .05f} : (V3){1.74f, 3.98f, -.05f}); if (storm) z_eagle(-1, 1.0f, (V3){1.95f, 4.35f, .05f}));
    if (storm) PUT(chest_hang, for (int i = 0; i < 9; i++) { const float a = -2.25f + .56f * (float)i; if (cosf(a) > .2f) continue; z_cloud((V3){sinf(a) * 1.45f, 4.62f - .18f * cosf(a), -.15f + cosf(a) * 1.15f}, .58f + .07f * sinf(3 * (float)i), (float)i); });
    else PUT(h_shoulder, const V3 o = ep_at(1.0f, 9.2f, .22f); disc(o, unit((V3){.4f, .4f, .8f}), .42f, .32f, .18f, SK_TRIM, SK_LIGHT1));

    s_hat = 2, s_bone = SKULL;
    {                                                        /* the crown: a band, laurel towards his temples, bolts ahead */
        V3 p[13]; float r[13];
        for (int i = 0; i < 13; i++) { const float t = -PI + 2 * PI * (float)i / 12; p[i] = (V3){sinf(t) * 1.46f, 1.52f + .20f * cosf(t), -.08f + cosf(t) * 1.50f}, r[i] = .15f; }
        s_tall = 1.5f, worm(p, r, 13, 2, SK_TRIM, -1), s_tall = 1;
        BOTH for (int i = 0; i < 4; i++) for (int u = -1; u <= 1; u += 2) { const float t = (float)d * (1.02f + .44f * (float)i); const V3 n = {sinf(t), 0, cosf(t)}; frond(add((V3){sinf(t) * 1.54f, 1.54f + .20f * cosf(t) + .06f * (float)u, -.08f + cosf(t) * 1.58f}, mul(n, .03f)), add((V3){cosf(t) * -.55f * (float)d, .50f * (float)u + .25f, sinf(t) * .55f * (float)d}, mul(n, .35f)), mul(n, -1), .86f, .25f, .35f, SK_TRIM); }
        for (int i = -2; i <= 2; i++) { const float t = .27f * (float)i, l = (storm ? 2.0f : 1.45f) - .28f * (float)abs(i); z_bolt((V3){sinf(t) * 1.48f, 1.76f, -.08f + cosf(t) * 1.54f}, (V3){.32f * (float)i, 1, .18f}, (V3){i < 0 ? -1 : 1, 0, 0}, l, .20f, .20f, i & 1 ? SK_TRIM : SK_LIGHT1); }
        ball((V3){0, 1.74f, 1.54f}, AHEAD, .20f, 0, PI, 4, SK_LIGHT1, 0);
    }
    {                                                        /* the beard: a full one, its mass first, then locks laid on it from the whiskers inwards, each row over the last */
        const float big = storm ? 1.12f : 1;
        const V3 m[6] = {{0, -.12f, .62f}, {0, -.52f, 1.18f}, {0, -.95f, 1.66f}, {0, -1.55f, 2.08f}, {0, -2.15f * big, 2.38f}, {0, -2.80f * big, 2.50f}};
        const float r[6] = {.55f, .96f, .92f, .70f, .42f, .05f};
        s_wax = (V3){1, 0, 0}, s_tall = .50f, worm(m, r, 6, 2, SK_GLASS, -1), s_wax = (V3){0, 0, 0}, s_tall = 1;
        BOTH {
            const V3 w[4] = {vx(d, 1.05f, .85f, .22f), vx(d, 1.10f, .30f, .34f), vx(d, 1.02f, -.25f, .58f), vx(d, .80f, -.75f, .84f)};      /* whiskers */
            const float q[4] = {.10f, .24f, .32f, .30f};
            worm(w, q, 4, 2, SK_LIGHT2, -1);
            z_lock(vx(d, 1.0f, -.05f, .66f), vx(d, .20f, -1, .62f), vx(d, 1, .15f, .1f), 1.45f * big, .70f, .06f, .32f, .4f, SK_LIGHT2);
            z_lock(vx(d, .78f, -.30f, 1.12f), vx(d, .02f, -1, .84f), vx(d, 1, .1f, 0), 1.50f * big, .62f, .08f, .25f, 1.6f, SK_METAL);
            z_lock(vx(d, .48f, -.22f, 1.44f), vx(d, .02f, -1, .84f), vx(d, 1, 0, .1f), 1.60f * big, .44f, .10f, .25f, 2.6f, SK_LIGHT2);
            z_lock(vx(d, .17f, -.42f, 1.66f), vx(d, .03f, -1, .80f), vx(d, 1, 0, .1f), (d > 0 ? 3.0f : 2.6f) * big, .30f, .10f, .22f, 3.4f + (float)d, d > 0 ? SK_LIGHT2 : SK_METAL);
            z_lock(vx(d, .06f, .20f, 1.44f), vx(d, .85f, -.42f, .10f), vx(d, .35f, -1, -.05f), 1.5f, 1.0f, .04f, .27f, 0, SK_LIGHT2);      /* his moustache, over it, its ends down */
            z_lock(vx(d, .20f, .92f, 1.26f), vx(d, 1, .30f, -.10f), vx(d, .2f, -1, -.4f), .85f, .8f, 0, .12f, 0, SK_LIGHT2);      /* and his brows */
        }
    }
    for (int i = 0; i < 9; i++) { const float a = -1.2f + .30f * (float)i; z_lock((V3){sinf(a) * 1.05f, .95f - .25f * fabsf(a), -.35f - cosf(a) * .85f}, (V3){sinf(a) * .75f, -.45f, -.65f}, DOWN, (storm ? 2.9f : 2.5f) - .3f * fabsf(a), .85f, .16f, .27f, (float)i * 1.3f, i & 1 ? SK_METAL : SK_LIGHT2); }      /* his mane */
}
