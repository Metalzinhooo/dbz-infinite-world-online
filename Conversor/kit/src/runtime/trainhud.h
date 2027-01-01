/* The training fight's own display: the input history, the frame meter and the pause menu (drawn by runtime/ui.c). */
#ifndef TRAINHUD_H
#define TRAINHUD_H
#include <stdint.h>

enum { TH_ROWS = 28, TH_PIPS = 80, TH_TRACK = 96 };
/* a frame of the meter. MOVE: busy with something that does not hit (a dash, a jump, a teleport) */
enum { TH_NONE, TH_START, TH_ACTIVE, TH_RECOVER, TH_MOVE, TH_STUN };
enum { TM_SAFE = 1, TM_SHOT = 2 };          /* cannot be hit; a ki blast of theirs is out */

typedef struct {
    uint8_t frames;          /* how long this input was held, 1..99 */
    uint16_t buttons;        /* port bits, active high; the stick's ways are the D-pad's */
} ThRow;
typedef struct { uint8_t kind, mark, len; } ThCell;      /* len: written on the last frame of a part, how long it was */

/* the pause menu: two pages, a row each TP_DY down (in the port's 1280 x 720) */
enum { TP_X = 96, TP_W = 640, TP_NAME = 330, TP_Y = 122, TP_DY = 45, TP_H = 39, TP_TAB_X = 148, TP_TAB_Y = 58, TP_TAB_H = 40, TP_TAB_W = 492 };
enum { TP_GAME, TP_TOOLS };
/* the first page is the game's own pause, by its cursor; the second is the port's */
enum { TG_CONTINUE, TG_CPU, TG_LEVEL, TG_KI, TG_COUNTER, TG_ROLL, TG_DISPLAY, TG_RESET, TG_SKILLS, TG_FIGHTER, TG_MAIN, TG_N };
enum { TT_METER, TT_INPUTS, TT_SAFE, TT_RECORD, TT_PLAY, TT_REVERSAL, TT_BLOCK, TT_RESET, TT_ICONS, TT_N };

/* a move of the fighter's, as the game's list has it: each blow its way (1 up, 2 right, 4 down, 8 left), its buttons (port bits) and what it is */
enum { TH_BLOWS = 16, TH_MOVES = 11 };
enum { TB_CHARGE = 0x80, TB_THROUGH = 0x20, TB_CRUSH = 0x10, TB_NOGUARD = 0x100, TB_NODODGE = 0x200, TB_NOWARP = 0x400 };
typedef struct {
    uint8_t n, dash, dim, ki;           /* dash: the way twice first; dim: not to be done as he is now; ki: the bars it takes */
    struct { uint8_t way, guard; uint16_t buttons, is; } b[TH_BLOWS];
} ThMove;
enum { TA_NONE, TA_SURE, TA_MOVES };
/* the two small windows over the pause: "are you sure" and the list of moves (a row each TV_DY down) */
enum { TW_W = 460, TW_H = 190, TW_X = 640 - TW_W / 2, TW_Y = 262, TW_BW = 190, TW_BH = 46, TW_BY = TW_Y + 118, TW_BX = TW_X + 30, TW_BDX = TW_W - 60 - TW_BW };
enum { TV_X = 96, TV_W = 760, TV_Y = 122, TV_DY = 45, TV_H = 39 };

typedef struct {
    int on;
    int replay;                         /* 0 the training, 1 a kept fight being seen: every step's pads as they were pressed */
    int show_in, show_meter;            /* (a replay's own choice: L1) */
    int rows[2];
    ThRow row[2][TH_ROWS];              /* [0] newest */
    ThCell cell[2][TH_PIPS];
    int at, running;                    /* the newest frame's cell, -1 none; still counting */
    int startup[2], total[2];           /* 0: nothing to say */
    int advantage, have_adv;            /* player 1's */
    int code[2][4];                     /* each one's last blow: who, act, which of the step's, what it took (the Painel's "dano por hit") */
    int menu, page, sel;                /* the pause menu is up; its page and row */
    int val[TG_N];                      /* what the game's rows are set to */
    int chr[2], costume[2], form[2];    /* who fights, as they are */
    int invuln, recording, playing, reversal, block, rec_len;
    int ask, ask_row, ask_no, dark;     /* TA_*: what is asked, for which row, on its NO; dark: 0 to 255, going away */
    int mv_n, mv_at, mv_top;            /* the moves: how many, the one under the cursor, the first one seen */
    ThMove mv[TH_MOVES], kept;          /* kept: the one that stays on the screen, .n 0 none */
    uint16_t kept_done;                 /* its blows already done */
    uint8_t track[TH_TRACK];            /* the recording: 1 a direction, 2 a button, in each part of it */
} ThView;

void trainhud_step(uint8_t *m, int fight);
void trainhud_guard(int side);
void trainhud_blow(int side, int by, int act, int blow, int lost);
int trainhud_on(void);
void trainhud_view(ThView *out);
int trainhud_lent(void);                   /* the player's buttons go to the dummy */
/* any other fight's pause, and the menu after a fight: the game's go on unseen under it (thor/ui_train.h draws it) */
enum { PW_CONTINUE, PW_1, PW_AGAIN, PW_RETRY, PW_MOVES, PW_FIGHTER, PW_MAIN, PW_7, PW_N, PW_ROWS = 6 };
enum { PW_W = 372, PW_X = 640 - PW_W / 2, PW_HEAD = 62, PW_DY = 50, PW_H = 42, PW_FOOT = 48 };
#define PW_Y(n) (360 - (PW_HEAD + (n) * PW_DY + PW_FOOT) / 2)
typedef struct {
    uint32_t at;                        /* when it was last there */
    int up, after, who, n, sel;         /* after: the fight is over; who: the player who stopped it, -1 */
    uint8_t row[PW_ROWS];               /* PW_* */
    int ask, ask_row, ask_no;           /* as in ThView */
    int mv_n, mv_at, mv_top;
    ThMove mv[TH_MOVES];
} PauseView;
int pause_view(PauseView *out);
int pause_on(void);
int trainhud_menu(int *page, int *sel);
int trainhud_ask(int *at, int *n);                         /* TA_*: the window over it; its cursor and rows */
int trainhud_quits(void);                                 /* the pause asks whether to leave for the main menu */
uint32_t trainhud_leave(int running, uint32_t step);      /* pad.c: the buttons that take the training to the main menu, by its own pause */   /* the pause menu is up */
int trainhud_live(int page, int row, const int *val);     /* the row can be chosen */
#endif
