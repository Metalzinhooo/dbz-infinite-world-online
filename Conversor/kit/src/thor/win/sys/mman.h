/* Windows: memory, nothing else of mmap's is used */
#ifndef THOR_WIN_MMAN
#define THOR_WIN_MMAN
#include <stdlib.h>
enum { PROT_READ = 1, PROT_WRITE = 2, MAP_PRIVATE = 2, MAP_ANONYMOUS = 32 };
#define MAP_FAILED ((void *)-1)
static inline void *mmap(void *a, size_t n, int p, int f, int fd, long o) { (void)a; (void)p; (void)f; (void)fd; (void)o; void *q = calloc(1, n); return q ? q : MAP_FAILED; }
static inline int munmap(void *a, size_t n) { (void)n; free(a); return 0; }
#endif
