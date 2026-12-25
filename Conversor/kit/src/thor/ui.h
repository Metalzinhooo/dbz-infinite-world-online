/* The port's own screens over the game: the settings, the shop and the players' profiles. Drawn in plain memory, as the
   panel is, by the window's thread; mouse, touch, keyboard and controller all work every one of them. */
#ifndef THOR_UI_INCLUDED
#define THOR_UI_INCLUDED
#include <stdint.h>
enum { UI_W = 1280, UI_H = 720 };
enum { UI_NONE, UI_SETTINGS, UI_SHOP, UI_PROFILE, UI_UPDATE, UI_BAG, UI_MAIL };
enum { UT_VIDEO, UT_GRAPHICS, UT_AUDIO, UT_CONTROLS, UT_LANGUAGE, UT_ONLINE, UT_N };       /* the settings' tabs */
/* what the game's thread is asked to do by a screen: taken by ui_wish */
enum { UW_NONE, UW_OPTIONS, UW_ACCOUNT, UW_REPLAYS };
void ui_open(int page, int tab, int from_main);      /* any thread; from_main: the game is at its main menu */
void ui_player(const char *id, int from_main);       /* ... the profile of somebody, "" one's own */
void ui_close(void);
int ui_up(void);
int ui_wish(void);
/* the button in the main menu's corner, the community's Discord */
void ui_corner(int lit);                     /* (the game's thread) each step of the menu; lit: chosen with the pad */
int ui_corner_on(void);
void ui_bag(int lit);                        /* the same in the ONLINE menu: the inventory's */
int ui_bag_on(void);
void ui_bag_go(void);
void ui_corner_go(void);
int ui_corner_mouse(float x, float y, int hit);      /* the pointer, 0 to 1 over the whole picture; 1: it is on it */
/* the languages' flags in the corner of the menu that asks who plays */
void ui_flags(void);                         /* (the game's thread) each step of that menu */
int ui_flags_pad(int key);                   /* ... a press, UK_*: 0 not theirs, 1 moved, 2 chosen, 3 back */
int ui_flags_lit(void);                      /* the pad is on them */
int ui_win_hold(void);                       /* the Victory Chest is on the screen (ui_win.h) or about to be: the menu after the fight waits */
int ui_win_opened(void), ui_win_up(void);
int ui_shown(void);                          /* a screen, or that button: ui_pixels is to be drawn */
uint32_t ui_pad(uint32_t buttons);           /* (the game's thread) what is left of the pad for the game */
int ui_typing(void);                         /* a text is being written: the keyboard is the screen's */

/* the window's thread */
enum { UK_OK = 1, UK_BACK, UK_UP, UK_DOWN, UK_LEFT, UK_RIGHT, UK_PREV, UK_NEXT, UK_ERASE };
void ui_mouse(float x, float y, int down);   /* in the screen's 1280 x 720; down: the left button, or the finger */
void ui_wheel(int by);
void ui_key(int key);
void ui_text(const char *utf8);
void ui_feed(uint32_t pad);                  /* the pad's buttons as they are now */
int ui_wants_key(void);                      /* 1 a key, 2 a controller's button is being asked for */
void ui_got_key(int scancode, int button);
int ui_tick(void);                           /* 1: there is a new picture */
const uint32_t *ui_pixels(void);             /* the picture's thread, between these two */
void ui_pixels_done(void);

/* the pointer in the game's own menus: the app tells where it is (0 to 1 over the picture) and of a click; a menu that
   knows its rows asks for it, 1: it is there */
void ui_game_point(float x, float y, int hit);
int ui_game_mouse(float *x, float *y, int *moved, int *hit);
int ui_game_exact(void);                     /* a menu asked for it just now: the click is its */

/* (runtime/pointer.c) the pointer in all the others: as above; the buttons it presses; 1 it is over something, 0 over
   nothing, -1 a screen without things of its own; a fight's window is up */
void pointer_at(float x, float y, int down, int hit);
uint32_t pointer_pad(void);
int pointer_over(void);
int pointer_window(void);

/* given by the app */
int plat_pad_kind(void);                     /* PK_*, -1 none connected */
const char *plat_key_name(int scancode);
void plat_restart(void);                     /* the game closed and opened again */
void plat_open_url(const char *url);          /* in the browser, or the app it belongs to */
int plat_update(int go);                       /* can the launcher bring the new version (0 no)? go: it is asked to, and the game ends */
int plat_can(int what);                      /* 1 a window (size, full screen), 2 a keyboard's keys, 3 restart, 4 controllers' buttons */
#endif
