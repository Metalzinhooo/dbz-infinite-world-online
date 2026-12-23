/* The swordsman of the forest's colours (skins.c includes it): his own trousers, boots and sword painted anew, and the
   picture of the pieces of wild.h. */
static const struct { uint64_t hash; uint32_t to; } k_krillin[] = {{0x54e31db717c96152ull, 0x1c4552}, {0x76b7d384f5dd7101ull, 0x2a5f6b}, {0xfc3b898ed44c2575ull, 0x9a7440}, {0, 0}},   /* his bands, trousers, boots */
  k_trunks[] = {             /* (his first costume; as he is, a Super Saiyan) */
    {0x1becf81cd3aa9790ull, 0x3a3f70}, {0xe91eb754735cd3c6ull, 0x8f97dc},       /* trousers (the light of the second takes far more) */
    {0xf8af0161905a2650ull, 0xa8683a}, {0x864803bca1e398ccull, 0xa8683a},       /* boots */
    {0xff2068e265daac26ull, 0x17706e}, {0x302339aae8f225ccull, 0x17706e},       /* the sword's sheath and strap */
    {0, 0}};
static uint32_t wild_cloth(int skin, uint64_t hash) {        /* what a picture of his own clothes becomes; 0: it stays */
    for (int i = 0; skin == SKIN_RANGER && k_trunks[i].hash; i++) if (k_trunks[i].hash == hash) return k_trunks[i].to;
    for (int i = 0; skin == SKIN_MONK && k_krillin[i].hash; i++) if (k_krillin[i].hash == hash) return k_krillin[i].to;
    return 0;
}
static void wild_texture(int skin, uint64_t hash, uint32_t *px, uint32_t w, uint32_t h) {
    const uint32_t to = wild_cloth(skin, hash);
    if (!to) return;
    /* as light as each texel was, next to the brightest that the cloth has much of */
    uint32_t many[256] = {0}, n = w * h, sum = 0;
    int lit = 255;
#define MOST(p) ((int)((p) & 255) > (int)((p) >> 8 & 255) ? ((int)((p) & 255) > (int)((p) >> 16 & 255) ? (int)((p) & 255) : (int)((p) >> 16 & 255)) : ((int)((p) >> 8 & 255) > (int)((p) >> 16 & 255) ? (int)((p) >> 8 & 255) : (int)((p) >> 16 & 255)))
    for (uint32_t i = 0; i < n; i++) many[MOST(px[i])]++;
    while (lit > 24 && (sum += many[lit]) < n / 12) lit--;
    for (uint32_t i = 0; i < n; i++) {
        float k = (float)MOST(px[i]) / (float)lit;
        k = k > 1.12f ? 1.12f : k;
        uint32_t o = px[i] & 0xFF000000u;
        for (int j = 0; j < 3; j++) { const float v = (float)(to >> (16 - 8 * j) & 255) * k; o |= (uint32_t)(v > 255 ? 255 : v) << (8 * j); }
        px[i] = o;
    }
#undef MOST
}
