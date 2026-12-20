/* Skins and auras: who wears what, and the pieces' colours (skins.c paints them, skins3d.c uses them). */
#ifndef IW_SKINS_H
#define IW_SKINS_H
#include <stdint.h>
enum { SKIN_NONE, SKIN_BLACK_GOLD, SKIN_ASTRONAUT, SKIN_DEMON /* (not in the shop yet) */, SKINS = SKIN_DEMON };
enum { AURA_NONE, AURA_KAIOKEN, AURA_LEGENDARY, AURA_SAIYAN, AURA_SAIYAN2, AURA_MAJIN, AURA_GOD, AURA_BLUE, AURA_INSTINCT, AURAS = AURA_INSTINCT };
void skin_wear(int side, int skin, int aura);      /* (side 0: the first player's) */
int skin_worn(int side);
int aura_worn(int side);

/* a look, as the textures' key has it: the form (0-5), the skin, and whether it is the pieces' picture */
#define SK_LOOK(skin, form) ((uint32_t)(skin) << 4 | (uint32_t)(form))
#define SK_PALETTE 0x1000u
enum { SK_MAIN, SK_TRIM, SK_DARK, SK_METAL, SK_LIGHT1, SK_LIGHT2, SK_ACCENT, SK_SILVER, SK_GLASS, SK_GLOW, SK_SOLIDS,
       P_FIRST = 16, P_PANEL = P_FIRST, P_VENT, P_HEX, P_CORE, P_SCREEN, P_STRIPE, P_STAR, P_BOLT, P_SCALE, P_BLADE, P_HORN, P_RAY };

/* an aura around a fighter, for the GPU back end (aura.h): four corners as its 3D draws have them (x y z w before the
   division), what is inside told by the shader */
typedef struct { float v[4][4]; int kind; float time, seed, power; uint32_t colour; } AuraShot;
extern AuraShot g_aura_shot[32];
/* an aura's colours: the edge's, the flame's, the light's, deep inside; and what goes on in it, 0 to 1 and a little more */
typedef struct { float c[4][3], bolts, second, motes, hide; } AuraLook;
static const AuraLook k_aura[AURAS + 1] = {
    {{{0}}, 0, 0, 0, 0},
    [AURA_KAIOKEN] = {{{.72f, .02f, .05f}, {1, .16f, .14f}, {1, .66f, .55f}, {.62f, .04f, .08f}}, 0, 0, 0, .55f},
    [AURA_LEGENDARY] = {{{.05f, .48f, .10f}, {.32f, .95f, .22f}, {.88f, 1, .62f}, {.10f, .42f, .10f}}, 0, 0, .7f, .5f},
    [AURA_SAIYAN] = {{{.95f, .50f, .02f}, {1, .82f, .14f}, {1, 1, .72f}, {.72f, .46f, .05f}}, 0, 0, .9f, .5f},
    [AURA_SAIYAN2] = {{{.95f, .56f, .04f}, {1, .88f, .22f}, {1, 1, .80f}, {.70f, .48f, .08f}}, 1, 0, .7f, .5f},
    [AURA_MAJIN] = {{{.30f, .02f, .50f}, {.66f, .10f, .85f}, {1, .62f, 1}, {.12f, 0, .20f}}, .9f, .8f, .5f, .8f},
    [AURA_GOD] = {{{.80f, .05f, .08f}, {1, .34f, .08f}, {1, .86f, .42f}, {.55f, .05f, .10f}}, 0, 1, 1.1f, .6f},
    [AURA_BLUE] = {{{.02f, .24f, .90f}, {.10f, .68f, 1}, {.82f, 1, 1}, {.03f, .22f, .62f}}, .5f, 1, 1.2f, .55f},
    [AURA_INSTINCT] = {{{.42f, .34f, .95f}, {.74f, .84f, 1}, {1, 1, 1}, {.34f, .22f, .62f}}, .8f, 1.2f, 1.4f, .5f}};
#endif
