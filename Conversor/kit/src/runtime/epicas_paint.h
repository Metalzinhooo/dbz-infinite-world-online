/* The colours of Olympus' eleven epics (demons_paint.h includes it): MAIN, TRIM, DARK, METAL, LIGHT1, LIGHT2, ACCENT, SILVER
   (his skin), GLASS, GLOW, each what epicas.h says of it. skin: what his own takes, face and hands (0: as the game has it) */
static const struct { uint8_t who; uint32_t skin, c[SK_SOLIDS]; } k_epic[] = {
    {26, 0x447e58, {0x1f3a2a, 0xb48c3c, 0x14201a, 0x3b5738, 0xffc83a, 0xa3ad7e, 0x2a4430, 0x487a56, 0x4c6e4c, 0x8c2622}},
    {25, 0, {0xece6d8, 0xc68f3e, 0x2a2026, 0xc4ccd6, 0x74d0f4, 0xfaf6ec, 0x2a56a0,  0xe2c392, 0x7a4c28, 0x6fa552}},
    {24, 0, {0x1e2f6e, 0xdcae4e,  0x161a30, 0x98938c, 0xffeaa0, 0xf2ede0, 0x8c3a2a, 0xe2c392, 0xe8702a, 0xbfe0ff}},
    {39, 0xc88a48, {0xb27432, 0xe0ac54, 0x36221a, 0x529080, 0xffc23a, 0xffe9a8, 0x82481f, 0xc88a48, 0x5e3a1c, 0xff8a1e}},
    {23, 0, {0x201a30, 0x98a2b8, 0x0e0b16, 0x3e3e58, 0x46e6c8, 0xe2e6ea, 0x4c2478, 0xddbcec, 0x6a5a90, 0xa8ffe4}},
    {12, 0, {0x12647c, 0xff7e5c, 0x0c2e3c, 0xe6cd8e, 0x7af0e0, 0xfff3dc, 0x1c93a4, 0x7fae3c, 0x2a7a6a, 0xffd06a}},
    {9, 0, {0xb8842f, 0xecc566, 0x2c1a14, 0xccd2da, 0xffe08a, 0xf2ead6, 0xa81e20, 0xe2c392, 0x65371c, 0xfff0b0}},
    {17, 0, {0xf2ecdc, 0xe4b642, 0x22304a, 0xd4dce6, 0x74d2ff, 0xfffbe8, 0x2c54a4, 0xe2c392, 0x8e6c48, 0xffc83c}},
    {18, 0, {0x5a9640, 0xdcb870, 0x16131a, 0x93643a, 0xff9cbc, 0xfff2d8, 0x744a2a, 0xfcdcc4, 0x9c6a42, 0xffe070}},
    {31, 0x8a7ec0, {0x35305c, 0xff7a1e, 0x15111f, 0x566e44, 0xff5a14, 0xffd060, 0x7e2018, 0x8a7e9a, 0x453f70, 0xffa030}},
    {37, 0, {0xe6dcc0, 0xa8853e, 0x261c16, 0x75756a, 0x9aff5a, 0xfff8e0, 0x82301e, 0xd2e24a, 0x64432a, 0xff5a3c}},
    {35, 0xeccca4, {0xeee8da, 0xdca638, 0x1a2144, 0xbecae0, 0x6cdcff, 0xf8faff, 0x2c4a9c, 0xe7c494, 0x8c9cc2, 0xc8f6ff}}};
static const uint32_t k_storm[SK_SOLIDS] = {0xd6d8e2, 0xc08c2c, 0x141a38, 0xb0bedc, 0x58d4ff, 0xeef4ff, 0x24407e, 0x6484c4, 0x6474a0, 0xb0f0ff};      /* (Zeus, become the storm) */
static const uint32_t *epic_colours(int who, int form) {
    static uint32_t lit[SK_SOLIDS];                          /* (his gold hair brings a light that washes everything: his colours deeper) */
    for (unsigned i = 0; i < sizeof k_epic / sizeof *k_epic; i++) if (k_epic[i].who == who)  {
        if (who == 35 && form > 0) return k_storm;
        if (who != 9 || form < 1) return k_epic[i].c;
        for (int j = 0; j < SK_SOLIDS; j++) { const uint32_t v = k_epic[i].c[j]; lit[j] = (v >> 16 & 255) * 74 / 100 << 16 | (v >> 8 & 255) * 70 / 100 << 8 | (v & 255) * 70 / 100; }
        lit[SK_SILVER] = k_epic[i].c[SK_SILVER];
        return lit;
    }
    return NULL;
}
static uint32_t epic_skin(int who) { for (unsigned i = 0; i < sizeof k_epic / sizeof *k_epic; i++) if (k_epic[i].who == who) return k_epic[i].skin; return 0; }static uint32_t epic_cloth(int who) { return who == 39 ? 0x82481f : who == 17 ? 0xe4b642 : who == 18 ? 0x744a2a : who == 9 ? 0x65371c : 0; }      /* what the game still draws of his own: gloves, scarf, helm */
static uint32_t epic_hair(int who, int form) { return who == 35 ? 0xdde3ee : who == 26 ? 0x2a4430 : who == 17 && !form ? 0xe4b642 : 0; }

