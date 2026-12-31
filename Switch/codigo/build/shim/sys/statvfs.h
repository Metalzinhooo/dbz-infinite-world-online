#pragma once
#include_next <sys/statvfs.h>
#include <errno.h>
static inline int fstatvfs(int fd, struct statvfs *s) { (void)fd; (void)s; errno = ENOSYS; return -1; }
