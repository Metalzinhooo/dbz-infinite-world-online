/* Windows: what the sources take from POSIX and MinGW lacks (included before every file there) */
#ifndef THOR_WIN_COMPAT
#define THOR_WIN_COMPAT
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <io.h>
#include <time.h>
#include <unistd.h>
#include <pthread.h>
#include <direct.h>
#include <sys/types.h>
#include <sys/stat.h>
#define mkdir(path, mode) _mkdir(path)
#define rename(a, b) thor_rename(a, b)
#define usleep(us) plat_sleep_us((uint32_t)(us))
#define nanosleep(t, r) (plat_sleep_us((uint32_t)((t)->tv_sec * 1000000 + (t)->tv_nsec / 1000)), 0)
void plat_sleep_us(uint32_t us);
int thor_rename(const char *from, const char *to);   /* over a file already there too */
long thor_pread(int fd, void *buf, size_t n, uint64_t off);
#define pread(fd, buf, n, off) thor_pread(fd, buf, n, off)
int setenv(const char *name, const char *value, int over);
void thor_crash_note_install(const char *dir);   /* win.c: a crash noted in <dir>/crash.txt */
#endif
