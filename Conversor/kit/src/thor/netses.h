/* The menus' conversation with the server (runtime/netses.c): one connection, open while the ONLINE pages are in use and
   through the matches entered from them. The commands and answers are those of Servidor/sessao.py. */
#ifndef NETSES_H
#define NETSES_H
#include <stdint.h>

/* the answers of several lines, the last one of each kept */
enum { SES_PROF, SES_LAST, SES_TOP, SES_SEASON, SES_FRIENDS, SES_ROOMS, SES_MATCHES, SES_LOBBIES, SES_THRONES, SES_LOBBY, SES_CARD, SES_FOUND, SES_SHOP, SES_GOALS, SES_CHESTS, SES_BOX, SES_LSEE, SES_BALLS, SES_N };
typedef struct { uint32_t serial; int n; char head[320]; char line[200][128]; } SesBlock;   /* serial 0: none came yet */

void ses_on(int on);                        /* 1; 2 the same away from the ONLINE pages, for the friends' invitations: it gives way to the same account in another game */
int ses_state(void);                        /* 0 off, 1 connecting, 2 on, -1 it failed (tried again by itself) */
/* an account made (make) or entered by its password, by the thread; then ses_account says 1 busy, 2 done, -1 refused (text: why,
   or the account's name at the server), once */
void ses_enter(int make, const char *name, const char *password);
int ses_account(char *text, int max);
const char *ses_error(void);
uint32_t ses_links(void);                   /* how many times it has connected: asks made before are lost */
void ses_ask(const char *fmt, ...);         /* a command, its line's end left out */
const SesBlock *ses_block(int which);       /* (the game's thread) the last answer of that kind */
uint32_t ses_copy(int which, SesBlock *to);  /* (any thread) the last answer copied, when its serial is not to's; its serial */
int ses_said_ui(char *out, int max);        /* the next OK or NO while the port's own screens are up (ui_up) */
void ses_forget(int which);                 /* ... waits for a new one */
int ses_said(char *out, int max);           /* 1: the next "OK X", "NO REASON" or "LX WHY" not read yet */
int ses_match(char mid[12], char token[20]);   /* 1: the lobby gave this player a fight */
int ses_call(char *out, int max);           /* 1: the next line about an invitation: INV, INVGO, INVOFF, INVNO */
int ses_chat(int back, char *out, int max); /* the chat's line, 0 the last: "hh:mm|id|name|text"; 0: none */
uint32_t ses_chats(void);                   /* lines so far */
int ses_field(const char *line, int i, char *out, int max);   /* the i-th of the fields between '|'; 0: none */
int ses_int(const char *line, int i);
/* typing: while g_ses_typing the keyboard writes instead of playing (thor/app_sdl.c) */
extern volatile int g_ses_typing;
void ses_type(const char *utf8);            /* (the window's thread) letters, "\b", "\n" or "\x1b" */
int ses_typed(void);                        /* (the game's thread) the next one, 0: none */
int ses_hud(char *out, int max);            /* a line over the picture during a match, 0: nothing to say */
extern volatile int g_ses_show_ping;
#endif
