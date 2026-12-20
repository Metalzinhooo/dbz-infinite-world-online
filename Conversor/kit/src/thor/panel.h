/* The bottom screen, 1240 x 1080 as on the AYN Thor. Drawn in plain memory, so macOS and Android show the same thing. */
#ifndef THOR_PANEL_INCLUDED
#define THOR_PANEL_INCLUDED
#include <stdint.h>
enum { PANEL_W = 1240, PANEL_H = 1080 };
enum { PANEL_SKILLS = 10, PANEL_COMBOS = 60 };
typedef struct {
    int id;                    /* who it is: the order of the game's faces, 0 Goku to 41 Pikkon */
    struct { short text; uint8_t type, level, press[2]; } skill[PANEL_SKILLS];   /* the capsules it brought: DATA_USA's file with its name and help */
    int skills, combos;
    uint8_t combo[PANEL_COMBOS][10];   /* the pictures of the buttons to press (the game's numbers for them, plus 1), 0 at the end */
} PanelFighter;
typedef struct {
    int running, fight, paused;   /* the game runs; a fight is on; the pause menu is up */
    int timed, unlocked;          /* the fight has a time limit; the save loaded has everything */
    PanelFighter p[2];
} PanelState;

void panel_set(const PanelState *s);        /* any thread */
void panel_message(const char *title, const char *text);   /* any thread: shown until the game runs */
void panel_open_disc(const char *iso);       /* UI thread, once: the game's pictures */
void panel_draw(uint32_t *px);              /* UI thread: PANEL_W x PANEL_H, bytes R G B A */
uint32_t panel_buttons(void);               /* game thread: the controller buttons the panel presses (pause) */
void panel_touch(int x, int y);             /* UI thread: a tap, in panel pixels */
void panel_step(uint8_t *m, int fight);      /* game thread: reads the fighters from the game's memory */
enum { MENU_W = 640, MENU_H = 540 };
int panel_fight(void);                      /* 0 none, 1 one goes on, 2 it is paused */
int panel_menu(void);                       /* the Mac's menu of cheats is up */
uint32_t panel_menu_pad(uint32_t buttons);  /* game thread: SELECT held opens it; the buttons left to the game */
void panel_menu_draw(uint32_t *px);         /* UI thread: PANEL_W x PANEL_H, the menu in its top left corner */
void panel_settings_flush(void);            /* game thread: saves the choices a tap changed */
void panel_select_tab(int tab);             /* (tests) 0 home, 1 skills, 2 combos */
#endif
