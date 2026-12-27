/* Training fight display in the Street Fighter 6 style: input history and frame meter. */
#ifndef TRAINHUD_H
#define TRAINHUD_H
#include <stdint.h>

enum { TH_ROWS = 14, TH_PIPS = 80 };
enum { TH_NONE, TH_START, TH_ACTIVE, TH_RECOVER, TH_STUN, TH_SHOT, TH_INVULN };

typedef struct {
    uint8_t frames;          /* how long this input was held, 1..99 */
    uint16_t buttons;        /* port bits, active high */
    uint8_t stick;           /* left stick in bits 0..3, right stick in bits 4..7: up, right, down, left */
} ThRow;

typedef struct {
    int on;
    int rows[2];
    ThRow row[2][TH_ROWS];   /* [0] newest */
    uint8_t pip[2][TH_PIPS]; /* [0] oldest */
    int startup[2], total[2];
    int advantage, have_adv;
    float wx[2];             /* fighter world x, for placing the history beside them */
    int menu, sel, invuln, recording, playing, reversal, block, rec_len;
} ThView;

void trainhud_step(uint8_t *m, int fight);
void trainhud_blow(const uint8_t *m, uint32_t who);
void trainhud_boxes(const uint8_t *m, uint32_t who, int shot);
void trainhud_guard(int side);
int trainhud_on(void);
int trainhud_hide(const uint8_t *m);
void trainhud_view(ThView *out);
uint32_t trainhud_port0(uint32_t b);
int trainhud_port1(void);
uint32_t trainhud_port1_buttons(void);
void trainhud_sticks(int port, uint8_t st[4]);
int trainhud_pause_page(void);
int trainhud_pause_sel(void);
int trainhud_pause_up(void);
#endif
