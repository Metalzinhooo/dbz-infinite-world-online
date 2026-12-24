/* Skins and auras: who wears what, and the pieces' colours (skins.c paints them, skins3d.c uses them). */
#ifndef IW_SKINS_H
#define IW_SKINS_H
#include <stdint.h>
enum { SKIN_NONE, SKIN_BLACK_GOLD, SKIN_ASTRONAUT, SKIN_DEMON, SKIN_DRIVER, SKIN_POSTBOY, SKIN_RANGER, SKIN_MONK, SKIN_NOMAD, SKIN_COAT_GOKU, SKIN_COAT_VEGETA, SKIN_DESERT, SKIN_CYBER, SKIN_DRUID, SKIN_BASALT, SKINS = SKIN_BASALT };
enum { CHR_GOKU = 0, CHR_KID = 2, CHR_GOHAN = 4, CHR_VEGETA = 7, CHR_TRUNKS = 9, CHR_KRILLIN = 11, CHR_PICCOLO = 12, CHR_HERCULE = 15, CHR_CELL = 28, CHR_SBUU = 30, CHR_DABURA = 32, CHR_BROLY = 35 };
/* whose clothes a skin is made for: on another fighter it does nothing */
static inline int skin_chr(int skin) { return skin == SKIN_POSTBOY ? CHR_PICCOLO : skin == SKIN_RANGER ? CHR_TRUNKS : skin == SKIN_MONK ? CHR_KRILLIN : skin == SKIN_COAT_VEGETA ? CHR_VEGETA : CHR_GOKU; }
/* the packs: a skin for all the fighters, each his own way. As a look each has a number of his own, SK_DEMONS and on, pack after pack
   (but Goku the astronaut, and his demon's third and fourth: those are the skins' own) */
enum { DEMONS = 42, SK_DEMONS = 32, PACK_DEMON = 0, PACK_SPACE, PACK_DESERT, PACK_CYBER, PACK_DRUID, PACK_BASALT, PACKS, SK_BASALT = SK_DEMONS + DEMONS * PACK_BASALT };      /* (the last: one fighter's alone, made as the packs are) */
static inline int pack_of(int skin) { return skin == SKIN_DEMON ? PACK_DEMON : skin == SKIN_ASTRONAUT ? PACK_SPACE : skin == SKIN_DESERT ? PACK_DESERT : skin == SKIN_CYBER ? PACK_CYBER : skin == SKIN_DRUID ? PACK_DRUID : skin == SKIN_BASALT ? PACK_BASALT : -1; }
static const uint8_t k_demon_forms[DEMONS] = {6, 3, 2, 3, 4, 1, 2, 4, 2, 3, 2, 2, 3, 1, 1, 2, 1, 2, 1, 1, 1, 1, 1, 6, 1, 1, 1, 1, 4, 1, 1, 1, 2, 3, 1, 2, 2, 1, 1, 1, 1, 1};
static inline int pack_forms(int who, int pack) { return pack == PACK_BASALT || (!who && pack <= PACK_SPACE) ? 4 : k_demon_forms[who]; }
static inline int demon_of(int chr) { return chr >= 0 && chr < DEMONS ? chr : -1; }
static inline int skin_fits(int skin, int chr) { return skin == SKIN_BASALT ? chr == CHR_SBUU : pack_of(skin) >= 0 ? demon_of(chr) >= 0 : skin_chr(skin) == chr; }
/* the look's number for a skin on a fighter in a form; 0: it is not for him */
static inline int skin_look(int skin, int chr, int form) { return !skin || !skin_fits(skin, chr) ? 0 : skin == SKIN_BASALT ? SK_BASALT : pack_of(skin) >= 0 && (chr != CHR_GOKU || pack_of(skin) > PACK_SPACE || (skin == SKIN_DEMON && form < 4)) ? SK_DEMONS + DEMONS * pack_of(skin) + demon_of(chr) : skin; }
/* a pack's look, from its number: the pack * DEMONS + the fighter */
static inline int pack_look(int look) { return look == SK_BASALT ? DEMONS * PACK_BASALT + CHR_SBUU : look - SK_DEMONS; }
enum { AURA_NONE, AURA_KAIOKEN, AURA_LEGENDARY, AURA_SAIYAN, AURA_SAIYAN2, AURA_MAJIN, AURA_GOD, AURA_BLUE, AURA_INSTINCT, AURA_ROSE, AURA_EVIL, AURA_FROST, AURA_EGO, AURA_MOON, AURA_INFERNO, AURA_RAINBOW, AURAS = AURA_RAINBOW };
/* the colour of one's energy attacks: only their picture (tasks.c marks them, gs_gles.c draws them so) */
enum { MAGIC_NONE, MAGIC_CRIMSON, MAGIC_SAPPHIRE, MAGIC_EMERALD, MAGIC_GOLD, MAGIC_VIOLET, MAGIC_ROSE, MAGIC_ICE, MAGIC_FIRE, MAGIC_SILVER, MAGIC_SHADOW, MAGIC_DIVINE, MAGIC_RAINBOW, MAGICS = MAGIC_RAINBOW };
/* what was coloured and what was white: the light's edge and its heart */
typedef struct { float edge[3], heart[3]; } MagicLook;
static const MagicLook k_magic[MAGICS + 1] = {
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
    [MAGIC_RAINBOW] = {{1, .3f, .3f}, {1, 1, 1}}};
void magic_wear(int side, int magic);
int magic_worn(int side);
void skin_wear(int side, int skin, int aura);      /* (side 0: the first player's) */
int skin_worn(int side);
int aura_worn(int side);

/* a look, as the textures' key has it: the form (0-5), the skin, and whether it is the pieces' picture */
#define SK_LOOK(skin, form) ((uint32_t)(skin) << 4 | (uint32_t)(form))
#define SK_GUESS 0x2000u        /* whose it is was told by what is nearest: the other's (SK_GUESS_1: the second side's) when the picture is not his */
#define SK_GUESS_1 0x4000u
extern uint32_t skin_side_look[2];
#define SK_PALETTE 0x1000u
enum { SK_MAIN, SK_TRIM, SK_DARK, SK_METAL, SK_LIGHT1, SK_LIGHT2, SK_ACCENT, SK_SILVER, SK_GLASS, SK_GLOW, SK_SOLIDS, SK_SHADE = SK_SOLIDS, SK_FOLD,      /* (these two: the main cloth in the shade and the line of a fold, on Goku's own suits alone) */
       P_FIRST = 16, P_PANEL = P_FIRST, P_VENT, P_HEX, P_CORE, P_SCREEN, P_STRIPE, P_STAR, P_BOLT, P_SCALE, P_BLADE, P_HORN, P_RAY };

/* an aura around a fighter, for the GPU back end (aura.h): four corners as its 3D draws have them (x y z w before the
   division), what is inside told by the shader */
typedef struct { float v[4][4]; int kind; float time, seed, power; uint32_t colour; } AuraShot;
extern AuraShot g_aura_shot[32];
/* an aura's colours: the edge's, the flame's, the light's, deep inside; and what goes on in it, 0 to 1 and a little more
   (hue: all the colours, running; rings: ribbons of light that wind around him; drift: how much faster the motes rise, below
   -1 they fall; own: its lightning in its own colour) */
typedef struct { float c[4][3], bolts, second, motes, hide, hue, rings, drift, own; } AuraLook;
static const AuraLook k_aura[AURAS + 1] = {
    {{{0}}, 0, 0, 0, 0},
    [AURA_KAIOKEN] = {{{.72f, .02f, .05f}, {1, .16f, .14f}, {1, .66f, .55f}, {.62f, .04f, .08f}}, 0, 0, 0, .55f},
    [AURA_LEGENDARY] = {{{.05f, .48f, .10f}, {.32f, .95f, .22f}, {.88f, 1, .62f}, {.10f, .42f, .10f}}, 0, 0, .7f, .5f},
    [AURA_SAIYAN] = {{{.95f, .50f, .02f}, {1, .82f, .14f}, {1, 1, .72f}, {.72f, .46f, .05f}}, 0, 0, .9f, .5f},
    [AURA_SAIYAN2] = {{{.95f, .56f, .04f}, {1, .88f, .22f}, {1, 1, .80f}, {.70f, .48f, .08f}}, 1, 0, .7f, .5f},
    [AURA_MAJIN] = {{{.30f, .02f, .50f}, {.66f, .10f, .85f}, {1, .62f, 1}, {.12f, 0, .20f}}, .9f, .8f, .5f, .8f},
    [AURA_GOD] = {{{.80f, .05f, .08f}, {1, .34f, .08f}, {1, .86f, .42f}, {.55f, .05f, .10f}}, 0, 1, 1.1f, .6f},
    [AURA_BLUE] = {{{.02f, .24f, .90f}, {.10f, .68f, 1}, {.82f, 1, 1}, {.03f, .22f, .62f}}, .5f, 1, 1.2f, .55f},
    [AURA_INSTINCT] = {{{.42f, .34f, .95f}, {.74f, .84f, 1}, {1, 1, 1}, {.34f, .22f, .62f}}, .8f, 1.2f, 1.4f, .5f},
    [AURA_ROSE] = {{{.62f, .02f, .30f}, {1, .30f, .62f}, {1, .86f, .94f}, {.16f, .01f, .10f}}, 0, .9f, 1.2f, .75f},
    [AURA_EVIL] = {{{.24f, 0, .02f}, {.80f, .02f, .06f}, {1, .30f, .26f}, {.05f, 0, .01f}}, .9f, .8f, .4f, 1, .own = 1},
    [AURA_FROST] = {{{.10f, .48f, .85f}, {.45f, .88f, 1}, {1, 1, 1}, {.18f, .46f, .70f}}, 0, .6f, 1.8f, .45f, .drift = -1.35f},
    [AURA_EGO] = {{{.30f, .02f, .48f}, {.84f, .05f, .60f}, {1, .58f, .92f}, {.20f, 0, .26f}}, .9f, 1.1f, .7f, .8f, .rings = .8f, .own = .8f},
    [AURA_MOON] = {{{.30f, .34f, .50f}, {.70f, .77f, .92f}, {1, 1, 1}, {.20f, .23f, .36f}}, 0, .7f, .9f, .5f, .rings = 1.2f, .drift = -.6f},
    [AURA_INFERNO] = {{{.55f, .03f, 0}, {1, .32f, .02f}, {1, .82f, .28f}, {.14f, .02f, .01f}}, 0, 1.2f, 1.9f, .85f, .drift = .5f},
    [AURA_RAINBOW] = {{{.70f, .70f, .70f}, {.92f, .92f, .92f}, {1, 1, 1}, {.30f, .30f, .30f}}, 0, 1, 1.4f, .95f, .hue = 1, .rings = .5f}};
#endif
