/* The vote for the stage in a match online (runtime/stagevote.c). */
#ifndef STAGEVOTE_H
#define STAGEVOTE_H
#include <stdint.h>
#define SV_CAN 0x40u              /* (in the low byte of the guest's delay, that nobody reads) this game knows the vote */
#define SV_MARK 0xfffffff0u       /* the place of a region that is none: the match has the vote */
void sv_reset(void);
void sv_step(uint32_t *b0, uint8_t *s0, uint32_t *b1, uint8_t *s1, int side, uint32_t step);
#endif
