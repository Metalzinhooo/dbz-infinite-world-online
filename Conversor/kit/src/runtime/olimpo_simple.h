/* Legends of Olympus, for the 27 who have no epic and no legendary one in it (simple_paint.h includes it). What each of them wears
   takes the colours of one of the myths, his skin and his hair staying his own (0); the four who wear nothing, a monster, a wind,
   a dragon and Chaos, take them on their bodies. The rare one has its drawing too, large on his back and small where it lies
   well, and the key pattern along his hems.
   A line: who; the common one, the rare one, each: skin, top, legs, boots, trim, hair, the hair of his other forms; the print; the eyes' light (0: as they are) */
typedef struct { uint32_t cloth[D_PARTS], other, print, eyes; } GreekDye_;
typedef struct { uint8_t who; GreekDye_ dye[2]; } GreekDye;
static const GreekDye k_greek[27] = {
    /* Heracles, the lion's gold on a man of bronze; Prometheus, burnt by the fire he stole */
    {0, {{{0, 0xe0a838, 0x641c24, 0x3a2418, 0xf0e2c0, 0}, 0, 0, 0}, {{0, 0x1c181c, 0x2c2226, 0x141114, 0xff7a1c, 0}, 0, 0xff8a24, 0}}},
    /* Hermes, fair and quick; Icarus, feathers and the sun that burnt him */
    {1, {{{0, 0xf4f0e4, 0x3a6ab0, 0xd8a038, 0xd8a038, 0}, 0, 0, 0}, {{0, 0xf8f4ea, 0xd85420, 0x7a3a20, 0xf0b030, 0}, 0, 0xf0b030, 0}}},
    /* Ganymede, the cupbearer; Phaethon, who drove the sun too low */
    {2, {{{0, 0xf0e0c0, 0xc84858, 0x8a5a34, 0x58a898, 0}, 0, 0, 0}, {{0, 0xf0a020, 0x24181c, 0x3c1c18, 0xffd860, 0}, 0, 0xffb828, 0}}},
    /* Theseus of Athens; a man off a vase, black glaze on red clay */
    {3, {{{0, 0xf4ecd8, 0x2c6aa0, 0x6a4426, 0xc83c30, 0}, 0, 0, 0}, {{0, 0x1c1614, 0x1c1614, 0x7a3014, 0xcc6630, 0}, 0, 0xdc7a40, 0}}},
    /* Achilles, gold and crimson; Achilles out of the Styx: all of him of its water but his heels */
    {4, {{{0, 0xb02028, 0xece0c8, 0xb07830, 0xe0b040, 0}, 0, 0, 0}, {{0, 0x10303c, 0x0c2430, 0xd8a838, 0x48e0d0, 0}, 0, 0x48d8cc, 0}}},
    /* Orion the hunter; Orion since he is stars */
    {5, {{{0, 0x4a5a94, 0xc8ccdc, 0x28305c, 0xf0c850, 0xe8ecf4}, 0, 0, 0}, {{0, 0x161238, 0x1e1a4c, 0x40349c, 0xb8a8ff, 0x5a48c0}, 0, 0xf4f6ff, 0}}},
    /* Eros; Anteros, his brother, who avenges love scorned */
    {6, {{{0, 0xf8f0ec, 0xf090a8, 0xd8a048, 0xe8b848, 0}, 0, 0, 0}, {{0, 0x2c1230, 0x54185a, 0x200e26, 0xff4c84, 0}, 0, 0xff4c84, 0}}},
    /* Apollo; the sun eclipsed */
    {7, {{{0, 0xf4ecd4, 0xd89020, 0xf4ecd4, 0xc85018, 0}, 0, 0, 0}, {{0, 0x18131f, 0x221b34, 0x100c16, 0xf0a828, 0}, 0, 0xf8b430, 0}}},
    /* Hephaestus, grey from the smoke; his forge at night */
    {8, {{{0, 0x50525c, 0x6a3c24, 0x28221e, 0xd87828, 0}, 0, 0, 0}, {{0, 0x8c1c10, 0x1e1716, 0x504a48, 0xff6a10, 0}, 0, 0xff8a20, 0}}},
    /* Narcissus, the flower's own colours; the one who looked back at him from the water */
    {10, {{{0, 0xf4e060, 0x4c9c58, 0x2c6038, 0xf8f8f0, 0}, 0, 0, 0}, {{0, 0x14405c, 0x0c2c48, 0x1c6478, 0xc0f4f0, 0}, 0, 0xf0fcff, 0}}},
    /* Odysseus, burnt by the sea; one of his drowned */
    {11, {{{0, 0xf0e8d4, 0x28587c, 0x6a4028, 0xb83828, 0}, 0, 0, 0}, {{0, 0x1c3438, 0x2c5458, 0x14242a, 0xa8d8d0, 0}, 0, 0xd0e8d0, 0}}},
    /* the peacock that had his eyes; Argus who never slept */
    {13, {{{0, 0x186c70, 0x3c2c80, 0xc89030, 0x40b870, 0}, 0, 0, 0}, {{0, 0x0c4048, 0x2c1e60, 0x0c2028, 0xe8c040, 0}, 0, 0x50e0a8, 0}}},
    /* Lycaon the king; the wolf that Zeus made of him */
    {14, {{{0, 0x6c2438, 0xc0b8b0, 0x3c2a26, 0xc89848, 0}, 0, 0, 0}, {{0, 0x701420, 0x24242e, 0x16161c, 0xc8c8d4, 0}, 0, 0xd8d8e4, 0}}},
    /* Artemis of the woods; Selene, the moon herself */
    {16, {{{0, 0x2c6448, 0x6a4a30, 0x8a6038, 0xe8dcc0, 0}, 0, 0, 0}, {{0, 0x1c2050, 0x12143a, 0xc8d0ec, 0x7c88d0, 0}, 0, 0xf4f4d8, 0}}},
    /* Cerberus' brown and bronze; the hound at the gate, by its fires */
    {19, {{{0, 0x3a2a2c, 0x241c1e, 0x3a2a2c, 0xc89848, 0}, 0, 0, 0}, {{0, 0x1c161a, 0x141014, 0x2c2026, 0xc8bca0, 0}, 0, 0xd0c4a4, 0}}},
    /* Proteus; what lives where no light comes */
    {21, {{{0, 0x1c4c70, 0x14344c, 0x28708c, 0xf0c088, 0}, 0, 0, 0}, {{0, 0x0c1430, 0x101c40, 0x0c1430, 0xff7848, 0}, 0, 0x40e0d8, 0}}},
    /* Dionysus; a satyr who drank with him */
    {22, {{{0, 0x742c6c, 0x3c7038, 0x58204c, 0xe0b850, 0}, 0, 0, 0}, {{0, 0xece4cc, 0x2c4424, 0x201c14, 0x6ca03c, 0}, 0, 0x782c80, 0}}},
    /* Daedalus; one of the statues he made walk, green with age */
    {27, {{{0, 0x8c5830, 0xc8b48c, 0x4c3020, 0xc89848, 0}, 0, 0, 0}, {{0, 0x2c2420, 0x54382a, 0x2c2420, 0xd89c48, 0}, 0, 0xe0a850, 0}}},
    /* the Hydra of the marsh; its venom */
    {28, {{{0x3c7cb0, 0x1c3c68, 0x224c88, 0x1c3c68, 0xf0d060, 0x1c3c68}, 0, 0, 0}, {{0x3a3046, 0x16111f, 0x221c30, 0x16111f, 0xa8f020, 0x16111f}, 0, 0xb0f428, 0xd0ff60}}},
    /* Hypnos; Night, his mother, and his poppies */
    {29, {{{0, 0x3c3478, 0x9084d0, 0x6c5cb0, 0xf0d078, 0}, 0, 0, 0}, {{0, 0x14143c, 0x242464, 0xc83048, 0xf0c860, 0}, 0, 0xf04058, 0}}},
    /* Charybdis; Scylla across the strait */
    {30, {{{0, 0x14506c, 0x1c7890, 0x14506c, 0xf0c068, 0}, 0, 0, 0}, {{0, 0x1c1038, 0x2c1c5c, 0x1c1038, 0x40e0c8, 0}, 0, 0x48e8d0, 0}}},
    /* Charon the ferryman; Thanatos */
    {32, {{{0, 0x1c4850, 0x16343c, 0x3c2c20, 0xc8a048, 0}, 0, 0, 0}, {{0, 0x141019, 0x1e172c, 0x0c0a10, 0x7c50c0, 0}, 0, 0xb890f0, 0}}},
    /* Boreas, snow and ice; Notus, who brings the storm */
    {33, {{{0xf0f8ff, 0x4890d0, 0x4890d0, 0xf0f8ff, 0x90d8f0, 0x2c5c98}, 0, 0, 0}, {{0x28305c, 0x7c94c8, 0x7c94c8, 0x28305c, 0xf0fcff, 0xf0d850}, 0, 0xe8f8ff, 0xfff080}}},
    /* Ladon round his tree; all that Midas touched */
    {36, {{{0x78a048, 0x2c4c28, 0x2c4c28, 0x2c4c28, 0xe8b830, 0xe8b830}, 0, 0, 0}, {{0xf0b428, 0x8c1c28, 0x8c1c28, 0x8c1c28, 0xfff0b0, 0xfff0b0}, 0, 0xfff4c0, 0xff5040}}},
    /* Pandora, made of clay; her jar's own picture, black on white ground */
    {38, {{{0, 0xc8603c, 0x8c3c28, 0xe8c890, 0xe8c890, 0}, 0, 0, 0}, {{0, 0x1c1816, 0xf0e6d0, 0x1c1816, 0xa83c28, 0}, 0, 0x2c2420, 0}}},
    /* Chaos; the void it was */
    {40, {{{0x5c3494, 0x281a48, 0x8c48b8, 0x281a48, 0xf0b040, 0xf0b040}, 0, 0, 0}, {{0x18202c, 0x24384c, 0x0e131c, 0x24384c, 0xff40a0, 0xff40a0}, 0, 0x38d8d0, 0xb0fff8}}},
    /* one of the blessed, in Elysium; a statue of him, marble and gold */
    {41, {{{0, 0xf0ead8, 0x4a3a90, 0x8a5c34, 0xe0b040, 0}, 0, 0, 0}, {{0, 0xf4f4f0, 0xc0c8d0, 0xa8b0b8, 0xe0b040, 0}, 0, 0xd8a830, 0}}}};
/* what the roster's table has not. less 1: that grey alone, not the white it shares a picture with */
static const struct { uint8_t who; DemonCloth c; } k_greek_more[] = {
    /* Super Saiyan 4: Vegeta's (7 and 8 become file 705), and small Goku's, who is the big one's (383) */
    {7, {0x21b3ef31ac64e716ull, 0x5d6284, 0, D_LEGS}}, {7, {0xf17f1ce508dd50feull, 0x5d6284, 0, D_LEGS}}, {7, {0xf17f1ce508dd50feull, 0xad92b3, 0, D_TRIM}}, {7, {0x3898ee494730c4edull, 0xad92b3, 0, D_TRIM}}, {7, {0xcf5ee9b5d0f71f47ull, 0xad92b3, 0, D_TRIM}},
    {7, {0x7b228d8a5c5b61c4ull, 0xad92b3, 0, D_BOOTS}}, {7, {0x7b228d8a5c5b61c4ull, 0xccbd00, 0, D_TRIM}}, {7, {0xfa86f5b5bd803b66ull, 0xccbd00, 0, D_TRIM}},
    {8, {0x21b3ef31ac64e716ull, 0x5d6284, 0, D_LEGS}}, {8, {0xf17f1ce508dd50feull, 0x5d6284, 0, D_LEGS}}, {8, {0xf17f1ce508dd50feull, 0xad92b3, 0, D_TRIM}}, {8, {0x3898ee494730c4edull, 0xad92b3, 0, D_TRIM}}, {8, {0xcf5ee9b5d0f71f47ull, 0xad92b3, 0, D_TRIM}},
    {8, {0x7b228d8a5c5b61c4ull, 0xad92b3, 0, D_BOOTS}}, {8, {0x7b228d8a5c5b61c4ull, 0xccbd00, 0, D_TRIM}}, {8, {0xfa86f5b5bd803b66ull, 0xccbd00, 0, D_BOOTS}},
    {1, {0x0b22ea942e928ff4ull, 0x565479, 0, D_TRIM}}, {1, {0x8ab8f9001ff70037ull, 0xccbd01, 0, D_LEGS}}, {1, {0xb77276e18bd336afull, 0x555379, 0, D_BOOTS}}, {1, {0xe30a7c64dcd8e9eeull, 0, 0, D_BOOTS}},
    {0, {0x51a4f163f9fc65ebull, 0xd07ab0, 0, D_HAIR}}, {0, {0xcd7ff9ca7885e31cull, 0, 0x010421, D_HAIR}}, {0, {0x82571b1a5e967ea7ull, 0, 0x010421, D_HAIR}}, {0, {0xa16498a3336de6eaull, 0x4a4a4a, 0, D_HAIR}},
    {0, {0x539f40caf00351d4ull, 0, 0x071327, D_SKIN}}, {0, {0xe411c9040a57360cull, 0, 0x071327, D_SKIN}}, {0, {0xee58b841fc463778ull, 0, 0x071327, D_SKIN}},
    {4, {0x2b180ed0081d7e40ull, 0x4a4a4a, 0, D_HAIR}}, {4, {0x487c969affa76397ull, 0x4a4a4a, 0, D_HAIR}}, {4, {0xa3aa04ea72fa6363ull, 0, 0x010421, D_HAIR}},
    {7, {0x7c3a8e5aca1f4b86ull, 0x4a4a4a, 0, D_HAIR}}, {7, {0x94170eefcb8d37b8ull, 0, 0x010421, D_HAIR}}, {7, {0xc72c2159362b841bull, 0, 0x010421, D_HAIR}},
    {28, {0xeb7e283e7f7a30caull, 0xe9edf1, 0, D_SKIN}}, {28, {0xc63ad2a860baa13bull, 0xe9edf1, 0, D_SKIN}},
    {16, {0xd8cc2fabc984e304ull, 0xd57996, 0, D_TRIM}}, {16, {0x9a86cf1bcf586378ull, 0xd47896, 0, D_TRIM}}, {16, {0x9a86cf1bcf586378ull, 0x4c4c4c, 1, D_LEGS}}, {16, {0x2f7852fa34067662ull, 0x4c4c4c, 1, D_LEGS}},
    {1, {0x771c35a12fd4f01aull, 0x4c4c4c, 1, D_BOOTS}}, {22, {0x3de5e99bea9df10dull, 0x4c4c4c, 1, D_LEGS}}, {22, {0x106c1b8397dbb16cull, 0x4c4c4c, 1, D_LEGS}}, {27, {0x539bb61eccc18857ull, 0x67471f, 0, D_LEGS}}};
/* The game takes a shade's colour away from what is drawn, and its shades for skin and hair are for his own: another skin
   under them turns to orange, another hair to black. Theirs are made again out of the new colour (`part`), or out of grey */
static const struct { uint64_t hash; int8_t part; float deep; } k_greek_shade[] = {
    {0x9915a8013e2ba682ull, D_SKIN, 1}, {0x8044d4cabb760196ull, D_SKIN, 1}, {0xdb73c9d5e16c7e94ull, D_SKIN, 1}, {0xe432f804228fede5ull, D_SKIN, 1.3f}, {0xf69d61474df9a8caull, D_SKIN, 1.2f},
    {TAN_SHADE, D_SKIN, 1.2f}, {0xcbf0b83c7497631cull, D_SKIN, 1}, {0x5d3f4d2736021d13ull, D_HAIR, .6f}, {0xb11eef326d2661d2ull, D_HAIR, .24f},
    {0xa6562de7315c3d05ull, -1, 1}, {0x86170dbb3c3eecd5ull, -1, .8f}, {0x1a686b85564aba21ull, -1, 1}, {0x7df4d1af8ffec2eeull, -1, .8f}};
static int greek_shade(uint64_t hash) { for (int i = 0; i < (int)(sizeof k_greek_shade / sizeof *k_greek_shade); i++) if (k_greek_shade[i].hash == hash) return i; return -1; }
static void greek_ramp(const GreekDye_ *d, int at, uint32_t *px, uint32_t n) {
    const int part = k_greek_shade[at].part;
    const uint32_t c = part < 0 ? (d->cloth[D_SKIN] ? 0xc8c0d0 : 0) : part == D_HAIR && k_greek_shade[at].hash == 0x5d3f4d2736021d13ull && d->other ? d->other : d->cloth[part];
    if (!c) return;
    int lit = 255;
    for (uint32_t i = 0; i < n; i++) { const uint8_t *p = (const uint8_t *)&px[i]; const int l = (p[0] + p[1] + p[2]) / 3; if (l < lit) lit = l; }
    for (uint32_t i = 0; i < n; i++) {
        uint8_t *p = (uint8_t *)&px[i];
        const float k = (float)((p[0] + p[1] + p[2]) / 3 - lit) / 255 * k_greek_shade[at].deep;
        static const float cool[3] = {1.12f, 1.04f, .84f};      /* (his shadows a little to the blue) */
        for (int j = 0; j < 3; j++) { const float v = (float)(c >> (16 - 8 * j) & 255) * k * (part == D_HAIR ? 1 : cool[j]); p[j] = (uint8_t)(v > 255 ? 255 : v); }
    }
}
static int greek_more(int who, uint64_t hash) { if (greek_shade(hash) >= 0) return 1; for (unsigned i = 0; i < sizeof k_greek_more / sizeof *k_greek_more; i++) if (k_greek_more[i].who == who && k_greek_more[i].c.hash == hash) return 1; return 0; }
static const GreekDye *greek_of(int who) { for (int i = 0; i < 27; i++) if (k_greek[i].who == who) return &k_greek[i]; return &k_greek[0]; }
/* the key pattern, a line that winds: 16 across, 14 high, v from its middle */
static int greek_key(float x, float v) {
    static const char *const k[7] = {"1111111.", "1.....1.", "1.111.1.", "1.1...1.", "1.11111.", "1.......", "11111111"};
    const int i = (int)(fr(x / 16) * 8) & 7, j = (int)floorf((v + 7) / 2);
    return j >= 0 && j < 7 && k[j][i] == '1';
}
static int greek_band(float x, float v) { const float a = ab(v); return a > 12 ? 0 : a > 10.4f ? 2 : a > 8.6f ? 3 : greek_key(x, v) ? 2 : 3; }
static int in_ell(float x, float y, float cx, float cy, float a, float b) { x = (x - cx) / a, y = (y - cy) / b; return x * x + y * y < 1; }
/* a fighter's own figure, u across and v down from its middle, 28 or so each way; inks as design_at's */
static int greek_figure(int who, float u, float v) {
    const float r = sqrtf(u * u + v * v), t = atan2f(v, u), au = ab(u), T = 6.2832f;
    switch (who) {
    case 0: {                                               /* a lion's head from ahead, its mane in locks */
        if (r > 27.5f) return 0;
        if (in_ell(au, v, 11, -11, 3.6f, 3.6f)) return 3;
        if (in_ell(u, v, 0, 1, 11.5f, 13)) {
            if (au > 2.6f && au < 7 && ab(v + 3 - (au - 5) * -.35f) < 1.5f) return 3;
            if (v > 3 && v < 7 && au < 3.6f - (v - 3) * .8f) return 3;
            if ((au < .8f && v > 6 && v < 10) || (ab(v - 10 + au * .45f) < .8f && au < 5.5f)) return 3;
            return ab(au - 7.6f) < .6f && v > 4 ? 3 : 1;
        }
        { const float s = fr(t * 14 / T + .3f * sinf(r * .3f)); return r > 22 + 5 * sinf(s * 3.1416f) ? 0 : s < .14f ? 3 : r < 18 ? 2 : 1; }
    }
    case 1: {                                               /* the staff with its serpents, a pair of wings */
        for (int i = 0; i < 4; i++) { const float ex = 27 - 4.5f * (float)i, ey = -19 + 7.5f * (float)i, d = seg_(au, v, 2, -9 + 2.5f * (float)i, ex, ey), k = 3.3f * (1 - .55f * (au / 27)); if (d < k) return d > k - 1.1f ? 3 : 1; }
        if (in_ell(u, v, 0, -18, 3.6f, 3.6f)) return 2;
        if (v > -8 && v < 24) { const float w = 6.5f * (1 - (v + 8) / 40) * sinf((v + 8) * .30f); if (ab(u - w) < 1.5f || ab(u + w) < 1.5f) return 1; }
        return au < 1.3f && v > -17 && v < 27 ? 2 : 0;
    }
    case 2: {                                               /* a feather that falls, the sun over it */
        const float p = (u * .64f - v * .77f) / 26, q = (u * .77f + v * .64f) + 3 * p * p, w = 8.5f * sqrtf(fmaxf(0, 1 - p * p)) * (1 - .25f * p);
        if (ab(p) < 1 && ab(q) < w) return ab(q) < .9f ? 2 : fr((p * 26 - ab(q) * 1.1f) / 7) < .16f ? 3 : 1;
        if (ab(q) < 1 && p < 0 && p > -1.2f) return 2;
        { const float x = u + 17, y = v + 16, d = sqrtf(x * x + y * y); return d < 5.5f ? 2 : d < 10 && fr(atan2f(y, x) * 8 / T) < .38f ? 2 : 0; }
    }
    case 3: {                                               /* the labyrinth, a way in from below */
        const float m = fmaxf(au, ab(v)); const int k = (int)(m / 4);
        if (m > 28) return 0; if (m < 3.4f) return 2;
        if (!(k & 1) && k) return (k / 2 & 1 ? v > 0 : v < 0) && au < 2.6f ? 0 : 1;
        return (k == 3 && u > 0 && ab(v) < 1.2f) || (k == 5 && u < 0 && ab(v) < 1.2f) ? 1 : 0;
    }
    case 4: {                                               /* a round shield: a turning star, a key about it */
        if (r > 28) return 0; if (r > 25.6f) return 2; if (r > 24) return 3;
        if (r > 17) return greek_key(t * 128 / T, (r - 20.5f) * 2) ? 1 : 3;
        if (r > 15.6f) return 2;
        return r < 3.6f ? 2 : r < 5 ? 3 : fr(t * 8 / T + r * .035f) < .5f ? 1 : 3;
    }
    case 5: {                                               /* the hunter in the sky: his shoulders, his belt, his feet */
        static const float s[9][3] = {{-12, -17, 5.5f}, {11, -18, 4}, {-5, 2, 3.4f}, {0, 0, 3.6f}, {5, -2, 3.4f}, {-10, 21, 4}, {13, 19, 5.5f}, {0, -25, 2.6f}, {24, -9, 2.6f}};
        static const uint8_t l[9][2] = {{0, 2}, {1, 4}, {2, 3}, {3, 4}, {2, 5}, {4, 6}, {0, 7}, {7, 1}, {1, 8}};
        for (int i = 0; i < 9; i++) { const float x = ab(u - s[i][0]), y = ab(v - s[i][1]), z = s[i][2]; if (x + y < z * .62f || (x < z * 1.5f && y < .8f * (1 - x / z / 1.5f)) || (y < z * 1.5f && x < .8f * (1 - y / z / 1.5f))) return i > 1 && i < 5 ? 2 : 1; }
        for (int i = 0; i < 9; i++) if (seg_(u, v, s[l[i][0]][0], s[l[i][0]][1], s[l[i][1]][0], s[l[i][1]][1]) < .7f) return 4;
        return 0;
    }
    case 6: {                                               /* a heart, his arrow through it */
        const float x = u / 13, y = -(v - 1) / 13, h = x * x + y * y - 1, a = (u - v) * .707f, b = (u + v) * .707f;
        if (h * h * h - x * x * y * y * y < 0) return ab(b) < 1.2f && ab(a) > 9 ? 2 : in_ell(u, v, -5.5f, -5, 2.6f, 3.4f) ? 4 : 1;
        if (ab(a) < 25 && ab(b) < 1.3f) return 2;
        if (a > 19 && a < 28 && ab(b) < (28 - a) * .55f) return 2;
        return a < -17 && a > -27 && ab(b) < 5 && fr((a + ab(b)) / 3.6f) < .55f ? 2 : 0;
    }
    case 7: {                                               /* the sun, straight rays and waves by turns */
        if (r < 11) return r < 8.6f ? 1 : 3;
        const float s = (fr(t * 8 / T) - .5f) * T / 8 * r, w = (28 - r) / 17, z = (fr(t * 8 / T + .5f) - .5f) * T / 8 * r - 1.7f * sinf((r - 11) * .5f);
        return r > 28 ? 0 : ab(s) < 4.4f * w ? 1 : r < 25 && ab(z) < 2.6f * w ? 2 : 0;
    }
    case 8: {                                               /* a smith's hammer, what flies off the iron */
        const float a = (u + v) * .707f, b = (u - v) * .707f;
        if (b > 4 && b < 15 && ab(a) < 13) return ab(a) > 10.6f ? 2 : b < 5.6f || b > 13.4f ? 3 : 1;
        if (ab(a) < 2.3f && b < 4 && b > -25) return b < -20 ? 2 : fr(b / 5) < .24f ? 3 : 4;
        for (int i = 0; i < 7; i++) { const float g = T * (float)i / 7 + .5f, d = 24 - 5 * (float)(i & 1); if (ab(u - d * cosf(g)) + ab(v - d * sinf(g)) < 2.9f) return 2; }
        return 0;
    }
    case 10: {                                              /* the flower he became */
        if (r < 7.5f) return r < 3 ? 3 : fr(t * 10 / T) < .2f ? 3 : 2;
        const float s = (fr(t * 6 / T) - .5f) * 2, w = 25 - 13 * powf(ab(s), 1.8f);
        return r < w ? r > w - 1.5f ? 3 : ab(s) < .07f && r < 20 ? 4 : 1 : 0;
    }
    case 11: {                                              /* a black ship, one square sail, the waves */
        if (v > 5 && v < 13 && au < 23 - (v - 5) * 1.1f) return ab(v - 8.5f) < .9f ? 2 : 1;
        if (u > 17 && u < 27 && ab(v - 5 + (u - 17) * 1.4f) < 2.2f) return 1;
        if (u < -17 && u > -27 && ab(v - 5 - (u + 17) * 1.1f) < 2.2f) return 1;
        if (v > -20 && v < -1 && au < 13 - 1.6f * sinf((v + 20) * .165f)) return fr((u + 13) / 8.7f) < .42f ? 2 : 1;
        if (au < 1 && v > -26 && v < 6) return 1;
        { const float w = 18 + 2.4f * sinf(u * .59f); return ab(v - w) < 1.4f || ab(v - w - 5) < 1.1f ? 1 : v > 12 && v < 18 && fr((u + (v - 12)) / 6) < .2f && au < 17 ? 1 : 0; }
    }
    case 13: {                                              /* an eye as on their ships, open, lashes about it */
        const float lid = 13 * (1 - u * u / 729);
        if (au < 27 && ab(v) < lid) return lid - ab(v) < 1.9f ? 3 : r < 3.6f ? 3 : r < 9.4f ? r > 8 ? 3 : 2 : 4;
        if (au < 25 && ab(v) < lid + 9 && ab(v) > lid + 1.6f) return fr((u * (1 - .012f * (ab(v) - lid))) / 7 + .5f) < .34f ? 1 : 0;
        return 0;
    }
    case 14: {                                              /* four claws tore it */
        for (int i = 0; i < 4; i++) { const float p = (v + 1 + 2 * (float)(i & 1)) / (25 - 3 * (float)(i & 1)), q = u - (-16.5f + 11 * (float)i) + 7 * p + 3 * p * p; if (ab(p) < 1) { const float w = 3.7f * (1 - p * p) * (1 + .2f * sinf(p * 9 + (float)i)); if (ab(q) < w) return ab(q) > w - 1 ? 2 : 1; } }
        return 0;
    }
    case 16: {                                              /* the horned moon, her arrow drawn across */
        const float d = sqrtf((u - 8) * (u - 8) + (v + 2) * (v + 2)), b = v * .966f + u * .259f, a = u * .966f - v * .259f;
        if (ab(b) < 1.2f && ab(a) < 26) return 2; if (a > 20 && a < 28 && ab(b) < (28 - a) * .6f) return 2; if (a < -19 && a > -27 && ab(b) < 4.4f && fr((a + ab(b)) / 3.4f) < .55f) return 2;
        if (r < 21 && d > 17) return d < 18.4f || r > 19.7f ? 4 : 1;
        return ab(u - 11) + ab(v + 14) < 3.4f || ab(u - 13) + ab(v - 13) < 2.6f ? 1 : 0;
    }
    case 19: {                                              /* a chain, a link on its side after one on its edge */
        const float e = sqrtf(u * u / 196 + v * v / 81);
        for (int i = -1; i < 2; i += 2) { const float x = u - 32 * (float)i; if (ab(x) < 22 && ab(v) < 3 && !(e > .8f && e < 1.24f && v > 0)) return ab(v) > 1.7f || ab(x) > 20.6f ? 3 : 2; }
        if (e > .72f && e < 1.28f) return e < .84f || e > 1.17f ? 3 : 1;
        return ab(v) > 19 && ab(v) < 28 && au < (28 - ab(v)) * .62f ? 1 : 0;      /* (fangs) */
    }
    case 21: {                                              /* an arm of the sea wound up, its cups along it */
        if (r > 28 || r < 1.5f) return r < 1.5f;
        const float s = fr(r / 10.5f - t / T), n = r + 10.5f * t / T;
        if (s > .72f) return 0; if (s < .09f || s > .63f) return 3;
        return s < .34f && fr(n * .33f + t * 1.3f) < .55f ? 2 : 1;
    }
    case 22: {                                              /* grapes, two leaves of the vine */
        for (int j = 0; j < 4; j++) for (int i = 0; i <= 3 - j; i++) { const float x = u - ((float)i - (float)(3 - j) / 2) * 8.6f, y = v - (-3 + 7.4f * (float)j), d = sqrtf(x * x + y * y); if (d < 4.7f) return d > 3.7f ? 3 : x < -.6f && y < -.6f && d < 2.9f ? 4 : 1; }
        { const float x = au - 10, y = v + 15, d = sqrtf(x * x + y * y), g = atan2f(y, x), w = 9 + 3 * cosf(5 * g); if (d < w) return ab(y + x * .25f) < .8f || d > w - 1.2f ? 3 : 2; }
        return au < 1.2f && v < -5 && v > -26 ? 2 : 0;
    }
    case 27: {                                              /* a wheel with teeth, a small one that it turns */
        const float x = u - 21, y = v - 19, d = sqrtf(x * x + y * y);
        if (d < 9 + 2 * (float)(fr(atan2f(y, x) * 9 / T) < .5f)) return d < 2.4f ? 0 : d < 4 ? 3 : 2;
        const float q = r + 3; const int tooth = fr(t * 14 / T) < .5f;
        if (q > 25 + (tooth ? 3.4f : 0)) return 0; if (q > 19) return q > 20.4f ? 1 : 3;
        if (q < 8) return q < 5 ? 0 : 2;
        return ab(fr(t * 5 / T) - .5f) * T / 5 * r < 2.2f ? 1 : 0;
    }
    case 28: {                                              /* two of its heads look at each other: a slit eye in a ring of scales */
        if (in_ell(u, v, 0, 0, 13, 8.5f)) return au < 1.7f && ab(v) < 6.6f ? 3 : in_ell(u, v, 0, 0, 10.8f, 6.8f) ? 2 : 3;
        const float e = sqrtf(u * u / 169 + v * v / 90); if (e > 2.15f) return 0;
        const int ring = e > 1.58f; const float s = fr(t * 12 / T + (ring ? .5f : 0)), h = (e - (ring ? 1.58f : 1.02f)) / .56f, tip = 1 - 3.2f * (s - .5f) * (s - .5f);
        return h > tip ? 3 : h > tip - .22f ? 4 : 1;
    }
    case 29: {                                              /* a poppy, and its pod asleep beside it */
        const float x = u - 18, y = v - 17;
        if (in_ell(x, y, 0, 0, 5.4f, 6.4f)) return ab(fr(x / 3.4f) - .5f) < .14f ? 3 : 2; if (y > -9 && y < -5.6f && ab(x) < 5) return 2; if (ab(x) < 1 && y > 5 && y < 12) return 2;
        const float a = u + 4, b = v + 4, d = sqrtf(a * a + b * b), g = atan2f(b, a), w = 20 + 2.6f * ab(cosf(2 * g)) + .8f * sinf(g * 17);
        if (d > w) return 0; if (d < 4) return 2; if (d < 8.4f) return fr(g * 14 / T) < .5f || d < 5 ? 3 : 2;
        return d > w - 1.3f || ab(fr(g * 4 / T) - .5f) < .025f ? 3 : 1;
    }
    case 30: {                                              /* the water that goes round and down */
        if (r > 28) return 0; if (r < 3.4f) return 3;
        const float s = fr(t * 3 / T + 5.6f / sqrtf(r + 3)); return s < .34f ? 1 : s < .44f ? 4 : s < .62f ? 3 : s < .70f && r > 9 ? 2 : 0;
    }
    case 32: {                                              /* a soul that goes: a butterfly, an eye on each wing */
        if (au < 1.5f && v > -12 && v < 13) return 2; if (v < -10 && v > -22 && ab(au - 1 - (-10 - v) * .55f) < .8f) return 2;
        const float x = au * .92f - v * -.30f, y = v * .92f + au * .34f;
        if (in_ell(x, y, 11.5f, -7, 13.5f, 10.5f)) return !in_ell(x, y, 11.5f, -7, 11.8f, 8.8f) ? 3 : in_ell(x, y, 14, -8, 4.2f, 4) ? in_ell(x, y, 14, -8, 2, 1.9f) ? 3 : 2 : ab(fr(atan2f(y, x) * 3) - .5f) < .07f ? 3 : 1;
        if (in_ell(au, v, 9, 13, 8.6f, 9.6f)) return !in_ell(au, v, 9, 13, 7, 8) ? 3 : in_ell(au, v, 10, 14, 2.8f, 2.8f) ? 2 : 1;
        return 0;
    }
    case 33: {                                              /* the wind: three breaths that curl, ice in them */
        for (int i = 0; i < 3; i++) {
            const float y = -11 + 13 * (float)i, cx = i == 1 ? 13 : 7, R = i == 1 ? 7 : 5.6f, dy = v - (y - R), d = sqrtf((u - cx) * (u - cx) + dy * dy), w = 1.9f;
            if (u < cx && u > -26 + 6 * (float)(i & 1) && ab(v - y) < w * (.35f + .65f * (u + 26) / 40)) return i == 1 ? 2 : 1;
            if (ab(d - R) < w * .92f && !(u < cx - 1 && v > y - R + 1)) return i == 1 ? 2 : 1;
        }
        for (int i = 0; i < 2; i++) { const float x = ab(u - (i ? -17 : 23)), y = ab(v - (i ? -21 : 22)); if (x + y < 4.6f && fminf(x, y) < 1) return 1; }
        return 0;
    }
    case 36: {                                              /* a golden apple, its leaves */
        if (in_ell(au, v, 6, 5, 12, 14.5f) && !(au < 3 && v < -8 + au)) return !in_ell(au, v, 6, 5, 10.6f, 13) && au > 2 ? 3 : in_ell(u, v, -9, -1, 3, 5) ? 4 : au < 4 && ab(v + 6 - au * .4f) < .9f ? 3 : 1;
        if (ab(u - (-8 - v) * .22f) < 1.4f && v < -5 && v > -20) return 2;
        { const float s = u > 0 ? 1.f : -1.f, p = (u * s * .87f - (v + 15) * .5f - 12) / 11, q = ((v + 15) * .87f + u * s * .5f) / 11; if (ab(p) < 1 && ab(q) < .46f * (1 - p * p)) return ab(q) < .07f ? 3 : 2; }
        return 0;
    }
    case 38: {                                              /* her jar, a band of the key on it, what flew out */
        static const float w[8][2] = {{-15, 8}, {-12.5f, 5.4f}, {-8, 5}, {-3, 13}, {4, 14.6f}, {13, 9.5f}, {20, 4.6f}, {24, 8}};
        for (int i = 0; i < 7; i++) if (v >= w[i][0] && v < w[i + 1][0]) { const float q = (v - w[i][0]) / (w[i + 1][0] - w[i][0]), h = w[i][1] + (w[i + 1][1] - w[i][1]) * q * q * (3 - 2 * q); if (au < h) return v > -1 && v < 7 ? fr(u / 6) < .5f ? (v < 3 ? 2 : 1) : (v < 3 ? 1 : 2) : ab(v + 2.5f) < .9f || ab(v - 8.5f) < .9f || v < -13 ? 2 : 1; }
        { const float d = sqrtf((au - 9.5f) * (au - 9.5f) + (v + 6) * (v + 6)); if (ab(d - 6) < 1.4f && au > 7) return 1; }
        { const float x = u - 4 * sinf(v * .55f); return v < -16 && v > -28 && ab(x) < 1.7f * (28 + v) / 12 + .3f ? 2 : 0; }
    }
    case 41: {                                              /* the victor's wreath, a star in it */
        const float s = 1 - r / 9 * (.62f + .38f * ab(cosf(t * 2.5f + .785f * 0 + 3.927f))); if (r < 9 && s > .28f) return 2;
        const float up = ab(ab(t + 1.5708f) > 3.1416f ? T - ab(t + 1.5708f) : ab(t + 1.5708f));
        if (up < .32f) return 0;
        if (ab(r - 19) < .9f) return 2;
        const float n = up * 4.2f, f = fr(n) - .5f, out = r > 19 ? 1.f : -1.f, h = (r - 19) * out / 8.2f, lean = f * 1.0f + h * .55f - .22f;
        return h > 0 && h < 1 && ab(lean) < .40f * sinf(3.1416f * powf(h, .7f)) ? ab(lean) < .05f ? 3 : 1 : 0;
    }
    }
    return 0;
}
#include "olimpo_net.h"
enum { GREEK_BACK, GREEK_CHEST, GREEK_THIGH, GREEK_CUFF, GREEK_ARM, GREEK_BOOT };
/* Chaos has no figure: all of it runs */
static int chaos_ink(float x, float y) {
    const float g = 6.2832f / 128, a = x + 9 * sinf(2 * g * y + 1) + 5 * sinf(5 * g * y), b = y + 9 * sinf(2 * g * x) + 5 * sinf(3 * g * (x + y)), q = fr((sinf(g * a) * 20 + sinf(g * b) * 20 + 6 * cloud(x, y, 6)) / 11);
    return q < .30f ? 1 : q < .40f ? 3 : q > .58f && q < .70f ? 2 : q > .86f ? 4 : 0;
}
/* what is drawn on a net at a, b (0 to 1 each) */
static int greek_drawn(int who, const GreekNet *g, float a, float b) {
    const int kind = g->kind & 15;
    if (kind >= GREEK_CUFF) return greek_band(a * (float)g->rep * 16, (b * 2 - 1) * 12.4f);
    return greek_figure(who, (a * 2 - 1) * 30, (b * 2 - 1) * 30);
}
/* the drawings of his that lie in this picture: how much of each ink every texel of it gets (4 a texel, 0 to 1) */
static float *greek_inks(int who, uint64_t hash, uint32_t w, uint32_t h) {
    float *ink = calloc((size_t)w * h * 4, sizeof *ink);
    if (!ink) return NULL;
    enum { K = 3 };                                          /* (each texel looked at in nine places) */
    if (who == 40) {
        for (uint32_t i = 0; i < w * h; i++) for (int s = 0; s < K * K; s++) { const int k = chaos_ink(((float)(i % w) + ((float)(s % K) + .5f) / K) * 128 / (float)w, ((float)(i / w) + ((float)(s / K) + .5f) / K) * 128 / (float)h); if (k) ink[4 * i + (uint32_t)k - 1] += 1.f / (K * K); }
        return ink;
    }
    uint8_t *had = calloc((size_t)w * h * K * K, 1);         /* (a net's cells meet, and both his legs may have one picture) */
    for (uint32_t q = 0; had && q < sizeof k_greek_net / sizeof *k_greek_net; q++) {
        const GreekNet *g = &k_greek_net[q];
        if (g->hash != hash || g->who != who) continue;
        for (int c = 0; c < g->cols * g->rows; c++) {
            const int i = c % g->cols, j = c / g->cols;
            const int16_t *p[4]; float x[4], y[4]; int ok = 1;
            for (int k = 0; k < 4; k++) { p[k] = &k_greek_at[g->first + 2 * (uint32_t)((j + (k >> 1)) * (g->cols + 1) + i + (k & 1))]; ok &= p[k][0] != -32768; x[k] = (float)p[k][0] / 4096 * (float)w * K, y[k] = (float)p[k][1] / 4096 * (float)h * K; }
            for (int k = 1; ok && k < 4; k++) ok = ab(x[k] - x[0]) < .22f * (float)w * K && ab(y[k] - y[0]) < .22f * (float)h * K;      /* (over a seam) */
            for (int t = 0; ok && t < 2; t++) {
                const int A = t ? 3 : 0, B = t ? 2 : 1, C = t ? 1 : 2;
                const float d = (x[B] - x[A]) * (y[C] - y[A]) - (x[C] - x[A]) * (y[B] - y[A]);
                if (ab(d) < 1e-4f) continue;
                const int x0 = (int)floorf(fminf(x[A], fminf(x[B], x[C])) - .6f), x1 = (int)ceilf(fmaxf(x[A], fmaxf(x[B], x[C])) + .6f), y0 = (int)floorf(fminf(y[A], fminf(y[B], y[C])) - .6f), y1 = (int)ceilf(fmaxf(y[A], fmaxf(y[B], y[C])) + .6f);
                for (int Y = y0; Y <= y1; Y++) for (int X = x0; X <= x1; X++) {
                    const float ex = (float)X + .5f - x[A], ey = (float)Y + .5f - y[A], s = (ex * (y[C] - y[A]) - ey * (x[C] - x[A])) / d, r = (ey * (x[B] - x[A]) - ex * (y[B] - y[A])) / d;
                    if (s < -.02f || r < -.02f || s + r > 1.02f) continue;
                    const int W = (int)w * K, H = (int)h * K, sx = ((X % W) + W) % W, sy = ((Y % H) + H) % H;
                    if (had[sy * W + sx]) continue;
                    const float a = ((float)i + (t ? 1 - s : s)) / (float)g->cols, b = ((float)j + (t ? 1 - r : r)) / (float)g->rows;
                    const int k = greek_drawn(who, g, a, b);
                    had[sy * W + sx] = 1;
                    if (k) ink[4 * ((uint32_t)(sy / K) * w + (uint32_t)(sx / K)) + (uint32_t)k - 1] += 1.f / (K * K);
                }
            }
        }
    }
    free(had);
    return ink;
}
/* the inks on a dyed texel; to: the cloth's dye, l how lit it is there */
static void greek_put(uint8_t *p, const float *ink, uint32_t print, uint32_t trim, float l) {
    float o[3];
    for (int j = 0; j < 3; j++) {
        const float v = (float)p[j]; const int s = 16 - 8 * j;
        o[j] = v * (1 - ink[0] - ink[1] - ink[2] - ink[3]) + ink[0] * (float)(print >> s & 255) * l + ink[1] * (float)(trim >> s & 255) * l + ink[2] * v * .58f + ink[3] * (v * .55f + 255 * .45f * l);
        p[j] = (uint8_t)(o[j] < 0 ? 0 : o[j] > 255 ? 255 : o[j]);
    }
}
static uint32_t more_(uint32_t c, uint32_t less) { uint32_t o = 0; for (int j = 0; j < 24; j += 8) { const uint32_t v = (c >> j & 255) + (less >> j & 255); o |= (v > 255 ? 255 : v) << j; } return o; }
/* bare skin or hair in the table of cloths */
static int greek_bare(int who, uint64_t hash, uint32_t from) {
    static const struct { uint8_t who; uint64_t hash; uint32_t from; } k[] = {
        {1, 0x771c35a12fd4f01aull, 0},                                                       /* (his boots, and his chest with them) */
        {16, 0x9a86cf1bcf586378ull, 0xffffff}, {22, 0x106c1b8397dbb16cull, 0}, {22, 0x3de5e99bea9df10dull, 0}, {27, 0x7f7d6945a6f6d7e9ull, 0xffffff}};
    for (unsigned i = 0; i < sizeof k / sizeof *k; i++) if (k[i].who == who && k[i].hash == hash && k[i].from == from) return 1;
    return 0;
}
/* whose colour of his a cloth takes: some clothes are told of as skin there, and some bodies are of two */
static int greek_part(int who, const DemonCloth *c) {
    if (greek_bare(who, c->hash, c->from)) return D_SKIN;
    static const struct { uint8_t who, part; uint32_t from; uint64_t hash; } cloth[] = {      /* (cloths the table calls skin) */
        {3, D_BOOTS, 0x844d1b, 0}, {3, D_LEGS, 0x79587d, 0xf59861704df9b552ull}, {3, D_TOP, 0x79587d, 0x3275bc3c34615aeeull}, {5, D_LEGS, 0x4b5d63, 0}, {19, D_TRIM, 0x744c24, 0}, {41, D_BOOTS, 0x391203, 0}};
    for (unsigned i = 0; i < sizeof cloth / sizeof *cloth; i++) if (cloth[i].who == who && cloth[i].from == c->from && (!cloth[i].hash || cloth[i].hash == c->hash)) return cloth[i].part;
    if (who == 29 && c->hash == 0x82ef29828d750b15ull) return D_LEGS;      /* (his trousers' front) */
    if (c->part != D_SKIN) return c->part;
    if (who == 33 || who == 36) { const int r = (int)(c->from >> 16), b = (int)(c->from & 255), l = lum(r, (int)(c->from >> 8 & 255), b) / 8; return !c->from || l > 165 ? D_SKIN : D_LEGS; }
    const int d = dye_of(who, c);
    return d < 0 ? D_SKIN : d;
}
static void greek_texture(int who, int rich, uint64_t hash, uint32_t *px, uint32_t w, uint32_t h) {
    const GreekDye_ *d = &greek_of(who)->dye[rich ? 1 : 0];
    const uint32_t n = w * h;
    if (greek_shade(hash) >= 0) { greek_ramp(d, greek_shade(hash), px, n); return; }
    uint8_t *a = malloc(n), *was = malloc(n), *own = calloc(n, 1);
    float *inks = rich ? greek_inks(who, hash, w, h) : NULL;
    if (!a || !was || !own) { free(a), free(was), free(own), free(inks); return; }
    uint32_t none = 0, all = 0;
    for (uint32_t i = 0; i < n; i++) { const uint8_t *p = (const uint8_t *)&px[i]; was[i] = (uint8_t)((p[0] + p[1] + p[2]) / 3), a[i] = p[3], none += !p[3], all += p[3] > 200, px[i] &= 0xFFFFFF; }
    const int face = w >= 128 && none > n / 3 && all > 50 && all < n / 6;      /* (its alpha says what no shade falls on: his eyes) */
    for (int q = k_demon_first[who], more = 0, last = (int)(sizeof k_greek_more / sizeof *k_greek_more); q < k_demon_first[who + 1] || more < last;) {
        const DemonCloth *c = q < k_demon_first[who + 1] ? &k_demon_cloth[q++] : k_greek_more[more++].who == who ? &k_greek_more[more - 1].c : NULL;
        if (!c || c->hash != hash) continue;
        const uint32_t less = c->less == 0x182714 || (!d->cloth[D_SKIN] && c->less != 0x010421) ? c->less : 0;      /* (the others are of the shades made again) */
        const int part = c->less == 0x010421 ? D_HAIR : greek_part(who, c), nude = who == 28 || who == 33 || who == 36 || who == 40;
        if (!d->cloth[part]) continue;                       /* (his own) */
        const uint32_t dye = part == D_HAIR && c->less == 0x010421 && d->other ? d->other : d->cloth[part], to = more_(dye, less), deep = part == D_HAIR ? mix(dye, 0x100c14, .62f) : 0;
        const int only = c->less == 1;
        if (only) for (uint32_t k = 0; k < n; k++) { uint8_t *p = (uint8_t *)&px[k]; if (!p[3] && was[k] > 130) p[3] = 9; }
        if (c->from) recolour(px, n, c->from, to, 1, 1);
        if (only) for (uint32_t k = 0; k < n; k++) { uint8_t *p = (uint8_t *)&px[k]; if (p[3] == 9) p[3] = 0; }
        for (uint32_t k = 0; k < n; k++) {
            uint8_t *p = (uint8_t *)&px[k];
            if (!c->from && !p[3]) {
                if (face && a[k] > 100) {                    /* (the white of his eyes) */
                    if (d->eyes && was[k] > 200) for (int j = 0; j < 3; j++) p[j] = (uint8_t)(d->eyes >> (16 - 8 * j) & 255);
                    p[3] = 2;
                    continue;
                }
                for (int j = 0; j < 3; j++) p[j] = (uint8_t)(p[j] * (to >> (16 - 8 * j) & 255) / 255);
                p[3] = 1;
            }
            if (deep && was[k] < 40 && p[3] < 2) { const float t = 1 - (float)was[k] / 40; for (int j = 0; j < 3; j++) p[j] = (uint8_t)((float)p[j] * (1 - t) + (float)(deep >> (16 - 8 * j) & 255) * t); p[3] = 1; }
            if (p[3] != 1) continue;
            p[3] = 2;
            if (!inks || part == D_HAIR || (part == D_SKIN && !nude) || (!c->from && was[k] < 96)) continue;
            const int full = lum((int)(to >> 16 & 255), (int)(to >> 8 & 255), (int)(to & 255));
            greek_put(p, &inks[4 * k], more_(d->print, less), more_(d->cloth[D_TRIM], less), full ? fminf((float)lum(p[0], p[1], p[2]) / (float)full, 1.1f) : 1);
        }
    }
    for (uint32_t i = 0; i < n; i++) px[i] = (px[i] & 0xFFFFFF) | (uint32_t)a[i] << 24;
    free(a), free(was), free(own), free(inks);
}
