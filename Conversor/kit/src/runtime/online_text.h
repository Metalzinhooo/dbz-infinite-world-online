/* The ONLINE menu's lettering: our own stroke font, drawn in the main menu's style (online_text.c). */
#ifndef ONLINE_TEXT_H
#define ONLINE_TEXT_H
#include <stdint.h>

enum { OT_MENU, OT_TITLE, OT_HELP, OT_SMALL, OT_TINY, OT_KAME, OT_PAUSE, OT_PAUSE_DIM, OT_STYLES };   /* OT_KAME: like the game's New Game / Load Game; OT_PAUSE: the training pause's white row, and the gray one */   /* a menu row, the page's title, the help bubble, a value in a row, a line of the side panel */

/* pal: 256 entries r g b a (a as the GS has it: 128 is opaque), in order */
void online_text_palette(uint8_t pal[1024], int style);
/* the width the text takes in texels, margins included */
int online_text_width(const char *s, int style);
/* s ('\n': another line, each centred) into an 8-bit picture of w x h; narrowed to fit w. Returns the width used. */
int online_text_draw(const char *s, int style, uint8_t *px, int w, int h);
/* the height of one line of the style, margins included */
int online_text_height(int style);
#endif
