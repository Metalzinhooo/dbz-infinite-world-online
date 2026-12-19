#ifndef THOR_H
#define THOR_H
/* the AYN Thor's top screen; the bottom one is in panel.h */
enum { THOR_TOP_W = 1920, THOR_TOP_H = 1080 };
void thor_thread_setup(void);    /* each game thread's floating-point mode */
void thor_fatal_text(void);      /* the runtime stopped: tell the player */
extern int g_thor_disc;          /* Android: the disc image already opened (-1 none) */
int thor_open(const char *path); /* a file to read; "disc.iso" is g_thor_disc when there is one */
#endif
