/* The strange ones (suit.h includes it, before fiends.h): who is not a man in a suit. From the covers of the pulps (eyes on stalks, tin men,
   brains under glass), from the sea, from the hive; and masks as old as bronze. k: his form. */
static void eyeball(V3 o, V3 ax, float r, int color) {       /* white, an iris, a glint */
    ax = unit(ax);
    ball(o, UP, r, 0, PI, 6, SK_SILVER, 0), ball(o, ax, r * 1.03f, 0, .62f, 3, color, 0), ball(o, ax, r * 1.06f, 0, .30f, 2, SK_DARK, 0);
}
static void almond(int color) {                              /* one great eye each side, wrapped on his face, its outer end up */
    s_bone = SKULL;
    BOTH for (int j = 0; j < 6; j++) {
        Strip *s = strip_new(color, 26);
        for (int k = 0; k <= 12; k++) for (int i = 0; i < 2; i++) {
            const float q = -1 + 2 * (float)k / 12, w = -1 + 2 * (float)(j + i) / 6, wide = powf(1 - q * q, .62f) * (.27f + .05f * q);
            const float x = .50f + .40f * q - .16f * w * wide, y = .80f + .20f * q + w * wide, e = (1 - q * q) * (1 - w * w);
            const float f = 1 - (x / 1.12f) * (x / 1.12f), z = 1.17f * sqrtf(f > .02f ? f : .02f) + .02f + .13f * sqrtf(e);
            s->p[2 * k + i] = vx(d, x, y, z), s->n[2 * k + i] = unit(vx(d, x * .8f + .45f * q, .7f * w, z * .8f));
            s->uv[2 * k + i][0] = .5f + .5f * q, s->uv[2 * k + i][1] = .5f - .5f * w;
        }
        wind(s);
    }
    BOTH ball(vx(d, .44f, .92f, 1.20f), AHEAD, .06f, 0, PI, 3, SK_GLOW, 0);
}
static void hive_eyes(float r) {                             /* a fly's: a dome each, in cells */
    s_bone = SKULL;
    BOTH { const V3 o = vx(d, .70f, .95f, .78f), ax = unit(vx(d, .75f, .15f, .8f)); s_shape.y = 1.25f; ball(o, ax, r, 0, 1.9f, 6, P_HEX, 0), ring(o, ax, -.10f, .06f, r * .95f, .10f, SK_TRIM); s_shape.y = 1; }
}
static void jaws(float l) { s_bone = SKULL; BOTH horn(vx(d, .42f, -.05f, 1.12f), vx(d, .55f, -.45f, 1), vx(d, -1, -.2f, .2f), l, 1.5f, .12f, .16f, 5, P_HORN), horn(vx(d, .28f, -.18f, 1.15f), vx(d, .2f, -.7f, 1), vx(d, -1, 0, 0), l * .55f, 1.2f, .08f, .10f, 4, SK_ACCENT); }
static void feelers_(float h, int color) { s_bone = SKULL; BOTH horn(vx(d, .35f, 1.85f, .75f), vx(d, .45f, 1, .35f), (V3){0, .1f, 1}, h, 1.1f, .07f, .07f, 6, color); }
static void tentacles(int n, float l, int a, int b) {        /* from his chin */
    s_bone = SKULL, s_wave = SWAY;
    for (int i = 0; i < n; i++) { const float q = n > 1 ? -1 + 2 * (float)i / (float)(n - 1) : 0; horn((V3){.72f * q, .08f + .10f * fabsf(q), 1.22f - .30f * q * q}, (V3){.45f * q, -.75f, 1}, (V3){q * .8f, -1, -.35f}, l * (1 - .22f * fabsf(q)), 1.5f + .3f * (float)(i & 1), .19f, .19f, 7, i & 1 ? b : a); }
    s_wave = 0;
}
static void gills(void) { s_bone = SKULL; BOTH for (int i = 0; i < 3; i++) frond(vx(d, 1.0f, .85f - .32f * (float)i, -.15f), vx(d, 1, .25f - .25f * (float)i, -.45f), BACK, 1.15f - .18f * (float)i, .22f, .5f, i & 1 ? SK_ACCENT : SK_TRIM); }
static void brain(float r) {                                 /* bare, in two halves, folds on it, under glass */
    s_bone = SKULL;
    BOTH { ball(vx(d, .44f * r, 2.05f, -.10f), UP, .78f * r, 0, PI, 6, SK_ACCENT, 0); for (int i = 0; i < 5; i++) { const float a = -1.0f + .62f * (float)i; ring(vx(d, .44f * r, 2.05f, -.10f), (V3){(float)d * .15f, sinf(a), cosf(a)}, -.05f, .05f, .79f * r * cosf(.12f), .05f, SK_ACCENT); } }
    s_glass = 0x30, ball((V3){0, 1.75f, -.08f}, UP, 1.55f * r, 0, PI / 2, 6, SK_GLASS, 0), s_glass = 0x60, gleam((V3){0, 1.75f, -.08f}, AHEAD, 1.57f * r, .75f, .16f, 1.7f, 2.5f, SK_GLOW), s_glass = 0;
    ring((V3){0, 1.70f, -.08f}, UP, -.12f, .14f, 1.52f * r, .13f, SK_TRIM);
    for (int i = 0; i < 6; i++) { const float a = 2 * PI * (float)i / 6 + .5f; ball((V3){sinf(a) * 1.62f * r, 1.71f, cosf(a) * 1.62f * r - .08f}, UP, .13f, 0, PI, 3, i & 1 ? SK_LIGHT1 : SK_LIGHT2, 0); }
}
static void tin_head(int lamps) {                            /* a drum with a grille, two lamps, an aerial */
    s_bone = SKULL;
    disc((V3){0, -.30f, -.02f}, UP, 1.24f, 1.30f, 2.10f, SK_MAIN, SK_MAIN), ball((V3){0, 1.80f, -.02f}, UP, 1.28f, 0, PI / 2, 4, SK_SILVER, 0);
    ring((V3){0, 1.80f, -.02f}, UP, -.12f, .10f, 1.31f, .09f, SK_TRIM), ring((V3){0, -.28f, -.02f}, UP, -.05f, .20f, 1.26f, .09f, SK_TRIM);
    BOTH disc(vx(d, .50f, 1.10f, 1.16f), unit(vx(d, .30f, 0, 1)), .36f, .30f, .24f, SK_TRIM, lamps), disc(vx(d, 1.30f, .95f, 0), vx(d, 1, 0, 0), .42f, .34f, .26f, SK_METAL, P_BOLT);
    for (int i = 0; i < 4; i++) block((V3){0, .52f - .19f * (float)i, 1.30f}, AHEAD, .52f, .055f, .08f, SK_DARK, SK_DARK);
    rod((V3){0, 3.0f, -.02f}, (V3){0, 3.7f, -.02f}, .06f, SK_METAL), ball((V3){0, 3.7f, -.02f}, UP, .18f, 0, PI, 4, SK_LIGHT1, 0);
    chest_(), ring((V3){0, 1.30f, .02f}, (V3){0, 1, .12f}, 0, .45f, 1.18f, .22f, SK_METAL), ring((V3){0, 1.62f, .05f}, (V3){0, 1, .12f}, 0, .40f, 1.02f, .22f, SK_TRIM);      /* his neck, in it */
}
static void jelly(float r) {                                 /* a bell one sees through, arms that trail from its edge */
    s_bone = SKULL, s_glass = 0x48;
    s_shape.y = 1; ball((V3){0, 1.12f, -.15f}, UP, r, 0, 1.75f, 7, SK_LIGHT1, 0), s_glass = 0;
    for (int i = 0; i < 12; i++) { const float a = 2 * PI * (float)i / 12; if (cosf(a) > .55f) continue; horn((V3){sinf(a) * r * .96f, .87f, cosf(a) * r * .96f - .15f}, (V3){sinf(a) * .25f, -1, cosf(a) * .25f}, i & 1 ? BACK : AHEAD, i & 1 ? 2.6f : 3.6f, .5f, .07f, .07f, 6, i & 1 ? SK_LIGHT2 : SK_ACCENT); }
    for (int i = 0; i < 16; i++) { const float a = 2 * PI * (float)i / 16; ball((V3){sinf(a) * r * .98f, .85f, cosf(a) * r * .98f - .15f}, UP, .12f, 0, PI, 3, i & 1 ? SK_LIGHT1 : SK_TRIM, 0); }
}
static void frill(float r) {                                 /* a lizard's, spread about his neck */
    s_bone = SKULL;
    for (int i = 0; i < 11; i++) { const float a = -.62f + (PI + 1.24f) * (float)i / 10; frond((V3){cosf(a) * .85f, .55f + sinf(a) * .75f, -.35f}, (V3){cosf(a), sinf(a), -.25f}, AHEAD, r, .52f, .3f, i & 1 ? SK_ACCENT : P_SCALE), horn((V3){cosf(a) * .85f, .55f + sinf(a) * .75f, -.32f}, (V3){cosf(a), sinf(a), -.25f}, BACK, r * 1.12f, .1f, .06f, .06f, 3, SK_TRIM); }
}
static void crystals(int where, float s) { BOTH { side_(where, d); for (int i = 0; i < 4; i++) horn(vx(d, .15f + .22f * (float)i, .55f, -.35f + .25f * (float)i), unit(vx(d, .15f + .35f * (float)i, 1, -.5f + .35f * (float)i)), BACK, s * (i == 1 ? 1.7f : 1.1f), 0, .22f * s, .22f * s, 1, i & 1 ? P_RAY : SK_LIGHT2); } }
static void raygun(void) { side_(J_HIPS, 1); joint_(J_HIPS); const V3 o = hug_at(H_HIPS, 1, 1.0f, 1.45f, .16f); disc(add(o, (V3){0, .25f, 0}), (V3){0, -1, .15f}, .22f, .16f, .7f, SK_TRIM, SK_METAL); for (int i = 0; i < 3; i++) ring(add(o, (V3){0, -.45f - .20f * (float)i, .1f}), (V3){0, -1, .15f}, 0, .06f, .24f - .05f * (float)i, .06f, SK_LIGHT1); ball(add(o, (V3){0, -1.15f, .2f}), UP, .14f, 0, PI, 3, SK_LIGHT1, 0); }

LOOK(x_krillin, almond(SK_DARK); chestwear('b', P_CORE); s_necked = 1; neckwear('a'); waistband(P_CORE, 0, 0); armwear('p', SK_ACCENT, 0, 0); legwear('j', SK_ACCENT, 0, 0); raygun(); if (k) chest_(), worlds((V3){0, .5f, 0}, UP, 3.4f, 6, .28f, SK_LIGHT1, SK_LIGHT2), bowl(2.2f, 1.45f);)
LOOK(x_piccolo, tentacles(7, 2.3f + .3f * (float)k, SK_ACCENT, SK_MAIN); gills(); neckwear('g'); if (k) { chest_(); s_wave = SWAY; BOTH for (int i = 0; i < 1 + k; i++) horn(vx(d, .55f, .9f - .75f * (float)i, -1.3f), vx(d, 1, .55f - .5f * (float)i, -.7f), vx(d, .2f, -1, .5f), 4.8f - .5f * (float)i, 2.4f, .26f, .26f, 8, i & 1 ? SK_MAIN : SK_ACCENT); s_wave = 0; } if (k == 2) bowl(2.3f, 1.0f); pads(1, .95f, P_SCALE, 0); waistwear('i', P_CORE, P_SCALE, 0); arms(P_SCALE, 0, 0); legwear('k', P_SCALE, 0, 0);)
LOOK(x_tien, s_bone = SKULL; { const V3 o = {0, 1.27f, .88f}; eyeball(o, unit((V3){0, .12f, 1}), .42f, SK_LIGHT1), ball(o, unit((V3){0, 1, -.30f}), .48f, 0, 1.40f, 5, SK_ACCENT, 0), ball(o, unit((V3){0, -1, -.40f}), .47f, 0, 1.10f, 4, SK_ACCENT, 0); } gills(); chestwear('c', P_SCREEN); neckwear('i'); waistband(P_CORE, 0, 0); armwear('l', SK_MAIN, 0, 0); legwear('i', SK_MAIN, 0, 0); padwear('e', .95f, P_CORE, 0); raygun();)
LOOK(x_nappa, tin_head(SK_LIGHT1); s_necked = 1; chest_(); block(hug_at(H_CHEST, 1, .25f, 0, -.25f), AHEAD, 1.15f, .95f, .42f, SK_MAIN, P_PANEL); for (int i = 0; i < 3; i++) disc(add(hug_at(H_CHEST, 1, .75f, 0, .15f), (V3){-.6f + .6f * (float)i, 0, 0}), AHEAD, .20f, .15f, .12f, SK_TRIM, i == 0 ? SK_LIGHT1 : i == 1 ? SK_LIGHT2 : P_CORE); block(add(hug_at(H_CHEST, 1, .05f, 0, .12f), (V3){0, 0, 0}), AHEAD, .75f, .28f, .10f, SK_TRIM, P_SCREEN); pack(1.0f, P_VENT, SK_SILVER, 0); padwear('a', 1.05f, 0, 0); waistwear('g', P_BOLT, 0, 0); armwear('q', SK_MAIN, 0, 0); legwear('q', SK_MAIN, 0, 0);)
LOOK(x_gero, brain(1.0f); neckwear('i'); chest_(); block((V3){0, .3f, -1.1f}, BACK, .9f, 1.0f, .8f, SK_MAIN, P_SCREEN); BOTH horn(vx(d, .7f, 1.0f, -1.5f), vx(d, .3f, 1, -.6f), AHEAD, 2.3f, 1.3f, .12f, .12f, 6, SK_TRIM); chestwear('c', P_SCREEN); waistwear('e', P_BOLT, 0, 0); armwear('i', SK_MAIN, P_SCREEN, 0); legwear('i', SK_MAIN, 0, 0);)
LOOK(x_cell, hive_eyes(.62f); jaws(.9f + .1f * (float)k); feelers_(1.9f + .2f * (float)k, SK_TRIM); neckwear('f'); if (k) { chest_(); s_glass = 0x58; BOTH { s_wave = d > 0 ? FLAP_L : FLAP_R; for (int i = 0; i < 2; i++) frond(vx(d, .5f, .8f - .5f * (float)i, -1.4f), vx(d, 1, .55f - .8f * (float)i, -.5f), BACK, (3.0f + .5f * (float)k) * (i ? .75f : 1), .85f, .25f, i ? SK_LIGHT1 : SK_LIGHT2); } s_wave = s_glass = 0; } padwear('h', .95f, 0, 0); waistwear('c', P_HEX, 0, 0); armwear('k', P_SCALE, 0, 0); legwear('k', P_SCALE, 0, 0);)
LOOK(x_buu, s_bone = SKULL; BOTH { const V3 o = vx(d, .50f, .98f, .92f); eyeball(o, unit(vx(d, .22f, .02f, 1)), .40f, SK_LIGHT1), ball(o, unit((V3){0, 1, -.35f}), .46f, 0, 1.45f, 5, SK_MAIN, 0), ball(o, unit((V3){0, -1, -.45f}), .45f, 0, 1.10f, 4, SK_MAIN, 0); } chest_(); for (int i = 0; i < 9; i++) { const float a = 2.4f * (float)i; ball(hug_at(H_CHEST, 1, .7f - .22f * (float)i, a, -.12f), UP, .22f + .10f * (float)(i % 3), 0, PI, 4, i & 1 ? SK_ACCENT : SK_LIGHT2, 0); } armwear('c', SK_MAIN, 0, 0); legwear('d', SK_MAIN, 0, 0);)
LOOK(x_kbuu, jelly(1.62f); neckwear('g'); chest_(); waistwear('f', P_CORE, P_SCALE, 2.0f); armwear('h', SK_MAIN, 0, 0); legwear('m', SK_MAIN, 0, 0);)
LOOK(x_dabura, frill(1.9f + .4f * (float)k); s_bone = SKULL; for (int i = 0; i < 5; i++) horn((V3){0, 2.0f - .1f * (float)i, .7f - .45f * (float)i}, (V3){0, 1, -.35f}, BACK, .85f - .08f * (float)i, .3f, .07f, .24f, 3, SK_ACCENT); neckwear('f'); if (k) spine(5, 1.2f, SK_ACCENT); padwear('c', 1.0f, 0, 0); waistwear('f', P_CORE, P_SCALE, 2.2f); armwear('k', P_SCALE, 0, k ? 1.4f : 0); clawed(1.2f); legwear('k', P_SCALE, 0, 0);)
LOOK(x_baby, s_bone = SKULL; for (int i = 0; i < 5; i++) { const float a = -1.3f + .65f * (float)i; horn((V3){sinf(a) * .85f, 1.55f, .75f * cosf(a)}, (V3){sinf(a) * .9f, 1, .15f}, BACK, i == 2 ? 1.7f : 1.15f, 0, .18f, .18f, 1, i & 1 ? P_RAY : SK_LIGHT2); } visor(.66f, 1.06f, SK_LIGHT1); neckwear('j'); crystals(J_SHOULDER_HALF, 1.0f); chestwear('d', P_CORE); waistwear('h', P_CORE, 0, 0); armwear('p', SK_MAIN, 0, 1.4f); crystals(J_CUFF, .42f); legwear('j', SK_MAIN, 0, 0);)
/* masks: a warrior's half mask with its tusks; a helmet of bronze with horns, eyes and a beak; a king's beard of the two rivers; a falcon god */
static void menpo(int color) {
    s_bone = SKULL;
    shell((V3){0, 0, 0}, -1.18f, 1.18f, -.42f, .92f, 1.10f, .50f, 1.10f, 1.34f, color, SK_TRIM);
    horn((V3){0, .62f, 1.28f}, (V3){0, -.35f, 1}, DOWN, .42f, .4f, .20f, .16f, 2, color);
    for (int i = 0; i < 6; i++) block((V3){-.40f + .16f * (float)i, .12f, 1.30f - .06f * fabsf((float)i - 2.5f)}, AHEAD, .065f, .09f, .10f, SK_SILVER, SK_SILVER);
    BOTH horn(vx(d, .50f, .02f, 1.18f), vx(d, .15f, 1, .55f), BACK, .75f, .5f, .09f, .09f, 4, P_HORN), horn(vx(d, .16f, .34f, 1.34f), vx(d, 1, -.10f, .1f), DOWN, .85f, .8f, .07f, .09f, 4, SK_DARK);
}
static void bronze_helm(float h) {
    s_bone = SKULL;
    ball((V3){0, 1.20f, -.10f}, UP, 1.29f, 0, 1.5f, 6, SK_TRIM, 0), ring((V3){0, 1.30f, -.10f}, UP, -.10f, .12f, 1.30f, .09f, SK_METAL);
    s_shape.x = .22f, ring((V3){0, 1.45f, -.10f}, (V3){1, 0, 0}, -.10f, .10f, 1.17f, .10f, SK_METAL), s_shape.x = 1;
    BOTH ball(vx(d, .46f, 1.72f, 1.05f), AHEAD, .20f, 0, PI, 4, SK_LIGHT1, 0), ring(vx(d, .46f, 1.72f, 1.05f), unit(vx(d, .25f, .3f, 1)), 0, .12f, .24f, .07f, SK_METAL);
    horn((V3){0, 1.55f, 1.18f}, (V3){0, .1f, 1}, DOWN, .75f, 1.1f, .14f, .16f, 4, SK_METAL);
    BOTH horn(vx(d, .85f, 2.05f, -.10f), vx(d, 1, .25f, .2f), UP, h, 1.75f, .20f, .20f, 9, SK_TRIM), horn(vx(d, .85f, 2.05f, -.10f), vx(d, 1, .25f, .2f), UP, .3f, 0, .28f, .28f, 1, SK_METAL);
}
static void braided_beard(float l) { s_bone = SKULL; for (int i = 0; i < 7; i++) { const float a = -.84f + .28f * (float)i; for (int j = 0; j < 5; j++) ball((V3){sinf(a) * (1.02f - .05f * (float)j), -.02f - .30f * l * (float)j, cosf(a) * 1.22f + .06f * (float)j}, UP, .185f, 0, PI, 3, j == 2 ? SK_TRIM : SK_DARK, 0); } }
static void falcon_head(void) {
    s_bone = SKULL;
    ball((V3){0, 1.15f, -.12f}, UP, 1.42f, 0, 1.45f, 6, P_SCALE, 0), horn((V3){0, 1.45f, 1.05f}, (V3){0, .15f, 1}, DOWN, 1.0f, 1.35f, .30f, .26f, 5, SK_TRIM);
    BOTH eyeball(vx(d, .62f, 1.55f, .95f), vx(d, .5f, 0, 1), .22f, SK_LIGHT1), horn(vx(d, .70f, 1.36f, 1.05f), vx(d, .35f, -1, 0), BACK, .85f, .4f, .06f, .07f, 3, SK_DARK);
    disc((V3){0, 3.35f, -.15f}, AHEAD, .95f, .88f, .16f, SK_TRIM, P_CORE), disc((V3){0, 3.35f, -.15f}, BACK, .95f, .88f, .02f, SK_TRIM, P_CORE);
}
LOOK(y_yam, menpo(SK_MAIN); neckwear('h'); padwear('b', 1.0f, P_CORE, 0); chestwear('d', P_CORE); waistwear('b', P_CORE, SK_ACCENT, 0); arms(SK_DARK, 0, 0); legwear('c', SK_MAIN, 0, 0);)
LOOK(y_nappa, menpo(SK_MAIN); s_bone = SKULL; BOTH horn(vx(d, .55f, 1.75f, .85f), vx(d, .45f, 1, .45f), BACK, 1.9f, .8f, .22f, .22f, 6, P_HORN); neckwear('f'); shoulders(1, 1.0f, 0); waistwear('f', P_CORE, P_SCALE, 2.4f); armwear('l', SK_DARK, 0, 0); legwear('b', SK_MAIN, P_CORE, 0);)
LOOK(y_tien, bronze_helm(2.6f); neckwear('d'); padwear('f', 1.0f, 0, 0); waistwear('d', P_CORE, 0, 0); armwear('j', SK_TRIM, 0, 0); legwear('e', SK_METAL, 0, 0);)
LOOK(z_nappa, s_bone = SKULL; crown(9, .7f, SK_TRIM, SK_TRIM); BOTH for (int i = 0; i < 2; i++) horn(vx(d, 1.05f, 1.75f + .35f * (float)i, .2f), vx(d, .5f, .35f, 1), vx(d, -1, .3f, .2f), 1.5f, 1.3f, .11f, .11f, 6, P_HORN); braided_beard(1.0f); gorget(P_CORE); feathers(.85f, .75f, -.35f, 5); waistwear('d', P_CORE, 0, 0); armwear('e', SK_TRIM, P_STAR, 0); legwear('e', SK_METAL, 0, 0);)
LOOK(z_cooler, falcon_head(); gorget(P_HEX); if (k) feathers(.85f + .12f * (float)k, .9f, -.7f, 4 + k); waistwear('f', P_HEX, P_VENT, 2.3f); armwear('e', SK_TRIM, P_HEX, 0); legwear(k ? 'b' : 'e', SK_TRIM, P_HEX, 0);)
typedef struct { uint8_t pack, who; void (*make)(int); } Odd;
static const Odd k_odd[] = {{1, 11, x_krillin}, {1, 12, x_piccolo}, {1, 13, x_tien}, {1, 20, x_nappa}, {1, 27, x_gero}, {1, 28, x_cell}, {1, 29, x_buu}, {1, 31, x_kbuu}, {1, 32, x_dabura}, {1, 38, x_baby}, {0, 14, y_yam}, {0, 20, y_nappa}, {0, 13, y_tien}, {2, 20, z_nappa}, {2, 33, z_cooler}};