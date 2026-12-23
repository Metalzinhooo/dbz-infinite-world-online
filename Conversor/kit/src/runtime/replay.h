/* The fights played or watched, kept in files (runtime/replay.c) and seen again (netplay.c np_replay). */
#ifndef REPLAY_H
#define REPLAY_H
#include <stdint.h>
enum { RP_LIST = 100 };       /* the newest ones are kept */
typedef struct {
    char magic[4];
    uint32_t version, steps, crc;
    int64_t when;
    char names[2][12];
    int16_t chars[2];         /* of the last fight */
    uint8_t flags, delay, votes, by_server, fights, wins[2], skins;       /* skins: what each wore at the start, 4 bits */
} RpHead;
typedef char rp_head_size[sizeof(RpHead) == 64 ? 1 : -1];
typedef struct { RpHead h; char file[24]; } RpItem;

/* writing: what who watches is sent, in the same frames (type, length in 3 bytes, data) */
void rp_begin(const RpHead *h);
void rp_put(uint8_t type, const void *p, uint32_t n);
void rp_pads(const void *two_pads);       /* a step: 2 x 8 bytes */
void rp_fight(int c0, int c1);
void rp_won(int side);                    /* -1: neither */
void rp_end(void);                        /* kept, if there was a fight in it */
uint32_t rp_version(void);                /* the one this game can see (netplay.c) */
/* reading */
int rp_list(RpItem *out, int max);        /* the newest first */
void rp_remove(const char *file);
uint8_t *rp_read(const char *file, RpHead *h, uint32_t *n);   /* the frames, to free(); NULL: not one of ours, or damaged */
#endif
