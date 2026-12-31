/* The port's own screens over the game: the settings, the shop and the players' profiles. Drawn in plain memory, as the
   panel is, by the window's thread; mouse, touch, keyboard and controller all work every one of them. */
#ifndef THOR_UI_INCLUDED
#define THOR_UI_INCLUDED
#include <stdint.h>
enum { UI_W = 1280, UI_H = 720 };
enum { UI_NONE, UI_SETTINGS, UI_SHOP, UI_PROFILE, UI_UPDATE, UI_BAG, UI_MAIL, UI_ROOMS, UI_HUNT };
enum { UT_VIDEO, UT_GRAPHICS, UT_AUDIO, UT_CONTROLS, UT_LANGUAGE, UT_ONLINE, UT_N };       /* the settings' tabs */
/* what the game's thread is asked to do by a screen: taken by ui_wish */
enum { UW_NONE, UW_OPTIONS, UW_ACCOUNT, UW_REPLAYS, UW_LAN, UW_WATCH, UW_TRAIN, UW_CANCEL, UW_HUNT };
void ui_open(int page, int tab, int from_main);      /* any thread; from_main: the game is at its main menu */
void ui_player(const char *id, int from_main);       /* ... the profile of somebody, "" one's own */
void ui_close(void);
void ui_preset_edit(int chr, int n);              /* the selection's: this fighter's preset n, over it */
int ui_preset_at(void);                          /* the one that was seen last */
int ui_up(void);
int ui_wish(void);
const char *ui_wish_arg(void);               /* ... of what */
typedef struct { int on, table, rival, count, face; uint32_t since; char who[12]; } OmWait;
int om_wait(OmWait *o);                       /* online_menu.c: training while a rival is waited for; rival: he came, count: the seconds left */
/* a friend's invitation (runtime/invite.h). kind 1 it waits for an answer, 2 accepted, on the way, 3 something about one is said */
typedef struct { int kind, left, all, open, fight, n, size, priv, face, rank, level; uint32_t since, rules; float hold; char who[12], lobby[16], say[96]; } OmInvite;
int om_invite(OmInvite *o);
void om_invite_place(int i, int x, int y, int w, int h);
int om_invite_pad(uint32_t b);               /* (the platform) L3 or F2 1, R3 or F3 2, each time they are read; 1: they are not the game's now */
int om_invite_point(float x, float y, int hit);      /* the pointer, 0 to 1; 1: on its buttons */
int om_call_left(const char *id);            /* seconds left of this player's own invitation to them, 0 none */
void om_call(const char *id);                /* invites, or takes it back */
void om_call_failed(void);
int om_found(void);                          /* ... a fight or a watching of the rooms' is coming: 1 going there, 2 everybody is there */
int om_hunting(void);                        /* ... the Sphere Hunt: 1 looking for a rival, 2 he is there, 3 going in */
int ui_hunt_up(void);
int ui_rooms_now(void);
int ui_rooms_up(void);                       /* the rooms, or a profile opened from them */
void ui_say(const char *s, int bad);         /* a notice over the screen that is up */
void ui_chat_key(void);                      /* (the window's thread) begins a line of the room's chat */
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

/* ---- the ONLINE menu as the screens draw it (thor/ui_online.h): online_menu.c says what there is, and is told where */
enum { OL_LIST, OL_HOME, OL_RANKED, OL_WAIT, OL_RESULT };
enum { OI_NONE, OI_RANKED, OI_FIGHT, OI_QUICK, OI_ROOMS, OI_HUNT, OI_SHOP, OI_BAG, OI_MAIL, OI_ME, OI_TOP, OI_PAST, OI_SEASON, OI_BACK, OI_NO };
enum { OL_LESS = -2, OL_MORE = -3 };
typedef struct { char text[64]; uint8_t dim, icon, sel, pad; } OlRow;      /* sel: it is being written */
typedef struct { char l[48], r[32]; int tint; } OlSide;
typedef struct { int state; char out, foe[15]; int rp, delta, rank, level, next, games, need, streak, moved, done; } OlResult;      /* state: 0 not told yet, 1 it did not count, 2 cut short, 3 a placement, 4 points; moved: 3 the first rank, 2 a new one, 1 up, -1 down */
typedef struct {
    int kind, n, row, sides, emblem, bar, edit, local, rank;
    uint32_t since;                          /* another for each page opened */
    float pulse;
    int state, queue, secs, others, nearby;   /* the search: 1 the rival is there; 1 quick, 2 ranked */
    char title[24], help[96], peer[16];
    OlResult res;
    OlSide side[12];
    OlRow r[110];
} OlView;
int ol_view(OlView *out);                    /* online_menu.c: 0: it is not up */
int ol_on(void);
int ol_covers(void);                         /* its picture hides the whole screen */
int ui_ol_row(float x, float y);             /* the row under the pointer (0 to 1 over the picture), OL_LESS, OL_MORE, -1 */

/* the window's thread */
enum { UK_OK = 1, UK_BACK, UK_UP, UK_DOWN, UK_LEFT, UK_RIGHT, UK_PREV, UK_NEXT, UK_ERASE };
void ui_mouse(float x, float y, int down);   /* in the screen's 1280 x 720; down: the left button, or the finger */
int ui_over(void);                           /* the pointer is on something that can be chosen */
void ui_wheel(int by);
void ui_key(int key);
void ui_text(const char *utf8);
void ui_feed(uint32_t pad, const uint8_t *sticks);      /* the pad's buttons as they are now, and its sticks (right x, y, left x, y), which are arrows too; NULL: they are not */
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
