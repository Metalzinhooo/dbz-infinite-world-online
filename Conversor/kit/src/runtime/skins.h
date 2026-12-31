/* Skins and auras: who wears what, and the pieces' colours (skins.c paints them, skins3d.c uses them). */
#ifndef IW_SKINS_H
#define IW_SKINS_H
#include <stdint.h>
enum { SKIN_NONE, SKIN_BLACK_GOLD, SKIN_ASTRONAUT, SKIN_DEMON, SKIN_DRIVER, SKIN_POSTBOY, SKIN_RANGER, SKIN_MONK, SKIN_NOMAD, SKIN_COAT_GOKU, SKIN_COAT_VEGETA, SKIN_DESERT, SKIN_CYBER, SKIN_DRUID, SKIN_BASALT, SKIN_NATAL,
       SKIN_SIMPLE, SKIN_RICH = SKIN_SIMPLE + 7, SKIN_SUPREME = SKIN_RICH + 7, SKIN_GREEK = SKIN_SUPREME + 6, SKIN_GREEK_RICH, SKIN_OLYMPUS, SKIN_OLYMPUS_EPIC, SKINS = SKIN_OLYMPUS_EPIC };      /* (the Greek two: Olympus common and rare, for who has no epic there) */
enum { CHR_GOKU = 0, CHR_KID = 2, CHR_GOHAN = 4, CHR_VEGETA = 7, CHR_TRUNKS = 9, CHR_KRILLIN = 11, CHR_PICCOLO = 12, CHR_HERCULE = 15, CHR_CELL = 28, CHR_SBUU = 30, CHR_DABURA = 32, CHR_BROLY = 35 };
/* whose clothes a skin is made for: on another fighter it does nothing */
static inline int skin_chr(int skin) { return skin == SKIN_POSTBOY ? CHR_PICCOLO : skin == SKIN_RANGER ? CHR_TRUNKS : skin == SKIN_MONK ? CHR_KRILLIN : skin == SKIN_COAT_VEGETA ? CHR_VEGETA : CHR_GOKU; }
/* the packs: a skin for all the fighters, each his own way. As a look each has a number of his own, SK_DEMONS and on, pack after pack
   (but Goku the astronaut, and his demon's third and fourth: those are the skins' own) */
enum { DEMONS = 42, SK_DEMONS = 40, PACK_DEMON = 0, PACK_SPACE, PACK_DESERT, PACK_CYBER, PACK_DRUID, PACK_BASALT, PACK_NATAL, PACKS, PACK_OLIMPO = 9, PACK_TOP, SK_BASALT = SK_DEMONS + DEMONS * PACK_BASALT };      /* (the basalt: one fighter's alone, made as the packs are) */
/* (PACK_TOP: the whole clothes of Olympus, legends and epics; what they start from and do not say is the space pack's) */
static inline int pack_row(int pack) { return pack == PACK_TOP ? PACK_SPACE : pack; }
static inline int is_olympus(int skin) { return skin == SKIN_OLYMPUS || skin == SKIN_OLYMPUS_EPIC; }
static inline int pack_of(int skin) { return skin == SKIN_DEMON ? PACK_DEMON : skin == SKIN_ASTRONAUT ? PACK_SPACE : skin == SKIN_DESERT ? PACK_DESERT : skin == SKIN_CYBER ? PACK_CYBER : skin == SKIN_DRUID ? PACK_DRUID : skin == SKIN_BASALT ? PACK_BASALT : skin == SKIN_NATAL ? PACK_NATAL : -1; }
/* the chests' other three rarities, each for all the fighters: the simple ones (his own clothes in a collection's colours, with a
   small print) and the rich ones (the same in fine cloth and metal), simple_paint.h, that have no pieces and are the same in each
   form; and the supreme ones, a pack's own in colours of theirs, with what streams off him (supreme.h).
   As a look the first two are the collection's pack with these for a form (Capsule's: the basalt's), the last has codes after all the packs' */
enum { SIMPLE_FORM = 7, RICH_FORM = 6 };
static inline int tier_of(int skin) { return skin == SKIN_GREEK ? 1 : skin == SKIN_GREEK_RICH ? 2 : skin < SKIN_SIMPLE || skin > SKINS ? 0 : skin < SKIN_RICH ? 1 : skin < SKIN_SUPREME ? 2 : 3; }
static inline int series_of(int skin) { if (skin >= SKIN_GREEK && skin <= SKIN_GREEK_RICH) return PACK_OLIMPO; if (is_olympus(skin)) return PACK_TOP; static const int8_t k[7] = {PACK_SPACE, PACK_DEMON, PACK_DESERT, PACK_CYBER, PACK_DRUID, PACK_NATAL, PACK_BASALT}; return tier_of(skin) ? k[(skin - SKIN_SIMPLE) % 7 * (skin < SKIN_SUPREME) + (skin >= SKIN_SUPREME ? skin - SKIN_SUPREME : 0)] : -1; }
static inline int dyed(int skin) { return tier_of(skin) == 1 || tier_of(skin) == 2; }
/* whose pieces and colours it starts from: a supreme one's, its pack's */
static inline int skin_base(int skin) { static const uint8_t k[6] = {SKIN_ASTRONAUT, SKIN_DEMON, SKIN_DESERT, SKIN_CYBER, SKIN_DRUID, SKIN_NATAL}; return is_olympus(skin) ? SKIN_ASTRONAUT : tier_of(skin) == 3 ? k[skin - SKIN_SUPREME] : skin; }
/* the collection whose streams a legendary one has (supreme.h); -1: none */
static inline int streams_of(int skin) { return tier_of(skin) == 3 ? series_of(skin) : skin == SKIN_BASALT ? PACK_BASALT : skin == SKIN_COAT_VEGETA ? PACK_NATAL : skin == SKIN_BLACK_GOLD ? PACK_DESERT : -1; }      /* (Vegeta has none of the Christmas ones: their place is free) */
static inline int skin_all(int skin) { return tier_of(skin) || (pack_of(skin) >= 0 && skin != SKIN_BASALT); }      /* one for each fighter */
static const uint8_t k_demon_forms[DEMONS] = {6, 3, 2, 3, 4, 1, 2, 4, 2, 3, 2, 2, 3, 1, 1, 2, 1, 2, 1, 1, 1, 1, 1, 6, 1, 1, 1, 1, 4, 1, 1, 1, 2, 3, 1, 2, 2, 1, 1, 1, 1, 1};
static inline int pack_forms(int who, int pack) { return pack == PACK_BASALT || (!who && pack <= PACK_SPACE) ? 4 : k_demon_forms[who]; }
/* whose the supreme ones are, three of each (the server's config.json says the same) */
static const uint8_t k_legend[6][3] = {{7, 23, 34}, {0, 35, 40}, {4, 12, 26}, {9, 25, 28}, {3, 24, 31}, {1, 8, 29}};
/* the epics of Olympus: whole clothes as a legend has, and nothing that streams, burns or floats */
static inline int olimpo_epic(int chr) { static const uint8_t k[12] = {26, 25, 24, 39, 23, 12, 9, 17, 18, 31, 37, 35}; for (int i = 0; i < 12; i++) if (k[i] == chr) return 1; return 0; }
static inline int olympus_legend(int chr) { return chr == 15 || chr == 20 || chr == 34 || chr == 35; }      /* (Zeus is made with the epics, and is none) */
static inline int legend_is(int pack, int chr) { if (pack == PACK_TOP) return olympus_legend(chr) || olimpo_epic(chr); static const uint8_t k[6] = {PACK_SPACE, PACK_DEMON, PACK_DESERT, PACK_CYBER, PACK_DRUID, PACK_NATAL}; for (int i = 0; i < 18; i++) if (k[i / 3] == pack && k_legend[i / 3][i % 3] == chr) return 1; return 0; }
static inline int demon_of(int chr) { return chr >= 0 && chr < DEMONS ? chr : -1; }
static inline int greek_fits(int chr) { return chr >= 0 && chr < DEMONS && chr != 15 && chr != 20 && chr != 34 && !olimpo_epic(chr); }
static inline int skin_fits(int skin, int chr) { return skin >= SKIN_GREEK && skin <= SKIN_GREEK_RICH ? greek_fits(chr) : skin == SKIN_BASALT ? chr == CHR_SBUU : is_olympus(skin) ? (skin == SKIN_OLYMPUS ? olympus_legend(chr) : olimpo_epic(chr) && !olympus_legend(chr)) : tier_of(skin) == 3 ? chr == k_legend[skin - SKIN_SUPREME][0] || chr == k_legend[skin - SKIN_SUPREME][1] || chr == k_legend[skin - SKIN_SUPREME][2] : skin_all(skin) ? demon_of(chr) >= 0 : skin_chr(skin) == chr; }
/* the look's number for a skin on a fighter in a form; 0: it is not for him */
static inline int skin_look(int skin, int chr, int form);
static inline int skin_look(int skin, int chr, int form) { return !skin || !skin_fits(skin, chr) ? 0 : dyed(skin) ? SK_DEMONS + DEMONS * series_of(skin) + demon_of(chr) : is_olympus(skin) ? SK_DEMONS + DEMONS * PACK_TOP + demon_of(chr) : tier_of(skin) ? (chr == CHR_GOKU ? SK_DEMONS + DEMONS * series_of(skin) : skin_look(skin_base(skin), chr, form)) : skin == SKIN_BASALT ? SK_BASALT : pack_of(skin) >= 0 && (chr != CHR_GOKU || pack_of(skin) > PACK_SPACE || (skin == SKIN_DEMON && form < 4)) ? SK_DEMONS + DEMONS * pack_of(skin) + demon_of(chr) : skin; }
/* a pack's look, from its number: the pack * DEMONS + the fighter */
static inline int pack_look(int look) { return look == SK_BASALT ? DEMONS * PACK_BASALT + CHR_SBUU : look - SK_DEMONS; }
enum { AURA_NONE, AURA_KAIOKEN, AURA_LEGENDARY, AURA_SAIYAN, AURA_SAIYAN2, AURA_MAJIN, AURA_GOD, AURA_BLUE, AURA_INSTINCT, AURA_ROSE, AURA_EVIL, AURA_FROST, AURA_EGO, AURA_MOON, AURA_INFERNO, AURA_RAINBOW, AURAS = AURA_RAINBOW };
/* the colour of one's energy attacks: only their picture (tasks.c marks them, gs_gles.c draws them so) */
enum { MAGIC_NONE, MAGIC_CRIMSON, MAGIC_SAPPHIRE, MAGIC_EMERALD, MAGIC_GOLD, MAGIC_VIOLET, MAGIC_ROSE, MAGIC_ICE, MAGIC_FIRE, MAGIC_SILVER, MAGIC_SHADOW, MAGIC_DIVINE, MAGIC_RAINBOW, MAGICS = MAGIC_RAINBOW, MAGIC_ARES, MAGIC_CYCLOPS, MAGIC_ZEUS, MAGIC_STORM };      /* (Ares's: his skin's own, not the shop's) */
/* what was coloured and what was white: the light's edge and its heart */
typedef struct { float edge[3], heart[3]; } MagicLook;
static const MagicLook k_magic[MAGIC_STORM + 1] = {
    {{1, 1, 1}, {1, 1, 1}},
    [MAGIC_CRIMSON] = {{1, .08f, .10f}, {1, .84f, .78f}},
    [MAGIC_SAPPHIRE] = {{.10f, .34f, 1}, {.80f, .92f, 1}},
    [MAGIC_EMERALD] = {{.08f, 1, .28f}, {.88f, 1, .84f}},
    [MAGIC_GOLD] = {{1, .70f, .06f}, {1, .97f, .76f}},
    [MAGIC_VIOLET] = {{.58f, .14f, 1}, {.94f, .82f, 1}},
    [MAGIC_ROSE] = {{1, .22f, .64f}, {1, .88f, .95f}},
    [MAGIC_ICE] = {{.22f, .88f, 1}, {.92f, 1, 1}},
    [MAGIC_FIRE] = {{1, .36f, .03f}, {1, .93f, .58f}},
    [MAGIC_SILVER] = {{.70f, .78f, .95f}, {1, 1, 1}},
    [MAGIC_SHADOW] = {{.40f, .02f, .62f}, {1, .20f, .36f}},
    [MAGIC_DIVINE] = {{1, .34f, .58f}, {1, .93f, .52f}},
    [MAGIC_RAINBOW] = {{1, .3f, .3f}, {1, 1, 1}},
    [MAGIC_ARES] = {{.78f, .04f, .02f}, {1, .46f, .14f}},
    [MAGIC_CYCLOPS] = {{.03f, .40f, .30f}, {.62f, .95f, .84f}},
    [MAGIC_ZEUS] = {{.08f, .42f, 1}, {.42f, .80f, 1}},
    [MAGIC_STORM] = {{.14f, .58f, 1}, {.55f, .90f, 1}}};
void magic_wear(int side, int magic);
int magic_worn(int side);
void skin_wear(int side, int skin, int aura);      /* (side 0: the first player's) */
int skin_worn(int side);
void skin_thrown(int side, int beam, const uint8_t *at, const uint8_t *v);      /* (a shot of his is there: skins3d.c) */
int skin_fx(void);                                 /* the option: the skins' effects drawn */
int aura_worn(int side);

/* a look, as the textures' key has it (15 bits of the GS's TEXA): the form (0-5) in 3, the look in 9, whether it is the pieces' picture */
#define SK_LOOK(skin, form) ((uint32_t)(skin) << 3 | ((uint32_t)(form) & 7))
#define SK_WHO(v) ((v) >> 3 & 511)
#define SK_GUESS 0x2000u        /* whose it is was told by what is nearest: the other's (SK_GUESS_1: the second side's) when the picture is not his */
#define SK_GUESS_1 0x4000u
extern uint32_t skin_side_look[2];
#define SK_PALETTE 0x1000u
/* the supreme ones' codes: a pack's (in the order of their skins), a fighter's, his forms, one after another */
enum { SUP_AT = (SK_DEMONS + DEMONS * PACKS) << 3, SUP_FORMS = 81 };
_Static_assert(SUP_AT + 8 * SUP_FORMS <= (SK_DEMONS + DEMONS * PACK_OLIMPO) << 3 && SK_DEMONS + DEMONS * (PACK_TOP + 1) <= 512, "the looks run into each other");
/* the look of one it fits, whole */
static inline uint32_t sk_wear(int skin, int chr, int form) {
    if (tier_of(skin) != 3) return SK_LOOK(skin_look(skin, chr, form), tier_of(skin) == 1 ? SIMPLE_FORM : tier_of(skin) == 2 ? RICH_FORM : form);
    int at = SUP_AT + SUP_FORMS * (is_olympus(skin) ? 6 + skin - SKIN_OLYMPUS : skin - SKIN_SUPREME);
    for (int i = 0; i < chr; i++) at += k_demon_forms[i];
    return (uint32_t)(at + (form < 0 ? 0 : form < k_demon_forms[chr] ? form : k_demon_forms[chr] - 1));
}
/* such a code's look as its pack's own has it (and *sup 1); any other as it is */
static inline uint32_t sk_plain(uint32_t v, int *sup) {
    int at = (int)(v & 0xFFF) - SUP_AT, chr = 0;
    *sup = at >= 0 && at < 8 * SUP_FORMS;
    if (!*sup) return v;
    const int skin = at / SUP_FORMS >= 6 ? SKIN_OLYMPUS + at / SUP_FORMS - 6 : SKIN_SUPREME + at / SUP_FORMS;
    for (at %= SUP_FORMS; at >= k_demon_forms[chr]; chr++) at -= k_demon_forms[chr];
    return (v & ~0xFFFu) | SK_LOOK(skin_look(skin, chr, at), at);
}
enum { SK_MAIN, SK_TRIM, SK_DARK, SK_METAL, SK_LIGHT1, SK_LIGHT2, SK_ACCENT, SK_SILVER, SK_GLASS, SK_GLOW, SK_SOLIDS, SK_SHADE = SK_SOLIDS, SK_FOLD,      /* (these two: the main cloth in the shade and the line of a fold, on Goku's own suits alone) */
       P_FIRST = 16, P_PANEL = P_FIRST, P_VENT, P_HEX, P_CORE, P_SCREEN, P_STRIPE, P_STAR, P_BOLT, P_SCALE, P_BLADE, P_HORN, P_RAY };

/* an aura around a fighter, for the GPU back end (aura.h): four corners as its 3D draws have them (x y z w before the
   division), what is inside told by the shader */
typedef struct { float v[4][4]; int kind; float time, seed, power; uint32_t colour; } AuraShot;
extern AuraShot g_aura_shot[32];
/* an aura is the game's own flame in other colours (tasks.c, aura_tasks): what is coloured in it takes the edge's, what is
   white in it the heart's. bolts: small lightning by him (aura.h); hue: all the colours, slowly, one after the other.
   AURA_POWER: how much of the flame there is, of the game's own */
#define AURA_POWER .6f
typedef struct { float edge[3], heart[3], bolts, hue; } AuraLook;
static const AuraLook k_aura[AURAS + 1] = {
    [AURA_KAIOKEN] = {{1, .26f, .22f}, {1, .70f, .62f}},
    [AURA_LEGENDARY] = {{.46f, .92f, .36f}, {.88f, 1, .74f}},
    [AURA_SAIYAN] = {{1, .82f, .24f}, {1, .97f, .72f}},
    [AURA_SAIYAN2] = {{1, .88f, .40f}, {1, 1, .86f}},
    [AURA_MAJIN] = {{.68f, .34f, .90f}, {.93f, .76f, 1}},
    [AURA_GOD] = {{1, .40f, .34f}, {1, .84f, .62f}},
    [AURA_BLUE] = {{.22f, .58f, 1}, {.72f, .93f, 1}},
    [AURA_INSTINCT] = {{.76f, .74f, 1}, {1, 1, 1}},
    [AURA_ROSE] = {{1, .48f, .72f}, {1, .86f, .93f}},
    [AURA_EVIL] = {{.60f, .08f, .14f}, {.88f, .42f, .42f}},
    [AURA_FROST] = {{.46f, .90f, .94f}, {.90f, 1, 1}},
    [AURA_EGO] = {{.66f, .10f, .58f}, {.92f, .56f, .88f}},
    [AURA_MOON] = {{.66f, .74f, .82f}, {.93f, .96f, 1}},
    [AURA_INFERNO] = {{1, .50f, .12f}, {1, .84f, .48f}},
    [AURA_RAINBOW] = {{.92f, .92f, .92f}, {1, 1, 1}, 0, 1}};
#endif
