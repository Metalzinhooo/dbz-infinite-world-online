/* Online play: rooms on the network and both players' pads in lockstep (runtime/netplay.c). */
#ifndef NETPLAY_H
#define NETPLAY_H
#include <stdint.h>

enum { NP_IDLE, NP_HOSTING, NP_JOINING, NP_CONNECTED, NP_PLAYING, NP_FAILED, NP_LOST };
#define NP_PORT 7777
#define NP_NAME 12            /* a player's name, its end included */
#define NP_ROOMS 32
#define NP_SERVER "wss://domestic-reassure-improvise.ngrok-free.dev"   /* the rooms' server of who has not set one */

typedef struct { char name[NP_NAME], addr[16]; int port; uint32_t id; int net; } NpRoom;   /* net: the server's, no address */
typedef struct { uint32_t addr, len; } NpRegion;

void np_name(const char *name);                          /* this player's name, for the rooms and the other player */
void np_delay(int steps);                                /* the host's: steps between a press and its effect, 1 to 8 */
void np_host(int port, int visible);                     /* opens a room (returns at once; np_state tells) */
void np_join(const char *addr, int port);                /* asks for a room (the same) */
void np_join_net(uint32_t id);                           /* asks for a room of the server's */
void np_server(const char *host_port);                   /* the rooms' server (Servidor/salas.py), "": none */
int np_server_state(void);                               /* 0: none, 1: not heard yet, 2: it answers, -1: it does not */
void np_quick(int port);                                 /* joins a room (local network or server), or opens one and waits */
void np_cancel(void);                                    /* closes whatever is open */
int np_state(void);
int np_is_host(void);
const char *np_error(void);                              /* what went wrong, for NP_FAILED and NP_LOST */
const char *np_peer(void);                               /* the other player's name, once connected */
int np_ping_ms(void);                                    /* -1: not known */
void np_browse(int on);                                  /* looks for rooms on the local network and the server */
int np_rooms(NpRoom *out, int max);
const char *np_local_addr(void);
/* Both players' game threads, at the same place of the game: waits for the other, the host's regions of main memory
   copied to the other, then the pads go in lockstep. 0: it failed (np_error). */
int np_begin(const NpRegion *r, int n);
void np_note_state(uint32_t hash);                       /* (a fight's state this step: compared with the other's) */
uint32_t np_step(void);                                  /* steps of the match so far */
int np_left(void);                                       /* the other player is gone and the duel still on: pad 2 stays in, idle (the
                                                            game would wait for it for ever), until np_cancel */
int np_pause(int running, int paused);                   /* the match was lost: press START now (until the fight is paused, once) */
int np_desync_step(void);                                /* the step the two games parted at, 0: they have not */

int netplay_active(void);                                /* the pads come from here */
void netplay_step(void);                                 /* the game reads port 0: the next step's pads */
uint32_t netplay_buttons(int port);                      /* active high, PS2 bit order */
void netplay_sticks(int port, uint8_t out[4]);
#endif
