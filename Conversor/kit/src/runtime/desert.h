/* The desert's (suit.h includes it, after packs.h): what its people wear, and then each of them, k his form. Linen, leather, gold and stone; every
   form has the sun a little higher. */
#define LOOK(name, ...) static void name(int k) { (void)k; __VA_ARGS__ }
#define BOTH for (int d = -1; d <= 1; d += 2)
static void chest_(void) { joint_(J_CHEST); }
static void turban(int cloth, float h, int gem) {
    s_bone = SKULL;
    for (int i = 0; i < 3; i++) ring((V3){0, 1.34f + .30f * h * (float)i, -.06f - .04f * (float)i}, (V3){i & 1 ? .16f : -.16f, 1, -.14f}, 0, .42f * h, 1.40f - .10f * (float)i, .34f, i & 1 ? SK_MAIN : cloth);
    ball((V3){0, 1.62f + .28f * h, -.1f}, UP, 1.12f, 0, 1.25f, 4, cloth, 0);
    disc((V3){0, 1.62f, 1.28f}, AHEAD, .30f, .22f, .22f, SK_TRIM, gem);
    horn((V3){0, 1.85f, 1.36f}, (V3){0, 1, -.1f}, BACK, 1.5f, .7f, .06f, .30f, 5, P_SCALE);
    s_wave = SWAY;
    horn((V3){.5f, 1.4f, -1.25f}, (V3){.25f, -.5f, -1}, DOWN, 3.0f, .9f, .08f, .42f, 6, cloth);
    s_wave = 0;
}
/* a king's headcloth, a serpent at its front */
static void nemes(int cloth, float cobra) {
    s_bone = SKULL;
    shell((V3){0, 0, -.05f}, 1.02f, 2 * PI - 1.02f, -.55f, 1.72f, 1.40f, 1.5f, 1.30f, 1.30f, cloth, SK_TRIM);
    shell((V3){0, 0, 0}, -1.25f, 1.25f, 1.34f, 1.16f, 1.28f, 1.66f, 1.18f, 1.26f, SK_TRIM, SK_TRIM);
    BOTH horn(vx(d, 1.22f, .55f, .55f), (V3){(float)d * .05f, -1, .10f}, BACK, 2.6f, .1f, .12f, .46f, 4, cloth);
    if (cobra > 0) horn((V3){0, 1.5f, 1.28f}, (V3){0, 1, .55f}, BACK, .9f * cobra, .8f, .24f, .10f, 4, P_SCALE), ball((V3){0, 1.5f + .72f * cobra, 1.60f}, UP, .15f, 0, PI, 3, SK_LIGHT1, 0);
}
static void headband(int cloth, int gem, float tails) {     /* tied behind */
    s_bone = SKULL;
    ring((V3){0, 1.36f, -.02f}, UP, 0, .28f, 1.24f, .16f, cloth);
    if (gem) disc((V3){0, 1.5f, 1.18f}, AHEAD, .26f, .2f, .18f, SK_TRIM, gem);
    s_wave = SWAY;
    if (tails > 0) BOTH horn((V3){(float)d * .15f, 1.45f, -1.2f}, vx(d, .35f, -.35f, -1), DOWN, tails, .7f, .06f, .26f, 5, cloth);
    s_wave = 0;
}
static void veil(int cloth) { s_bone = SKULL; shell((V3){0, 0, 0}, -1.25f, 1.25f, -.42f, .92f, 1.16f, .42f, 1.10f, 1.34f, cloth, SK_TRIM); }
static void neckcloth(int cloth, float tails) {
    chest_();
    ring((V3){0, 1.42f, .06f}, (V3){0, 1, .16f}, 0, .42f, 1.30f, .42f, cloth), ring((V3){0, 1.70f, .02f}, (V3){.1f, 1, .1f}, 0, .36f, 1.12f, .36f, SK_ACCENT);
    s_wave = SWAY;
    if (tails > 0) horn((V3){.55f, 1.55f, -1.05f}, (V3){.30f, -.25f, -1}, DOWN, tails, .75f, .08f, .55f, 7, cloth), horn((V3){.2f, 1.5f, -1.1f}, (V3){-.12f, -.45f, -1}, DOWN, tails * .75f, .7f, .08f, .45f, 6, SK_ACCENT);
    s_wave = 0;
}
static void sun_back(float r, int n, float l, int face) {   /* the sun at his back, its rays */
    chest_();
    const V3 o = {0, .85f, -1.9f};
    disc((V3){0, .85f, -1.1f}, BACK, .5f, .4f, .8f, SK_METAL, SK_METAL);
    disc(o, BACK, r, r * .9f, .24f, SK_TRIM, face), disc(o, AHEAD, r, r * .9f, .1f, SK_TRIM, face);
    for (int i = 0; i < n; i++) {
        const float a = 2 * PI * (float)i / (float)n + PI / 2;
        horn(add(o, (V3){cosf(a) * r * .92f, sinf(a) * r * .92f, -.05f}), (V3){cosf(a), sinf(a), 0}, UP, l * (i & 1 ? .62f : 1), 0, .09f, .30f * (.5f + .3f * r), 3, i & 1 ? P_RAY : P_BLADE);
    }
}
static void feathers(float size, float from, float to, int n) { chest_(); BOTH blade_wing(d, vx(d, .5f, .85f, -1.35f), size, from, to, n, P_SCALE, P_BLADE); }
static void stinger(float s) {                              /* a scorpion's tail, up and over his head */
    joint_(J_HIPS);
    V3 p = {0, 1.0f, -1.5f};
    for (int i = 0; i < 9; i++) {
        const float a = -.25f + .27f * (float)i, r = (.58f - .035f * (float)i) * s;
        ball(p, (V3){0, sinf(a), -cosf(a)}, r, 0, PI, 5, i & 1 ? SK_ACCENT : SK_MAIN, 0);
        ring(p, (V3){0, sinf(a), -cosf(a)}, -.07f, .07f, r * 1.02f, .1f, SK_TRIM);
        p = add(p, mul((V3){0, sinf(a), -cosf(a)}, 1.12f * s));
    }
    horn(p, (V3){0, .5f, 1}, DOWN, 1.9f * s, 1.3f, .30f * s, .34f * s, 6, P_HORN);
}
static void gorget(int gem) {                               /* a wide collar in rows, on his shoulders and chest */
    chest_();
    for (int i = 0; i < 3; i++) shell((V3){0, .02f, .05f}, -PI + .02f, PI - .02f, .96f - .36f * (float)i, 2.02f + .16f * (float)i, 1.92f + .10f * (float)i, 1.44f - .36f * (float)i, 1.56f + .28f * (float)i, 1.52f + .24f * (float)i, i == 1 ? SK_ACCENT : P_SCALE, SK_TRIM);
    if (gem) disc((V3){0, .58f, 2.0f}, AHEAD, .40f, .34f, .2f, SK_TRIM, gem);
}
static void kilt(int cloth, float down) {                   /* before, behind and at his sides */
    waistband(P_CORE, P_BOLT, down);
    BOTH shell((V3){0, 0, 0}, (float)d * 1.15f - .62f, (float)d * 1.15f + .62f, .15f, 2.12f, 1.82f, 1.95f, 1.86f, 1.50f, cloth, SK_TRIM);
}
static void bandolier(int color) {                          /* across his chest, with small flasks */
    chest_();
    for (int i = 0; i < 7; i++) {
        const float q = (float)i / 6, x = 1.35f - 2.7f * q;
        const V3 o = {x, 1.45f - 2.0f * q, 1.45f - .30f * x * x * .5f};
        block(o, unit((V3){x * .25f, .05f, 1}), .30f, .24f, .22f, color, i & 1 ? SK_TRIM : color);
        if (i & 1) horn(add(o, (V3){0, .22f, .28f}), DOWN, AHEAD, .55f, 0, .12f, .12f, 2, SK_TRIM);
    }
}
static void saber(float l, int blade) {                     /* curved, at his back */
    chest_();
    horn((V3){1.35f, 1.2f, -1.55f}, (V3){-.72f, -1, -.05f}, (V3){-1, .6f, 0}, l, .75f, .08f, .34f, 8, blade);
    ring((V3){1.35f, 1.2f, -1.55f}, (V3){-.72f, -1, 0}, -.1f, .1f, .5f, .3f, SK_TRIM);
    disc((V3){1.4f, 1.28f, -1.55f}, (V3){.72f, 1, 0}, .14f, .14f, 1.1f, SK_ACCENT, SK_TRIM);
}
static void palms(int n, float l) {
    chest_();
    s_wave = SWAY;
    BOTH for (int i = 0; i < n; i++) { const float a = 1.35f - .42f * (float)i; horn(vx(d, .25f, .9f, -1.45f), vx(d, cosf(a), sinf(a), -.35f), DOWN, l * (1 - .1f * (float)i), 1.15f, .06f, .42f, 7, i & 1 ? SK_MAIN : SK_ACCENT); }
    s_wave = 0;
}
static void thorns(int where, int n, float l) {             /* a cactus's: on his shoulders and arms */
    BOTH { side_(where, d); for (int i = 0; i < n; i++) { const float a = 2 * PI * (float)i / (float)n; horn(vx(d, .3f * sinf(a * 2), .8f * cosf(a), .8f * sinf(a)), (V3){(float)d * .4f, cosf(a), sinf(a)}, UP, l, 0, .07f, .07f, 2, SK_TRIM); } }
}
static void wrapped(float claws, float blade) { arms(P_STRIPE, claws, blade); }
static void sandals(int color, int jewel) { greaves(color, jewel, 0); }
static void muzzle(void) {                                  /* a jackal's: ears, and its snout above his brow */
    s_bone = SKULL;
    BOTH horn(vx(d, .62f, 1.55f, -.05f), vx(d, .22f, 1, -.05f), BACK, 2.4f, .12f, .16f, .46f, 4, SK_MAIN), horn(vx(d, .62f, 1.6f, .10f), vx(d, .22f, 1, -.02f), BACK, 1.9f, .12f, .10f, .28f, 4, SK_TRIM);
    shell((V3){0, 0, 0}, -1.3f, 1.3f, 1.30f, 1.14f, 1.26f, 1.86f, 1.06f, 1.12f, SK_MAIN, SK_TRIM);
    horn((V3){0, 1.62f, 1.0f}, (V3){0, -.12f, 1}, DOWN, 1.5f, .15f, .42f, .34f, 4, SK_MAIN);
    BOTH ball(vx(d, .34f, 1.82f, 1.12f), UP, .12f, 0, PI, 3, SK_LIGHT1, 0);
}
static void rocks(int n, float l) { chest_(); BOTH for (int i = 0; i < n; i++) horn(vx(d, .8f + .15f * (float)i, 1.2f - .7f * (float)i, -1.2f), vx(d, .6f, .9f - .3f * (float)i, -.9f), UP, l * (1 - .16f * (float)i), .1f, .34f, .34f, 2, P_PANEL); }

LOOK(d_goku, headband(SK_ACCENT, k ? P_CORE : 0, 3.0f + .3f * (float)k); if (k == 1) neckcloth(P_BOLT, 6.0f); if (k > 1) sun_back(1.2f + .22f * (float)k, 8 + 2 * k, 1.1f + .35f * (float)k, P_CORE); else neckcloth(SK_ACCENT, 4.6f);
     if (k > 3) gorget(P_CORE); if (k == 5) nemes(P_VENT, 1.3f), stinger(1.0f); pads(k > 2 ? 1 : 3, 1, P_CORE, k ? 0 : 1); kilt(P_VENT, 2.6f); wrapped(k == 5 ? 1.6f : 0, k > 2 ? 1.5f : 0); sandals(P_STRIPE, k > 1 ? P_STAR : 0);)
LOOK(d_ggt, headband(SK_ACCENT, P_STAR, 3.4f); if (k < 2) neckcloth(SK_ACCENT, 4 + k); if (k == 1) saber(6.0f, P_BLADE); if (k == 2) sun_back(1.7f, 12, 1.9f, P_CORE), gorget(P_STAR); pads(k ? 1 : 3, .95f, P_STAR, 0); waistband(P_CORE, P_VENT, 2.0f); wrapped(0, k ? 1.2f : 0); sandals(P_STRIPE, 0);)
LOOK(d_kid, stinger(k ? .95f : .62f); headband(SK_MAIN, P_SCREEN, 2.0f); if (k) s_bone = SKULL, horn((V3){0, 1.7f, 1.0f}, (V3){0, .8f, .7f}, UP, 1.6f, .7f, .16f, .2f, 4, P_HORN); neckcloth(SK_ACCENT, k ? 3.4f : 0); pads(k ? 1 : 3, .95f, P_SCREEN, 0); waistband(P_SCREEN, P_BOLT, 1.7f); arms(P_SCALE, k ? 1.6f : .8f, 0); legs(P_SCALE, k ? .9f : 0);)
LOOK(d_teen, turban(SK_ACCENT, .8f, P_SCREEN); if (k) saber(6 + (float)k, k == 2 ? P_RAY : P_BLADE); if (k == 2) sun_back(1.6f, 8, 2.0f, P_STAR); rags(1.7f, .7f, 5.4f + (float)k, .8f, P_VENT); pads(1, .95f, P_STAR, k ? 0 : -1); kilt(P_VENT, 2.0f); wrapped(0, k ? 1.2f : 0); sandals(P_SCALE, 0);)
LOOK(d_gohan, headband(SK_TRIM, P_SCREEN, 0); s_bone = SKULL; if (k) horn((V3){0, 1.62f, 1.2f}, (V3){0, -.1f, 1}, DOWN, .8f, .9f, .16f, .2f, 4, P_HORN); feathers(.75f + .2f * (float)k, 1.15f, -.35f - .15f * (float)k, 4 + k); if (k == 3) sun_back(1.5f, 12, 1.4f, P_CORE);
     bandolier(SK_MAIN); pads(1, .95f + .04f * (float)k, P_SCREEN, k > 1 ? 0 : -1); kilt(P_SCALE, 2.4f); arms(P_SCALE, k > 1 ? 1.3f : 0, 0); sandals(P_SCALE, P_STAR);)
LOOK(d_saiya, turban(SK_ACCENT, 1.0f, P_STAR); veil(SK_ACCENT); breast(P_STAR, 0); pads(1, 1, P_STAR, 0); waistband(P_STAR, P_BOLT, 2.2f); wrapped(0, 1.2f); sandals(P_SCALE, P_STAR);)
LOOK(d_goten, headband(SK_ACCENT, P_CORE, 3.0f); if (!k) neckcloth(SK_ACCENT, 3.0f); else palms(3, 4.2f), sun_back(1.2f, 8, 1.2f, P_CORE), gorget(P_CORE); pads(3, .95f, P_CORE, 0); waistband(P_CORE, P_VENT, 1.7f); wrapped(0, 0); sandals(P_STRIPE, 0);)
LOOK(d_vegeta, nemes(P_VENT, 1 + .3f * (float)k); gorget(k == 3 ? P_SCREEN : P_CORE); if (k == 0) rags(1.8f, 1.0f, 7.8f, 1.1f, P_VENT); if (k) sun_back(1.2f + .25f * (float)k, 10 + 2 * k, 1.2f + .4f * (float)k, P_CORE); if (k > 1) feathers(1.0f, .15f, -.95f, 5); pads(1, .95f, P_CORE, 0); kilt(P_VENT, 2.8f); arms(P_SCALE, k == 3 ? 1.5f : 0, k ? 1.4f : 0); greaves(P_SCALE, P_CORE, k > 1 ? .8f : 0);)
LOOK(d_vgt, neckcloth(SK_ACCENT, k ? 6.0f : 4.6f); headband(SK_ACCENT, 0, 0); bandolier(SK_DARK); if (k) saber(7.0f, P_RAY), sun_back(1.4f, 8, 1.5f, P_CORE); pads(k ? 1 : 2, .95f, P_STAR, k ? 0 : 1); waistband(P_STAR, P_VENT, 0); cuffs(P_STRIPE, 0, 0, k ? 1.4f : 0); greaves(P_PANEL, 0, 0);)
LOOK(d_trunks, s_bone = SKULL; shell((V3){0, 0, 0}, -1.3f, 1.3f, 1.32f, 1.14f, 1.26f, 1.70f, 1.18f, 1.26f, P_SCALE, SK_TRIM); BOTH horn(vx(d, .2f, 1.6f, 1.25f), vx(d, .5f, 1, .25f), UP, 1.1f + .4f * (float)k, .7f, .08f, .2f, 5, P_BLADE);
     chest_(); shell((V3){0, .1f, -.15f}, 1.0f, 2 * PI - 1.0f, .8f, 1.7f, 1.4f, 2.6f + .5f * (float)k, 2.1f + .4f * (float)k, 1.7f, P_SCALE, SK_TRIM); saber(6.8f + .6f * (float)k, k ? P_RAY : P_BLADE); if (k == 2) sun_back(1.8f, 10, 2.0f, P_SCREEN); pads(1, .95f, P_SCREEN, 0); waistband(P_SCREEN, P_SCALE, 2.2f); cuffs(P_SCALE, 0, k == 2 ? 1.3f : 0, k ? 1.4f : 0); greaves(P_SCALE, 0, .7f * (float)k);)
LOOK(d_ktr, headband(SK_ACCENT, P_STAR, 2.6f); if (k) sun_back(1.3f, 8, 1.3f, P_STAR); saber(k ? 6.4f : 5.0f, k ? P_RAY : P_BLADE); bandolier(SK_ACCENT); pads(k ? 1 : 3, .95f, P_STAR, 0); waistband(P_STAR, P_VENT, 1.6f); wrapped(0, 0); sandals(P_SCALE, 0);)
LOOK(d_krillin, s_bone = SKULL; ball((V3){0, 1.15f, -.1f}, UP, 1.45f, 0, .95f, 5, SK_MAIN, 0); for (int i = 0; i < 9; i++) { const float a = 2 * PI * (float)i / 9; horn((V3){sinf(a) * .85f, 2.25f, -.1f + cosf(a) * .85f}, (V3){sinf(a), 1, cosf(a)}, UP, .5f, 0, .06f, .06f, 2, SK_TRIM); }
     for (int i = 0; i < 6; i++) { const float a = 2 * PI * (float)i / 6; horn((V3){0, 2.55f, -.1f}, (V3){sinf(a), .75f, cosf(a)}, UP, k ? 1.0f : .65f, .5f, .07f, .24f, 3, SK_LIGHT1); } ball((V3){0, 2.6f, -.1f}, UP, .2f, 0, PI, 3, SK_LIGHT2, 0);
     if (k) sun_back(1.5f, 10, 1.4f, P_STAR), palms(3, 5.0f); else neckcloth(SK_ACCENT, 3.4f); pads(0, .95f, P_STAR, 0); thorns(J_SHOULDER_HALF, 6, 1.75f); waistband(P_STAR, P_VENT, 2.2f); wrapped(0, 0); sandals(P_STRIPE, 0);)
LOOK(d_piccolo, turban(k == 2 ? P_HEX : SK_ACCENT, 1.05f, P_STAR); gorget(P_STAR); if (!k) rags(1.8f, 1.1f, 7.6f, 1.0f, P_VENT); chest_(); if (k) saturn((V3){0, -.6f, 0}, (V3){.18f, 1, .1f}, 3.2f, .5f * (float)k, P_VENT, SK_LIGHT1); if (k == 1) saber(7.0f, P_BLADE); if (k == 2) sun_back(1.9f, 16, 2.0f, P_HEX), chest_(), worlds((V3){0, -.3f, 0}, (V3){.18f, 1, .1f}, 4.8f, 6, .32f, SK_TRIM, SK_LIGHT1);
     kilt(P_HEX, 3.0f); arms(P_HEX, 0, k == 2 ? 1.5f : 0); greaves(SK_TRIM, P_STAR, 0);)
LOOK(d_tien, s_bone = SKULL; ring((V3){0, 1.34f, 0}, UP, 0, .24f, 1.24f, .14f, SK_TRIM); disc((V3){0, 2.0f, -.75f}, BACK, 1.55f, 1.4f, .14f, SK_TRIM, P_CORE), disc((V3){0, 2.0f, -.75f}, AHEAD, 1.55f, 1.4f, .08f, SK_TRIM, P_CORE); gorget(P_SCREEN); rags(1.7f, .8f, 6.8f, .9f, P_VENT); pads(1, 1, P_SCREEN, 0); kilt(P_VENT, 3.0f); wrapped(0, 0); sandals(P_STRIPE, P_SCREEN);)
LOOK(d_yam, veil(SK_ACCENT); headband(SK_ACCENT, 0, 3.6f); chest_(); shell((V3){0, .1f, -.1f}, .75f, 2 * PI - .75f, .7f, 2.0f, 1.65f, 1.65f, 1.45f, 1.30f, SK_MAIN, SK_TRIM); spine(4, .7f, SK_TRIM); saber(7.0f, P_BLADE); bandolier(SK_DARK); pads(3, 1, 0, 0); waistband(P_BOLT, P_VENT, 2.0f); cuffs(P_STRIPE, 0, 1.0f, 0); legs(P_STRIPE, 0);)
LOOK(d_hercule, turban(SK_ACCENT, 1.25f, P_CORE); rags(1.9f, 1.4f, 8.4f, 1.4f, P_VENT); if (k) sun_back(2.0f, 16, 2.2f, P_CORE), feathers(.95f, 0, -.9f, 4); gorget(P_CORE); pads(1, 1.1f, P_CORE, 0); kilt(P_HEX, 0); joint_(J_HIPS); disc((V3){0, 1.9f, 1.55f}, AHEAD, .95f, .84f, .34f, SK_TRIM, P_SCREEN); arms(P_HEX, 0, 0); greaves(SK_TRIM, P_CORE, k ? .8f : 0);)
LOOK(d_videl, headband(SK_TRIM, P_SCREEN, 0); s_bone = SKULL; BOTH horn(vx(d, .15f, 1.62f, 1.2f), vx(d, 1, .55f, 0), UP, 1.2f, .7f, .07f, .24f, 4, P_SCALE); gorget(P_SCREEN); rags(1.5f, .6f, 5.2f, .7f, P_VENT); pads(3, .95f, 0, 0); waistband(P_SCREEN, P_VENT, 2.4f); cuffs(SK_TRIM, P_SCREEN, 0, 0); greaves(SK_TRIM, P_SCREEN, 0);)
LOOK(d_sa2, turban(SK_ACCENT, .95f, P_SCREEN); veil(P_VENT); feathers(.8f + .3f * (float)k, .9f, -.5f, 4 + k); breast(P_SCREEN, 0); pads(1, .95f, P_SCREEN, 0); waistband(P_SCREEN, P_VENT, 2.2f); wrapped(0, 0); greaves(P_SCALE, P_SCREEN, k ? .8f : 0);)
LOOK(d_pan, headband(SK_ACCENT, P_CORE, 3.4f); neckcloth(SK_ACCENT, 3.6f); s_bone = SKULL; visor(1.40f, 1.80f, SK_LIGHT1); bandolier(SK_TRIM); chest_(); block((V3){0, -.1f, -1.1f}, BACK, .95f, 1.0f, .8f, SK_MAIN, P_BOLT); band((V3){-1.2f, 1.15f, -1.5f}, (V3){1, 0, 0}, (float[]){0, .36f}, (float[]){2.4f, .36f}, (float[]){0, 1}, (float[]){0, 1}, P_STRIPE); waistband(P_CORE, P_VENT, 0); wrapped(0, 0); sandals(P_STRIPE, 0);)
LOOK(d_raditz, s_bone = SKULL; shell((V3){0, 0, 0}, -1.3f, 1.3f, 1.30f, 1.14f, 1.26f, 1.74f, 1.16f, 1.22f, SK_TRIM, SK_TRIM); BOTH horn(vx(d, .75f, 1.55f, .55f), vx(d, 1, .5f, .4f), UP, 2.0f, 1.1f, .2f, .22f, 6, P_HORN); ribs(3); rocks(3, 2.2f); shoulders(1, .92f, 0); waistband(P_SCREEN, P_STRIPE, 2.4f); arms(P_STRIPE, 1.6f, 0); legs(P_STRIPE, 1.1f);)
LOOK(d_nappa, s_bone = SKULL; crown(5, .9f, P_PANEL, P_PANEL); rocks(4, 3.0f); shoulders(3, 1.05f, 0); chest_(); for (int i = 0; i < 2; i++) BOTH shell((V3){0, 0, .02f}, d > 0 ? .08f : -1.05f, d > 0 ? 1.05f : -.08f, .35f - .75f * (float)i, 1.90f - .12f * (float)i, 1.52f, 1.05f - .75f * (float)i, 2.0f - .1f * (float)i, 1.62f, P_PANEL, SK_TRIM); waistband(P_CORE, P_VENT, 2.2f); arms(P_PANEL, 0, 0); legs(P_PANEL, 1.2f);)
LOOK(d_ginyu, crown(5, 1.3f, SK_TRIM, P_BLADE); nemes(P_VENT, 0); gorget(P_STAR); rags(1.8f, 1.1f, 8.0f, 1.2f, P_VENT); pads(1, 1.05f, P_STAR, 0); kilt(P_HEX, 2.6f); arms(P_HEX, 0, 1.3f); greaves(P_HEX, P_STAR, .8f);)
LOOK(d_recoome, s_bone = SKULL; ring((V3){0, 1.34f, 0}, UP, 0, .34f, 1.26f, .2f, SK_TRIM); for (int i = 0; i < 9; i++) { const float a = -2.0f + .5f * (float)i; horn((V3){sinf(a) * 1.2f, 1.6f, cosf(a) * 1.2f}, (V3){sinf(a) * .4f, 1, cosf(a) * .3f}, BACK, 1.3f, .4f, .07f, .28f, 3, P_SCALE); } saber(7.5f, P_BLADE); pads(1, 1.1f, P_CORE, 1); bandolier(SK_DARK); chest_(); disc((V3){0, .3f, -1.4f}, BACK, 2.0f, 1.8f, .3f, SK_TRIM, P_STAR); kilt(P_STRIPE, 2.0f); arms(P_STRIPE, 0, 0); greaves(SK_TRIM, P_STAR, 0);)
LOOK(d_frieza, crown(3 + k, 1.0f + .22f * (float)k, SK_TRIM, P_BLADE); if (k > 2) nemes(P_VENT, 1.5f); gorget(P_SCREEN); if (k < 2) rags(1.7f, 1.0f, 6.6f + (float)k, 1.0f, P_VENT); if (k == 2) rocks(3, 3.2f); if (k > 2) sun_back(1.0f + .22f * (float)k, 8 + 2 * k, .8f + .35f * (float)k, P_SCREEN); if (k > 3) feathers(1.05f, .1f, -.9f, k + 1); pads(1, .95f, P_SCREEN, 0); waistband(P_SCREEN, P_VENT, 2.0f); arms(P_SCALE, k == 2 || k == 5 ? 1.4f : 0, k > 3 ? 1.6f : 0); greaves(P_SCALE, P_SCREEN, .25f * (float)k);)
LOOK(d_a16, s_bone = SKULL; ring((V3){0, 1.36f, 0}, UP, 0, .3f, 1.26f, .18f, SK_TRIM); disc((V3){0, 1.52f, 1.2f}, AHEAD, .28f, .2f, .2f, SK_TRIM, P_SCREEN); palms(4, 5.4f); heart(.75f, 1.45f, .5f, 8, P_BLADE); shoulders(3, .95f, 0); waistband(P_CORE, P_SCALE, 2.4f); arms(P_PANEL, 0, 0); legs(P_PANEL, .7f);)
LOOK(d_a17, neckcloth(SK_ACCENT, 6.0f); veil(SK_ACCENT); chest_(); s_wave = 0; horn((V3){-1.2f, -1.7f, -1.6f}, (V3){.55f, 1, 0}, UP, 6.0f, 0, .16f, .16f, 3, SK_DARK); BOTH horn((V3){.1f, .7f, -1.7f}, vx(d, .85f, -.55f * (float)d + .15f, 0), UP, 3.6f, .8f * (float)d, .1f, .2f, 6, P_HORN); bandolier(SK_MAIN); pads(3, .95f, 0, 1); waistband(P_STAR, 0, 0); cuffs(P_STRIPE, 0, 0, 0); greaves(P_STRIPE, 0, 0);)
LOOK(d_a18, s_bone = SKULL; ring((V3){0, 1.36f, 0}, UP, 0, .24f, 1.24f, .14f, SK_TRIM); horn((V3){0, 1.45f, 1.22f}, (V3){0, 1, .4f}, BACK, .9f, .7f, .16f, .08f, 4, P_SCALE); BOTH horn(vx(d, 1.05f, 1.4f, .2f), vx(d, .25f, 1, -.4f), BACK, 1.7f, .7f, .07f, .3f, 5, P_SCALE); gorget(P_SCREEN); feathers(.95f, .7f, -.75f, 6); waistband(P_SCREEN, P_VENT, 3.0f); cuffs(SK_TRIM, P_SCREEN, 0, 0); greaves(SK_TRIM, P_SCREEN, 0);)
LOOK(d_gero, nemes(P_STRIPE, 1.0f); chest_(); for (int i = 0; i < 4; i++) shell((V3){0, 0, 0}, -PI + .02f, PI - .02f, -1.0f + .6f * (float)i, 1.70f + .07f * (float)i, 1.38f + .05f * (float)i, -.5f + .6f * (float)i, 1.74f + .07f * (float)i, 1.42f + .05f * (float)i, P_STRIPE, SK_DARK); heart(.7f, 1.55f, .4f, 0, 0); rags(1.6f, .5f, 6.0f, .7f, P_STRIPE); waistband(P_CORE, P_BOLT, 2.8f); wrapped(1.0f, 0); legs(P_STRIPE, 0);)
LOOK(d_cell, s_bone = SKULL; horn((V3){0, 1.9f, .9f}, (V3){0, .7f, .9f}, UP, 1.6f + .3f * (float)k, 1.0f, .18f, .3f, 6, SK_TRIM); chest_(); BOTH shell((V3){0, .1f, -1.0f}, d > 0 ? 1.75f : -PI + .05f, d > 0 ? PI - .05f : -1.75f, -2.4f, 1.6f, 1.5f, 1.3f, 1.8f, 1.7f, P_SCALE, SK_TRIM); heart(.7f, 1.5f, .42f, 8, P_BLADE); if (k) feathers(.75f + .2f * (float)k, 1.0f - .1f * (float)k, -.6f, 4 + k); if (k == 3) sun_back(1.9f, 14, 2.0f, P_STAR); pads(1, .95f, P_CORE, 0); waistband(P_CORE, P_SCALE, 0); arms(P_SCALE, k > 1 ? 1.4f : 0, 1.4f); legs(P_SCALE, .8f);)
LOOK(d_buu, s_bone = SKULL; ring((V3){0, 1.45f, -.05f}, UP, 0, .5f, 1.42f, .36f, SK_ACCENT), ring((V3){0, 1.75f, -.05f}, UP, 0, .34f, 1.26f, .3f, SK_MAIN); disc((V3){0, 1.72f, 1.25f}, AHEAD, .34f, .26f, .24f, SK_TRIM, P_STAR); gorget(P_STAR); chest_(); s_wave = FLOAT; saturn((V3){0, -2.8f, 0}, UP, 2.4f, .5f, SK_LIGHT1, SK_LIGHT2); s_wave = 0; waistband(P_STAR, P_HEX, 2.4f); arms(SK_TRIM, 0, 0); greaves(P_HEX, P_STAR, 0);)
LOOK(d_sbuu, nemes(P_VENT, 1.5f); gorget(P_STAR); sun_back(1.4f, 12, 1.5f, P_SCREEN); saber(7.0f, P_RAY); pads(1, 1, P_STAR, 0); kilt(P_HEX, 2.4f); arms(P_HEX, 0, 1.4f); greaves(P_HEX, P_STAR, 0);)
LOOK(d_kbuu, headband(P_STRIPE, P_SCREEN, 3.0f); stinger(.8f); gorget(P_SCREEN); thorns(J_SHOULDER_HALF, 6, 1.7f); waistband(P_SCREEN, P_VENT, 2.2f); arms(P_STRIPE, 1.6f, 0); greaves(P_STRIPE, 0, 0);)
LOOK(d_dabura, muzzle(); gorget(k ? P_CORE : P_SCREEN); if (k) stinger(1.05f), sun_back(1.7f, 14, 2.0f, P_CORE); pads(1, 1, P_SCREEN, 0); waistband(P_SCREEN, P_VENT, 3.0f); arms(P_SCALE, k ? 1.7f : 0, 1.4f); greaves(P_SCALE, P_SCREEN, k ? 1.0f : 0);)
LOOK(d_cooler, crown(5, 1.0f + .5f * (float)k, SK_TRIM, P_SCALE); gorget(P_HEX); if (!k) rags(1.7f, .9f, 6.6f, 1.0f, P_HEX); if (k) feathers(.9f + .15f * (float)k, .9f, -.7f, 4 + k); if (k == 2) sun_back(1.8f, 16, 1.8f, P_HEX); pads(1, 1, P_HEX, 0); waistband(P_HEX, P_VENT, 2.0f); arms(P_HEX, k ? 1.4f : 0, k == 2 ? 1.6f : 0); greaves(P_HEX, P_HEX, .5f * (float)k);)
LOOK(d_bardock, headband(SK_ACCENT, 0, 4.4f); neckcloth(SK_ACCENT, 5.0f); saber(7.0f, P_BLADE); bandolier(SK_DARK); pads(1, 1, P_STAR, -1); ribs(2); waistband(P_BOLT, P_VENT, 2.2f); cuffs(P_STRIPE, 0, 0, 1.2f); greaves(P_STRIPE, 0, 0);)
LOOK(d_broly, crown(k ? 7 : 5, 1.1f + .5f * (float)k, SK_TRIM, P_PANEL); shoulders(3, k ? 1.12f : 1, 0); rocks(k ? 5 : 3, k ? 3.4f : 2.6f); heart(.7f, 1.6f, .55f, 8, P_PANEL); chest_(); if (k) worlds((V3){0, .2f, 0}, (V3){.2f, 1, 0}, 4.6f, 9, .42f, P_PANEL, SK_TRIM), sun_back(1.7f, 10, 2.0f, P_CORE); waistband(P_CORE, P_VENT, 2.0f); arms(P_PANEL, k ? 1.5f : 0, 0); legs(P_PANEL, 1.2f);)
LOOK(d_syn, BOTH { s_bone = SKULL; horn(vx(d, .7f, 1.7f, .1f), vx(d, .5f, 1, -.6f), BACK, 2.4f + .5f * (float)k, .6f, .2f, .24f, 5, SK_TRIM); } gorget(P_CORE); rocks(4, 2.6f); chest_(); for (int i = 0; i < 7; i++) { const float a = -.5f + (PI + 1.0f) * (float)i / 6; s_wave = FLOAT; ball((V3){cosf(a) * 3.6f, 1 + sinf(a) * 3.2f, -2.0f}, UP, .5f, 0, PI, 6, SK_LIGHT1, 0); s_wave = 0; } if (k) sun_back(1.9f, 14, 2.4f, P_SCREEN); pads(1, 1, P_CORE, 0); waistband(P_CORE, P_VENT, 2.4f); arms(P_PANEL, 1.4f, 0); legs(P_PANEL, 1.0f);)
LOOK(d_saiba, s_bone = SKULL; for (int i = 0; i < 6; i++) { const float a = 2 * PI * (float)i / 6; horn((V3){0, 1.95f, 0}, (V3){sinf(a), .8f, cosf(a)}, UP, 1.1f, .5f, .07f, .34f, 4, SK_LIGHT1); } ball((V3){0, 2.05f, 0}, UP, .26f, 0, PI, 4, SK_TRIM, 0); thorns(J_SHOULDER_HALF, 7, 1.6f); thorns(J_KNEE, 6, 1.4f); neckcloth(SK_ACCENT, 3.0f); palms(2, 3.6f); waistband(P_BOLT, P_VENT, 1.6f); arms(P_STRIPE, 0, 0); legs(P_STRIPE, 0);)
LOOK(d_baby, crown(3, 1.6f, SK_TRIM, P_BLADE); nemes(P_VENT, 1.4f); gorget(P_SCREEN); rags(1.8f, 1.2f, 8.2f, 1.2f, P_VENT); sun_back(1.5f, 10, 1.6f, P_SCREEN); pads(1, 1.05f, P_SCREEN, 0); kilt(P_HEX, 2.6f); arms(P_HEX, 0, 1.2f); greaves(P_HEX, P_SCREEN, 0);)
LOOK(d_s17, neckcloth(SK_ACCENT, 5.0f); chest_(); BOTH { band(vx(d, 1.0f, -1.6f, -1.6f), UP, (float[]){0, .55f}, (float[]){2.8f, .55f}, (float[]){0, 1}, (float[]){0, 1}, P_BOLT), ring(vx(d, 1.0f, 1.2f, -1.6f), UP, 0, .3f, .5f, .2f, SK_TRIM), ring(vx(d, 1.0f, -.4f, -1.6f), UP, 0, .3f, .62f, .2f, SK_TRIM); } pads(2, 1, P_CORE, 0); bandolier(SK_MAIN); waistband(P_CORE, P_STRIPE, 1.8f); cuffs(P_PANEL, P_CORE, 0, 1.6f); greaves(P_PANEL, P_CORE, .7f);)
LOOK(d_janemba, crown(7, 1.4f, SK_TRIM, P_BLADE); stinger(1.0f); gorget(P_SCREEN); pads(1, 1.1f, P_SCREEN, 0); saber(8.0f, P_RAY); kilt(P_HEX, 3.0f); arms(P_SCALE, 1.6f, 0); legs(P_SCALE, 1.3f);)
LOOK(d_pikkon, s_bone = SKULL; disc((V3){0, 1.62f, 1.25f}, AHEAD, .34f, .28f, .24f, SK_TRIM, P_CORE); gorget(P_CORE); rags(1.7f, .9f, 7.2f, 1.0f, P_VENT); chest_(); halo((V3){0, 1.5f, -2.0f}, AHEAD, 2.8f, 0, SK_TRIM); pads(3, 1, 0, 0); kilt(P_VENT, 3.0f); wrapped(0, 0); greaves(SK_TRIM, P_CORE, 0);)
static void (*const k_desert_make[DEMONS])(int) = {d_goku, d_ggt, d_kid, d_teen, d_gohan, d_saiya, d_goten, d_vegeta, d_vgt, d_trunks, d_ktr, d_krillin, d_piccolo, d_tien, d_yam, d_hercule, d_videl, d_sa2, d_pan, d_raditz, d_nappa, d_ginyu, d_recoome, d_frieza, d_a16, d_a17, d_a18, d_gero, d_cell, d_buu, d_sbuu, d_kbuu, d_dabura, d_cooler, d_bardock, d_broly, d_syn, d_saiba, d_baby, d_s17, d_janemba, d_pikkon};