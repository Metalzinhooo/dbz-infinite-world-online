#pragma once
/* mmap de mentira: so leitura de arquivo e memoria anonima. */
#include <errno.h>
#include <stdlib.h>
#include <malloc.h>
#include <string.h>
#include <sys/types.h>
#include <unistd.h>
#define PROT_NONE 0
#define PROT_READ 1
#define PROT_WRITE 2
#define PROT_EXEC 4
#define MAP_SHARED 1
#define MAP_PRIVATE 2
#define MAP_FIXED 0x10
#define MAP_ANON 0x20
#define MAP_ANONYMOUS 0x20
#define MADV_DONTNEED 4
#define MAP_FAILED ((void *)-1)
static inline void *mmap(void *a, size_t n, int prot, int flags, int fd, off_t off) {
  (void)a;
  if ((flags & MAP_SHARED) && (prot & PROT_WRITE)) { errno = ENOSYS; return MAP_FAILED; }
  char *p = (char *)memalign(4096, n ? n : 1);
  if (!p) { errno = ENOMEM; return MAP_FAILED; }
  memset(p, 0, n);
  if (!(flags & MAP_ANON)) {
    off_t old = lseek(fd, 0, SEEK_CUR);
    lseek(fd, off, SEEK_SET);
    size_t got = 0;
    while (got < n) { ssize_t r = read(fd, p + got, n - got); if (r <= 0) break; got += (size_t)r; }
    lseek(fd, old, SEEK_SET);
  }
  return p;
}
static inline int munmap(void *p, size_t n) { (void)n; free(p); return 0; }
static inline int mprotect(void *p, size_t n, int f) { (void)p; (void)n; (void)f; return 0; }
static inline int madvise(void *p, size_t n, int f) { (void)p; (void)n; (void)f; return 0; }
