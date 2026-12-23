/* The city's (suit.h includes it, after desert.h): chrome, holograms and lamps, and then each of them, k his form. */
static void shades(int color) { visor(.60f, 1.10f, color); }
static void phones(float r, int lamp) { cups(r, 0, lamp); s_shape.y = 1.30f; ring((V3){0, .95f, -.12f}, BACK, -.13f, .13f, 1.12f, .14f, SK_MAIN); s_shape.y = 1; }      /* (their band goes over his head) */
static void ears(float h, float w, int color) {
    s_bone = SKULL;
    BOTH horn(vx(d, .66f, 1.62f, -.05f), vx(d, .32f, 1, 0), BACK, h, .08f, w * .4f, w, 3, color), horn(vx(d, .66f, 1.68f, .12f), vx(d, .32f, 1, .02f), BACK, h * .72f, .08f, w * .2f, w * .6f, 3, SK_LIGHT1);
}
static void mohawk(int n, float h, int color) {
    s_bone = SKULL;
    for (int i = 0; i < n; i++) { const float a = .75f - 2.0f * (float)i / (float)(n - 1); horn((V3){0, .72f + 1.12f * cosf(a), -.05f + 1.12f * sinf(a)}, (V3){0, cosf(a), sinf(a) - .25f}, BACK, h * (1 - .3f * fabsf(a)), .25f, .08f, .30f, 3, i & 1 ? P_RAY : color); }
}
static void mask(int color) { s_bone = SKULL; shell((V3){0, 0, 0}, -1.15f, 1.15f, -.40f, .90f, 1.16f, .44f, 1.08f, 1.32f, color, SK_TRIM); BOTH disc(vx(d, .72f, .0f, .98f), unit(vx(d, .7f, -.1f, .8f)), .22f, .18f, .22f, SK_METAL, SK_LIGHT1); }
static void helm(int face) {                                /* whole, a screen for a face */
    s_bone = SKULL;
    ball((V3){0, .95f, -.15f}, AHEAD, 1.62f, .95f, PI, 6, SK_MAIN, 0);
    ring((V3){0, .95f, -.15f}, AHEAD, .86f, 1.10f, 1.34f, .2f, SK_TRIM);
    disc((V3){0, .95f, .55f}, AHEAD, 1.30f, 1.22f, .42f, SK_DARK, face);
    BOTH disc(vx(d, 1.5f, .95f, -.2f), vx(d, 1, 0, 0), .5f, .4f, .22f, SK_METAL, P_CORE);
}
static void box_head(int face, float h) {                   /* a television on his shoulders */
    s_bone = SKULL;
    block((V3){0, 1.0f, -1.35f}, AHEAD, 1.75f, 1.45f, 2.75f, SK_MAIN, SK_DARK), block((V3){0, 1.0f, 1.35f}, AHEAD, 1.45f, 1.15f, .16f, SK_TRIM, face);
    BOTH horn(vx(d, .3f, 2.4f, 0), vx(d, .55f, 1, 0), BACK, h, .1f, .07f, .07f, 3, SK_METAL), ball(vx(d, .3f + .48f * h, 2.4f + .87f * h, 0), UP, .16f, 0, PI, 3, SK_LIGHT1, 0);
}
static void holo(float size, float from, float to, int n) { /* wings of light: nothing of them is there */
    chest_();
    BOTH disc(vx(d, .55f, .8f, -1.2f), unit(vx(d, .5f, 0, -1)), .44f, .34f, .5f, SK_METAL, P_CORE);
    s_glass = 0x5c;
    if (n & 1) BOTH bat_wing(d, vx(d, .7f, .85f, -1.75f), size, from - .85f, n > 5 ? 6 : n < 4 ? 4 : n, to < -.75f ? P_HEX : P_VENT, SK_LIGHT1);
    else BOTH blade_wing(d, vx(d, .7f, .85f, -1.75f), size, from, to, n, SK_LIGHT1, P_VENT);
    s_glass = 0;
}
static void drones(int n, float r, float up) {
    chest_();
    for (int i = 0; i < n; i++) {
        const float a = PI * (float)(2 * i + 1) / (float)n + PI / 2;
        const V3 o = {sinf(a) * r, up + .5f * (float)(i % 2), cosf(a) * r * .75f - .6f};
        s_wave = FLOAT;
        block(o, AHEAD, .52f, .30f, .5f, SK_MAIN, P_SCREEN);
        BOTH ring(add(o, vx(d, .82f, .1f, .25f)), UP, -.05f, .05f, .36f, .09f, SK_LIGHT1), ring(add(o, vx(d, .82f, .1f, .25f)), UP, -.03f, .03f, .12f, .12f, SK_METAL);
        horn(add(o, (V3){0, .28f, .2f}), UP, BACK, .6f, 0, .05f, .05f, 2, SK_TRIM);
        s_wave = 0;
    }
}
static void screens(int n, float r, float size) {           /* pages that float about him */
    chest_();
    s_wave = FLOAT;
    for (int i = 0; i < n; i++) {
        const float a = (n > 1 ? -1.2f + 2.4f * (float)i / (float)(n - 1) : 0) + PI;
        const V3 o = {sinf(a) * r, 1.0f + .9f * (float)(i & 1), cosf(a) * r - .5f}, out = {sinf(a), 0, cosf(a)};
        block(o, out, size, size * .68f, .14f, SK_TRIM, P_SCREEN);
    }
    s_wave = 0;
}
static void katana(int n, float l) {
    chest_();
    for (int i = 0; i < n; i++) {
        const float d = i & 1 ? -1.f : 1.f;
        const V3 o = {d * 1.15f, 1.45f, -1.5f - .3f * (float)i}, v = unit((V3){-d * .62f, -1, -.05f});
        horn(o, v, (V3){-d, .3f, 0}, l, .22f, .09f, .26f, 7, P_BLADE), ring(o, v, -.08f, .08f, .42f, .24f, SK_TRIM), disc(o, mul(v, -1), .15f, .13f, 1.4f, P_STRIPE, SK_LIGHT1);
    }
}
static void speakers(float s) {
    chest_();
    BOTH { block(vx(d, 1.45f * s, .7f, -1.3f), unit(vx(d, .15f, 0, -1)), .95f * s, 1.5f * s, 1.0f * s, SK_MAIN, SK_DARK); for (int i = 0; i < 2; i++) disc(vx(d, 1.60f * s, .7f + (i ? .75f : -.45f) * s, -1.3f - 1.0f * s), unit(vx(d, .15f, 0, -1)), (i ? .42f : .74f) * s, (i ? .34f : .62f) * s, .16f, SK_TRIM, P_CORE); }
}
static void cables(int n, float l) { chest_(); BOTH for (int i = 0; i < n; i++) horn(vx(d, .5f + .2f * (float)i, 1.2f - .5f * (float)i, -1.2f), vx(d, .8f, .5f - .3f * (float)i, -1), DOWN, l - .4f * (float)i, 2.4f, .15f, .15f, 9, i & 1 ? SK_LIGHT1 : SK_ACCENT); }
static void arms_back(int n, float l, int blade) {          /* limbs of steel off his back */
    chest_();
    BOTH for (int i = 0; i < n; i++) {
        const V3 o = vx(d, .6f, .9f - .8f * (float)i, -1.3f), v = unit(vx(d, 1, .85f - .8f * (float)i, -.35f)), e = add(o, mul(v, l * .52f));
        horn(o, v, UP, l * .62f, 0, .26f, .26f, 3, SK_METAL), ball(e, UP, .36f, 0, PI, 4, SK_TRIM, 0), horn(e, unit(vx(d, .35f, .4f - .5f * (float)i, 1)), DOWN, l * .72f, .5f, .22f, .26f, 5, blade);
    }
}
static void collar_neon(float up) { chest_(); shell((V3){0, .1f, -.05f}, .85f, 2 * PI - .85f, 1.25f, 1.46f, 1.24f, 1.6f + up, 1.86f, 1.54f, SK_MAIN, SK_LIGHT1); }
static void coat(float tall, int cloth) { rags(1.75f, .8f, tall, .8f, cloth); }
static void vest(int face) { breast(face, 1); }
static void rig(int box) {                                  /* what runs it all, on his back */
    chest_();
    block((V3){0, .3f, -1.1f}, BACK, .95f, 1.15f, .75f, SK_MAIN, box);
    BOTH disc(vx(d, .5f, -.9f, -1.5f), (V3){0, -1, -.3f}, .24f, .36f, .4f, SK_METAL, SK_LIGHT1);
}
static void sleeves_neon(int color, int lamp, float claws, float blade) { cuffs(color, lamp, claws, blade); BOTH { side_(J_ELBOW, d); ring((V3){0, 0, 0}, vx(d, 1, 0, 0), -.10f, .10f, 1.0f, .2f, SK_LIGHT1); } }
static void soles(int color, int lamp, float fin) { greaves(color, lamp, fin); BOTH { side_(J_SHIN, d); ring((V3){0, .55f, .1f}, UP, -.06f, .10f, 1.18f, .14f, SK_LIGHT1); } }
static void ring_holo(float r, int n) { chest_(); s_glass = 0x68; saturn((V3){0, .8f, -2.2f}, AHEAD, r, .5f, P_VENT, SK_LIGHT1); s_glass = 0; for (int i = 0; i < n; i++) { const float a = 2 * PI * (float)i / (float)n; s_wave = FLOAT; block((V3){sinf(a) * (r + .3f), .8f + cosf(a) * (r + .3f), -2.3f}, BACK, .22f, .22f, .2f, SK_METAL, SK_LIGHT1); s_wave = 0; } }

LOOK(c_goku, if (k < 4) shades(k > 1 ? SK_LIGHT2 : SK_LIGHT1); phones(.55f, P_CORE); if (!k) rig(P_STRIPE); if (k == 1) speakers(.7f); if (k > 1) holo(.8f + .18f * (float)k, 1.1f, -.2f - .15f * (float)k, 2 + k); if (k > 2) ring_holo(1.8f, 6); if (k == 5) ears(1.8f, .5f, SK_MAIN), arms_back(1, 5.0f, P_BLADE); vest(P_CORE); collar_neon(.2f); pads(k > 1 ? 1 : 0, 1, P_CORE, 0); waistband(P_STAR, 0, 0); sleeves_neon(SK_MAIN, P_SCREEN, k == 5 ? 1.6f : 0, k > 2 ? 1.6f : 0); soles(SK_MAIN, P_BOLT, k > 1 ? .9f : 0);)
LOOK(c_ggt, visor(1.42f, 1.86f, SK_LIGHT1); phones(.55f, P_STAR); if (k < 2) rig(k ? P_CORE : P_SCREEN); if (k) holo(.7f + .3f * (float)k, .9f, -.4f, 2 + k); if (k == 2) drones(2, 3.8f, 2.0f); collar_neon(.1f); pads(0, .95f, P_CORE, 0); waistband(P_STAR, 0, 0); sleeves_neon(SK_MAIN, P_SCREEN, 0, 0); soles(SK_MAIN, P_CORE, k ? .8f : 0);)
LOOK(c_kid, ears(k ? 1.7f : 1.1f, .55f, SK_MAIN); shades(SK_LIGHT1); drones(k ? 4 : 2, 3.6f, 2.0f); rig(P_SCREEN); if (k) holo(.8f, .8f, -.3f, 3); collar_neon(.2f); pads(0, .95f, P_SCALE, 0); waistband(P_SCALE, 0, 0); sleeves_neon(SK_MAIN, P_SCREEN, 0, 0); soles(SK_MAIN, P_SCALE, 0);)
LOOK(c_teen, mask(SK_MAIN); phones(.5f, P_CORE); coat(5.6f + (float)k, P_VENT); if (k) katana(k, 6.2f); if (k == 2) ring_holo(2.0f, 6); collar_neon(.35f); pads(k ? 1 : 3, .95f, P_CORE, 0); waistband(P_BOLT, 0, 0); sleeves_neon(SK_MAIN, P_BOLT, 0, k ? 1.4f : 0); soles(SK_MAIN, P_BOLT, 0);)
LOOK(c_gohan, shades(SK_LIGHT1); cups(.5f, k ? 0 : 1.0f, P_SCREEN); if (k < 2) screens(3 + 2 * k, 3.6f, .95f); if (k) holo(.7f + .22f * (float)k, 1.1f, -.2f - .2f * (float)k, 3 + k); if (k == 3) ring_holo(2.3f, 8); if (!k) coat(6.4f, SK_MAIN); vest(P_SCREEN); collar_neon(.2f); pads(k > 1 ? 1 : 0, .95f, P_SCREEN, 0); waistband(P_SCREEN, 0, 0); sleeves_neon(SK_MAIN, P_SCREEN, 0, k > 1 ? 1.4f : 0); soles(SK_MAIN, P_PANEL, .3f * (float)k);)
LOOK(c_saiya, helm(P_STAR); mohawk(5, .9f, SK_LIGHT1); vest(P_STAR); pads(1, 1, P_STAR, 0); waistband(P_STAR, 0, 0); sleeves_neon(SK_MAIN, P_SCREEN, 0, 1.2f); soles(SK_MAIN, P_STAR, .8f);)
LOOK(c_goten, visor(1.42f, 1.86f, SK_LIGHT1); phones(.6f, P_CORE); if (k) speakers(.75f), holo(.8f, .6f, -.3f, 3); else rig(P_SCALE); collar_neon(.1f); pads(0, .95f, P_SCALE, 0); waistband(P_SCALE, 0, 0); sleeves_neon(SK_MAIN, P_SCALE, 0, 0); soles(SK_MAIN, P_CORE, k ? .8f : 0);)
LOOK(c_vegeta, shades(SK_LIGHT1); collar_neon(.75f); vest(P_CORE); if (!k) coat(7.6f, SK_MAIN); if (k) holo(.85f + .2f * (float)k, 1.15f, -.6f, 3 + k); if (k > 1) drones(2, 4.2f, 2.4f); if (k == 3) arms_back(1, 5.0f, P_BLADE), ears(1.6f, .4f, SK_MAIN); pads(1, 1, P_CORE, 0); waistband(P_CORE, 0, 0); sleeves_neon(P_PANEL, P_SCREEN, k == 3 ? 1.5f : 0, k ? 1.3f : 0); soles(P_PANEL, P_CORE, .3f * (float)k);)
LOOK(c_vgt, shades(SK_DARK); collar_neon(.45f); coat(k ? 7.4f : 6.0f, k ? P_VENT : SK_MAIN); if (k) katana(2, 6.4f), ring_holo(1.9f, 6); pads(2, .95f, P_BOLT, k ? 0 : 1); waistband(P_STAR, 0, 0); sleeves_neon(SK_METAL, P_BOLT, 0, 0); soles(SK_MAIN, P_BOLT, 0);)
LOOK(c_trunks, phones(.52f, P_CORE); if (k) shades(SK_LIGHT1); katana(k == 2 ? 2 : 1, 6.6f + .5f * (float)k); if (k) holo(.7f + .25f * (float)k, .9f, -.4f, 2 + k); if (k == 2) ring_holo(2.1f, 8); collar_neon(.35f); vest(P_BOLT); pads(k ? 1 : 0, .95f, P_BOLT, 0); waistband(P_BOLT, 0, 0); sleeves_neon(SK_MAIN, P_SCREEN, 0, k ? 1.5f : 0); soles(SK_MAIN, P_BOLT, .4f * (float)k);)
LOOK(c_ktr, ears(k ? 1.5f : .9f, .45f, SK_MAIN); phones(.55f, P_STAR); rig(P_BOLT); if (k) holo(.85f, .9f, -.4f, 4), drones(2, 3.6f, 2.4f); collar_neon(.2f); pads(0, .95f, P_STAR, 0); waistband(P_STAR, 0, 0); sleeves_neon(SK_MAIN, P_BOLT, 0, 0); soles(SK_MAIN, P_STAR, k ? .8f : 0);)
LOOK(c_krillin, phones(.78f, P_CORE); shades(SK_LIGHT1); s_bone = SKULL; shell((V3){0, 0, -.1f}, -PI + .02f, PI - .02f, 1.75f, 1.05f, 1.02f, 2.05f, .78f, .78f, P_SCALE, SK_LIGHT1); speakers(k ? 1.05f : .8f); if (k) ring_holo(2.5f, 10), screens(2, 4.2f, .8f); collar_neon(.1f); pads(0, .95f, P_CORE, 0); waistband(P_SCALE, 0, 0); sleeves_neon(SK_MAIN, P_SCALE, 0, 0); soles(SK_MAIN, P_CORE, 0);)
LOOK(c_piccolo, shades(SK_LIGHT1); s_bone = SKULL; BOTH for (int i = 0; i <= k; i++) horn(vx(d, .5f + .22f * (float)i, 1.75f - .1f * (float)i, .1f - .3f * (float)i), vx(d, .4f + .25f * (float)i, 1, -.4f), BACK, 2.6f + .4f * (float)i, 1.0f, .08f, .08f, 6, SK_LIGHT1); coat(8.0f, k ? P_VENT : SK_MAIN); cables(1 + k, 4.6f); if (k) screens(3, 4.2f, .9f); if (k == 2) ring_holo(2.6f, 8), arms_back(1, 5.4f, P_HORN); collar_neon(.6f); pads(1, 1, P_HEX, 0); waistband(P_HEX, 0, 0); sleeves_neon(P_PANEL, P_SCREEN, 0, k ? 1.4f : 0); soles(P_PANEL, P_HEX, 0);)
LOOK(c_tien, s_bone = SKULL; ring((V3){0, 1.36f, 0}, UP, 0, .22f, 1.22f, .14f, SK_MAIN); disc((V3){0, 1.62f, 1.1f}, unit((V3){0, .15f, 1}), .34f, .26f, .3f, SK_TRIM, P_STAR); cups(.45f, 0, P_CORE); arms_back(1, 5.6f, SK_METAL); drones(3, 3.8f, 2.2f); vest(P_STAR); pads(0, 1, P_STAR, 0); waistband(P_STAR, 0, 0); sleeves_neon(SK_MAIN, P_STAR, 0, 0); soles(SK_MAIN, P_STAR, 0);)
LOOK(c_yam, ears(1.6f, .55f, SK_MAIN); mask(SK_TRIM); rig(P_BOLT); collar_neon(.4f); spine(4, 1.0f, P_BLADE); pads(0, 1, P_CORE, 1); vest(P_BOLT); waistband(P_BOLT, 0, 0); sleeves_neon(SK_MAIN, P_CORE, 1.8f, 0); soles(SK_MAIN, P_BOLT, .8f);)
LOOK(c_hercule, box_head(P_STAR, k ? 2.0f : 1.4f); if (k) screens(5, 4.4f, 1.15f), ring_holo(2.6f, 10); else coat(8.0f, P_VENT); pads(2, 1.1f, P_SCALE, 0); waistband(0, 0, 0); joint_(J_HIPS); disc((V3){0, 1.9f, 1.5f}, AHEAD, .98f, .86f, .34f, SK_TRIM, P_STAR); sleeves_neon(SK_MAIN, P_SCALE, 0, 0); soles(SK_MAIN, P_STAR, k ? 1.0f : 0);)
LOOK(c_videl, phones(.6f, P_CORE); visor(1.42f, 1.82f, SK_LIGHT1); rig(P_SCREEN); drones(1, 3.2f, 2.8f); collar_neon(.25f); pads(0, .95f, P_BOLT, 0); waistband(P_BOLT, 0, 0); sleeves_neon(SK_MAIN, P_SCREEN, 0, 0); soles(SK_MAIN, P_CORE, .7f);)
LOOK(c_sa2, helm(P_SCALE); ears(1.1f + .5f * (float)k, .4f, SK_LIGHT1); if (k) holo(1.0f, .9f, -.5f, 5); vest(P_SCALE); pads(1, .95f, P_SCALE, 0); waistband(P_SCALE, 0, 0); sleeves_neon(SK_MAIN, P_SCALE, 0, 0); soles(SK_MAIN, P_SCALE, .6f);)
LOOK(c_pan, visor(1.44f, 1.86f, SK_LIGHT1); phones(.55f, P_STAR); chest_(); block((V3){0, -.5f, -1.2f}, BACK, .55f, 2.6f, .22f, SK_LIGHT1, P_STRIPE); BOTH for (int i = 0; i < 2; i++) disc(vx(d, .62f, i ? 1.3f : -2.3f, -1.45f), vx(d, 1, 0, 0), .3f, .26f, .2f, SK_TRIM, P_CORE); collar_neon(.1f); pads(0, .95f, P_STAR, 0); waistband(P_STAR, 0, 0); sleeves_neon(SK_MAIN, P_SCREEN, 0, 0); soles(SK_MAIN, P_CORE, .6f);)
LOOK(c_raditz, shades(SK_LIGHT1); mask(SK_METAL); cables(3, 5.0f); vest(P_BOLT); pads(2, 1, P_CORE, 0); arms_back(1, 5.0f, P_BLADE); waistband(P_BOLT, 0, 0); sleeves_neon(SK_METAL, P_CORE, 1.5f, 0); soles(SK_METAL, P_BOLT, .8f);)
LOOK(c_nappa, mohawk(6, 1.3f, SK_LIGHT1); shades(SK_LIGHT1); vest(P_STRIPE); pads(2, 1.1f, P_STRIPE, 0); rig(P_CORE); chest_(); BOTH band(vx(d, 1.7f, 1.0f, -1.6f), unit((V3){(float)d * .15f, .5f, 1}), (float[]){0, .50f}, (float[]){3.0f, .42f}, (float[]){0, 1}, (float[]){0, 1}, SK_METAL), ring(vx(d, 2.05f, 2.25f, .95f), unit((V3){(float)d * .15f, .5f, 1}), 0, .3f, .56f, .2f, SK_LIGHT1); waistband(P_STRIPE, 0, 0); sleeves_neon(P_PANEL, P_CORE, 0, 0); soles(P_PANEL, P_STRIPE, 0);)
LOOK(c_ginyu, shades(SK_LIGHT1); collar_neon(.8f); vest(P_CORE); coat(7.8f, P_VENT); screens(3, 4.0f, .95f); pads(1, 1.1f, P_STAR, 0); waistband(P_STAR, 0, 0); sleeves_neon(P_PANEL, P_SCREEN, 0, 1.2f); soles(P_PANEL, P_STAR, .8f);)
LOOK(c_recoome, visor(.62f, 1.10f, SK_LIGHT1); vest(P_STRIPE); speakers(1.1f); pads(2, 1.12f, P_CORE, 0); waistband(P_CORE, 0, 0); sleeves_neon(P_PANEL, P_CORE, 0, 0); BOTH { side_(J_WRIST, d); block(vx(d, .3f, 0, 0), vx(d, 1, 0, 0), .95f, .95f, 1.2f, SK_MAIN, P_STRIPE); } soles(P_PANEL, P_CORE, 0);)
LOOK(c_frieza, if (k != 2) shades(SK_LIGHT1); if (k == 2) mask(SK_METAL); s_bone = SKULL; BOTH horn(vx(d, 1.0f, 1.3f, 0), vx(d, 1, .5f, -.1f), UP, .9f + .25f * (float)k, .7f, .12f, .24f, 4, P_HORN); collar_neon(.3f); vest(P_HEX); if (k == 0) chest_(), saturn((V3){0, -3.4f, 0}, UP, 2.6f, .7f, P_VENT, SK_LIGHT1); if (k == 1) speakers(.9f); if (k == 2) arms_back(2, 5.4f, P_BLADE); if (k > 2) holo(.65f + .14f * (float)k, 1.1f, -.7f, k + 1); if (k > 3) ring_holo(2.4f, 8); if (k == 5) drones(4, 4.4f, 2.6f); pads(1, .95f, P_HEX, 0); waistband(P_HEX, 0, 0); sleeves_neon(P_PANEL, P_HEX, k == 2 || k == 5 ? 1.4f : 0, k > 3 ? 1.5f : 0); soles(P_PANEL, P_HEX, .2f * (float)k);)
LOOK(c_a16, shades(SK_LIGHT1); cups(.5f, 1.4f, P_CORE); vest(P_CORE); rig(P_PANEL); chest_(); BOTH for (int i = 0; i < 3; i++) disc(vx(d, .7f + .55f * (float)i, 1.6f - .1f * (float)i, -1.5f), (V3){(float)d * .1f, 1, -.2f}, .26f, .34f, 1.3f - .25f * (float)i, SK_METAL, SK_LIGHT1); pads(2, 1.05f, P_CORE, 0); waistband(P_CORE, 0, 0); sleeves_neon(P_PANEL, P_SCREEN, 0, 0); soles(P_PANEL, P_CORE, 0);)
LOOK(c_a17, mask(SK_MAIN); neckcloth(P_VENT, 5.4f); rig(P_STAR); drones(2, 3.8f, 2.4f); pads(0, .95f, P_STAR, 1); waistband(P_STAR, 0, 0); sleeves_neon(SK_MAIN, P_SCREEN, 0, 1.4f); soles(SK_MAIN, P_STAR, .6f);)
LOOK(c_a18, shades(SK_LIGHT1); s_bone = SKULL; BOTH disc(vx(d, 1.08f, .35f, .05f), vx(d, 1, 0, 0), .2f, .2f, .12f, SK_TRIM, SK_LIGHT2); holo(1.05f, .95f, -.75f, 6); collar_neon(.35f); vest(P_BOLT); pads(3, .95f, 0, 0); waistband(P_BOLT, 0, 0); sleeves_neon(SK_MAIN, P_SCREEN, 0, 0); soles(SK_MAIN, P_BOLT, .6f);)
LOOK(c_gero, s_bone = SKULL; s_glass = 0x30; ball((V3){0, 1.35f, -.05f}, UP, 1.45f, 0, 1.35f, 5, SK_GLASS, 0); s_glass = 0; ring((V3){0, 1.60f, -.05f}, UP, -.1f, .18f, 1.46f, .2f, SK_TRIM); visor(.62f, 1.08f, SK_LIGHT1); cables(3, 4.2f); screens(4, 3.8f, .85f); arms_back(1, 5.2f, P_HORN); collar_neon(.4f); waistband(P_SCREEN, 0, 0); sleeves_neon(SK_METAL, P_CORE, 0, 0); soles(SK_MAIN, P_SCREEN, 0);)
LOOK(c_cell, visor(.62f, 1.06f, SK_LIGHT1); vest(P_HEX); cables(1 + (k > 1), 4.4f); if (k) drones(1 + k, 4.0f, 2.2f); if (k > 1) holo(.7f + .2f * (float)k, .9f, -.7f, 3 + k); if (k == 3) ring_holo(2.6f, 12); pads(1, .95f, P_HEX, 0); waistband(P_HEX, 0, 0); sleeves_neon(P_PANEL, P_HEX, k > 1 ? 1.4f : 0, 1.4f); soles(P_PANEL, P_HEX, .3f * (float)k);)
LOOK(c_buu, shades(SK_LIGHT1); phones(.75f, P_CORE); chest_(); disc((V3){0, -.7f, 1.95f}, AHEAD, .95f, .8f, .3f, SK_TRIM, P_SCALE); speakers(1.0f); collar_neon(.2f); pads(0, 1, P_STAR, 0); waistband(P_STAR, 0, 0); sleeves_neon(SK_MAIN, P_SCALE, 0, 0); soles(SK_MAIN, P_STAR, 0);)
LOOK(c_sbuu, shades(SK_LIGHT1); cups(.55f, 1.6f, P_CORE); holo(1.0f, .8f, -.6f, 4); cables(2, 4.4f); vest(P_SCALE); pads(1, 1, P_SCALE, 0); waistband(P_SCALE, 0, 0); sleeves_neon(P_PANEL, P_SCREEN, 0, 1.4f); soles(P_PANEL, P_SCALE, .8f);)
LOOK(c_kbuu, mask(SK_TRIM); mohawk(5, 1.4f, SK_LIGHT1); arms_back(2, 4.6f, P_BLADE); vest(P_BOLT); pads(3, .95f, 0, 0); waistband(P_BOLT, 0, 0); sleeves_neon(SK_MAIN, P_BOLT, 1.6f, 0); soles(SK_MAIN, P_BOLT, .9f);)
LOOK(c_dabura, mask(SK_TRIM); s_bone = SKULL; BOTH horn(vx(d, .55f, 1.6f, .85f), vx(d, .4f, 1, .5f), BACK, 2.0f + (float)k, .7f, .2f, .22f, 6, P_HORN); collar_neon(.9f); if (k) holo(1.3f, 1.0f, -.6f, 6), katana(2, 7.0f); else katana(1, 7.0f); pads(1, 1.05f, P_STAR, 0); waistband(P_STAR, 0, 0); sleeves_neon(P_PANEL, P_BOLT, k ? 1.6f : 0, 1.2f); soles(P_PANEL, P_STAR, k ? 1.0f : 0);)
LOOK(c_cooler, shades(SK_LIGHT1); mohawk(5, 1.0f + .3f * (float)k, P_HORN); vest(P_HEX); if (!k) drones(3, 4.0f, 2.4f); if (k == 1) arms_back(2, 5.4f, P_BLADE); if (k == 2) holo(1.2f, 1.1f, -.8f, 7), ring_holo(2.4f, 8); pads(1, 1, P_HEX, 0); waistband(P_HEX, 0, 0); sleeves_neon(P_PANEL, P_HEX, k ? 1.5f : 0, k ? 1.5f : 0); soles(P_PANEL, P_HEX, .5f * (float)k);)
LOOK(c_bardock, headband(SK_LIGHT1, 0, 3.6f); shades(SK_LIGHT1); vest(P_BOLT); rig(P_STRIPE); pads(2, 1, P_BOLT, -1); waistband(P_BOLT, 0, 0); sleeves_neon(SK_METAL, P_CORE, 0, 1.6f); soles(SK_MAIN, P_BOLT, 0);)
LOOK(c_broly, visor(.60f, 1.12f, SK_LIGHT1); vest(P_CORE); arms_back(k ? 2 : 1, k ? 6.4f : 5.4f, SK_METAL); rig(P_STRIPE); if (k) cables(3, 5.4f), ring_holo(2.6f, 10); pads(2, k ? 1.15f : 1.05f, P_STRIPE, 0); waistband(P_CORE, 0, 0); sleeves_neon(SK_METAL, P_CORE, k ? 1.6f : 0, 0); BOTH { side_(J_CUFF, d); for (int e = -1; e <= 1; e += 2) disc((V3){(float)-d * 1.0f, .2f, (float)e * .85f}, vx(d, 1, 0, 0), .18f, .18f, 1.5f, SK_TRIM, SK_LIGHT1); } soles(SK_METAL, P_STRIPE, 0);)
LOOK(c_syn, mask(SK_METAL); shades(SK_LIGHT1); vest(P_STAR); drones(k ? 7 : 5, 4.2f, 2.0f); if (k) holo(1.25f, 1.0f, -.7f, 6); spine(4, 2.0f, P_BLADE); pads(1, 1.05f, P_STAR, 0); waistband(P_STAR, 0, 0); sleeves_neon(P_PANEL, P_STAR, 1.4f, k ? 1.6f : 0); soles(P_PANEL, P_STAR, .8f);)
LOOK(c_saiba, shades(SK_LIGHT1); mohawk(5, 1.1f, SK_ACCENT); rig(P_SCALE); collar_neon(.4f); pads(0, .9f, P_SCALE, 0); waistband(P_SCALE, 0, 0); sleeves_neon(SK_MAIN, 0, 1.0f, 0); soles(SK_MAIN, P_SCALE, 0);)
LOOK(c_baby, visor(.62f, 1.10f, SK_LIGHT1); s_bone = SKULL; crown(5, .9f, SK_TRIM, P_BLADE); collar_neon(.7f); vest(P_CORE); cables(3, 5.0f); holo(1.0f, .2f, -1.0f, 5); pads(1, 1.05f, P_CORE, 0); waistband(P_CORE, 0, 0); sleeves_neon(P_PANEL, P_SCREEN, 0, 1.4f); soles(P_PANEL, P_CORE, .8f);)
LOOK(c_s17, shades(SK_LIGHT1); vest(P_CORE); rig(P_CORE); chest_(); BOTH horn(vx(d, 1.0f, 1.2f, -1.6f), vx(d, .35f, 1, -.2f), BACK, 3.2f, .3f, .4f, .4f, 3, SK_METAL), disc(vx(d, 1.0f, 1.0f, -1.6f), unit(vx(d, .35f, 1, -.2f)), .5f, .42f, 1.6f, SK_MAIN, SK_LIGHT1); pads(2, 1.1f, P_CORE, 0); waistband(P_CORE, 0, 0); sleeves_neon(P_PANEL, P_CORE, 1.2f, 0); BOTH { side_(J_WRIST, d); disc(vx(d, .1f, 1.0f, 0), vx(d, 1, 0, 0), .34f, .30f, 1.4f, SK_METAL, SK_LIGHT1); } soles(P_PANEL, P_CORE, .8f);)
LOOK(c_janemba, mask(SK_TRIM); shades(SK_LIGHT1); arms_back(1, 5.6f, P_BLADE); katana(1, 8.0f); vest(P_SCALE); screens(2, 4.4f, 1.0f); pads(2, 1.05f, P_BOLT, 0); waistband(P_SCALE, 0, 0); sleeves_neon(P_PANEL, P_BOLT, 1.6f, 0); soles(P_PANEL, P_BOLT, .8f);)
LOOK(c_pikkon, shades(SK_LIGHT1); cups(.5f, 0, P_CORE); coat(7.0f, P_VENT); ring_holo(2.4f, 8); collar_neon(.55f); vest(P_STAR); pads(3, 1, 0, 0); waistband(P_STAR, 0, 0); sleeves_neon(SK_MAIN, P_SCREEN, 0, 0); soles(SK_MAIN, P_STAR, 0);)
static void (*const k_cyber_make[DEMONS])(int) = {c_goku, c_ggt, c_kid, c_teen, c_gohan, c_saiya, c_goten, c_vegeta, c_vgt, c_trunks, c_ktr, c_krillin, c_piccolo, c_tien, c_yam, c_hercule, c_videl, c_sa2, c_pan, c_raditz, c_nappa, c_ginyu, c_recoome, c_frieza, c_a16, c_a17, c_a18, c_gero, c_cell, c_buu, c_sbuu, c_kbuu, c_dabura, c_cooler, c_bardock, c_broly, c_syn, c_saiba, c_baby, c_s17, c_janemba, c_pikkon};