/* The legends' clothes (supreme.h includes it): whole ones, cut for each of the eighteen with natal.h's patterns and fitted to
   him in every one of his forms (k), with nothing of what he wore under them (skins3d.c: clad). Each is somebody: an emperor of
   stars, a samurai of hell, a falcon king, a racer of light... The higher the form, the more there is of it. */
static int s_edge = SK_TRIM;                                /* what runs along every edge: a cord, or fur */
static float s_edge_fat = .13f, s_edge_tufts = 0;
static void edge(Rail (*line)(float), int n, Hang hang, float more) { fur(line, n, s_edge_fat * .8f * more, s_edge_tufts, s_edge, hang); }
static void edges(int color, float fat, float tufts) { s_edge = color, s_edge_fat = fat, s_edge_tufts = tufts; }
enum { BRIEF, COAT, GOWN, BELL };
/* the body and its skirt; zig: its hem in points */
static void cut(int cloth, int inside, int skirt, float zig) {
    static const struct { const Ring *r; int n; } k[4] = {{k_brief, 3}, {k_coat, 5}, {k_gown, 6}, {k_bell, 4}};
    bodice(.8f, -.16f, cloth), skirt_of(k[skirt].r, k[skirt].n, zig, cloth, inside, long_hang);
    if (zig <= 0) sheets(n_band, 2, 2, P_STRIPE, -1, long_hang), edge(hem_line, 2, long_hang, 1);
    edge(neck_line, 1, body_hang, 1.15f);
}
static void sleeved(int cloth) {
    armed(cloth, 0);
    for (int d = -1; d <= 1; d += 2) s_rail_way = (float)d, edge(cuff_line, 1, sleeve_hang, 1.2f);
}
static void booted(int leg, int boot, int skirt, int curl) {
    s_gowned = skirt == COAT || skirt == GOWN;
    feet(leg, boot, 0, curl);
    s_gowned = 0;
    BOTH { side_(J_SHIN, d); edge(shaft_line, 1, NULL, 1.2f); }
}
/* a strip of cloth down before him, from his belt */
static void panel_(int cloth, float down) { joint_(J_HIPS); shell((V3){0, 0, .12f}, -.30f, .30f, 1.7f - down, 2.25f, 2.35f, 1.7f, 1.85f, 1.62f, cloth, SK_TRIM); }
/* plates in rows down each upper arm, a samurai's */
static void sode(int color, int rim, float more) {
    BOTH {
        side_(J_SHOULDER_HALF, d);
        for (int i = 0; i < 4; i++) {
            const V3 v = unit(vx(d, 1, .32f - .30f * (float)i, 0)), o = vx(d, .10f + .34f * (float)i, .95f - .30f * (float)i, 0);
            s_shape.y = 1.25f;
            block(o, unit(add(v, (V3){0, .65f, 0})), (.52f + .03f * (float)i) * more, .84f * more, .14f, rim, color);
            s_shape.y = 1;
        }
    }
}
/* a vambrace with a jewel, a finned greave */
static void plated(int color, int gem, float fin) {
    BOTH {
        hug_wall(H_CUFF, d, .12f, 1.50f, .05f, .09f, ROUND, color);
        hug_ring(H_CUFF, d, .16f, .18f, .11f, SK_TRIM), hug_ring(H_CUFF, d, 1.46f, .18f, .15f, SK_TRIM);
        gem_on(H_CUFF, d, .80f, 0, .24f, SK_TRIM, gem);
        hug_wall(H_SHIN, d, .50f, 2.45f, .05f, .10f, -1.7f, 1.7f, color), hug_edge(H_SHIN, d, 2.42f, .18f, .15f, -1.72f, 1.72f, SK_TRIM), hug_edge(H_SHIN, d, .54f, .15f, .10f, -1.72f, 1.72f, SK_TRIM);
        gem_on(H_SHIN, d, 2.0f, 0, .24f, SK_TRIM, gem);
        if (fin > 0) hug_bone(H_SHIN, d), horn(hug_at(H_SHIN, d, 1.9f, 1.8f, -.05f), vx(d, .6f, 1, -.45f), BACK, (fin > 1.6f ? 1.6f : fin) * .8f, .5f, .07f, .28f, 4, SK_TRIM);
    }
}
static void buckled(int gem, float r) { r *= .74f; joint_(J_HIPS); disc((V3){0, 1.85f, 1.72f}, AHEAD, r, r * .84f, .24f, SK_TRIM, gem); }
#define WORN(name, ...) static void name(int k) { const float m = 1 + .07f * (float)(k > 3 ? 3 : k); (void)m; __VA_ARGS__ }
/* ---- of the stars: the emperor of a galaxy; the astronomer; the pilot */
WORN(w_vegeta, edges(SK_TRIM, .14f, 0); cut(SK_MAIN, SK_ACCENT, COAT, 0); edge(front_line, 1, body_hang, 1); edge(skirt_line, 1, long_hang, 1); braids(4, SK_TRIM); belted(SK_ACCENT, 1); sleeved(SK_MAIN); plated(SK_ACCENT, SK_LIGHT1, 0); epaulets(1.08f * m);
     high_collar(.75f * m, .95f, SK_ACCENT); chest_(); star5((V3){1.05f, .75f, 1.85f}, AHEAD, .42f, SK_LIGHT2); crown(5 + 2 * (k > 1), .8f + .28f * (float)k, SK_ACCENT, SK_TRIM); booted(SK_SILVER, SK_DARK, COAT, 0);)
WORN(w_frieza, edges(SK_TRIM, .15f, 0); cut(SK_MAIN, SK_ACCENT, BRIEF, 0); belted(SK_ACCENT, 0); buckled(P_STAR, .62f); sleeved(SK_ACCENT); jagged(SK_ACCENT, SK_TRIM); high_collar(.9f * m, 1.1f, SK_ACCENT);
     BOTH { s_bone = SKULL; disc(vx(d, 1.12f, .95f, 0), vx(d, 1, .1f, 0), .36f, .26f, .22f, SK_TRIM, SK_LIGHT1); horn(vx(d, 1.2f, 1.1f, 0), vx(d, .45f, 1, -.35f), BACK, 1.5f + .3f * (float)k, .4f, .07f, .20f, 4, SK_TRIM); } booted(SK_ACCENT, SK_DARK, BRIEF, 0);)
WORN(w_bardock, edges(SK_SILVER, .27f, 10); bodice(0, -.10f, SK_MAIN); edge(neck_line, 1, body_hang, 1.3f); edges(SK_TRIM, .17f, 0); edge(waist_line, 2, body_hang, 1); edge(front_line, 1, body_hang, .8f); belted(SK_METAL, 1); sleeved(SK_MAIN); shoulders(0, 1.0f, 0);
     bandolier(SK_METAL); scarfed(SK_ACCENT, 6.2f); s_bone = SKULL; ring((V3){0, 1.30f, -.02f}, UP, 0, .24f, 1.25f, .12f, SK_DARK); BOTH disc(vx(d, .46f, 1.44f, 1.12f), unit(vx(d, .24f, .1f, 1)), .42f, .34f, .30f, SK_TRIM, SK_LIGHT2);
     chest_(); disc((V3){-1.0f, .55f, 1.70f}, unit((V3){-.25f, 0, 1}), .46f, .40f, .14f, SK_TRIM, P_STAR); booted(SK_METAL, SK_DARK, BRIEF, 0); BOTH { knee_cap(d, .95f, SK_TRIM); })
/* ---- of hell: a samurai; a barbarian king; a knight of chaos */
WORN(w_goku, edges(SK_TRIM, .12f, 0); cut(SK_MAIN, SK_ACCENT, BRIEF, 0); waistwear('g', P_CORE, 0, 0); sleeved(SK_ACCENT); sode(SK_MAIN, SK_TRIM, .92f * m); breast(P_CORE, 1); plated(SK_MAIN, SK_LIGHT1, .7f * (float)k);
     joint_(J_HIPS); s_shape.y = .84f; for (int i = 0; i < 2; i++) ring((V3){0, 1.35f + .42f * (float)i, 0}, (V3){i ? .06f : -.06f, 1, 0}, 0, .36f, 2.12f, .34f, SK_SILVER); s_shape.y = 1; BOTH ball(vx(d, .42f, 1.6f, 2.0f), AHEAD, .36f, 0, PI, 4, SK_SILVER, 0); panel_(SK_ACCENT, 3.4f);
     crown(1, .01f, SK_DARK, SK_TRIM); BOTH { s_bone = SKULL; horn(vx(d, .30f, 1.62f, 1.22f), vx(d, .55f, 1, .25f), BACK, 1.9f + .35f * (float)k, .55f, .10f, .22f, 6, SK_TRIM); } disc((V3){0, 1.52f, 1.22f}, AHEAD, .30f, .22f, .20f, SK_TRIM, SK_LIGHT1); booted(SK_DARK, SK_MAIN, BRIEF, 0);)
WORN(w_broly, edges(SK_METAL, .34f, 12); bodice(.8f, -.12f, SK_ACCENT); skirt_of(k_coat, 4, .30f, SK_METAL, SK_DARK, long_hang); edge(neck_line, 1, body_hang, 1.35f); ribs(3); belted(SK_DARK, 0); buckled(P_CORE, .85f); sleeved(SK_ACCENT); arms(SK_DARK, .9f, 1.6f * m);
     s_wave = SWAY; chest_(); BOTH for (int i = 0; i < 5; i++) ring(vx(d, 1.35f - .1f * (float)i, .9f - .62f * (float)i, 1.95f), i & 1 ? AHEAD : (V3){1, 0, 0}, -.07f, .07f, .30f, .13f, SK_SILVER); s_wave = 0;
     crown(5, .9f * m, SK_DARK, P_HORN); temples(1, 3.6f * m, .32f, P_HORN); panel_(SK_ACCENT, 3.0f); booted(SK_DARK, SK_METAL, COAT, 0);)
WORN(w_janemba, edges(SK_TRIM, .13f, 0); cut(SK_MAIN, SK_ACCENT, BRIEF, .40f); sleeved(SK_DARK); jagged(SK_ACCENT, SK_TRIM); breast(P_CORE, 1); shoulders(0, 1.15f, 0); belted(SK_ACCENT, 1); BOTH { side_(J_SHIN, d); hug_wall(H_SHIN, d, .5f, 2.4f, .05f, .10f, -1.7f, 1.7f, SK_ACCENT); }
     s_bone = SKULL; crown(3, 1.2f, SK_ACCENT, SK_TRIM); high_collar(.9f, 1.0f, SK_MAIN); booted(SK_DARK, SK_ACCENT, BRIEF, 1);)
/* ---- of the desert: the falcon king; the vizier; the queen */
WORN(w_gohan, edges(SK_TRIM, .15f, 0); cut(SK_MAIN, SK_ACCENT, BRIEF, 0); gorget(SK_LIGHT1); belted(SK_TRIM, 0); buckled(P_CORE, .72f); panel_(P_VENT, 3.4f + .2f * (float)k); sleeved(SK_MAIN); plated(SK_TRIM, SK_LIGHT1, .8f * m);
     crown(1, .01f, SK_TRIM, SK_TRIM); s_bone = SKULL; horn((V3){0, 1.55f, 1.24f}, (V3){0, 1, .55f}, BACK, 1.1f * m, .8f, .24f, .10f, 4, SK_LIGHT1); BOTH horn(vx(d, 1.05f, 1.55f, .3f), vx(d, .35f, .9f, -.55f), BACK, 1.3f + .3f * (float)k, .35f, .07f, .30f, 4, SK_ACCENT); booted(SK_MAIN, SK_TRIM, BRIEF, 0);)
WORN(w_piccolo, edges(SK_TRIM, .16f, 0); cut(SK_MAIN, SK_ACCENT, COAT, 0); edge(skirt_line, 1, long_hang, 1); turban(SK_SILVER, 1.1f * m, SK_LIGHT1); capelet(SK_ACCENT, 0); edge(mantle_line, 2, mantle_hang, 1.2f); belted(SK_ACCENT, 0); buckled(P_SCREEN, .75f); sleeved(SK_MAIN); plated(SK_TRIM, SK_LIGHT1, 0);
     chest_(); disc((V3){0, .55f, 2.05f}, AHEAD, .50f, .42f, .2f, SK_TRIM, P_CORE); booted(SK_ACCENT, SK_TRIM, COAT, 1);)
WORN(w_a18, edges(SK_TRIM, .13f, 0); cut(SK_MAIN, SK_ACCENT, BELL, 0); gorget(SK_LIGHT1); belted(SK_TRIM, 0); buckled(SK_LIGHT1, .50f); panel_(P_VENT, 3.0f); sleeved(SK_MAIN); plated(SK_TRIM, SK_LIGHT1, 0); crown(7, 1.0f, SK_TRIM, SK_TRIM); s_bone = SKULL; disc((V3){0, 1.62f, 1.22f}, AHEAD, .28f, .20f, .20f, SK_TRIM, SK_LIGHT1);
     BOTH horn(vx(d, 1.08f, 1.45f, .3f), vx(d, .12f, -1, .02f), BACK, 1.7f, .1f, .10f, .16f, 3, SK_TRIM), ball(vx(d, 1.20f, -.30f, .3f), UP, .17f, 0, PI, 4, SK_LIGHT1, 0); booted(SK_ACCENT, SK_TRIM, BRIEF, 0);)
/* ---- of the city: a runner in white; a racer in black; a body of steel */
WORN(w_trunks, edges(SK_LIGHT1, .13f, 0); cut(SK_MAIN, SK_ACCENT, BRIEF, 0); edge(front_line, 1, body_hang, 1); collar_neon(.65f * m); belted(SK_DARK, 1); sleeved(SK_MAIN); plated(SK_ACCENT, SK_LIGHT1, .7f * (float)k); shades(SK_LIGHT1);
     chest_(); block((V3){1.0f, .75f, 1.62f}, unit((V3){.25f, 0, 1}), .42f, .24f, .16f, SK_TRIM, SK_TRIM); BOTH { side_(J_SHOULDER_HALF, d); s_shape.y = 1.1f; ball(vx(d, .35f, .15f, 0), vx(d, .6f, 1, 0), 1.10f, 0, 1.05f, 4, SK_ACCENT, 0); s_shape.y = 1; } booted(SK_DARK, SK_MAIN, BRIEF, 0);)
WORN(w_a17, edges(SK_LIGHT1, .15f, 0); bodice(0, -.10f, SK_MAIN); edge(waist_line, 2, body_hang, 1); edge(front_line, 1, body_hang, .8f); edge(neck_line, 1, body_hang, 1); collar_neon(.35f); sleeved(SK_MAIN); plated(SK_ACCENT, SK_LIGHT2, 0); phones(.62f, SK_LIGHT1); scarfed(SK_ACCENT, 6.4f);
     belted(SK_ACCENT, 0); buckled(P_CORE, .52f); BOTH { side_(J_SHOULDER_HALF, d); block(vx(d, .15f, .75f, 0), unit(vx(d, .5f, 1, 0)), .72f, .95f, .34f, SK_LIGHT1, SK_ACCENT); knee_cap(d, .95f, SK_ACCENT); } booted(SK_DARK, SK_TRIM, BRIEF, 0);)
WORN(w_cell, edges(SK_LIGHT1, .13f, 0); cut(SK_MAIN, SK_ACCENT, BRIEF, .42f); breast(P_CORE, 1); sleeved(SK_ACCENT); plated(SK_MAIN, SK_LIGHT1, 1.0f + .3f * (float)k); shoulders(3, .9f * m, 0); belted(SK_ACCENT, 0); buckled(P_CORE, .70f); ribs(3); crown(3 + 2 * (k > 1), .8f + .25f * (float)k, SK_ACCENT, SK_LIGHT1); booted(SK_ACCENT, SK_MAIN, BRIEF, 0);)
/* ---- of the wood: the prince of the fairies; the oak's guardian; the imp of the flowers */
WORN(w_teen, edges(SK_TRIM, .12f, 0); cut(SK_MAIN, SK_ACCENT, BRIEF, .42f); mantle(2, 1.5f * m, SK_ACCENT); belted(SK_METAL, 1); sleeved(SK_TRIM); vines(SK_METAL, 0, 0, .8f * m); wreath(9 + 2 * k, SK_ACCENT, SK_LIGHT1); BOTH { side_(J_SHIN, d); for (int i = 0; i < 4; i++) { const float a = -1.2f + .8f * (float)i; frond((V3){sinf(a) * 1.1f, 2.6f, cosf(a) * 1.15f}, (V3){sinf(a) * .7f, .8f, cosf(a) * .7f}, BACK, 1.5f, .38f, .8f, i & 1 ? SK_ACCENT : SK_MAIN); } }
     chest_(); flower((V3){0, .75f, 1.85f}, AHEAD, .62f, 7, SK_LIGHT1, SK_LIGHT2); booted(SK_TRIM, SK_METAL, BRIEF, 1);)
WORN(w_a16, edges(SK_TRIM, .15f, 0); s_slim = .91f, bodice(.8f, -.16f, SK_MAIN), edge(neck_line, 1, body_hang, 1.15f); s_slim = .93f, skirt_of(k_brief, 3, .30f, SK_MAIN, SK_METAL, long_hang); barkmail(); mantle(1, 1.5f, SK_ACCENT); belted(SK_METAL, 0); buckled(P_SCREEN, .70f); s_slim = .66f; sleeved(SK_MAIN); s_slim = .94f; vines(SK_METAL, SK_LIGHT1, 0, 1.0f); barkshin(SK_METAL, SK_LIGHT1, .9f); wreath(11, SK_ACCENT, SK_LIGHT1); booted(SK_DARK, SK_METAL, BRIEF, 0);)
WORN(w_kbuu, edges(SK_TRIM, .13f, 0); cut(SK_MAIN, SK_ACCENT, BELL, .48f); jagged(SK_ACCENT, SK_TRIM); belted(SK_ACCENT, 1); sleeved(SK_TRIM); vines(SK_ACCENT, 0, 0, .7f); chest_(); flower((V3){0, .75f, 1.95f}, AHEAD, .70f, 8, SK_LIGHT1, SK_LIGHT2); BOTH { side_(J_SHOULDER_HALF, d); flower(vx(d, .55f, .85f, 0), unit(vx(d, .7f, 1, 0)), .95f, 7, SK_MAIN, SK_LIGHT1); } studs(2, SK_TRIM); booted(SK_ACCENT, SK_MAIN, BRIEF, 1);)
/* ---- of the north: the prince of the frost; its emperor; the king of sweets */
WORN(w_ggt, edges(SK_SILVER, .24f, 10); cut(SK_MAIN, SK_ACCENT, BRIEF, 0); edge(front_line, 1, body_hang, .85f); studs(4, SK_TRIM); belted(SK_ACCENT, 1); sleeved(SK_MAIN); capelet(SK_ACCENT, SK_SILVER); crown(7, .9f + .25f * (float)k, SK_SILVER, SK_LIGHT1); s_bone = SKULL; disc((V3){0, 1.52f, 1.24f}, AHEAD, .28f, .2f, .2f, SK_SILVER, SK_LIGHT1);
     chest_(); flake((V3){0, .55f, 2.35f}, AHEAD, .62f, SK_LIGHT2); booted(SK_SILVER, SK_ACCENT, BRIEF, 0); BOTH { side_(J_ANKLE, d); block((V3){0, -1.55f, .5f}, DOWN, .10f, 1.75f, .34f, SK_SILVER, SK_LIGHT1); })
WORN(w_vgt, edges(SK_SILVER, .28f, 12); cut(SK_MAIN, SK_ACCENT, COAT, 0); edge(front_line, 1, body_hang, .8f); edge(skirt_line, 1, long_hang, .9f); braids(4, SK_SILVER); belted(SK_ACCENT, 1); sleeved(SK_MAIN); fur(neck_line, 1, .40f, 11, SK_SILVER, body_hang); high_collar(.6f, 1.2f, SK_ACCENT); crown(9, 1.1f + .4f * (float)k, SK_ACCENT, SK_LIGHT1); booted(SK_ACCENT, SK_DARK, COAT, 0);)
WORN(w_buu, edges(SK_TRIM, .17f, 0); armed(P_STRIPE, 0); for (int d = -1; d <= 1; d += 2) s_rail_way = (float)d, edge(cuff_line, 1, sleeve_hang, 1.3f); feet(SK_ACCENT, SK_LIGHT1, 0, 1); BOTH { side_(J_SHIN, d); edge(shaft_line, 1, NULL, 1.3f); }
     joint_(J_SPINE), s_shape.x = 1.03f, ball((V3){0, .10f, 0}, UP, 2.52f, 0, PI, 8, SK_MAIN, 0), s_shape.x = 1; chest_(); ball((V3){0, -.15f, .05f}, UP, 2.02f, 0, PI, 9, SK_MAIN, 0); joint_(J_HIPS); s_shape.x = 1.02f; ball((V3){0, .75f, 0}, UP, 2.45f, 0, PI, 10, SK_ACCENT, 0); s_shape.x = 1;
     for (int i = 0; i < 3; i++) { joint_(i < 2 ? J_SPINE : J_CHEST); const float a = i == 0 ? -.25f : i == 1 ? .30f : .05f; ball(i < 2 ? (V3){0, .10f + 2.52f * sinf(a), 2.52f * cosf(a)} : (V3){0, -.15f + 2.02f * sinf(a), .05f + 2.02f * cosf(a)}, AHEAD, .25f, 0, PI, 4, SK_LIGHT1, 0); }
     joint_(J_HIPS); ring((V3){0, 1.55f, 0}, UP, 0, .55f, 2.40f, .24f, SK_LIGHT1); disc((V3){0, 1.82f, 2.45f}, AHEAD, .62f, .52f, .26f, SK_TRIM, SK_LIGHT2); chest_(); bigbow((V3){0, 1.35f, 1.75f}, AHEAD, 1.0f, SK_LIGHT1);
     BOTH { side_(J_SHOULDER_HALF, d); for (int i = 0; i < 2; i++) ball(vx(d, .45f + .25f * (float)i, .80f - .25f * (float)i, 0), vx(d, .5f, 1, 0), 1.05f + .10f * (float)i, 0, 1.2f, 4, i ? SK_TRIM : SK_ACCENT, 0); }
     s_bone = SKULL; crown(5, 1.0f, SK_LIGHT1, SK_TRIM);)
/* ---- of the first chest: the emperor of black and gold; a dragon's scales on him, and more of the dragon in each form */
WORN(w_gold, const int brief = k == 1 || k == 3; edges(SK_TRIM, .15f, 0); cut(SK_MAIN, SK_ACCENT, brief ? BRIEF : COAT, 0); edge(front_line, 1, body_hang, 1); if (!brief) edge(skirt_line, 1, long_hang, 1);
     belted(SK_TRIM, 0); buckled(P_CORE, .74f); panel_(P_SCALE, 3.4f); sleeved(SK_MAIN); plated(SK_TRIM, SK_LIGHT1, k ? .7f + .2f * (float)k : 0); breast(P_STAR, 1); high_collar(.6f + .1f * (float)k, 1.0f, SK_MAIN);
     BOTH { side_(J_SHOULDER_HALF, d); const V3 o = vx(d, .20f, .22f, 0); const V3 ax = unit(vx(d, .45f, 1, 0));
          for (int i = 0; i < 1 + (k + 1) / 2; i++) ball(add(o, vx(d, .30f * (float)i, .30f - .34f * (float)i, 0)), ax, 1.18f + .12f * (float)i, 0, 1.1f, 4, i & 1 ? SK_MAIN : SK_TRIM, 0);
          ring(o, ax, .42f, .60f, 1.20f, .14f, SK_LIGHT1);
          for (int i = 0; i < k && i < 4; i++) horn(add(o, vx(d, .25f + .28f * (float)i, 1.15f - .20f * (float)i, 0)), unit(vx(d, .3f + .4f * (float)i, 1, -.3f)), BACK, 1.1f + .22f * (float)k - .2f * (float)i, .6f, .18f, .24f, 4, i & 1 ? SK_LIGHT1 : SK_TRIM);
          knee_cap(d, .95f, SK_TRIM); }
     s_bone = SKULL; ring((V3){0, 1.40f, -.02f}, UP, 0, .22f, 1.24f, .11f, SK_TRIM); disc((V3){0, 1.52f, 1.24f}, AHEAD, .30f, .22f, .20f, SK_TRIM, SK_LIGHT1);
     if (k > 1) BOTH horn(vx(d, .55f, 1.55f, 1.0f), vx(d, .55f, 1, .10f), BACK, 1.2f + .35f * (float)k, .9f, .15f, .18f, 6, SK_TRIM);
     if (k > 3) BOTH horn(vx(d, 1.10f, 1.10f, .5f), vx(d, 1, .35f, .1f), BACK, 1.5f, .8f, .13f, .15f, 5, SK_LIGHT1);
     if (k == 5) ribs(3);
     booted(SK_DARK, SK_TRIM, brief ? BRIEF : COAT, k > 3);)
#undef WORN
#include "olimpo.h"
#include "ciclope.h"
#include "epicas_kit.h"
#include "epicas.h"
static void (*const k_wear_make[DEMONS])(int) = {[0] = w_goku, [1] = w_ggt, [3] = w_teen, [4] = w_gohan, [7] = w_vegeta, [8] = w_vgt, [9] = w_trunks, [12] = w_piccolo, [23] = w_frieza, [24] = w_a16, [25] = w_a17, [26] = w_a18, [28] = w_cell, [29] = w_buu, [31] = w_kbuu, [34] = w_bardock, [35] = w_broly, [40] = w_janemba};
typedef void (*Wear)(int);
static Wear wear_of(int pack, int who) { return pack != PACK_TOP ? k_wear_make[who] : olimpo_epic(who) ? epic_wear(who) : who == 15 ? w_minotaur : who == 20 ? w_polyphemus : who == 34 ? w_ares : NULL; }
static uint8_t s_hats_l[2 * DEMONS][6];                     /* (the second half: Olympus's) */
#define HATS(pack, who) ((who) + DEMONS * ((pack) == PACK_TOP))
/* what a higher form adds, whoever he is: caps with spires on his shoulders, fins on his arms, a circlet over his head */
static void ascended(int pack, int who, int k) {
    if (k < 1 || who == 15) return;                        /* (the Minotaur's has a body of its own: asterio.h) */
    const float s = .55f + .28f * (float)(k > 4 ? 4 : k);
    const int cap_ = !(who == 28 || who == 8 || who == 24 || who == CHR_BROLY || who == CHR_GOKU);      /* (these have theirs) */
    BOTH {
        if (cap_) {
            side_(J_SHOULDER_HALF, d);
            const V3 o = vx(d, .20f, .22f, 0), ax = unit(vx(d, .45f, 1, 0));
            ball(o, ax, 1.12f, 0, 1.05f, 4, SK_ACCENT, 0), ring(o, ax, .46f, .58f, 1.02f, .09f, SK_TRIM);
            for (int i = 0; i < 3; i++) horn(add(o, vx(d, .35f + .30f * (float)i, 1.05f - .22f * (float)i, 0)), unit(vx(d, .35f + .45f * (float)i, 1, -.15f)), pack == PACK_CYBER ? BACK : vx(d, -1, 0, 0), (1.9f - .4f * (float)i) * s, pack == PACK_CYBER ? 0 : .55f, .20f, .26f, 3, i == 1 ? SK_LIGHT1 : SK_TRIM);
        }
        if (k > 1) { side_(J_CUFF, d); for (int i = 0; i < 2; i++) horn(vx(-d, .55f + .6f * (float)i, .72f, -.1f), vx(-d, .65f, 1, -.35f), BACK, (1.05f - .25f * (float)i) * s, .35f, .07f, .24f, 3, i ? SK_TRIM : SK_LIGHT1); }
    }
}