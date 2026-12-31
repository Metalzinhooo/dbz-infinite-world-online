#pragma once
#include_next <sys/resource.h>
#include <errno.h>
#include <sys/types.h>
typedef unsigned long rlim_t;
struct rlimit { rlim_t rlim_cur, rlim_max; };
#define RLIMIT_CORE 4
#define RLIMIT_DATA 2
#define RLIMIT_RSS 5
#define RLIMIT_AS 9
#define RLIMIT_STACK 3
static inline int getrlimit(int r, struct rlimit *l) { (void)r; l->rlim_cur = l->rlim_max = ~0ul; return 0; }
static inline int setrlimit(int r, const struct rlimit *l) { (void)r; (void)l; return 0; }
static inline pid_t wait4(pid_t p, int *s, int o, struct rusage *u) { (void)p; (void)s; (void)o; (void)u; errno = ENOSYS; return -1; }
