/* Online play: rooms on the network and both players' pads in lockstep (runtime/netplay.c). */
#ifndef NETPLAY_H
#define NETPLAY_H
#include <stdint.h>

enum { NP_IDLE, NP_HOSTING, NP_JOINING, NP_CONNECTED, NP_PLAYING, NP_FAILED, NP_LOST };
#define NP_PORT 7777
#define NP_NAME 12            /* a player's name, its end included */
#define NP_ROOMS 32
#define GAME_VERSION "2.0.5"      /* this game's, as VERSION in launcher.py */
void np_look_latest(void);                /* asks the server now and then which version is the newest */
const char *np_latest(void);              /* the one that is out and newer than this, "": none that is known */
int np_must_update(void);                 /* ... and the server takes only that one */
unsigned np_version(void);                /* the online protocol: both players and the server must have the same */
#define NP_SERVER "wss://domestic-reassure-improvise.ngrok-free.dev"   /* the rooms' server of who has not set one */

typedef struct { char name[NP_NAME], addr[16]; int port; uint32_t id; } NpRoom;   /* (of the local network) */
typedef struct { uint32_t addr, len; } NpRegion;

void np_name(const char *name);                          /* this player's name, for the rooms and the other player */
void np_delay(int steps);                                /* the host's: steps between a press and its effect, 1 to 8 (the server sets its own) */
void np_host(int port, int visible, const char *title, const char *pass);   /* opens a room (returns at once; np_state tells) */
void np_join(const char *addr, int port);                /* asks for a room (the same) */
void np_join_net(const char *room, const char *pass);    /* asks for a room of the server's: its id or its code */
void np_ranked(void);                                    /* waits for a ranked fight */
void np_enter(const char *mid, const char *token);       /* goes to the fight a lobby gave */
void np_watch(const char *mid);                          /* watches a fight */
int np_waited(int *others);                              /* seconds in the queue; how many are in it */
const char *np_code(void);                               /* our room's code at the server, "": it has none yet */
const char *np_player(int i);                            /* (watching) the two names */
const char *np_side_name(int side);                      /* who is 1P (0) and 2P (1) */
void np_direct(int on);   /* the pads straight to the other player too (the default) */
void np_near(int on);                                    /* the queues: rivals of this player's region only */
const char *np_mid(void);                                /* the match's number at the server */
int np_watching(void);
int np_replay(const char *file);                         /* sees a kept fight (replay.h), as if watching it; 0: it cannot be */
int np_replaying(void);
int np_replay_fast(void);
int np_replay_show(void);                                /* what L1 chose of a replay: bit 0 the commands, bit 1 the frame meter */
int np_fight_state(void);                                /* 3: the fighting itself; -1 none */
int np_watchers(void);
int np_by_server(void);      /* the match goes by the server */
int np_one_fight(void);                                  /* the match is a single fight: after it, the main menu */
int np_is_ranked(void);
int np_quick_match(void);                                /* a partida rapida */
int np_again(void);                                      /* the two capsules that bring a fighter back to life count in this match (balance.c) */
int np_comp(void);                                       /* the rules of ours in this match: 0 none, 1 the mod's (not in use), 2 a tournament's */
/* a room's own rules, in one number (Servidor/regras.py): 0 the tournament's of every match */
enum { NR_LIFE, NR_TIME, NR_CAPS, NR_FORMS, NR_SHIPS, NR_STAGE, NR_WINS, NR_STYLE, NR_KI, NR_N };
static inline uint32_t nr_mask(int i, int *at) { static const uint8_t k[NR_N][2] = {{0, 3}, {3, 3}, {6, 1}, {7, 1}, {8, 1}, {9, 4}, {13, 2}, {15, 1}, {16, 1}}; *at = k[i][0]; return (1u << k[i][1]) - 1u; }
static inline int nr_get(uint32_t w, int i) { int at; const uint32_t m = nr_mask(i, &at); return (int)(w >> at & m); }
static inline uint32_t nr_set(uint32_t w, int i, int v) { int at; const uint32_t m = nr_mask(i, &at); return (w & ~(m << at)) | ((uint32_t)v & m) << at; }
static inline int nr_bars(uint32_t w) { const int v = nr_get(w, NR_LIFE); return v ? v : 5; }
static inline int nr_secs(uint32_t w) { static const short k[8] = {180, 60, 90, 120, 300, 180, 180, 180}; return k[nr_get(w, NR_TIME)]; }
uint32_t np_rules(void);                                 /* those of this match */
int np_score(int won[2]);                                /* a table's set: the wins of each side; how many decide it, 0 none */
void np_hunt(int balls);                                 /* the Sphere Hunt's queue: so many of the Discord's dragon balls at stake */
#define ONLINE_BARS 5                                    /* the health every fighter has in a match (runtime/balance.c, secret.c) */
int np_leaving(void);
uint32_t np_leave_buttons(int menu);
int np_fight_over(void);      /* runtime/tasks.c */
int rematch_up(void);         /* runtime/rematch.c */
int np_finished(void);                                   /* the match is over: nothing to go back to the characters for */
/* After each fight, one menu for both players (runtime/rematch.c). The server decides (Servidor/decisao.py); in a room
   of the local network, the host's game does. */
enum { NV_REMATCH, NV_CHANGE, NV_LOBBY, NV_MAIN, NV_NONE = 255 };
typedef struct {
    int known;                                           /* this menu's board came: the rest is the judge's word */
    int side, row[2], ok[2], open[2];                    /* side: this game's, -1 who watches */
    int secs, left, allowed, other;                      /* left: rematches, NV_NONE no limit; allowed: a bit for each row; other: what the other
                                                            player may choose (who watches: allowed the first one's, other the second's) */
    int flow, now, choice[2];                            /* flow -1: not decided yet; now: this is the step it takes effect */
} NpVote;
int np_votes(void);
void np_vote(NpVote *v);
void np_vote_set(int row, int ok);                       /* this player's arrow, each step: told when it changes */
void np_vote_done(int flow);                             /* the decision is carried out */
int np_points(int p[7]);                                 /* a ranked fight's points, told once it is counted: each side's, how much of it is a
                                                            bonus, its placement fights (0: placed), and how many there are. 0: not told */
int np_winner(void);                                     /* 0, 1, -1 (none) of the last fight */
int np_in_fight(void);
int np_giving_up(void);                                  /* START held in a fight: the seconds until it is given up */
int np_away(void);                                       /* seconds left for the other player to come back; below 0: for us */
void np_fight(int on, int state, int winner, int kind, int c0, int c1, int stage, float hp0, float hp1, uint32_t hash);
/* the server, for the menus (runtime/netses.c): a connection with this player known to it, -1: err says why; lines of text */
int64_t np_login(char *err, int n);
int np_has_server(void);
int np_account_id(char id[8]);  /* the account this computer has a key to, its id; 0 none */
int np_has_account(void);       /* this computer has a key to an account at the server */
void np_forget_account(void);
int np_account(int make, char name[NP_NAME], const char *password, char *err, int n);   /* waits for the server */
int np_say(int64_t s, const char *t);
int np_line(int64_t s, char *out, int max, uint32_t ms);   /* 1: a line, 0: nothing in that time, -1: gone */
void np_hang_up(int64_t s);
void np_server(const char *host_port);                   /* the rooms' server (Servidor/salas.py), "": none */
int np_server_state(void);                               /* 0: none, 1: not heard yet, 2: it answers, -1: it does not */
void np_quick(int port);                                 /* joins a room (local network or server), or opens one and waits */
void np_cancel(void);                                    /* closes whatever is open */
int np_state(void);
int np_is_host(void);
int np_searching(void);                                  /* waiting for a rival: a quick match or the ranked queue */
int np_search_ranked(void);                              /* ... the ranked queue */
void np_presence_tick(void);                             /* Discord Rich Presence (Windows), each frame */
const char *np_error(void);                              /* what went wrong, for NP_FAILED and NP_LOST */
const char *np_peer(void);                               /* the other player's name, once connected */
int np_ping_ms(void);                                    /* -1: not known */
int np_slow_rival(void);                                 /* 1 while the player is to be told that the other's game is slow */
void np_browse(int on);                                  /* looks for rooms on the local network */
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

int np_full(void);                                      /* a match where both choose among every skill */
int netplay_active(void);                                /* the pads come from here */
void netplay_step(void);                                 /* the game reads port 0: the next step's pads */
uint32_t netplay_buttons(int port);                      /* active high, PS2 bit order */
void netplay_sticks(int port, uint8_t out[4]);
#endif
