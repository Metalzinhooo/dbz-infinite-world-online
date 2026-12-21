/* What the ONLINE menu (online_menu.c) and the menu after a fight (rematch.c) draw with: pictures of our own in a texture
   pack of the game's format, shown by the game's own sprites. */
#ifndef ONLINE_GFX_H
#define ONLINE_GFX_H
#include "game.h"
#include <string.h>
#include "rt.h"
#include "target.h"
#include "online_text.h"

#define GPA(o) ((IW_GP - (o)) & (IW_RAM_SIZE - 1u))
#define FN(a) void a(CPU *restrict c, uint8_t *restrict m)
enum { SND_MOVE = 2, SND_OK = 3, SND_BACK = 5, SND_NO = 6 };

/* ---- the game's memory ---- */
extern uint8_t *og_m;
static inline uint32_t adr(uint32_t a) { return a & (IW_RAM_SIZE - 1u); }
static inline uint32_t rd(uint32_t a) { uint32_t v; memcpy(&v, og_m + adr(a), 4); return v; }
static inline void wr(uint32_t a, uint32_t v) { memcpy(og_m + adr(a), &v, 4); }
static inline uint32_t rd16(uint32_t a) { uint16_t v; memcpy(&v, og_m + adr(a), 2); return v; }
static inline void wr16(uint32_t a, uint32_t v) { uint16_t w = (uint16_t)v; memcpy(og_m + adr(a), &w, 2); }

typedef struct {         /* a queued sprite */
    float rot;
    uint32_t flags, blend, clamp, pack, base;
    int16_t tex, sub;
    uint32_t rgb;
    float x, y, z, one, l, t, r, b, u0, v0, u1, v1, col[4];
} Spr;
_Static_assert(sizeof(Spr) == 0x60, "a sprite of the game's");

enum { N_BIG = 6, N_ROW = 22, N_TINY = 44, SLOTS = N_BIG + N_ROW + N_TINY, PX_BIG = 0x5c00, PX_ROW = 0x2c00, PX_TINY = 0x1a00,
       PACK_HEAD = 0x20 + 4 * SLOTS + 0x30 * SLOTS, LIST_MAX = 560, SPR_MAX = 220, KEY_BASE = 0x4000 };
#define SLOT_EXTRA (0x20u + 0x20u + 0x400u)
#define A16(v) (((v) + 15u) & ~15u)
#define OFF_SLOTS A16(PACK_HEAD)
#define OFF_LIST (OFF_SLOTS + SLOTS * SLOT_EXTRA + N_BIG * PX_BIG + N_ROW * PX_ROW + N_TINY * PX_TINY)
#define OFF_SPR A16(OFF_LIST + LIST_MAX * 8u)
#define BLOCK_SIZE (OFF_SPR + SPR_MAX * 0x60u + 64u)
enum { PIC_EMBLEM = 100, PIC_BAR, PIC_ARROW, PIC_GLOW, PIC_COVER, PIC_QUESTION, PIC_FILL };   /* PIC_FILL: one colour, 0xRRGGBB     /* styles that are no lettering: the text is a number */
enum { ARROW_W = 48, ARROW_H = 32 };
extern uint32_t og_block;                /* in the game's heap, for as long as the menu that has it is */
extern uint32_t og_draws;
typedef struct { char text[110]; int style, w, h, used; uint32_t last; } Slot;
extern Slot og_slot[SLOTS];
void og_pack(void);                                    /* an empty pack at og_block */
int og_text(const char *s, int style, int max_w);      /* the slot with that picture, drawn if none has it; -1: none free */
void og_spr(Spr *s, int slot, float k);
void og_sound(CPU *restrict c, uint8_t *restrict m, int n);
#endif
