/* The eleven epics of Olympus (legend_wear.h includes it), each a model of its own made of epicas_kit.h; k his form */
#define NONE -1
static struct { float slot; } s_ek;
static Spot ep_cheek(float a, float b) {                     /* from the ear to the slot of the face, and down past the chin */
    const float t0 = s_ek.slot + (.66f - s_ek.slot) * smooth(.16f, .42f, .95f - 1.75f * b), low = -.80f + 1.05f * smooth(.10f, 1.0f, a), y = .95f - (.95f - low) * b, t = t0 + (1.72f - t0) * a;
    const float in = .10f * smooth(.1f, -.8f, y) * (1 - a);
    return (Spot){{sinf(t) * (1.31f - in), y, -.10f + cosf(t) * (1.43f - in)}, a, b};
}
static Spot ep_cheek_l(float a, float b) { return ep_cheek(a, b); }
static Spot ep_cheek_r(float a, float b) { Spot s = ep_cheek(a, b); s.p.x = -s.p.x; return s; }
static Rail ep_cheek_rim(float q) {                          /* down the slot, back along the bottom */
    const Spot s = q < .6f ? ep_cheek(0, q / .6f) : ep_cheek((q - .6f) / .4f, 1);
    return (Rail){s.p, unit((V3){s.p.x, 0, s.p.z})};
}
static Rail ep_cheek_rim_r(float q) { Rail r = ep_cheek_rim(q); r.o.x = -r.o.x, r.u.x = -r.u.x; return r; }
static void ep_cheeks(int color, int trim, float slot, int nose) {      /* the cheeks of a helm; its nose piece */
    s_ek.slot = slot, s_bone = SKULL;
    sheets(ep_cheek_l, 1, 8, color, -1, NULL), sheets(ep_cheek_r, 1, 8, color, 1, NULL);
    s_lining = .07f, sheets(ep_cheek_l, 1, 8, SK_DARK, 1, NULL), sheets(ep_cheek_r, 1, 8, SK_DARK, -1, NULL), s_lining = 0;
    fur(ep_cheek_rim, 1, .055f, 0, trim, NULL), fur(ep_cheek_rim_r, 1, .055f, 0, trim, NULL);
    fur(ep_cap_rim, 2, .06f, 0, trim, NULL);
    if (nose) { const V3 p[3] = {{0, 1.05f, 1.36f}, {0, .60f, 1.42f}, {0, .16f, 1.50f}}; const float r[3] = {.10f, .11f, .15f}; s_wax = (V3){1, 0, 0}, s_tall = .5f, worm(p, r, 3, 2, trim, -1), s_tall = 1, s_wax = (V3){0, 0, 0}; }
}
static void ep_build(float pec, float abs_, float lat, float breast, float waist, float big, float arms, float legs) { s_eb = (EpBuild){pec, abs_, lat, breast, waist, big}, s_ea = arms, s_el = legs, s_hat = 0, s_foot = 1, s_zeus_own = 0, s_nape = 0, s_tucked = 0, s_thighs = 0, s_enk = .60f, s_wax = (V3){0, 0, 0}, s_tall = 1; }
/* a belt that lies on him, its clasp */
static void ep_belt(float at, float wide, int color, int trim, int clasp) {
    ep_wear(at - wide / 2, at + wide / 2, .13f, color), ep_trim(0, .055f, trim), ep_trim(1, .055f, trim);
    if (clasp >= 0) PUT(body_hang, const V3 o = ep_at(0, at, .10f), n = ep_n(0, at); disc(o, n, .40f, .34f, .14f, trim, clasp));
}
/* ---- 26, Medusa: dark green from head to foot, all scales, plates down her belly, a tail behind; serpents wound about her head,
   mouths open. METAL her hide, GLASS and ACCENT its scales, light and dark, LIGHT2 belly and fangs, MAIN what covers her chest,
   LIGHT1 eyes, GLOW mouths */
static void viper(V3 o, V3 v, V3 up, float r, int color) {   /* a serpent's head, its mouth open */
    v = unit(v), up = unit(sub(up, mul(v, dot(up, v))));
    const V3 x = cross(up, v), hi = unit(add(v, mul(up, .22f))), lo = unit(sub(v, mul(up, .62f))), keep = s_wax;
    const V3 a[5] = {sub(o, mul(v, r * .5f)), add(o, mul(hi, r * .55f)), add(o, mul(hi, r * 1.5f)), add(o, mul(hi, r * 2.5f)), add(o, mul(hi, r * 3.2f))}, b[4] = {o, add(o, mul(lo, r * .9f)), add(o, mul(lo, r * 1.9f)), add(o, mul(lo, r * 2.7f))};
    const float ra[5] = {r * .95f, r * 1.45f, r * 1.30f, r * .85f, r * .30f}, rb[4] = {r * .8f, r * 1.0f, r * .75f, r * .25f};
    s_wax = x, s_tall = .62f, worm(a, ra, 5, 1, color, SK_GLOW), s_tall = .40f, worm(b, rb, 4, 1, color, -1), s_tall = 1;
    const V3 m[3] = {add(o, mul(v, r * .5f)), add(o, mul(unit(add(hi, lo)), r * 1.0f)), add(o, mul(unit(add(hi, lo)), r * 1.5f))};
    const float rm[3] = {r * .8f, r * .75f, r * .3f};
    worm(m, rm, 3, 1, SK_GLOW, -1), s_wax = keep;
    const int seg = s_seg;
    s_seg = 6;
    BOTH {
        horn(add(a[3], add(mul(x, (float)d * r * .45f), mul(up, -r * .25f))), sub(mul(v, .15f), up), v, r * 1.0f, .3f, r * .20f, r * .20f, 2, SK_LIGHT2);
        ball(add(a[2], add(mul(x, (float)d * r * .95f), mul(up, r * .45f))), up, r * .34f, 0, PI, 3, SK_LIGHT1, 0);
    }
    s_seg = seg;
}
static V3 ep_scalp(float a, float u, float r) { return (V3){sinf(a) * cosf(u) * r, .98f + sinf(u) * r, -.20f + cosf(a) * cosf(u) * r}; }
static void serpent_hair(int i, float a1, float u1, float turn, float lift, float r, int color) {      /* wound over her head, then out of it: where its head is */
    enum { P = 13 };
    V3 p[P];
    float q[P];
    const int first = s_nstrip;
    const float g = 1.9f * (float)i, layer = 1.20f + .07f * (float)(i % 3);
    for (int k = 0; k < P; k++) {
        const float t = (float)k / (P - 1), back = 1 - t, a = a1 - turn * back * (1 - .25f * back), out = smooth(.52f, 1, t);
        float u = u1 + (.34f + .20f * sinf(g)) * back + .24f * sinf(g + 7.5f * t) * back + .30f * sinf(PI * smooth(.5f, 1, t)) * (i & 1 ? 1 : -.6f);
        if (cosf(a) > .35f && u < .42f && out < .9f) u = .42f;      /* (none over her face) */
        p[k] = ep_scalp(a, u, layer + lift * out), q[k] = r * (k ? 1.05f - .30f * t : .7f);
    }
    s_rows_of = 2, worm(p, q, P, 2, color, -1), s_rows_of = 1;
    const int many = s_nstrip - first;
    if (lift > 0) {
        const V3 out = unit(sub(p[P - 1], (V3){0, .98f, -.20f})), way = unit(sub(p[P - 1], p[P - 2]));
        viper(p[P - 1], add(add(mul(out, .9f), mul(way, .5f)), (V3){0, -.10f, .35f}), UP, r * .92f, color);
        for (int s = first; s < s_nstrip; s++) for (int e = 0; e < s_strip[s].nv; e++) { const float at = s < first + many ? ((float)(s - first) + s_strip[s].uv[e][1]) / (float)many * .9f : .9f + .1f * s_strip[s].uv[e][1]; s_strip[s].uv[e][0] += 4 * floorf(1 + 1020 * at); }      /* (how far along it its picture is: its v tells how it moves) */
        for (int s = first; s < s_nstrip; s++) { s_strip[s].wave = 100 + i; for (int e = 0; e < s_strip[s].nv; e++) { const V3 v = sub(s_strip[s].p[e], (V3){0, .98f, -.20f}); const float l = (sqrtf(dot(v, v)) - 1.42f) / 1.1f; s_strip[s].uv[e][1] = l < 0 ? 0 : l > 1 ? 1 : l; } }      /* (they live: skins3d.c, serpent) */
    } else for (int s = first; s < s_nstrip; s++) for (int e = 0; e < s_strip[s].nv; e++) s_strip[s].uv[e][1] = ((float)(s - first) + s_strip[s].uv[e][1]) / (float)many;
    ep_onto(first, color, color == SK_ACCENT ? EA_S0 : color == SK_METAL ? EA_S1 : EA_S2);
}
static const Ring k_med_skirt[5] = {{1.80f, 1.46f, 1.54f, -.10f, -.10f, -.10f}, {2.36f, 1.90f, 2.02f, -1.55f, -1.55f, -1.55f}, {2.66f, 2.14f, 2.30f, -3.30f, -3.30f, -3.35f}, {2.82f, 2.26f, 2.48f, -5.20f, -5.20f, -5.30f}, {3.02f, 2.42f, 2.72f, -7.0f, -7.0f, -7.1f}};
static void e_medusa(int k) {
    (void)k;
    ep_build(0, 0, -.16f, .36f, .24f, -.07f, .70f, .82f), s_foot = .78f, s_enk = .72f;
    ep_skin_pic(SK_SILVER, .50f, .10f);
    PIC(EA_WIDE3, SK_MAIN, ep_wear_(3.9f, 8.3f, .08f, SK_MAIN, -.5f, -.6f, 0, 0, -PI, PI)); ep_trim(1, .075f, SK_GLASS);      /* closer scales over her chest */
    for (int i = 0; i < 8; i++) PIC(EA_S3, SK_LIGHT2, ep_wear_(.05f + .49f * (float)i, .46f + .49f * (float)i, .06f, SK_LIGHT2, 0, 0, 0, 0, -.40f + .015f * (float)i, .40f - .015f * (float)i));      /* the plates of her belly */
    BOTH {
        PUT(h_fore, for (int i = 0; i < 3; i++) horn(ep_arm(d, -PI * .5f, 4.5f + .5f * (float)i, .0f), vx(d, -.7f, .1f, -1), UP, .62f - .1f * (float)i, .3f, .10f, .16f, 3, SK_LIGHT2));
        PUT(h_shin, horn(ep_leg(d, 0, -4.9f, -.02f), (V3){0, .8f, 1}, UP, .5f, .3f, .22f, .16f, 3, SK_LIGHT2));
    }
    PIC(EA_T3, SK_METAL, ep_feet(SK_METAL, SK_ACCENT, NONE));
    BOTH { side_(J_ANKLE, d); for (int i = -1; i <= 1; i++) horn((V3){.27f * (float)i, -.72f, 1.85f - .12f * (float)abs(i)}, (V3){.2f * (float)i, .05f, 1}, DOWN, .62f, .7f, .14f, .16f, 3, SK_LIGHT2); }
    PUT(h_hips, V3 p[9]; float r[9]; static const float t[9][4] = {{0, .10f, -.75f, .95f}, {0, -.9f, -1.75f, .92f}, {.2f, -2.5f, -2.55f, .80f}, {.6f, -4.3f, -3.0f, .68f}, {.7f, -6.1f, -3.4f, .56f}, {.1f, -7.5f, -4.3f, .45f}, {-1.1f, -8.0f, -5.4f, .33f}, {-2.3f, -7.4f, -6.1f, .20f}, {-2.9f, -6.3f, -6.2f, .03f}};
        for (int i = 0; i < 9; i++) p[i] = (V3){t[i][0], t[i][1], t[i][2]}, r[i] = t[i][3]; s_wax = (V3){1, 0, 0}; PIC(EA_WIDE2, SK_METAL, PIC(EA_S3, SK_LIGHT2, worm(p, r, 9, 3, SK_METAL, SK_LIGHT2))); s_wax = (V3){0, 0, 0};
        for (int i = 0; i < 13; i++) { const float q = .5f + .55f * (float)i; const V3 c = ep_spline(p, 9, q), w = unit(sub(ep_spline(p, 9, q + .1f), c)), b = unit(cross(w, (V3){1, 0, 0})), up = b.z < 0 ? b : mul(b, -1); const int j = (int)q; const float e = r[j] + (r[j + 1] - r[j]) * (q - (float)j); horn(add(c, mul(up, e * .80f)), add(up, mul(w, .9f)), w, e * 1.0f + .12f, .5f, e * .22f, e * .40f, 3, i & 1 ? SK_GLASS : SK_ACCENT); });
    /* a queen: a long skirt in two halves, open ahead and for her tail; gold at her neck, her hips, her arms, her brow */
    PIC(EA_WIDE, SK_MAIN, ep_skirt(k_med_skirt, 5, .60f, .93f, 17, .26f, 0, SK_MAIN, SK_DARK, SK_TRIM), ep_skirt(k_med_skirt, 5, 1.07f, 1.40f, 17, .26f, 0, SK_MAIN, SK_DARK, SK_TRIM));
    PIC(EA_T2, SK_TRIM, ep_wear(1.44f, 2.06f, .13f, SK_TRIM)); ep_trim(0, .055f, SK_TRIM), ep_trim(1, .055f, SK_TRIM); PUT(body_hang, const V3 o = ep_at(0, 1.75f, .10f), n = ep_n(0, 1.75f); disc(o, n, .40f, .34f, .14f, SK_TRIM, SK_LIGHT1));
    BOTH PIC(EA_T0, SK_TRIM, ep_on(0, d, 2.5f, 3.0f, .07f, .07f, SK_TRIM));
    BOTH { PIC(EA_T0, SK_TRIM, ep_on(0, d, 5.6f, 6.3f, .07f, .06f, SK_TRIM)); ep_band_on(0, d, 5.95f, .09f, .06f, SK_LIGHT1); }
    for (int j = 0; j < 9; j++) { const float th = -.80f + .20f * (float)j; PUT(chest_hang, ball(ep_at(th, 9.5f - .9f * cosf(th * 1.4f), .10f), ep_n(th, 9.0f), j == 4 ? .24f : .14f, 0, PI, 4, j == 4 ? SK_LIGHT1 : SK_TRIM, 0)); }

    s_hat = 5, s_bone = SKULL;
    ball((V3){0, .98f, -.20f}, unit((V3){0, .75f, -1}), 1.20f, 0, 1.92f, 7, SK_ACCENT, 0);
    { V3 p[9]; float r[9]; for (int i = 0; i < 9; i++) { const float t = -1.35f + 2.7f * (float)i / 8; p[i] = (V3){sinf(t) * 1.16f, 1.26f - .16f * cosf(t) * cosf(t), -.02f + cosf(t) * 1.14f}, r[i] = .085f; } worm(p, r, 9, 2, SK_TRIM, -1); }      /* her diadem */
    ball((V3){0, 1.12f, 1.15f}, AHEAD, .16f, 0, PI, 4, SK_LIGHT1, 0);
    static const float to[24][3] = {{1.25f, .10f, 1.5f}, {-1.25f, .16f, -1.5f}, {1.85f, -.12f, 1.3f}, {-1.85f, -.08f, -1.4f}, {2.55f, .10f, 1.6f}, {-2.55f, .05f, -1.6f}, {3.14f, -.10f, 1.5f}, {.62f, .72f, 1.7f}, {-.58f, .78f, -1.7f}, {1.25f, .62f, -1.6f}, {-1.30f, .66f, 1.6f}, {2.10f, .58f, 1.5f}, {-2.10f, .55f, -1.5f}, {.05f, 1.02f, 1.9f}, {1.45f, 1.12f, -1.5f}, {-1.60f, 1.10f, 1.5f}, {3.10f, .75f, -1.7f}, {1.75f, -.50f, 1.2f}, {-1.75f, -.52f, -1.2f}, {2.30f, -.42f, -1.3f}, {-2.35f, -.40f, 1.3f}, {2.85f, -.62f, 1.2f}, {-2.85f, -.60f, -1.2f}, {1.35f, -.30f, -1.0f}};
    for (int i = 0; i < 24; i++) serpent_hair(i, to[i][0], to[i][1], to[i][2], .62f + .16f * (float)(i % 3), .185f, i % 3 == 0 ? SK_ACCENT : i % 3 == 1 ? SK_METAL : SK_GLASS);
    for (int i = 0; i < 9; i++) serpent_hair(i, -1.3f + .75f * (float)i, .45f + .28f * (float)(i % 3), i & 1 ? 2.4f : -2.4f, 0, .20f, i % 3 == 0 ? SK_GLASS : i % 3 == 1 ? SK_ACCENT : SK_METAL);      /* those that do not show their heads */
}
/* ---- 25, Perseus: a short white tunic on one shoulder, a blue half cloak, Hermes' winged cap and sandals, the harpe at his hip, a
   mirror for a shield on his arm, and the bag that something still moves in. ACCENT blue, GLASS leather, GLOW snake */
static void e_perseus(int k) {
    (void)k;
    ep_build(.20f, .10f, .16f, 0, .04f, 0, .90f, .92f);
    s_thighs = 1, s_tucked = .16f, ep_skin_pic(SK_SILVER, .52f, .15f), ep_drawers(SK_ACCENT, SK_TRIM), s_tucked = 0;
    PIC(EA_WIDE2, SK_MAIN, ep_wear_(.2f, 6.6f, .08f, SK_MAIN, 0, -.3f, 0, 2.9f, -PI, PI)); ep_trim(1, .08f, SK_ACCENT);
    {                                                        /* a gold thread at its edge */
        static const float hem[5][2] = {{1.05f, 8.55f}, {.55f, 7.35f}, {.05f, 6.05f}, {-.55f, 4.65f}, {-1.15f, 3.7f}};
        ep_ribbon_(hem, 5, 0, 1, .10f, .125f, .2f, SK_TRIM);
    }
    PIC(EA_WIDE, SK_MAIN, ep_skirt(k_ep_short, 3, 0, 1, 15, .22f, 0, SK_MAIN, SK_METAL, SK_ACCENT));
    PIC(EA_S1, SK_GLASS, ep_belt(2.3f, .9f, SK_GLASS, SK_TRIM, SK_TRIM));
    PIC(EA_S1, SK_GLASS, RIBBON(0, -1, .40f, .10f, 0, SK_GLASS, {1.10f, 9.3f}, {.60f, 7.4f}, {-.10f, 5.0f}, {-.85f, 3.1f}, {-1.45f, 2.2f}));      /* the baldric */
    PIC(EA_BIG, SK_ACCENT, ep_cape(1.80f, 1.60f, 6.4f, .24f, .7f, .35f, SK_ACCENT, SK_DARK));
    PUT(h_shoulder, const V3 o = ep_at(1.10f, 8.5f, .10f); disc(o, unit((V3){.5f, .6f, .6f}), .38f, .30f, .16f, SK_TRIM, SK_LIGHT1));
    PIC(EA_T3, SK_ACCENT, RIBBON(0, 1, .55f, .13f, 0, SK_ACCENT, {1.0f, 8.3f}, {1.30f, 9.0f}, {1.75f, 9.2f}, {2.2f, 8.9f}));
    BOTH { PIC(EA_S1, SK_GLASS, ep_on(0, d, 4.9f, 6.1f, .05f, .05f, SK_GLASS)); ep_band_on(0, d, 4.95f, .07f, .06f, SK_TRIM), ep_band_on(0, d, 6.0f, .07f, .06f, SK_TRIM); }
    ep_lacing(-5.9f, SK_GLASS), ep_feet(SK_SILVER, SK_GLASS, SK_GLASS);
    BOTH PUT(h_shin, const V3 o = ep_leg(d, PI / 2, -8.7f, .05f); ep_wing(o, vx(d, .55f, 1, -.55f), vx(d, .3f, -.2f, -1), vx(d, 1, 0, .3f), 2.1f, 5, P_PART + EA_S2, P_PART + EA_S2));
    PUT(h_fore, const V3 o = ep_arm(1, -PI / 2, 5.2f, .10f); ep_shield(ep_arm(1, 0, 5.2f, .16f), UP, 1.35f, P_PART + EA_BIG2, P_PART + EA_S0, P_PART + EA_S1); (void)o; ball(ep_arm(1, 0, 5.2f, .42f), UP, .30f, 0, PI / 2, 4, SK_TRIM, 0));
    PUT(h_hips, const V3 o = {2.0f, .05f, .35f}, v = unit((V3){.22f, -1, -.35f});      /* the harpe: a straight blade, its hook ahead */
        rod(sub(o, mul(v, 1.0f)), o, .13f, SK_GLASS); ball(sub(o, mul(v, 1.05f)), UP, .20f, 0, PI, 4, SK_TRIM, 0); s_wax = (V3){1, 0, 0};
        rod(add(o, (V3){0, 0, -.42f}), add(o, (V3){0, 0, .42f}), .11f, SK_TRIM);
        const V3 q[5] = {o, add(o, mul(v, 1.2f)), add(o, mul(v, 2.4f)), add(o, mul(v, 3.3f)), add(o, mul(v, 4.0f))}; const float r[5] = {.07f, .07f, .07f, .06f, .01f}; s_tall = 3.2f; worm(q, r, 5, 2, P_PART + EA_S3, -1); s_tall = 1; s_wax = (V3){0, 0, 0};
        horn(add(o, mul(v, 2.3f)), unit((V3){0, -.35f, 1}), DOWN, 1.9f, 1.5f, .06f, .24f, 7, P_PART + EA_S3);
        rod((V3){1.55f, -.1f, .30f}, o, .10f, SK_GLASS));
    PUT(h_hips, const V3 o = {-1.95f, -.55f, .35f}; s_shape.y = 1.15f; PIC(EA_S1, SK_GLASS, ep_globe(o, .72f, .25f, 7, SK_GLASS)); s_shape.y = 1;
        ring(add(o, (V3){0, .66f, 0}), UP, -.10f, .10f, .30f, .08f, SK_TRIM); rod(add(o, (V3){0, .6f, 0}), (V3){-1.55f, .75f, .30f}, .07f, SK_GLASS);
        for (int i = 0; i < 4; i++) snake(add(o, (V3){.10f * cosf(1.6f * (float)i), .55f, .10f * sinf(1.6f * (float)i)}), (V3){-.5f + .5f * cosf(1.6f * (float)i), 1, .7f * sinf(1.6f * (float)i)}, (V3){-1, -.8f, .4f}, .85f, 1.7f, .10f, .10f, (float)i, P_PART + EA_T0, SK_LIGHT2, NONE));
    s_hat = 1;
    PIC(EA_WIDE3, SK_TRIM, ep_cap(1.12f, .98f, .55f, .06f, -.05f, SK_TRIM, SK_GLASS));
    BOTH { s_bone = SKULL; ep_wing(vx(d, 1.26f, 1.35f, -.05f), vx(d, .55f, 1, -.35f), vx(d, .25f, -.1f, -1), vx(d, 1, .1f, .1f), 2.5f, 6, P_PART + EA_S2, P_PART + EA_S2); }
}
/* ---- 24, Atlas: bare to the waist, mountains grown on his shoulders, the sphere of heaven on his back in its rings of gold */
static void ep_rock(V3 o, V3 ax, float r, float seed, int color) {
    ax = unit(ax);
    const V3 u = unit(cross(fabsf(ax.y) > .9f ? AHEAD : UP, ax)), v = cross(ax, u);
    V3 at[4][6];
    static const float h[4] = {-.35f, .25f, .75f, 1.05f}, w[4] = {.95f, 1, .66f, .12f};
    for (int i = 0; i < 4; i++) for (int j = 0; j < 6; j++) { const float g = 2 * PI * (float)j / 6 + .3f * sinf(seed + (float)i), e = 1 + .22f * sinf(seed * 3 + (float)(j * 5 + i * 7)); at[i][j] = add(o, add(mul(ax, r * h[i] * (1 + .15f * sinf(seed + (float)j))), add(mul(u, cosf(g) * r * w[i] * e), mul(v, sinf(g) * r * w[i] * e)))); }
    for (int i = 0; i < 3; i++) for (int j = 0; j < 6; j++) {
        Strip *s = strip_new(color, 4);
        s->p[0] = at[i][j], s->p[1] = at[i + 1][j], s->p[2] = at[i][(j + 1) % 6], s->p[3] = at[i + 1][(j + 1) % 6];
        V3 n = unit(cross(sub(s->p[2], s->p[0]), sub(s->p[1], s->p[0])));
        if (dot(n, sub(s->p[0], o)) < 0) n = mul(n, -1);
        for (int e = 0; e < 4; e++) s->n[e] = n, s->uv[e][0] = .62f * fr1(seed * 3.7f + .37f * (float)j) + .38f * (float)(e >> 1), s->uv[e][1] = .62f * fr1(seed * 1.9f + .43f * (float)i) + .38f * (float)(e & 1);
        wind(s);
    }
}
/* his beard, on the very lines of his jaw (from his head's mesh: how far to his side, up, ahead): seven places from the chin to
   the ear, each at its upper edge, its middle and the jaw's; it hangs from there in locks */
static float s_eb_in;
static V3 ep_jaw(float s, float row) {                       /* s 0 the chin, 6 the ear; row 0 to 2 */
    static const V3 k[7][3] = {{{0, -.23f, 1.34f}, {0, -.50f, 1.26f}, {0, -.79f, 1.08f}}, {{.19f, -.19f, 1.28f}, {.20f, -.44f, 1.19f}, {.20f, -.73f, 1.00f}}, {{.31f, -.05f, 1.26f}, {.32f, -.29f, 1.14f}, {.33f, -.58f, .88f}}, {{.45f, .00f, 1.12f}, {.46f, -.21f, 1.02f}, {.45f, -.43f, .86f}},
        {{.56f, .12f, .98f}, {.55f, -.09f, .88f}, {.54f, -.32f, .69f}}, {{.62f, .32f, .80f}, {.61f, .10f, .70f}, {.59f, -.16f, .52f}}, {{.645f, .58f, .70f}, {.65f, .34f, .60f}, {.64f, .10f, .46f}}};
    V3 r[3];
    for (int i = 0; i < 3; i++) { const V3 p[7] = {k[0][i], k[1][i], k[2][i], k[3][i], k[4][i], k[5][i], k[6][i]}; r[i] = ep_spline(p, 7, s); }
    return ep_spline(r, 3, row);
}
static Spot ep_beard_at(float a, float b) {
    const float d = a < .5f ? -1 : 1, s = fabsf(a * 2 - 1) * 6, lock = fabsf(2 * fr1(a * 11 + .5f) - 1), long_ = .62f * powf(smooth(5.6f, .2f, s), 1.3f) + .05f;
    const float fat = .075f * smooth(0, .16f, b) * (1 - s_eb_in) - .03f * (b < .02f), row = b < .62f ? 2 * b / .62f : 2, down = b < .62f ? 0 : (b - .62f) / .38f;
    V3 p = ep_jaw(s, row);
    const V3 out = unit((V3){p.x * 1.5f, -.25f * smooth(1, 2, row), .25f + .75f * p.z});
    p = add(p, mul(out, fat * (1 - .7f * down) + .035f * (lock - .5f) * smooth(.2f, .7f, b) * (1 - s_eb_in)));
    p.y -= down * long_ * (.55f + .45f * lock), p.x *= 1 - .22f * down, p.z += .10f * down * long_ - s_eb_in * .10f * (1 - down);
    return (Spot){{p.x * d, p.y, p.z}, fr1(a * 11 / 3), b};
}
static void ep_beard(int color) {
    s_bone = SKULL;
    s_eb_in = 0, sheets(ep_beard_at, 3, 9, color, -1, NULL);
    s_eb_in = 1, sheets(ep_beard_at, 3, 9, color, 1, NULL), s_eb_in = 0;
    BOTH { const V3 p[5] = {vx(d, .015f, .09f, 1.45f), vx(d, .12f, .10f, 1.45f), vx(d, .23f, .05f, 1.38f), vx(d, .32f, -.08f, 1.27f), vx(d, .36f, -.27f, 1.16f)}; const float r[5] = {.035f, .062f, .070f, .062f, .015f}; worm(p, r, 5, 2, color, -1); }      /* the hair on his lip */
}
static void e_atlas(int k) {
    (void)k;
    ep_build(-.16f, .20f, .20f, 0, 0, .10f, 1.12f, 1.10f);
    BOTH { side_(J_WRIST, d); const V3 p[3] = {vx(d, -1.3f, 0, 0), vx(d, -.35f, 0, 0), vx(d, .40f, 0, 0)}; const float r[3] = {.64f, .54f, .44f}; worm(p, r, 3, 2, SK_SILVER, -1); }      /* his wrists, up to the game's hands */
    s_thighs = 1, s_tucked = .30f, ep_skin_pic(SK_SILVER, .62f, .22f), ep_drawers(SK_DARK, SK_TRIM), s_tucked = 0;
    static const Ring broad[4] = {{1.80f, 1.50f, 1.56f, -.10f, -.10f, -.10f}, {2.22f, 1.88f, 2.00f, -.70f, -.70f, -.70f}, {2.50f, 2.12f, 2.26f, -1.50f, -1.52f, -1.55f}, {2.72f, 2.28f, 2.42f, -2.75f, -2.85f, -2.95f}};
    PIC(EA_WIDE, SK_ACCENT, ep_skirt(broad, 4, 0, 1, 11, .28f, .06f, SK_ACCENT, SK_DARK, SK_TRIM));
    { static const Ring r[5] = {{1.84f, 1.58f, 1.60f, -.10f, -.10f, -.10f}, {2.26f, 2.00f, 2.04f, -.70f, -.70f, -.70f}, {2.54f, 2.26f, 2.30f, -1.50f, -1.52f, -1.55f}, {2.76f, 2.44f, 2.46f, -2.85f, -2.90f, -2.95f}, {2.90f, 2.50f, 2.60f, -4.3f, -4.3f, -4.3f}};      /* the night sky ahead of him */
      s_thighs = 0, s_apron = 1; PIC(EA_WIDE2, SK_MAIN, ep_skirt(r, 5, .435f, .565f, 1, .04f, 0, SK_MAIN, SK_DARK, SK_TRIM)); s_apron = 0;
      PUT(apron_hang, for (int i = 0; i < 6; i++) { const V3 p = ep_fold(.5f + .27f * sinf(2.1f * (float)i), .30f + .11f * (float)i).p; star5(add(p, (V3){0, .01f, .03f}), unit((V3){p.x * .3f, .1f, 1}), .15f + .05f * (float)(i & 1), SK_LIGHT1); }); }
    PIC(EA_WIDE3, SK_DARK, ep_wear(1.75f, 3.35f, .20f, SK_DARK)); ep_trim(0, .09f, SK_TRIM), ep_trim(1, .09f, SK_TRIM);
    PUT(body_hang, const V3 o = ep_at(0, 2.55f, .14f), n = ep_n(0, 2.55f); disc(o, n, .85f, .80f, .18f, SK_TRIM, SK_MAIN); for (int i = 0; i < 8; i++) { const float a = 2 * PI * (float)i / 8; ball(add(o, (V3){sinf(a) * .60f, cosf(a) * .60f, .20f}), AHEAD, .08f, 0, PI, 3, SK_LIGHT1, 0); } star5(add(o, (V3){0, 0, .20f}), AHEAD, .32f, SK_LIGHT1));
    BOTH { PIC(EA_T2, SK_TRIM, ep_on(0, d, 4.7f, 6.1f, .10f, .08f, SK_TRIM)); ep_band_on(0, d, 4.72f, .12f, .07f, SK_MAIN), ep_band_on(0, d, 6.08f, .10f, .07f, SK_MAIN); PIC(EA_S0, SK_TRIM, ep_on(0, d, 2.9f, 3.35f, .07f, .07f, SK_TRIM)); }
    BOTH PUT(h_shoulder,                                     /* the mountains, snow on their tops */
        ep_rock(vx(d, 1.75f, 4.55f, -.05f), vx(d, .35f, 1, 0), 1.10f, (float)d, P_PART + EA_BIG2); ep_rock(vx(d, 2.45f, 4.45f, .30f), vx(d, .75f, 1, .2f), .72f, 2 + (float)d, P_PART + EA_BIG2); ep_rock(vx(d, 2.25f, 4.45f, -.65f), vx(d, .55f, 1, -.4f), .70f, 5 + (float)d, P_PART + EA_BIG2);
        ep_rock(vx(d, 2.05f, 5.30f, -.05f), vx(d, .35f, 1, 0), .42f, (float)d, P_PART + EA_S2); ep_rock(vx(d, 2.85f, 4.92f, .40f), vx(d, .75f, 1, .2f), .28f, 2 + (float)d, P_PART + EA_S2));
    BOTH { PIC(EA_T0, SK_METAL, ep_on(1, d, -5.7f, -9.2f, .10f, .16f, SK_METAL)); ep_band_on(1, d, -5.7f, .12f, .11f, SK_TRIM), ep_band_on(1, d, -9.0f, .16f, .10f, SK_TRIM); PUT(h_shin, ep_rock(ep_leg(d, 0, -5.5f, .05f), (V3){0, .5f, 1}, .48f, 3 + (float)d, P_PART + EA_BIG2)); }
    ep_feet(SK_SILVER, SK_ACCENT, SK_TRIM);
    PUT(chest_hang, const V3 o = {0, 3.95f, -2.95f};         /* heaven */
        ep_globe(o, 1.78f, 0, 12, P_PART + EA_BIG);
        for (int i = 0; i < 22; i++) { const float y = 1 - 2 * ((float)i + .5f) / 22, r = sqrtf(1 - y * y), a = 2.4f * (float)i; const V3 n = {cosf(a) * r, y, sinf(a) * r}; if (n.z > .6f) continue; if (i % 3) ball(add(o, mul(n, 1.78f)), n, .08f, 0, PI / 2, 2, SK_LIGHT1, 0); else star5(add(o, mul(n, 1.82f)), n, .24f, SK_LIGHT1); }
        ring(o, unit((V3){.40f, 1, .1f}), -.10f, .10f, 1.94f, .11f, P_PART + EA_S0); ring(o, unit((V3){-1, .30f, .2f}), -.10f, .10f, 1.94f, .11f, P_PART + EA_S0); ring(o, unit((V3){.2f, -.5f, 1}), -.08f, .08f, 1.94f, .11f, P_PART + EA_S0);
        BOTH rod(vx(d, 1.2f, 4.3f, -1.1f), vx(d, 1.5f, 4.3f, -2.2f), .16f, SK_TRIM));
    BOTH { static const float p[5][2] = {{2.45f, 7.6f}, {1.9f, 9.4f}, {1.05f, 9.6f}, {.75f, 7.6f}, {.95f, 4.6f}}; ep_ribbon_(p, 5, 0, d, .42f, .13f, 0, P_PART + EA_S3); }      /* the straps it hangs by */
    ep_beard(P_PART + EA_S1);                                /* of his own red */
}
/* ---- 39, Talos: a man of bronze plates, joints dark between them, the one vein of gods' blood from his neck to the nail in his heel */
static void ep_rivets(int legs, int d, float at, float out, int n, int color) {
    s_em.legs = legs, s_em.d = d, s_leg = legs ? d : 0;
    PUT(legs ? h_shin : at > 4 ? h_fore : sleeve_hang, for (int i = 0; i < n; i++) ball(ep_limb(2 * PI * (float)i / (float)n, at, out), UP, .085f, 0, PI, 2, color, 0));
    s_leg = 0;
}
static void e_talos(int k) {
    (void)k;
    ep_build(.30f, 0, .20f, 0, .06f, .04f, 1.0f, 1.0f);
    ep_skin(SK_DARK);
    ep_wear_(5.0f, 10.4f, .20f, SK_MAIN, .25f, -.5f, 0, 0, -PI, PI), ep_trim(0, .10f, SK_TRIM), ep_trim(1, .10f, SK_TRIM);
    for (int i = 0; i < 3; i++) ep_wear(1.35f + 1.18f * (float)i, 2.35f + 1.18f * (float)i, .13f + .02f * (float)i, i & 1 ? SK_ACCENT : SK_MAIN);
    ep_wear(0, 1.2f, .16f, SK_ACCENT), ep_trim(1, .08f, SK_TRIM);
    ep_straps(k_ep_short, 3, 9, .5f, .78f, 1.06f, SK_MAIN, SK_TRIM);
    RIBBON(0, -1, .16f, .235f, 0, SK_TRIM, {0, 9.4f}, {0, 7.4f}, {0, 5.3f});
    for (int e = 0; e < 2; e++) {                            /* the vein, its light within a dark groove */
        const float w = e ? .11f : .24f, o = e ? .25f : .235f;
        const int c = e ? SK_LIGHT1 : SK_DARK;
        RIBBON(0, 1, w, o, 0, c, {.55f, 9.6f}, {.62f, 8.2f}, {.38f, 7.2f}, {.55f, 6.2f}, {.42f, 5.35f});
        RIBBON(0, 1, w, o - .055f, 0, c, {.42f, 5.2f}, {.55f, 4.0f}, {.45f, 2.8f}, {.60f, 1.5f});
        RIBBON(2, 1, w, o - .03f, 0, c, {.55f, -2.1f}, {.70f, -2.9f}, {.50f, -3.6f}, {.62f, -4.3f}); RIBBON(2, 1, w, o + .02f, 0, c, {.62f, -5.5f}, {.80f, -6.4f}, {.95f, -7.4f}, {1.3f, -8.3f}, {1.57f, -8.9f});
    }
    BOTH {
        ep_on(0, d, 1.75f, 3.55f, .20f, .15f, SK_MAIN), ep_band_on(0, d, 3.5f, .16f, .10f, SK_TRIM), ep_rivets(0, d, 3.15f, .19f, 6, SK_TRIM);
        ep_on(0, d, 4.55f, 6.15f, .20f, .14f, SK_MAIN), ep_band_on(0, d, 4.62f, .20f, .10f, SK_TRIM), ep_band_on(0, d, 6.05f, .14f, .09f, SK_TRIM), ep_rivets(0, d, 5.0f, .22f, 6, SK_TRIM);
        ep_on(1, d, -2.0f, -4.25f, .17f, .16f, SK_MAIN), ep_band_on(1, d, -4.2f, .17f, .10f, SK_TRIM);
        ep_on(1, d, -5.3f, -9.0f, .20f, .22f, SK_MAIN), ep_band_on(1, d, -5.35f, .20f, .11f, SK_TRIM), ep_band_on(1, d, -8.9f, .22f, .10f, SK_TRIM), ep_rivets(1, d, -5.8f, .22f, 6, SK_TRIM);
        PUT(h_shoulder, const V3 ax = unit(vx(d, .55f, 1, 0)), o = vx(d, 1.75f, 3.95f, 0); ball(o, ax, 1.42f, 0, 1.35f, 5, SK_MAIN, 0); ring(o, ax, .28f, .46f, 1.36f, .10f, SK_TRIM); ring(o, ax, .98f, 1.10f, .92f, .08f, SK_TRIM);      /* and cogs that stand out of it */
            for (int i = 0; i < 9; i++) { const V3 u = {0, 0, 1}, v = cross(ax, u); const float g = 2 * PI * (float)i / 9; const V3 n = add(mul(u, cosf(g)), mul(v, sinf(g))); block(add(o, add(mul(ax, .37f), mul(n, 1.30f))), n, .17f, .12f, .32f, SK_TRIM, SK_TRIM); } disc(add(o, mul(ax, 1.32f)), ax, .34f, .26f, .24f, SK_TRIM, SK_METAL));
        side_(J_KNEE, d), ball((V3){0, 0, .45f}, AHEAD, .74f, 0, 1.2f, 4, SK_TRIM, 0), ball((V3){0, 0, 1.12f}, AHEAD, .20f, 0, PI, 3, SK_METAL, 0);
        PUT(h_fore, ball(ep_arm(d, 0, 4.15f, -.72f), UP, .80f, 0, PI, 6, SK_ACCENT, 0));
    }
    PUT(h_shin, const V3 o = ep_leg(1, PI / 2, -8.95f, .15f); disc(o, (V3){1, 0, 0}, .26f, .20f, .22f, SK_METAL, SK_METAL); ball(add(o, (V3){.24f, 0, 0}), (V3){1, 0, 0}, .13f, 0, PI, 3, SK_LIGHT1, 0));
    BOTH { side_(J_ANKLE, d); sheets(ep_foot_at, 1, 9, SK_MAIN, 1, NULL); s_shape.y = .62f, ball((V3){0, -.50f, -.20f}, UP, .90f, 0, PI, 5, SK_MAIN, 0), s_shape.y = 1; s_rail = ep_sole, s_fat = .16f, s_tufts = 0, sheets(fur_at, 1, 4, SK_ACCENT, 1, NULL); for (int i = 0; i < 3; i++) s_lace = .32f + .20f * (float)i, s_rail = ep_lace, s_fat = .09f, sheets(fur_at, 1, 4, SK_TRIM, 1, NULL); }
    PUT(chest_hang, for (int i = 0; i < 3; i++) { const float y = 3.15f - .62f * (float)i; block((V3){0, y, -1.35f}, BACK, .95f - .12f * (float)i, .20f, .42f, SK_ACCENT, SK_LIGHT1); });      /* the furnace of Hephaestus */
    s_hat = 4;
    ep_cap(.98f, .60f, -.35f, .05f, -.14f, SK_MAIN, SK_TRIM);
    for (int i = 0; i < 9; i++) { const float a = -.62f + 1.95f * (float)i / 8; const V3 n = {0, cosf(a), -sinf(a)}; block((V3){0, 1 + 1.20f * cosf(a), -.10f - 1.42f * sinf(a)}, n, .13f, .22f, .55f + .30f * sinf(PI * (float)i / 8), i & 1 ? SK_ACCENT : SK_TRIM, SK_TRIM); }
    ep_cheeks(SK_MAIN, SK_TRIM, .50f, 0);
    BOTH ball(vx(d, 1.33f, .80f, .05f), vx(d, 1, 0, 0), .28f, 0, PI / 2, 4, SK_TRIM, 0);
}
/* ---- 23, Hades: the dead king's black robe open on a pale chest, bone at its edges, the crown that hides, the two-pronged
   staff on his back; Cerberus grows a head on him with every other form. LIGHT1 the fire of souls */
static void ep_hound(V3 o, V3 v, V3 up, float s, int fire) {
    v = unit(v), up = unit(sub(up, mul(v, dot(up, v))));
    const V3 x = cross(up, v);
#define H(a, b, c) add(o, add(mul(x, (a) * s), add(mul(up, (b) * s), mul(v, (c) * s))))
    const V3 p[6] = {H(0, -.35f, -.9f), H(0, 0, -.2f), H(0, .22f, .35f), H(0, .18f, .85f), H(0, .04f, 1.35f), H(0, 0, 1.75f)}, j[4] = {H(0, -.22f, .35f), H(0, -.42f, .80f), H(0, -.55f, 1.20f), H(0, -.55f, 1.50f)};
    const float r[6] = {.62f * s, .58f * s, .56f * s, .42f * s, .29f * s, .16f * s}, q[4] = {.34f * s, .24f * s, .17f * s, .08f * s};
    s_wax = x, worm(p, r, 6, 1, SK_DARK, -1), worm(j, q, 4, 1, SK_DARK, -1), s_wax = (V3){0, 0, 0};
    ball(p[5], v, .16f * s, 0, PI / 2, 2, SK_METAL, 0);
    BOTH {
        const float f = (float)d;
        horn(H(f * .36f, .55f, .20f), add(up, add(mul(x, f * .35f), mul(v, -.35f))), v, .75f * s, .2f, .10f * s, .20f * s, 3, SK_METAL);
        ball(H(f * .30f, .42f, .80f), v, .11f * s, 0, PI, 3, fire, 0);
        for (int i = 0; i < 2; i++) horn(H(f * (.24f - .06f * (float)i), -.12f, 1.05f + .32f * (float)i), mul(up, -1), v, .34f * s, .1f, .06f * s, .06f * s, 2, SK_LIGHT2);
    }
    for (int i = 0; i < 5; i++) horn(H(0, .50f - .10f * (float)i, .05f - .24f * (float)i), add(up, mul(v, -.9f)), mul(v, -1), .65f * s, .4f, .08f * s, .16f * s, 3, SK_METAL);
#undef H
}
static void e_hades(int k) {
    const float m = 1 + .05f * (float)(k > 4 ? 4 : k);
    ep_build(.14f, .10f, .12f, 0, .08f, 0, .86f, .86f);
    ep_skin_(SK_SILVER, SK_MAIN);
    BOTH { ep_wear_(.2f, 11.4f, .10f, SK_MAIN, 0, 0, 0, 0, d > 0 ? .30f : -PI, d > 0 ? PI : -.30f), ep_trim(1, .10f, SK_TRIM);      /* the robe, parted ahead, its lapels of bone */
        static const float p[6][2] = {{.36f, 11.2f}, {.40f, 9.0f}, {.52f, 7.0f}, {.48f, 5.0f}, {.38f, 3.6f}, {.32f, 2.4f}}; ep_ribbon_(p, 6, 0, d, .42f, .14f, 0, SK_ACCENT); }
    ep_skirt(k_ep_long, 5, .535f, 1.465f, 9, .30f, .16f, SK_MAIN, SK_ACCENT, NONE);
    ep_legs(-5.6f, -9.4f, .03f, .05f, SK_METAL);
    ep_belt(2.1f, 1.1f, SK_METAL, SK_TRIM, NONE);
    PUT(body_hang, const V3 o = ep_at(0, 2.1f, .14f); s_shape.y = 1.1f; ball(o, AHEAD, .52f, 0, PI / 2, 5, SK_LIGHT2, 0); s_shape.y = 1; BOTH ball(add(o, vx(d, .20f, .04f, .42f)), AHEAD, .13f, 0, PI, 3, SK_LIGHT1, 0); for (int i = 0; i < 3; i++) block(add(o, (V3){-.17f + .17f * (float)i, -.42f, .14f}), AHEAD, .07f, .15f, .16f, SK_LIGHT2, SK_LIGHT2));
    PUT(h_hips, ring((V3){-1.75f, -.35f, .85f}, unit((V3){-1, 0, .6f}), -.05f, .05f, .34f, .06f, SK_TRIM); for (int i = 0; i < 3; i++) { const V3 o = {-1.70f - .08f * (float)i, -.68f, .72f + .16f * (float)i}; rod(o, add(o, (V3){-.05f, -.85f, .02f}), .055f, SK_TRIM); block(add(o, (V3){-.05f, -.80f, .02f}), AHEAD, .15f, .10f, .08f, SK_TRIM, SK_TRIM); } rod((V3){-1.5f, .05f, .7f}, (V3){-1.70f, -.10f, .82f}, .07f, SK_TRIM));      /* the keys */
    BOTH {                                                   /* wide sleeves, cut in points */
        ep_on(0, d, 1.5f, 5.0f, .12f, .30f, SK_MAIN), ep_band_on(0, d, 4.95f, .30f, .08f, SK_TRIM), ep_on(0, d, 5.0f, 6.1f, .04f, .04f, SK_METAL);
        PUT(h_fore, for (int i = 0; i < 5; i++) { const float a = PI + .5f * (float)(i - 2); frond(ep_arm(d, a, 4.8f, .28f), vx(d, .45f, -1, 0), vx(d, 1, 0, 0), 1.5f - .22f * (float)abs(i - 2), .30f, .3f, i & 1 ? SK_ACCENT : SK_MAIN); });
        ep_cord(1, d, -5.6f, -9.0f, 2.5f, 0, .06f, .07f, SK_TRIM);
    }
    ep_feet(SK_METAL, SK_DARK, SK_TRIM);
    ep_cape(1.95f * m, 2.7f * m, 10.2f, .06f, 2.0f, 0, SK_DARK, SK_ACCENT);
    PUT(chest_hang, for (int i = 0; i < 9; i++) { const float a = .75f + (2 * PI - 1.5f) * (float)i / 8; const V3 o = {sinf(a) * 1.45f, 4.55f - .25f * cosf(a), cosf(a) * 1.05f - .15f}; horn(o, (V3){sinf(a) * .8f, 1, cosf(a) * .8f}, (V3){-sinf(a), 0, -cosf(a)}, (1.35f + .25f * (float)(i & 1)) * m, .8f, .15f, .24f, 4, SK_LIGHT2); });      /* a collar of ribs */
    PUT(h_shoulder, ep_hound((V3){2.15f, 4.75f, .25f}, (V3){.55f, .15f, 1}, UP, 1.0f * m, SK_LIGHT1));
    if (k > 1) PUT(h_shoulder, ep_hound((V3){-2.15f, 4.75f, .25f}, (V3){-.55f, .15f, 1}, UP, 1.0f * m, SK_LIGHT1));
    if (k > 3) PUT(chest_hang, ep_hound((V3){0, 4.6f, -1.9f}, (V3){0, .9f, -.75f}, (V3){0, 1, .6f}, 1.1f * m, SK_LIGHT1));
    if (k < 2) PUT(h_shoulder, ball((V3){-1.8f, 4.35f, 0}, unit((V3){-.5f, 1, 0}), 1.05f, 0, 1.3f, 5, SK_METAL, 0); ring((V3){-1.8f, 4.35f, 0}, unit((V3){-.5f, 1, 0}), .22f, .38f, 1.0f, .09f, SK_TRIM); for (int i = 0; i < 3; i++) horn((V3){-2.2f, 5.0f - .15f * (float)i, .55f - .55f * (float)i}, (V3){-.7f, 1, .25f - .25f * (float)i}, UP, .95f, .2f, .16f, .16f, 3, SK_LIGHT2));
    PUT(chest_hang, const V3 a = {2.0f, -2.6f, -2.15f}, b = {-1.75f, 5.6f, -1.95f}, v = unit(sub(b, a)), x = unit(cross(v, BACK)); rod(a, b, .14f, SK_METAL); for (int i = 0; i < 4; i++) ring(mid(a, b, .55f + .07f * (float)i), v, -.07f, .07f, .20f, .06f, SK_TRIM);
        ball(b, v, .30f, 0, PI, 5, SK_TRIM, 0); BOTH { const V3 p[5] = {b, add(b, add(mul(x, (float)d * .55f), mul(v, .15f))), add(b, add(mul(x, (float)d * .75f), mul(v, .8f))), add(b, add(mul(x, (float)d * .55f), mul(v, 1.6f))), add(b, add(mul(x, (float)d * .42f), mul(v, 2.4f)))}; const float r[5] = {.13f, .14f, .14f, .13f, .01f}; worm(p, r, 5, 2, SK_TRIM, -1); } ball(add(b, mul(v, .45f)), v, .17f, 0, PI, 4, SK_LIGHT1, 0); horn(a, mul(v, -1), UP, .7f, 0, .14f, .14f, 2, SK_TRIM);
        rod((V3){-.6f, 3.2f, -1.2f}, mid(a, b, .70f), .10f, SK_METAL));
    s_bone = SKULL;
    for (int i = 0; i < 9; i++) { const float a = 2 * PI * (float)i / 9, h = (i == 0 ? 1.9f : i & 1 ? 1.0f : 1.4f) * (1 + .10f * (float)k); horn((V3){sinf(a) * 1.16f, 1.42f, -.10f + cosf(a) * 1.24f}, (V3){sinf(a) * .28f, 1, cosf(a) * .28f}, (V3){-sinf(a), 0, -cosf(a)}, h, .35f, .12f, .20f, 4, i & 1 ? SK_TRIM : SK_METAL); }
    s_shape.y = 1.07f, ring((V3){0, 1.38f, -.10f}, UP, -.17f, .17f, 1.18f, .12f, SK_METAL), s_shape.y = 1;
    ball((V3){0, 1.40f, 1.24f}, AHEAD, .20f, 0, PI, 4, SK_LIGHT1, 0);
    s_hat = k == 1 || k == 2 ? 9 : 0;                        /* (natal.h, in_hat) */
}
/* ---- 12, Triton: scales from the waist down, fins at arms, legs and back, a coral grown on one shoulder, his conch, his trident */
static void ep_fin(V3 o, V3 along, V3 out, float l, float high, int n, int web, int spine) {      /* a sail between spines, its foot on him from o along */
    along = unit(along), out = unit(sub(out, mul(along, dot(out, along))));
    V3 tip[8], root[8];
    for (int i = 0; i < n; i++) {
        const float q = (float)i / (float)(n - 1), a = .15f + .75f * q, h = high * (1 - .55f * q) * (.75f + .25f * smooth(0, .3f, q));
        root[i] = add(o, mul(along, l * q)), tip[i] = add(root[i], mul(add(mul(out, cosf(a)), mul(along, sinf(a))), h));
        horn(sub(root[i], mul(out, .10f)), sub(tip[i], root[i]), along, h * 1.12f + .10f, .1f, .06f, .09f, 3, spine);
    }
    for (int i = 0; i + 1 < n; i++) { const Web w = {root[i + 1], root[i], tip[i], tip[i + 1], .22f, 0}; leaf(web_at, &w, 1, web); }
}
static void ep_coral(V3 o, V3 v, V3 u, float l, float r, int deep, float seed, int color) {
    v = unit(v), u = unit(sub(u, mul(v, dot(u, v))));
    const V3 e = add(o, mul(v, l)), p[3] = {o, add(add(o, mul(v, l * .55f)), mul(u, .10f * l * sinf(seed))), e};
    const float q[3] = {r, r * .82f, r * .66f};
    worm(p, q, 3, 1, color, -1), ball(e, v, r * .72f, 0, PI, 3, deep ? color : SK_LIGHT2, 0);
    if (!deep) return;
    const V3 x = cross(v, u), side = add(mul(u, cosf(seed * 2)), mul(x, sinf(seed * 2)));
    ep_coral(e, add(v, mul(side, .62f)), side, l * .78f, r * .72f, deep - 1, seed + 1.3f, color), ep_coral(e, add(v, mul(side, -.70f)), side, l * .66f, r * .72f, deep - 1, seed + 2.1f, color);
}
static void e_triton(int k) {
    const float m = 1 + .14f * (float)k;
    ep_build(.32f, .16f, .26f, 0, .05f, 0, .98f, .96f);
    ep_skin_(SK_SILVER, SK_MAIN);
    ep_wear_(.0f, 3.1f, .09f, SK_MAIN, 0, -.7f, 0, 0, -PI, PI);
    ep_trim(1, .09f, SK_LIGHT1);
    BOTH { ep_on(1, d, .4f, -9.45f, .05f, .05f, SK_MAIN); for (int i = 0; i < 6; i++) ep_cord(1, d, -2.6f - 1.15f * (float)i, -2.6f - 1.15f * (float)i, 1, 0, .055f, .055f, SK_ACCENT); }
    {                                                        /* what is drawn on his chest, as the game draws it: few thin dark lines; then his scales, thinning out from the shoulders and the flanks */
        static const float pec[5][2] = {{.05f, 5.55f}, {.22f, 5.05f}, {.55f, 4.85f}, {.95f, 5.25f}, {1.22f, 6.3f}}, collar[4][2] = {{.10f, 9.15f}, {.35f, 9.0f}, {.75f, 9.25f}, {1.10f, 9.7f}}, rib[3][2] = {{.95f, 4.9f}, {.78f, 4.2f}, {.72f, 3.3f}};
        static const float line[3][2] = {{0, 5.0f}, {.02f, 4.4f}, {0, 3.7f}}, ab[2][3][2] = {{{.06f, 4.45f}, {.30f, 4.35f}, {.56f, 4.55f}}, {{.06f, 3.75f}, {.28f, 3.66f}, {.52f, 3.85f}}}, back_[4][2] = {{2.55f, 8.9f}, {2.15f, 8.0f}, {2.30f, 6.9f}, {2.75f, 6.2f}};
        ep_ribbon_(line, 3, 0, 1, .09f, .025f, .7f, SK_DARK);
        BOTH { ep_ribbon_(pec, 5, 0, d, .15f, .05f, .7f, SK_DARK), ep_ribbon_(collar, 4, 0, d, .12f, .025f, .7f, SK_DARK), ep_ribbon_(rib, 3, 0, d, .10f, .025f, .7f, SK_DARK), ep_ribbon_(back_, 4, 0, d, .12f, .025f, .7f, SK_DARK); for (int i = 0; i < 2; i++) ep_ribbon_(ab[i], 3, 0, d, .09f, .025f, .7f, SK_DARK); }
        BOTH for (int r = 0; r < 9; r++) for (int i = 0; i < 5; i++) {
            const float y = 9.1f - .47f * (float)r, x = 1.45f - .17f * (float)i - .085f * (float)(r & 1), in = .62f + .030f * (float)(r * r) * .5f, l = (x - in) / .25f;
            if (l > 0 && !(r > 5 && x > .95f && y < 4.9f)) ep_scale(0, d, x, y, .075f * (.55f + .45f * smooth(0, 1.6f, l)), .30f * (.55f + .45f * smooth(0, 1.6f, l)), .035f, (r + i) % 3 ? SK_GLASS : SK_ACCENT);
        }
        BOTH for (int r = 0; r < 7; r++) for (int i = 0; i < 4; i++) { const float s = 1 - .10f * (float)r; ep_scale(1, d, 1.1f + .42f * (float)i + .21f * (float)(r & 1), 1.75f + .38f * (float)r, .17f * s, .26f * s, .035f, (r + i) % 3 ? SK_GLASS : SK_ACCENT); }
    }
    BOTH for (int i = 0; i < 3; i++) { static const float p[3][3][2] = {{{1.0f, 4.7f}, {1.3f, 4.3f}, {1.6f, 4.5f}}, {{1.0f, 4.1f}, {1.3f, 3.7f}, {1.6f, 3.9f}}, {{1.0f, 3.5f}, {1.3f, 3.1f}, {1.6f, 3.3f}}}; ep_ribbon_(p[i], 3, 0, d, .16f, .03f, .7f, SK_DARK); }      /* gills */
    ep_belt(1.7f, .8f, SK_METAL, SK_TRIM, NONE);
    PUT(body_hang, for (int i = -4; i <= 4; i++) frond(add(ep_at(0, 1.35f, .12f), (V3){0, -.10f, .04f}), (V3){sinf(.30f * (float)i), cosf(.30f * (float)i), .12f}, BACK, .85f, .14f, .25f, i & 1 ? SK_LIGHT2 : SK_TRIM));      /* a scallop for its clasp */
    PUT(long_hang, BOTH for (int i = 0; i < 6; i++) { const float a = (float)d * (1.30f + .33f * (float)i); const V3 o = {sinf(a) * 1.80f, -.35f, cosf(a) * 1.50f}; frond(o, (V3){sinf(a) * .30f, -1, cosf(a) * .30f}, (V3){sinf(a), 0, cosf(a)}, (3.3f + .8f * (float)(i & 1) + .5f * (float)(i > 3)) * (1 + .06f * (float)k), .62f, .35f, i & 1 ? SK_ACCENT : SK_LIGHT1); });      /* his tail's fins about his thighs */
    BOTH {
        ep_on(0, d, 4.7f, 6.05f, .07f, .06f, SK_MAIN), ep_band_on(0, d, 4.75f, .09f, .08f, SK_METAL), ep_band_on(0, d, 6.0f, .08f, .08f, SK_METAL);
        PUT(h_fore, ep_fin(ep_arm(d, -PI * .5f, 5.95f, .05f), vx(d, -1, 0, 0), vx(d, 0, .25f, -1), 1.35f, 1.55f * m, 4, SK_LIGHT1, SK_TRIM));
        PUT(h_shin, ep_fin(ep_leg(d, PI * .78f, -8.6f, .04f), UP, vx(d, .75f, 0, -.75f), 2.5f, 1.45f * m, 5, SK_LIGHT1, SK_TRIM));
        if (k) ep_on(0, d, 2.7f, 3.3f, .07f, .07f, SK_METAL), ep_band_on(0, d, 3.0f, .10f, .07f, SK_TRIM);
    }
    ep_feet(SK_MAIN, SK_ACCENT, SK_LIGHT1);
    PUT(body_hang, ep_fin(ep_at(PI, 9.6f, .02f), (V3){0, -1, 0}, BACK, 4.6f, 1.75f * m, 6, SK_LIGHT1, SK_TRIM));
    PUT(h_shoulder, const V3 o = {1.75f, 4.65f, -.05f}; ball((V3){1.75f, 3.95f, 0}, unit((V3){.45f, 1, 0}), 1.22f, 0, 1.2f, 5, SK_METAL, 0); for (int i = 0; i < 3 + k; i++) { const float a = 1.9f * (float)i; ep_coral(add(o, (V3){.42f * cosf(a), .32f, .42f * sinf(a)}), (V3){.45f + .55f * cosf(a), 1, .55f * sinf(a)}, AHEAD, .68f * m, .17f, 2, a, SK_TRIM); });
    if (k > 1) PUT(h_shoulder, const V3 o = {-1.75f, 4.65f, -.05f}; ball((V3){-1.75f, 3.95f, 0}, unit((V3){-.45f, 1, 0}), 1.22f, 0, 1.2f, 5, SK_METAL, 0); for (int i = 0; i < 3; i++) { const float a = 1.9f * (float)i; ep_coral(add(o, (V3){-.42f * cosf(a), .32f, .42f * sinf(a)}), (V3){-.45f - .55f * cosf(a), 1, .55f * sinf(a)}, AHEAD, .62f * m, .17f, 2, a, SK_TRIM); });
    PUT(h_hips, V3 p[9]; float r[9]; for (int i = 0; i < 9; i++) { const float a = .8f * (float)i; p[i] = (V3){1.95f + .12f * (float)i * .5f, -.35f - .16f * (float)i + .22f * cosf(a), .55f + .22f * sinf(a)}, r[i] = .40f - .042f * (float)i; } worm(p, r, 9, 1, SK_LIGHT2, SK_TRIM); ball(p[0], UP, .40f, 0, PI, 5, SK_TRIM, 0); rod((V3){1.55f, .1f, .5f}, p[0], .10f, SK_METAL));      /* the conch */
    PUT(chest_hang, const V3 a = {1.9f, -3.0f, -1.75f}, b = {-2.0f, 5.2f, -1.72f}, v = unit(sub(b, a)), x = unit(cross(v, BACK)); rod(a, b, .14f, SK_METAL); ball(b, v, .26f, 0, PI, 4, SK_TRIM, 0); s_wax = BACK;
        for (int i = -1; i <= 1; i++) { const V3 p[4] = {b, add(b, add(mul(x, .62f * (float)i), mul(v, .25f))), add(b, add(mul(x, .72f * (float)i), mul(v, 1.1f))), add(b, add(mul(x, .72f * (float)i), mul(v, 2.1f + .5f * (float)!i)))}; const float r[4] = {.13f, .13f, .12f, .01f}; worm(p, r, 4, 2, SK_METAL, -1); horn(add(p[2], mul(v, .45f)), sub(mul(x, i < 0 ? -1.f : 1.f), mul(v, .8f)), v, .38f, 0, .06f, .10f, 2, SK_METAL); } s_wax = (V3){0, 0, 0}; ball(a, v, .24f, 0, PI, 4, SK_TRIM, 0));
    s_bone = SKULL;
    { V3 p[17]; float r[17]; for (int i = 0; i < 17; i++) { const float t = 2 * PI * (float)i / 16; p[i] = (V3){sinf(t) * 1.14f, 1.30f, .26f + cosf(t) * 1.08f}, r[i] = .12f; } worm(p, r, 17, 1, SK_METAL, -1); }
    for (int i = 0; i < 5; i++) { const float t = -.9f + .45f * (float)i; ep_coral((V3){sinf(t) * 1.12f, 1.35f, .26f + cosf(t) * 1.05f}, (V3){sinf(t) * .45f, 1, cosf(t) * .15f}, (V3){1, 0, 0}, (.45f + .22f * cosf(t * 1.7f)) * m, .11f, 1 + (i == 2 || k > 0), (float)i, SK_TRIM); }
    ep_fin((V3){0, 2.15f, .0f}, unit((V3){0, -.55f, -1}), (V3){0, 1, -.35f}, 1.7f, 1.05f * m, 5, SK_LIGHT1, SK_TRIM);
}
/* ---- 9, the Spartan: muscles of bronze, white straps in two rows, the red cloak, his helm pushed up off his face, the lambda on
   his back; then the crest of an officer, and a king's, from ear to ear */
/* his sword, where the game has his own (espada.h): a leaf blade, bronze and ivory; its scabbard of red leather */
static V3 sw_blade(float t, float side, float up) {          /* t 0 the guard, 1 the point */
    const float w = t < .55f ? .27f + .13f * smooth(.10f, .55f, t) : .40f * sqrtf((1 - t) / .45f);
    return (V3){side * w, -.05f - 6.6f * t, up * (.19f - .10f * t)};
}
static void ep_sword(int k) {
    const int edge = k > 1 ? SK_LIGHT1 : SK_METAL;
    s_bone = JOINTED + J_CHEST, s_wave = SWORD;
    for (int f = -1; f <= 1; f += 2) for (int e = -1; e <= 1; e += 2) {      /* two faces, each of two slopes to its ridge */
        Strip *s = strip_new(e * f > 0 ? edge : SK_METAL, 22);
        for (int i = 0; i < 11; i++) {
            const float t = (float)i / 10;
            for (int j = 0; j < 2; j++) s->p[2 * i + j] = sw_blade(t, j ? (float)e : 0, j ? 0 : (float)f), s->n[2 * i + j] = unit((V3){(float)e * .35f, 0, (float)f}), s->uv[2 * i + j][0] = (float)j, s->uv[2 * i + j][1] = t;
        }
        wind(s);
    }
    rod((V3){0, -.1f, 0}, (V3){0, -4.4f, 0}, .10f, SK_TRIM);      /* its midrib */
    s_wax = (V3){0, 0, 1};
    s_tall = 1; { const V3 p[5] = {{-1.05f, -.42f, 0}, {-.62f, -.12f, 0}, {0, .02f, 0}, {.62f, -.12f, 0}, {1.05f, -.42f, 0}}; const float r[5] = {.10f, .19f, .27f, .19f, .10f}; worm(p, r, 5, 2, SK_TRIM, -1); }
    BOTH ball((V3){1.08f * (float)d, -.45f, 0}, UP, .19f, 0, PI, 4, SK_ACCENT, 0);
    { const V3 p[6] = {{0, .05f, 0}, {0, .5f, 0}, {0, 1.0f, 0}, {0, 1.5f, 0}, {0, 2.1f, 0}, {0, 2.5f, 0}}; const float r[6] = {.20f, .17f, .23f, .18f, .22f, .16f}; worm(p, r, 6, 2, SK_LIGHT2, -1); }
    for (int i = 0; i < 4; i++) ring((V3){0, .45f + .52f * (float)i, 0}, UP, -.09f, .09f, .23f, .05f, SK_GLASS);
    s_wax = (V3){0, 0, 0};
    ball((V3){0, 2.72f, 0}, UP, .34f, 0, PI, 6, SK_TRIM, 0);
    BOTH ball((V3){0, 2.72f, .26f * (float)d}, (V3){0, 0, (float)d}, .15f, 0, PI / 2, 4, SK_ACCENT, 0);
    s_wave = SHEATH, s_wax = (V3){1, 0, 0}, s_tall = .42f;
    { const V3 p[7] = {{0, -.35f, 0}, {0, -1.2f, 0}, {0, -2.6f, 0}, {0, -4.0f, 0}, {0, -5.4f, 0}, {0, -6.4f, 0}, {0, -7.1f, 0}}; const float r[7] = {.50f, .47f, .48f, .54f, .50f, .36f, .10f}; worm(p, r, 7, 2, SK_ACCENT, -1); }
    { const V3 p[4] = {{0, -5.7f, 0}, {0, -6.3f, 0}, {0, -6.9f, 0}, {0, -7.3f, 0}}; const float r[4] = {.51f, .43f, .27f, .10f}; worm(p, r, 4, 2, SK_TRIM, -1); }
    { const V3 p[3] = {{0, -.30f, 0}, {0, -.62f, 0}, {0, -.95f, 0}}; const float r[3] = {.56f, .55f, .53f}; worm(p, r, 3, 1, SK_TRIM, -1); }
    { const V3 p[3] = {{0, -3.1f, 0}, {0, -3.3f, 0}, {0, -3.5f, 0}}; const float r[3] = {.54f, .56f, .56f}; worm(p, r, 3, 1, SK_TRIM, -1); }
    ball((V3){0, -7.35f, 0}, UP, .17f, 0, PI, 4, SK_TRIM, 0);
    s_wave = 0, s_wax = (V3){0, 0, 0}, s_tall = 1;
}
static void e_spartan(int k) {
    ep_build(.34f, .22f, .20f, 0, .05f, 0, .96f, .96f);
    ep_skin(SK_SILVER); ep_drawers(SK_ACCENT, SK_TRIM);
    ep_wear_(1.2f, 10.2f, .12f, k > 1 ? SK_TRIM : SK_MAIN, .35f, -.8f, 0, 0, -PI, PI), ep_trim(0, .11f, k > 1 ? SK_ACCENT : SK_TRIM), ep_trim(1, .10f, k > 1 ? SK_ACCENT : SK_TRIM);
    BOTH { static const float p[5][2] = {{.05f, 5.2f}, {.45f, 4.85f}, {.90f, 5.2f}, {1.15f, 6.2f}, {1.0f, 7.4f}}, q[3][2] = {{.50f, 4.5f}, {.55f, 3.4f}, {.42f, 2.2f}}; ep_ribbon_(p, 5, 0, d, .11f, .145f, .6f, SK_GLASS), ep_ribbon_(q, 3, 0, d, .09f, .145f, .6f, SK_GLASS); PUT(body_hang, disc(ep_at((float)d * .55f, 6.6f, .11f), ep_n((float)d * .55f, 6.6f), .11f, .08f, .06f, SK_TRIM, SK_TRIM)); }
    RIBBON(0, 1, .09f, .145f, .6f, SK_GLASS, {0, 8.8f}, {0, 6.0f}, {0, 2.6f});
    PUT(h_shoulder, BOTH { block(ep_at((float)d * .95f, 9.2f, .08f), unit(vx(d, .35f, .75f, .6f)), .36f, .62f, .20f, SK_TRIM, SK_LIGHT2); });
    ep_straps(k_ep_short, 3, 14, 0, 1.0f, .97f, SK_ACCENT, NONE), ep_straps(k_ep_short, 3, 14, .5f, .72f, 1.09f, SK_LIGHT2, SK_TRIM);
    BOTH PUT(sleeve_hang, for (int i = 0; i < 6; i++) { const float a = -1.25f + .5f * (float)i; frond(ep_arm(d, a, 1.75f, .10f), vx(d, 1, .10f * cosf(a), .1f * sinf(a)), vx(d, 0, cosf(a), sinf(a)), 1.25f, .27f, .2f, i & 1 ? SK_ACCENT : SK_LIGHT2); });
    ep_cape(1.95f, 2.45f + .2f * (float)k, 9.3f, .04f, .55f, 0, SK_ACCENT, SK_DARK);
    BOTH PUT(h_shoulder, disc(ep_at((float)d * .80f, 10.1f, .10f), unit(vx(d, .35f, .5f, .8f)), .34f, .27f, .20f, SK_TRIM, SK_ACCENT));
    BOTH {
        ep_on(0, d, 4.75f, 6.1f, .08f, .06f, SK_MAIN), ep_band_on(0, d, 4.8f, .09f, .07f, SK_TRIM), ep_band_on(0, d, 6.05f, .07f, .07f, SK_TRIM);
        ep_on(1, d, -4.35f, -9.0f, .13f, .10f, k > 1 ? SK_TRIM : SK_MAIN), ep_band_on(1, d, -4.4f, .13f, .09f, SK_TRIM), ep_band_on(1, d, -8.9f, .10f, .08f, SK_TRIM);
        static const float p[4][2] = {{0, -5.6f}, {.05f, -6.6f}, {0, -7.6f}, {0, -8.6f}}; ep_ribbon_(p, 4, 2, d, .14f, .15f, .6f, SK_TRIM);
        PUT(h_shin, ball(ep_leg(d, 0, -4.95f, .02f), AHEAD, .44f, 0, PI / 2, 4, SK_TRIM, 0));
    }
    ep_feet(SK_SILVER, SK_GLASS, SK_GLASS);
    PUT(chest_hang, const V3 o = {0, 2.15f, -2.28f}; ep_shield(o, BACK, 2.05f, k > 1 ? SK_TRIM : SK_MAIN, SK_TRIM, SK_GLASS); BOTH rod(add(o, (V3){0, 1.25f, -.27f}), add(o, vx(d, .95f, -1.10f, -.20f)), .17f, SK_ACCENT); BOTH rod(vx(d, .8f, 2.6f, -1.2f), add(o, vx(d, .8f, .4f, .05f)), .12f, SK_GLASS));
    ep_sword(k);
    s_hat = 8;
    ep_cap(.98f, .62f, -.35f, .05f, -.14f, k > 1 ? SK_TRIM : SK_MAIN, NONE), ep_cheeks(k > 1 ? SK_TRIM : SK_MAIN, SK_TRIM, .24f, 1);
    { V3 p[9]; float r[9]; for (int i = 0; i < 9; i++) { const float t = -1.0f + .25f * (float)i; p[i] = (V3){sinf(t) * 1.20f, 1.08f, .02f + cosf(t) * 1.40f}, r[i] = i % 8 ? .15f : .06f; } worm(p, r, 9, 1, SK_TRIM, -1); }      /* the brow of it, over his own */
    if (k < 2) ep_crest(-.30f, 2.0f, .52f + .16f * (float)k, .20f, 0, SK_ACCENT, SK_TRIM);
    else ep_crest(-1.45f, 1.45f, .72f, .20f, 1, SK_ACCENT, SK_MAIN);
    for (int i = -2; i <= 2 && k < 2; i++) horn((V3){.09f * (float)i, .55f, -1.62f}, (V3){.10f * (float)i, -.55f, -1}, DOWN, 1.9f - .3f * (float)abs(i), .75f, .11f, .20f, 6, SK_ACCENT);
}
/* ---- 17, Athena: a white gown to her ankles, the aegis with its serpents and the Gorgon's face, helm raised, her owl */
static void ep_owl(V3 o, float s) {
#define O(x, y, z) add(o, (V3){(x) * s, (y) * s, (z) * s})
    s_shape.y = .90f, ball(O(0, .75f, 0), UP, .62f * s, 0, PI, 6, SK_GLASS, 0), s_shape.y = 1;
    ball(O(0, .70f, .20f), AHEAD, .50f * s, 0, PI / 2, 4, SK_LIGHT2, 0), ball(O(0, 1.48f, .08f), UP, .50f * s, 0, PI, 6, SK_GLASS, 0);
    BOTH {
        disc(O((float)d * .20f, 1.52f, .46f), unit((V3){(float)d * .25f, 0, 1}), .23f * s, .21f * s, .08f * s, SK_LIGHT2, SK_LIGHT2), ball(O((float)d * .21f, 1.52f, .53f), AHEAD, .125f * s, 0, PI, 3, SK_GLOW, 0), ball(O((float)d * .21f, 1.52f, .62f), AHEAD, .06f * s, 0, PI, 2, SK_DARK, 0);
        horn(O((float)d * .28f, 1.82f, .12f), (V3){(float)d * .55f, 1, .1f}, BACK, .42f * s, .2f, .08f * s, .12f * s, 2, SK_GLASS);
        frond(O((float)d * .55f, 1.10f, .05f), (V3){(float)d * .12f, -1, -.35f}, (V3){(float)d, 0, 0}, 1.35f * s, .30f * s, .3f, SK_GLASS), horn(O((float)d * .20f, .22f, .15f), DOWN, AHEAD, .32f * s, .8f, .08f * s, .08f * s, 2, SK_TRIM);
    }
    horn(O(0, 1.46f, .55f), (V3){0, -.5f, 1}, DOWN, .30f * s, .7f, .07f * s, .09f * s, 3, SK_TRIM), frond(O(0, .35f, -.35f), (V3){0, -1, -.5f}, BACK, .95f * s, .26f * s, .2f, SK_GLASS);
#undef O
}
static void e_athena(int k) {
    ep_build(0, 0, 0, .34f, .15f, 0, .76f, .84f), s_foot = .86f;
    ep_skin_(SK_SILVER, SK_MAIN);
    ep_wear(.2f, 9.6f, .06f, SK_MAIN);
    ep_skirt(k_ep_long, 5, 0, 1, 17, .24f, 0, SK_MAIN, SK_METAL, SK_TRIM), ep_skirt(k_ep_short, 3, 0, 1, 13, .20f, .22f, SK_ACCENT, SK_DARK, SK_TRIM);
    ep_wear_(2.0f, 6.2f, .13f, SK_TRIM, .2f, .5f, 0, 0, -PI, PI);
    BOTH { static const float p[4][2] = {{.05f, 3.0f}, {.35f, 3.8f}, {.75f, 4.0f}, {1.2f, 3.4f}}; ep_ribbon_(p, 4, 0, d, .12f, .15f, .6f, SK_GLOW); }
    ep_belt(2.2f, .7f, SK_ACCENT, SK_TRIM, SK_LIGHT1);
    ep_wear_(6.1f, 11.2f, .16f, SK_ACCENT, -.6f, -.2f, 0, 0, -PI, PI), ep_trim(0, .09f, SK_TRIM), ep_trim(1, .10f, SK_TRIM);      /* the aegis: scales, a fringe of snakes */
    PUT(body_hang, for (int r = 0; r < 4; r++) for (int i = 0; i < 12 - r; i++) { const float th = 2 * PI * ((float)i + .5f * (float)(r & 1)) / (float)(12 - r), t = 10.4f - 1.12f * (float)(3 - r) - .5f * cosf(th); frond(ep_at(th, t, .19f), add(sub(ep_at(th, t - 1, 0), ep_at(th, t, 0)), mul(ep_n(th, t), .12f)), ep_n(th, t), .72f, .30f, .1f, r & 1 ? SK_METAL : SK_TRIM); }
        for (int i = 0; i < 12; i++) { const float th = 2 * PI * ((float)i + .5f) / 12, t = 6.1f - .6f * cosf(th); snake(ep_at(th, t, .14f), add(sub(ep_at(th, t - 1, 0), ep_at(th, t, 0)), mul(ep_n(th, t), .5f)), ep_n(th, t), .75f, .9f, .10f, .085f, (float)i * 2, SK_TRIM, SK_LIGHT2, NONE); });
    PUT(body_hang, const V3 o = ep_at(0, 7.3f, .22f), n = ep_n(0, 7.3f); disc(o, n, .66f, .58f, .16f, SK_TRIM, SK_ACCENT); s_shape.y = 1.12f; ball(add(o, mul(n, .12f)), n, .38f, 0, PI / 2, 4, SK_MAIN, 0); s_shape.y = 1; BOTH ball(add(o, add(mul(n, .44f), vx(d, .14f, .06f, 0))), n, .07f, 0, PI, 2, SK_LIGHT1, 0); block(add(o, add(mul(n, .42f), (V3){0, -.17f, 0})), n, .13f, .05f, .07f, SK_DARK, SK_DARK); for (int i = 0; i < 8; i++) { const float a = 2 * PI * (float)i / 8 + .2f; horn(add(o, mul(n, .15f)), add((V3){cosf(a), sinf(a), 0}, mul(n, .25f)), UP, .72f, .8f, .08f, .08f, 4, SK_TRIM); });
    BOTH {
        ep_on(0, d, 4.7f, 6.1f, .08f, .06f, SK_TRIM), ep_band_on(0, d, 5.4f, .09f, .08f, SK_ACCENT), ep_on(0, d, 2.7f, 3.1f, .06f, .06f, SK_TRIM);
        ep_on(1, d, -6.6f, -9.1f, .08f, .08f, SK_TRIM);
    }
    PUT(h_shoulder, const V3 ax = unit((V3){.5f, 1, 0}); ball((V3){1.72f, 3.98f, 0}, ax, 1.12f, 0, 1.25f, 5, SK_TRIM, 0); ring((V3){1.72f, 3.98f, 0}, ax, .30f, .42f, 1.05f, .08f, SK_ACCENT);); PUT(sleeve_hang, for (int i = 0; i < 6; i++) { const float a = -1.25f + .5f * (float)i; frond(ep_arm(1, a, 1.75f, .10f), (V3){1, .10f * cosf(a), .1f * sinf(a)}, (V3){0, cosf(a), sinf(a)}, 1.15f, .25f, .2f, i & 1 ? SK_METAL : SK_TRIM); });
    PUT(h_shoulder, ball((V3){-1.72f, 3.98f, 0}, unit((V3){-.5f, 1, 0}), 1.08f, 0, 1.2f, 5, SK_ACCENT, 0); ring((V3){-1.72f, 3.98f, 0}, unit((V3){-.5f, 1, 0}), .30f, .42f, 1.02f, .08f, SK_TRIM); ep_owl((V3){-1.95f, 4.85f, 0}, 1.02f));
    ep_feet(SK_SILVER, SK_TRIM, SK_TRIM);
    PUT(chest_hang, const V3 o = {0, 2.0f, -1.95f}; ep_shield(o, BACK, 1.75f, SK_ACCENT, SK_TRIM, SK_GLASS); BOTH { disc(add(o, vx(d, .55f, .25f, -.16f)), BACK, .42f, .38f, .12f, SK_TRIM, SK_LIGHT2); ball(add(o, vx(d, .55f, .25f, -.24f)), BACK, .20f, 0, PI / 2, 3, SK_DARK, 0); } horn(add(o, (V3){0, .10f, -.24f}), (V3){0, -1, -.35f}, UP, .75f, .2f, .16f, .14f, 3, SK_TRIM);
        const V3 a = {-1.5f, -3.4f, -1.80f}, b = {1.95f, 6.2f, -1.55f}, v = unit(sub(b, a)); rod(a, b, .11f, SK_GLASS); s_tall = .3f; const V3 p[4] = {b, add(b, mul(v, .35f)), add(b, mul(v, .9f)), add(b, mul(v, 1.8f))}; const float r[4] = {.12f, .34f, .28f, .01f}; s_wax = (V3){1, 0, 0}; worm(p, r, 4, 2, SK_METAL, -1); s_tall = 1, s_wax = (V3){0, 0, 0}; BOTH rod(vx(d, .7f, 2.4f, -1.2f), add(o, vx(d, .7f, .3f, .05f)), .11f, SK_GLASS));
    if (!k) {                                                /* her own helm, gilt (epicas_paint.h), and a crest along it */
        s_bone = SKULL, s_hat = 6, s_eh.out = -.24f, s_eh.high = -.10f;
        ep_crest(-.45f, 1.55f, .55f, .17f, 0, SK_ACCENT, SK_LIGHT1);
        disc((V3){0, 1.42f, 1.14f}, unit((V3){0, .45f, 1}), .50f, .42f, .26f, SK_TRIM, SK_TRIM), ball((V3){0, 1.52f, 1.38f}, AHEAD, .15f, 0, PI, 4, SK_LIGHT1, 0);      /* over the sign on it */
    } else {                                                 /* bareheaded: laurels of gold, and the owl's wings on her back */
        s_bone = SKULL;
        BOTH for (int i = 0; i < 6; i++) { const float t = .16f + .36f * (float)i; frond((V3){(float)d * sinf(t) * 1.24f, 1.30f + .03f * (float)i, .06f + cosf(t) * 1.28f}, vx(d, -.55f * cosf(t) + .35f * sinf(t), .85f, .55f * sinf(t)), (V3){-(float)d * sinf(t), 0, -cosf(t)}, .82f - .05f * (float)i, .17f, .1f, i & 1 ? SK_GLOW : SK_TRIM); }
        { V3 p[17]; float r[17]; for (int i = 0; i < 17; i++) { const float t = 2 * PI * (float)i / 16; p[i] = (V3){sinf(t) * 1.24f, 1.28f, .06f + cosf(t) * 1.26f}, r[i] = .08f; } worm(p, r, 17, 1, SK_TRIM, -1); }
        ball((V3){0, 1.34f, 1.36f}, AHEAD, .18f, 0, PI, 4, SK_LIGHT1, 0);
        BOTH PUT(chest_hang, ep_wing(vx(d, .75f, 3.3f, -1.35f), vx(d, .75f, 1, -.45f), vx(d, .75f, -1, -.35f), BACK, 5.2f, 8, SK_LIGHT2, SK_TRIM));
    }
}
/* ---- 18, the faun: a coat of leaves over goat's legs, small ram's horns, long ears, a wreath in bloom, the pipes at her side */
static void e_faun(int k) {
    (void)k;
    ep_build(0, 0, 0, 0, .04f, 0, .86f, 1.0f);
    ep_wear(0, RINGS - 1, 0, SK_SILVER), ep_arms(1.10f, 6.90f, 0, 0, SK_SILVER), ep_neck(.52f, SK_SILVER);
    ep_wear(.2f, 9.8f, .08f, SK_MAIN), ep_trim(1, .09f, SK_TRIM);
    PUT(body_hang, for (int r = 0; r < 2; r++) for (int i = 0; i < 9; i++) { const float th = 2 * PI * ((float)i + .5f * (float)r) / 9, t = 9.2f - 1.0f * (float)r; frond(ep_at(th, t, .10f), add(sub(ep_at(th, t - 1, 0), ep_at(th, t, 0)), mul(ep_n(th, t), .35f)), ep_n(th, t), 1.25f, .34f, -.35f, r ? SK_MAIN : SK_METAL); });
    PUT(long_hang, for (int r = 0; r < 2; r++) for (int i = 0; i < 11; i++) { const float a = 2 * PI * ((float)i + .5f * (float)r) / 11, x = r ? 1.78f : 1.68f, z = r ? 1.56f : 1.46f; frond((V3){sinf(a) * x, -.35f + .15f * (float)r, cosf(a) * z}, (V3){sinf(a) * .42f, -1, cosf(a) * .42f}, (V3){sinf(a), 0, cosf(a)}, r ? 1.7f : 2.35f, .50f, .25f, r ? SK_MAIN : SK_METAL); });
    ep_belt(1.9f, .8f, SK_METAL, SK_TRIM, SK_GLOW);
    BOTH {                                                   /* fur in locks, then the hoof */
        ep_on(1, d, .4f, -9.0f, .10f, .10f, SK_ACCENT);
        s_leg = d; PUT(h_leg, for (int r = 0; r < 6; r++) for (int i = 0; i < 7; i++) { const float a = 2 * PI * ((float)i + .5f * (float)(r & 1)) / 7, y = -2.6f - 1.15f * (float)r; const V3 p = ep_leg(d, a, y, .02f), n = unit(sub(ep_leg(d, a, y, .3f), p)); horn(p, add(mul(n, .42f), DOWN), DOWN, r == 5 ? 1.05f : 1.25f, .3f, .30f, .20f, 3, (r + i) & 1 ? SK_ACCENT : SK_GLASS); }); s_leg = 0;
        side_(J_ANKLE, d);
        s_shape.x = .82f, disc((V3){0, .10f, .10f}, unit((V3){0, -1, .16f}), .78f, 1.02f, 1.18f, SK_DARK, SK_DARK), s_shape.x = 1;
        for (int e = -1; e <= 1; e += 2) s_shape.y = .8f, ball((V3){.30f * (float)e, -.62f, .72f}, unit((V3){0, -.3f, 1}), .50f, 0, PI, 5, SK_DARK, 0), s_shape.y = 1;
        for (int i = 0; i < 9; i++) { const float a = 2 * PI * (float)i / 9; horn((V3){sinf(a) * .62f, .55f, .05f + cosf(a) * .66f}, (V3){sinf(a) * .55f, -1, cosf(a) * .55f}, DOWN, .95f, .2f, .26f, .18f, 3, i & 1 ? SK_GLASS : SK_ACCENT); }
        ep_on(0, d, 4.6f, 6.0f, .06f, .05f, SK_METAL), ep_cord(0, d, 4.7f, 5.9f, 2, 0, .08f, .05f, SK_MAIN);
        PUT(h_fore, for (int i = 0; i < 3; i++) frond(ep_arm(d, 1.2f + 2.1f * (float)i, 4.75f, .06f), vx(d, -.7f, cosf(1.2f + 2.1f * (float)i), sinf(1.2f + 2.1f * (float)i)), UP, .62f, .20f, .3f, SK_MAIN));
    }
    PUT(h_hips, for (int i = 0; i < 7; i++) { const float a = 2 * PI * (float)i / 7; horn((V3){0, -.45f, -1.25f}, (V3){.5f * cosf(a), .9f + .4f * sinf(a), -1}, UP, i ? 1.15f : 1.5f, .5f, .26f, .26f, 4, i & 1 ? SK_ACCENT : SK_GLASS); });
    PUT(h_hips, for (int i = 0; i < 6; i++) { const V3 a = {-1.95f - .02f * (float)i, .05f, -.45f + .27f * (float)i}, b = add(a, (V3){-.12f, -1.75f + .20f * (float)i, 0}); rod(a, b, .15f, SK_TRIM); disc(a, UP, .10f, .10f, .02f, SK_DARK, SK_DARK); ball(b, DOWN, .15f, 0, PI / 2, 2, SK_TRIM, 0); } BOTH rod((V3){-2.10f, -.55f + .12f * (float)d, -.62f}, (V3){-2.16f, -.55f + .12f * (float)d, 1.06f}, .07f, SK_METAL); rod((V3){-1.5f, .1f, .1f}, (V3){-1.98f, -.15f, .15f}, .09f, SK_METAL));
    s_bone = SKULL, s_hat = 1;
    { V3 p[17]; float r[17]; for (int i = 0; i < 17; i++) { const float t = 2 * PI * (float)i / 16; p[i] = (V3){sinf(t) * 1.26f, 1.32f + .05f * sinf(t * 5), -.10f + cosf(t) * 1.38f}, r[i] = .11f; } worm(p, r, 17, 1, SK_METAL, -1); }
    for (int i = 0; i < 18; i++) { const float t = 2 * PI * (float)i / 18; const V3 n = {sinf(t), 0, cosf(t)}; frond((V3){sinf(t) * 1.28f, 1.32f, -.10f + cosf(t) * 1.40f}, add(n, (V3){cosf(t) * .8f, i & 1 ? .9f : -.15f, -sinf(t) * .8f}), n, .82f, .22f, .4f, i % 3 ? SK_MAIN : SK_GLASS); }
    for (int i = 0; i < 5; i++) { const float t = -.95f + .48f * (float)i + (i > 2 ? .1f : 0); flower((V3){sinf(t) * 1.36f, 1.36f, -.10f + cosf(t) * 1.48f}, unit((V3){sinf(t), .25f, cosf(t)}), .30f + .08f * (float)(i & 1), 5, i & 1 ? SK_LIGHT1 : SK_LIGHT2, SK_GLOW); }
    ball((V3){0, 1.30f, -.12f}, UP, 1.14f, 0, 1.50f, 6, SK_DARK, 0);
    for (int r = 0; r < 3; r++) for (int i = 0; i < 9 - 2 * r; i++) { const float t = 2 * PI * ((float)i + .5f * (float)(r & 1)) / (float)(9 - 2 * r), u = .25f + .48f * (float)r; const V3 n = {sinf(t) * cosf(u), sinf(u), cosf(t) * cosf(u)}; horn(add((V3){0, 1.30f, -.12f}, mul(n, 1.02f)), add(n, (V3){.5f * cosf(t), .15f, -.5f * sinf(t) - .3f}), DOWN, .95f, .9f, .38f, .24f, 4, SK_DARK); }      /* her hair in curls */
    BOTH {
        V3 p[10]; float r[10];
        for (int i = 0; i < 10; i++) { const float a = .55f * (float)i, w = .62f - .035f * (float)i; p[i] = vx(d, .95f + .085f * (float)i, 1.95f + .05f - w * .75f + w * cosf(a) , .25f - w * sinf(a) * 1.15f), r[i] = .30f * (1 - .085f * (float)i); }
        p[0] = vx(d, .78f, 1.72f, .30f), worm(p, r, 10, 2, SK_LIGHT2, -1); for (int i = 1; i < 6; i++) ring(p[i], unit(sub(p[i + 1], p[i - 1])), -.05f, .05f, r[i] * 1.06f, .05f, SK_TRIM);
        frond(vx(d, .92f, .72f, -.10f), vx(d, 1, .05f, -.35f), vx(d, 0, 0, 1), 1.68f, .30f, .25f, SK_SILVER), frond(vx(d, .95f, .74f, -.04f), vx(d, 1, .05f, -.33f), vx(d, 0, 0, 1), 1.20f, .18f, .25f, SK_LIGHT1);
    }
}
/* ---- 31, Typhon: the father of monsters: storm coloured, serpents for feet and shoulders, wings that hide the sun, fire under his skin */
static void ep_drake(V3 o, V3 v, V3 to, float l, float turn, float r, float phase) {      /* a serpent with horns and an open mouth */
    snake(o, v, to, l, turn, .22f, r, phase, SK_METAL, SK_TRIM, SK_LIGHT2);
}
static void e_typhon(int k) {
    (void)k;
    ep_build(.26f, .20f, .22f, 0, .10f, 0, .96f, .94f);
    ep_skin_(SK_SILVER, SK_MAIN);
    ep_wear_(0, 2.6f, .10f, SK_MAIN, 0, -.8f, 0, 0, -PI, PI); ep_trim(1, .08f, SK_GLASS);
    BOTH { ep_on(1, d, .4f, -9.4f, .06f, .06f, SK_MAIN); for (int i = 0; i < 7; i++) ep_cord(1, d, -2.4f - 1.0f * (float)i, -2.4f - 1.0f * (float)i, 1, 0, .06f, .06f, SK_GLASS); }
    RIBBON(0, 1, .08f, .02f, .7f, SK_DARK, {.05f, 5.1f}, {.45f, 4.8f}, {.95f, 5.2f}, {1.2f, 6.2f}); RIBBON(0, -1, .08f, .02f, .7f, SK_DARK, {.05f, 5.1f}, {.45f, 4.8f}, {.95f, 5.2f}, {1.2f, 6.2f});
    for (int e = 0; e < 2; e++) {                            /* Etna, under his skin */
        const float w = e ? .11f : .24f, o = e ? .045f : .03f; const int c = e ? SK_LIGHT1 : SK_DARK;
        RIBBON(0, 1, w, o, .6f, c, {-.35f, 8.8f}, {-.10f, 7.6f}, {-.30f, 6.6f}, {.05f, 5.6f}, {-.12f, 4.4f}, {.20f, 3.4f}); RIBBON(0, 1, w, o, .6f, c, {-.10f, 7.6f}, {.45f, 7.9f}, {.80f, 7.2f}, {1.15f, 7.7f});
        RIBBON(0, 1, w, o, .6f, c, {.05f, 5.6f}, {.50f, 5.3f}, {.85f, 4.4f}); RIBBON(0, -1, w, o, .6f, c, {.30f, 6.6f}, {.75f, 6.3f}, {1.05f, 5.5f}); RIBBON(0, 1, w, o, .6f, c, {2.9f, 8.6f}, {2.6f, 7.2f}, {2.95f, 5.8f}, {2.7f, 4.4f});
        for (int d = -1; d <= 1; d += 2) { static const float p[5][2] = {{.6f, 1.9f}, {.2f, 2.5f}, {.7f, 3.1f}, {.3f, 3.8f}, {.6f, 4.6f}}; ep_ribbon_(p, 5, 1, d, w * .9f, o, .6f, c); }
    }
    BOTH {
        PUT(h_shoulder, ball(vx(d, 1.52f, 3.62f, -.15f), unit(vx(d, .5f, 1, -.1f)), .80f, 0, 1.9f, 5, SK_METAL, 0); for (int i = 0; i < 3; i++) ep_drake(vx(d, 1.15f + .30f * (float)i, 3.95f - .10f * (float)i, -.45f + .25f * (float)i), vx(d, .35f + .3f * (float)i, 1, -.55f + .15f * (float)i), vx(d, .55f, .1f, 1), 3.4f - .35f * (float)i, 1.75f, .30f - .03f * (float)i, 1.3f * (float)i));
        ep_on(0, d, 5.0f, 6.3f, .07f, .06f, SK_MAIN); for (int i = 0; i < 3; i++) ep_band_on(0, d, 5.1f + .45f * (float)i, .08f, .06f, SK_GLASS);
        PUT(h_fore, for (int i = 0; i < 3; i++) horn(ep_arm(d, -PI * .5f, 4.6f + .50f * (float)i, -.10f), vx(d, -.4f, .2f, -1), UP, .95f - .15f * (float)i, .4f, .15f, .15f, 3, SK_DARK));
        s_leg = d; PUT(h_shin, V3 p[14]; float r[14]; for (int i = 0; i < 14; i++) { const float q = (float)i / 13, a = .6f + 2 * PI * 1.9f * q; p[i] = ep_leg(d, a, -5.6f - 3.4f * q, .16f), r[i] = .10f + .16f * q; } worm(p, r, 14, 2, SK_METAL, -1); ep_drake(p[13], vx(d, .45f, -.15f, 1), UP, 1.5f, .8f, .27f, 0)); s_leg = 0;      /* and his legs end in them */
    }
    PUT(long_hang, for (int i = 0; i < 9; i++) { const float a = 2 * PI * ((float)i + .5f) / 9; ep_drake((V3){sinf(a) * 1.72f, -.35f, cosf(a) * 1.48f}, (V3){sinf(a) * .35f, -1, cosf(a) * .35f}, (V3){sinf(a), .1f, cosf(a)}, 2.1f + .5f * (float)(i & 1), .9f, .22f, 2.1f * (float)i); });
    ep_belt(1.9f, .8f, SK_ACCENT, SK_TRIM, SK_GLOW);
    side_(J_ANKLE, 1);
    ep_feet(SK_MAIN, SK_DARK, NONE);
    BOTH { side_(J_ANKLE, d); for (int i = -1; i <= 1; i++) horn((V3){.34f * (float)i, -.72f, 1.95f - .15f * (float)abs(i)}, (V3){.2f * (float)i, -.05f, 1}, DOWN, .75f, .6f, .16f, .18f, 3, SK_LIGHT2); }
    chest_();
    BOTH {                                                   /* the wings: arms of bone, skin between */
        s_wave = d > 0 ? FLAP_L : FLAP_R;
        const V3 o = vx(d, .5f, .9f, -1.15f), e = vx(d, 2.1f, 3.6f, -2.1f), h = vx(d, 4.5f, 5.0f, -2.5f), tip[5] = {vx(d, 7.4f, 4.5f, -3.0f), vx(d, 6.9f, 1.6f, -3.2f), vx(d, 5.2f, -.6f, -3.0f), vx(d, 3.0f, -1.4f, -2.5f), vx(d, .7f, -.6f, -1.3f)};
        const V3 arm[4] = {o, e, h, tip[0]}; const float ar[4] = {.34f, .26f, .20f, .03f}; worm(arm, ar, 4, 4, SK_DARK, -1);
        horn(h, vx(d, .1f, 1, .3f), vx(d, 1, 0, 0), .9f, .6f, .13f, .13f, 3, SK_LIGHT2);
        for (int i = 1; i < 4; i++) { const V3 f[3] = {h, add(mid(h, tip[i], .5f), (V3){0, .35f, -.15f}), tip[i]}; const float r[3] = {.13f, .10f, .02f}; worm(f, r, 3, 4, SK_DARK, -1); }
        for (int i = 0; i < 4; i++) { const Web w = {i == 3 ? o : h, i ? h : h, tip[i], tip[i + 1], .22f, .25f}; leaf(web_at, &w, 2, SK_ACCENT); }
        const Web in_ = {o, h, tip[3], e, 0, .1f}; (void)in_;
        s_wave = 0;
    }
    s_bone = SKULL;
    BOTH for (int i = 0; i < 3; i++) horn(vx(d, i ? .54f - .16f * (float)i : .46f, i ? 1.06f - .04f * (float)i : 1.00f, i ? .12f - .30f * (float)i : .10f), vx(d, 1, .55f + .3f * (float)i, -.1f), (V3){0, 1, -.3f}, i ? 2.0f - .4f * (float)i : 2.4f, .8f, .20f, .20f, 6, i ? SK_DARK : SK_LIGHT2);
    for (int i = 0; i < 5; i++) { const float a = -.6f + .3f * (float)i; horn((V3){sinf(a) * .85f, -.22f, .12f + cosf(a) * .90f}, (V3){sinf(a) * .5f, -1, .55f}, AHEAD, .85f - .5f * fabsf(a), .5f, .13f, .13f, 3, i & 1 ? SK_LIGHT1 : SK_TRIM); }
}
/* ---- 37, the Spartoi: a soldier sown as a dragon's tooth: bones over dark roots, teeth for armour, an old helm of bronze cracked open */
static void ep_bone(V3 a, V3 b, float r, int color) { const V3 p[5] = {a, mid(a, b, .18f), mid(a, b, .5f), mid(a, b, .82f), b}; const float q[5] = {r * 1.35f, r * .95f, r * .75f, r * .95f, r * 1.35f}; worm(p, q, 5, 1, color, -1); ball(a, sub(a, b), r * 1.35f, 0, PI / 2, 3, color, 0), ball(b, sub(b, a), r * 1.35f, 0, PI / 2, 3, color, 0); }
static void ep_tooth(V3 o, V3 v, V3 to, float l, float r, int color) { horn(o, v, to, l, .75f, r, r * .8f, 6, color); }
static void e_spartoi(int k) {
    (void)k;
    ep_build(.10f, .05f, .10f, 0, .20f, 0, .84f, .82f);
    s_enk = .30f, ep_skin(SK_GLASS);
    PUT(body_hang, for (int i = 0; i < 5; i++) BOTH {        /* the ribs, from the spine to the breastbone */
            V3 p[8]; float r[8]; const float t = 8.6f - 1.05f * (float)i; for (int j = 0; j < 8; j++) { const float q = (float)j / 7, th = (float)d * (.06f + (PI - .10f) * q); p[j] = ep_at(th, t + .55f * q - .5f * sinf(PI * q) - (i > 3 ? .3f * (1 - q) : 0), .10f), r[j] = .15f + .03f * sinf(PI * q); } if (i > 3) { p[0] = ep_at((float)d * .45f, t - .4f, .08f); } worm(p, r, 8, 2, SK_MAIN, -1); }
        { V3 p[5]; float r[5]; for (int j = 0; j < 5; j++) p[j] = ep_at(0, 9.2f - 1.1f * (float)j, .10f), r[j] = .22f - .025f * (float)j; worm(p, r, 5, 2, SK_LIGHT2, -1); }
        for (int j = 0; j < 9; j++) { const V3 o = ep_at(PI, 10.4f - 1.1f * (float)j, .05f); ball(o, UP, .27f, 0, PI, 4, SK_MAIN, 0); horn(o, (V3){0, -.35f, -1}, DOWN, .75f, .4f, .12f, .18f, 3, SK_LIGHT2); });
    BOTH PUT(body_hang, const V3 p[5] = {ep_at((float)d * .10f, .6f, .08f), ep_at((float)d * .60f, 1.5f, .14f), ep_at((float)d * 1.35f, 2.2f, .16f), ep_at((float)d * 2.2f, 1.9f, .12f), ep_at((float)d * 2.95f, 1.0f, .08f)}; const float r[5] = {.17f, .24f, .28f, .24f, .17f}; worm(p, r, 5, 3, SK_MAIN, -1));
    ep_straps(k_ep_short, 3, 9, .5f, .95f, 1.0f, SK_ACCENT, SK_TRIM);
    BOTH {
        PUT(sleeve_hang, ep_bone(ep_arm(d, .9f, 2.1f, .02f), ep_arm(d, .9f, 3.9f, .02f), .19f, SK_MAIN)); PUT(h_fore, ep_bone(ep_arm(d, .3f, 4.6f, .02f), ep_arm(d, .3f, 6.2f, .02f), .15f, SK_MAIN); ep_bone(ep_arm(d, 1.6f, 4.6f, .02f), ep_arm(d, 1.6f, 6.2f, .02f), .15f, SK_MAIN); ball(ep_arm(d, 0, 4.25f, -.55f), UP, .66f, 0, PI, 5, SK_MAIN, 0));
        PUT(jeans_hang, ep_bone(ep_leg(d, .25f, -2.3f, .02f), ep_leg(d, .05f, -4.4f, .02f), .24f, SK_MAIN)); PUT(h_shin, ep_bone(ep_leg(d, -.25f, -5.5f, .02f), ep_leg(d, -.25f, -8.9f, .02f), .19f, SK_MAIN); ep_bone(ep_leg(d, .75f, -5.5f, .02f), ep_leg(d, .75f, -8.9f, .02f), .14f, SK_MAIN); ball(ep_leg(d, 0, -4.95f, -.20f), AHEAD, .60f, 0, PI, 5, SK_LIGHT2, 0));
        ep_cord(1, d, -9.2f, -6.2f, 1.6f, (float)d, .05f, .11f, SK_DARK), ep_cord(1, d, -9.2f, -3.2f, 1.4f, 2 + (float)d, .04f, .09f, SK_DARK);      /* roots that never let go */
        PUT(h_shoulder, ball(vx(d, 1.75f, 3.95f, 0), unit(vx(d, .5f, 1, 0)), 1.14f, 0, 1.15f, 4, SK_TRIM, 0); for (int i = 0; i < 4; i++) ep_tooth(vx(d, 1.55f + .35f * (float)i, 4.95f - .20f * (float)i, .10f - .10f * (float)(i & 1)), vx(d, .35f + .30f * (float)i, 1, 0), vx(d, -1, .2f, 0), 1.65f - .22f * (float)i, .33f, SK_LIGHT2));
    }
    ep_belt(2.1f, .7f, SK_ACCENT, SK_TRIM, NONE);
    PUT(body_hang, for (int i = -2; i <= 2; i++) ep_tooth(ep_at(.24f * (float)i, 1.75f, .14f), (V3){.12f * (float)i, -1, .25f}, BACK, .85f - .15f * (float)abs(i), .15f, SK_LIGHT2));
    ep_feet(SK_GLASS, SK_DARK, SK_TRIM);
    BOTH { side_(J_ANKLE, d); for (int i = -1; i <= 1; i++) horn((V3){.32f * (float)i, -.70f, 1.9f}, (V3){.2f * (float)i, 0, 1}, DOWN, .8f, .5f, .15f, .15f, 3, SK_LIGHT2); }
    PUT(chest_hang, const V3 o = {0, 2.1f, -1.98f}; ep_shield(o, BACK, 1.55f, SK_TRIM, SK_METAL, SK_GLASS); for (int i = 0; i < 6; i++) { const float a = 2 * PI * (float)i / 6 + .5f; ep_tooth(add(o, (V3){.75f * cosf(a), .75f * sinf(a), -.14f}), (V3){cosf(a) * .7f, sinf(a) * .7f, -.7f}, (V3){-cosf(a), -sinf(a), 0}, .85f, .17f, SK_LIGHT2); } ball(add(o, (V3){0, 0, -.18f}), BACK, .36f, 0, PI / 2, 4, SK_MAIN, 0); BOTH rod(vx(d, .5f, 2.4f, -1.0f), add(o, vx(d, .5f, .2f, .05f)), .12f, SK_DARK));
    s_bone = SKULL;
    ep_cap(1.12f, .85f, .20f, .20f, -.06f, SK_TRIM, SK_METAL);
    s_wax = (V3){1, 0, 0};
    for (int i = 0; i < 7; i++) { const float a = -.65f + 2.05f * (float)i / 6; ep_tooth((V3){0, 1 + 1.32f * cosf(a), -.10f - 1.50f * sinf(a)}, (V3){0, cosf(a), -sinf(a) - .25f}, BACK, 1.15f + .5f * sinf(PI * (float)i / 6), .22f, i & 1 ? SK_MAIN : SK_LIGHT2); }
    s_wax = (V3){0, 0, 0};
    for (int i = 0; i < 8; i++) { const float t = -1.15f + 2.3f * (float)i / 7; const V3 p = ep_dome(t, ep_brim(t) + .06f, -.04f); horn(p, (V3){-sinf(t) * .10f, -1, -.05f}, (V3){-sinf(t), 0, -cosf(t)}, i == 0 || i == 7 ? .75f : .36f, .35f, .11f, .12f, 3, SK_LIGHT2); }      /* teeth along its rim */
}
#include "zeus.h"
static void (*epic_wear(int who))(int) {
    static void (*const k[DEMONS])(int) = {[26] = e_medusa, [25] = e_perseus, [24] = e_atlas, [39] = e_talos, [23] = e_hades, [12] = e_triton, [9] = e_spartan, [17] = e_athena, [18] = e_faun, [31] = e_typhon, [37] = e_spartoi, [35] = e_zeus};
    return k[who];
}
#undef NONE
