/* The lighting styles (CF_LIGHT, 0 the game's own): drawn over the finished picture by gs_gles.c (light_post) and on
   the settings screen's preview by ui.c, from these same numbers. In order: the glow's strength, saturation, the S
   curve's share; the colour multiplied at the top and at the bottom of the screen; what is added; the sun's light
   (top right). */
#ifndef LIGHT_STYLES_H
#define LIGHT_STYLES_H
enum { LIGHT_N = 7 };
typedef struct { float glow, sat, curve, top[3], bot[3], lift[3], sun[3]; } LightStyle;
static const LightStyle k_light_styles[LIGHT_N] = {
    {0},                                                                                                             /* original */
    {.65f, 1.06f, 0,    {1, 1, 1},          {1, 1, 1},          {0, 0, 0},           {0, 0, 0}},                     /* soft glow */
    {.45f, 1.08f, 0,    {1.10f, .97f, .78f}, {1.10f, .97f, .88f}, {.02f, 0, .015f},  {.35f, .217f, .087f}},          /* sunset */
    {.25f, 1.22f, .55f, {1, 1, 1},          {1, 1, 1},          {0, 0, 0},           {0, 0, 0}},                     /* anime */
    {.55f, .88f,  .10f, {.74f, .83f, 1.08f}, {.82f, .91f, 1.04f}, {.01f, .025f, .055f},    {.10f, .14f, .22f}},            /* night */
    {.55f, 1.05f, 0,    {1.08f, .94f, 1.02f}, {1.0f, .98f, .95f}, {.03f, .015f, .03f}, {.28f, .20f, .18f}},          /* dawn */
    {.30f, 1.08f, .35f, {.93f, 1.0f, 1.08f}, {1.07f, 1.0f, .90f}, {0, .012f, .028f},  {0, 0, 0}}};                   /* cinema */
#endif
