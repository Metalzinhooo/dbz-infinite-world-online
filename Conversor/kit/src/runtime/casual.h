/* The driving lesson's clothes (suit.h includes it), whole ones of their own (garment.h).
   The driver's: an open shirt over a white one, short sleeves, jeans. The post boy's: a tee over a purple one with long
   sleeves and a neck, jeans, the cap put on backwards. */
#include "garment.h"
static void suit_driver(void) {
    s_box = 1;
    s_hem = .25f, s_open = 3.20f, s_ease = 0, s_neck = 0, s_collar_v = .670f;
    s_body_v[0] = .252f, s_body_v[1] = .655f;
    sheets(shirt_body, 2, 24, P_WHOLE, 1, body_hang);
    sheets(shirt_inside, 2, 2, SK_DARK, -1, body_hang);
    sheets(neck_inside, 2, 3, SK_DARK, 1, body_hang);
    sheets(collar, 2, 6, P_WHOLE, -1, body_hang);
    sheets(collar, 2, 6, SK_DARK, 1, body_hang);
    sheets(neck_skin, 1, 3, SK_GLOW, 1, body_hang);
    sheets(under_shirt, 1, 6, SK_LIGHT2, 1, body_hang);
    sheets(under_neck, 1, 1, SK_SILVER, 1, body_hang);
    for (int i = 0; i < 5; i++) button_at(1.30f + 1.12f * (float)i, SK_SILVER);
    sleeves_of(k_short, 7, 10, P_WHOLE, SK_DARK, 0, 1, .665f, .755f);
    s_jeans_hem = -1.3f, jeans_of(.765f, .995f), s_jeans_hem = 0;
    s_box = 0;
}
static const V3 k_cap = {0, .98f, -.22f};
/* how far his skull goes from there: up from level by .2 (-.1 to 1.5), around from ahead (0) to behind (8) */
static const float k_skull[9][9] = {
    {.98f, .98f, 1.0f, 1.03f, 1.07f, 1.15f, 1.29f, 1.47f, 1.52f}, {.98f, .98f, 1.0f, 1.03f, 1.07f, 1.15f, 1.32f, 1.48f, 1.52f}, {.96f, .97f, 1.0f, 1.05f, 1.08f, 1.16f, 1.34f, 1.50f, 1.53f},
    {.95f, .96f, 1.0f, 1.06f, 1.11f, 1.19f, 1.36f, 1.48f, 1.51f}, {.95f, .97f, 1.02f, 1.10f, 1.18f, 1.22f, 1.36f, 1.47f, 1.50f}, {1.0f, 1.01f, 1.08f, 1.13f, 1.21f, 1.25f, 1.34f, 1.40f, 1.41f},
    {1.10f, 1.09f, 1.11f, 1.14f, 1.22f, 1.25f, 1.31f, 1.35f, 1.38f}, {1.12f, 1.12f, 1.14f, 1.17f, 1.23f, 1.26f, 1.27f, 1.28f, 1.30f}, {1.24f, 1.24f, 1.24f, 1.24f, 1.24f, 1.24f, 1.24f, 1.24f, 1.24f}};
static float cap_rim(float t) { const float c = cosf(t); return c > 0 ? .14f + .14f * c : .14f + .16f * c; }      /* where its edge is: over the brow, low at the nape */
static V3 cap_at(float t, float e, float out) {              /* t around from his front, e up from level (to pi/2) */
    float f = fabsf(atan2f(sinf(t), cosf(t))) / PI * 8, g = (e + .1f) / .2f;
    f = f > 7.999f ? 7.999f : f;
    g = g < 0 ? 0 : g > 7.999f ? 7.999f : g;
    const int i = (int)f, j = (int)g;
    f -= (float)i; g -= (float)j;
    f = f * f * (3 - 2 * f);
    const float skull = (k_skull[j][i] * (1 - f) + k_skull[j][i + 1] * f) * (1 - g) + (k_skull[j + 1][i] * (1 - f) + k_skull[j + 1][i + 1] * f) * g;
    const float r = skull + .09f + .07f * sinf(2 * (e < 0 ? 0 : e)) + out, c = cosf(e);      /* (a crown of cloth, a little fuller) */
    return add(k_cap, (V3){sinf(t) * c * r, sinf(e) * r, cosf(t) * c * r});
}
#define HOLE .44f
static Spot cap_front(float a, float b) {                    /* around the opening over the brow */
    const float t = (a * 2 - 1) * .62f, h = fabsf(t) < HOLE ? .50f * sqrtf(1 - t * t / (HOLE * HOLE)) : 0, e0 = cap_rim(t) + h;
    return (Spot){cap_at(t, e0 + (PI / 2 - e0) * b, 0), .99f, .70f};
}
static Spot cap_rest(float a, float b) {
    const float t = .62f + (2 * PI - 1.24f) * a, e0 = cap_rim(t);
    return (Spot){cap_at(t, e0 + (PI / 2 - e0) * b, 0), .5f + .5f * (t / (2 * PI)), .81f - .18f * b};
}
static Spot cap_strap(float a, float b) {
    const float t = (a * 2 - 1) * (HOLE + .04f);
    return (Spot){cap_at(t, cap_rim(t) + .13f * b, .025f), 0, 0};
}
static Spot cap_hole_edge(float a, float b) {                /* white around the opening */
    const float g = PI * a, r = HOLE + .05f * b, t = -cosf(g) * r;
    return (Spot){cap_at(t, cap_rim(t) + sinf(g) * (.50f + .06f * b), .02f), 0, 0};
}
static Spot cap_panel(float a, float b) {                    /* the white one, that is ahead when the cap is */
    const float s = a * 2 - 1, t = PI + s * (.80f - .18f * b * b), e = cap_rim(PI) + .03f + 1.02f * b;
    return (Spot){cap_at(t, e, .02f), .005f + .49f * a, .81f - .182f * b};
}
static Spot cap_brim(float a, float b) {
    const float s = a * 2 - 1, t = PI + s * .92f, l = 1.05f * powf(1 - s * s * s * s, .6f);
    const V3 o = cap_at(t, cap_rim(t) + .02f, -.03f);
    return (Spot){{o.x + sinf(t) * l * b * .30f, o.y - (.10f + .30f * s * s) * l * b * b - .05f * b, o.z - l * b}, 0, 0};
}
static Spot cap_under(float a, float b) { Spot s = cap_brim(a, b); s.p.y -= .05f; return s; }
static Spot cap_lip(float a, float b) { Spot s = cap_brim(a, 1); s.p.y -= .05f * b; return s; }
static void suit_postboy(void) {
    s_hem = .55f, s_open = 0, s_ease = 0, s_neck = .33f;
    s_body_v[0] = .252f, s_body_v[1] = .525f;
    sheets(shirt_body, 2, 24, P_WHOLE, 1, body_hang);
    sheets(shirt_inside, 2, 2, SK_DARK, -1, body_hang);
    sheets(neck_band, 2, 1, SK_DARK, 1, body_hang);
    sheets(high_neck, 2, 3, SK_TRIM, 1, body_hang);
    sleeves_of(k_short, 7, 10, P_WHOLE, SK_DARK, .003f, .497f, .532f, .620f);
    sleeves_of(k_long, 11, 20, P_WHOLE, SK_TRIM, .503f, .997f, .532f, .620f);
    s_jeans_hem = -1.2f, jeans_of(.8155f, .996f), s_jeans_hem = 0;
    s_bone = HEAD;
    sheet(cap_front, 7, P_WHOLE, 1);
    sheet(cap_rest, 7, P_WHOLE, 1);
    sheet(cap_strap, 1, SK_LIGHT2, 1);
    sheet(cap_hole_edge, 1, SK_LIGHT2, -1);
    sheet(cap_panel, 6, P_WHOLE, 1);
    sheet(cap_brim, 4, SK_ACCENT, 1);
    sheet(cap_under, 4, SK_ACCENT, -1);
    sheet(cap_lip, 1, SK_ACCENT, 1);
    disc(cap_at(0, PI / 2, -.01f), UP, .13f, .09f, .07f, SK_SILVER, SK_SILVER);
    for (int d = -1; d <= 1; d += 2) {
        const V3 p = cap_at((float)d * .62f, .98f, -.01f);
        disc(p, unit(sub(p, k_cap)), .075f, .06f, .04f, SK_LIGHT2, SK_LIGHT2);
    }
}
static void suit_none(void) {}
