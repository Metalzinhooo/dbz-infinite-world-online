/* The three presets: for each fighter an ultimate, two powers and up to two green capsules, kept on this device and picked in
   the selection. */
#ifndef PRESETS_H
#define PRESETS_H
enum { PRESETS = 3, PRE_SLOTS = 5 };              /* the ultimate, the two powers, the two greens */
typedef struct { short first, shop; unsigned char levels, kind, ki; const char *name, *say; } Caps;      /* (presets_data.h) */
const Caps *caps_of(int first);                   /* NULL: none */
int caps_again(int first);                        /* it brings him back to life: locked in a ranked match (balance.c) */
int caps_first(int shop);                         /* a capsule's number in the shop, at any level -> its first; 0 none */
void caps_give_all(void);                         /* (ux.c, outside fights) */
int caps_level(const Caps *c);                    /* the highest one the player has, 0 none */
int caps_list(int chr, int slot, const Caps **out, int max);      /* what may go there */
int preset_get(int n, int chr, int set[PRE_SLOTS]);               /* 0: not touched, his own as the game has them */
const Caps *preset_put(int n, int chr, int slot, int first);      /* first 0: empty. Saved at once; what had to leave for it, NULL nothing */
void preset_clear(int n, int chr);                /* back to his own */
#endif
