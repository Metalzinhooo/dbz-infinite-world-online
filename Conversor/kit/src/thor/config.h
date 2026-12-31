/* What the player sets in the game's own settings screen (thor/ui.c): config.txt in the data folder, key=value. */
#ifndef CONFIG_H
#define CONFIG_H
#include <stdint.h>
enum { CF_LANG, CF_FULL, CF_SIZE, CF_VSYNC, CF_FPS, CF_WIDE, CF_RES, CF_MIP, CF_SHARP, CF_DEFLICK, CF_GRADE, CF_BRIGHT, CF_CONTRAST, CF_COLOUR,
       CF_MASTER, CF_MUSIC, CF_FX, CF_BACKMUTE, CF_DEAD, CF_RUMBLE, CF_OTHERPADS, CF_MOUSE, CF_BURST, CF_SMOOTH, CF_LIGHT, CF_SOFTSHADOW, CF_ICONS, CF_METER, CF_INPUTS, CF_TEX, CF_SKINFX, CF_N };
extern volatile int g_cfg[CF_N];
extern volatile uint32_t g_cfg_serial;              /* goes up with each change */
void config_load(void);                             /* once, before the game reads its environment */
void config_set(int key, int value);                /* kept at once, saved by config_flush */
void config_flush(void);
void config_defaults(int from, int to);
int config_max(int key);
int config_restart(void);                           /* something set waits for the next start */
extern const short k_sizes[][2];                    /* the window's, CF_SIZE: 0 what fits */

/* ---- the controls. What the game gets, in the PS2 pad's order; then the left stick's four ways */
enum { IN_UP, IN_RIGHT, IN_DOWN, IN_LEFT, IN_TRIANGLE, IN_CIRCLE, IN_CROSS, IN_SQUARE, IN_L1, IN_R1, IN_L2, IN_R2, IN_START, IN_SELECT,
       IN_SUP, IN_SRIGHT, IN_SDOWN, IN_SLEFT, IN_N };
extern const uint16_t k_in_bit[IN_N];               /* the pad's bit, 0 for the stick's */
/* a controller's own buttons, whatever it is */
enum { PB_UP, PB_RIGHT, PB_DOWN, PB_LEFT, PB_Y, PB_B, PB_A, PB_X, PB_LB, PB_RB, PB_LT, PB_RT, PB_START, PB_BACK, PB_LS, PB_RS, PB_RAW, PB_N = PB_RAW + 16 };
enum { PK_XBOX, PK_SONY, PK_OTHER, PK_N };
extern uint8_t g_key_map[512];                      /* a key's scancode: the input it gives, plus 1 */
extern uint8_t g_pad_map[PK_N][PB_N];               /* a controller's button: the same */
/* the buttons' pictures: those of what was used last, or the player's choice (CF_ICONS) */
enum { IK_KEYS, IK_XBOX, IK_SONY, IK_SWITCH, IK_N };
int input_kind(void);                               /* IK_* */
int input_button(int in);                           /* the controller's button (PB_*, below PB_RAW) that gives an input, -1 none */
int input_key(int in);                              /* the key's scancode, 0 none */
void config_bind_key(int in, int scancode);         /* the input gets that key; what the key gave before gets the old one */
void config_bind_pad(int kind, int in, int button);
void config_binds_default(int kind);                /* -1 the keyboard */
#endif
