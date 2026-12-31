/* The server's rules (the Painel's "Regras do server"): the damage and the capsules of a match online, changed there with no new
 * version. Lines of the server's to the game that hosts, "TUNE n,n,..." and then "TUNE+ a-b,..." (greens let in) and "TUNE- a-b,..."
 * (capsules locked out), each shorter than a line may be; the other game, who watches and the replay
 * have it from that one (netplay.c). The numbers and their order are Servidor/tune.py's, and these are what is used with no line. */
#ifndef TUNE_H
#define TUNE_H
#include <stdint.h>
enum { T_BARS, T_ULT, T_ULT5, T_TWO, T_ONE, T_TEN, T_TIRES, T_REST, T_STRING, T_STRING_REST, T_RESETS, T_FORM, T_TRIPLE, T_CHAINED, T_N };
#define TUNE_DEFAULTS {5, 1000, 1200, 500, 250, 600, 50, 20, 320, 100, 3, 50, 40, 60}
#define TUNE_CAPS 2048
typedef struct { int16_t v[T_N]; uint8_t on[TUNE_CAPS / 8], off[TUNE_CAPS / 8]; } Tune;    /* a bit for each capsule's number */
const Tune *np_tune(void);                               /* this match's, NULL: none */
static inline int tune_has(const uint8_t *set, int id) { return id > 0 && id < TUNE_CAPS && set[id >> 3] >> (id & 7) & 1; }
#endif
