/* The port's own selection of a fight against the computer: the fighters, the stage, and the screen that says who fights whom
   while the fight loads (drawn by thor/ui_select.h). */
#ifndef SELECT_H
#define SELECT_H
#include <stdint.h>
enum { SEL_NONE, SEL_FIGHTER, SEL_MAP, SEL_VS };
enum { SEL_WHO = 42, SEL_COLS = 6 };                 /* the fighters, and how many to a row */
enum { ROW_SKIN, ROW_LOOK, ROW_SKILL, ROW_HEALTH, ROW_TIME, ROW_LEVEL, ROW_GO, SEL_ROWS };      /* a fighter's small menu */
enum { AT_CELL = 0, AT_LIST = 50, AT_ROW = 60, AT_LESS = 80, AT_MORE = 100, AT_BACK = 120, AT_EDIT };     /* select_point's places */
enum { SEL_STAGES = 13, SEL_ANY = 12 };              /* a stage's number: 0 to 11, 12: any */
typedef struct {
    int phase;
    uint32_t serial;                /* another each time something the player sees changes */
    uint32_t since;                 /* ms: when the phase began */
    int chr[2], skin[2], costume[2];
    int stages, stage[SEL_STAGES];  /* those that can be chosen, by their numbers */
    int at, chosen;                 /* which of them; it is decided */
    int stage_won;                  /* (the VS screen) the stage's number */
    int loaded;                     /* the fight is there */
    /* the fighters' screen */
    int side;                       /* who is choosing: 0 the player, 1 the computer's */
    int menu;                       /* 0 the roster, 1 his small menu */
    int ready[2], row;              /* ROW_...; */
    uint64_t may, fav;              /* those the save has; the player's favourites */
    int list, shown, who[SEL_WHO];  /* the roster: 0 all, 1 the favourites, 2 the last ones used */
    int skins, skin_at, looks;      /* the skins had for him and which it is, 1 his own clothes; how many outfits he has */
    int skill;                      /* 0 his own skills, 1 those of the game's Skill Edit, 2 to 4 a preset (presets.h) */
    int fit;                        /* online: the preset's slots already filled, a bit each */
    /* a match online: who is choosing is always side */
    int train;                      /* the training's: no health, time nor level to be set */
    int online;                     /* 1, 2 a ranked one, 3 a quick match */
    int locked;                     /* he keeps his fighter: a ranked match's rematch, for who won */
    int hidden;                     /* the side that is not to be seen yet, -1 neither */
    int warn;                       /* pressed once more it leaves the match */
    int vote[2], voted[2];          /* the stage's: where each is in stage[] (-1: not known), and has voted */
    int left, lot, by;              /* its seconds; 0 choosing, 1 the lot is being drawn, 2 decided, 3 going back; whose vote it was */
    int health[2], time, level;     /* 1 to 7; 0 to 4: 60, 90, 120, 180, none; 0 to 4 */
} SelView;
void select_fought(void);                        /* rematch.c: the fight is over: who fought is noted */
int select_on(void);                             /* its screen covers the game's */
void select_view(SelView *out);
uint32_t select_pad(uint32_t b, uint8_t st[4]);  /* pad.c: what the player presses -> what the game is given */
void select_net(uint32_t *b, uint8_t st[4], int delay);      /* netplay.c: the same in a match, before it is sent; delay: the steps it takes to be heard */
void select_point(int at, int hit);              /* the pointer is over this stage of the row; a click */
void select_shown(void);                         /* the VS screen has ended */
int select_loading(void);                        /* tasks.c: the game would draw its loading picture now; 1: it need not */
int select_fast(void);                           /* tasks.c: the game's steps go fast on its account */
int select_sound(void);                          /* secret.c: 0: this sound of the game's is not to be heard */
#endif
