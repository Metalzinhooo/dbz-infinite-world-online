/* Compiled with musl's headers (zig has them) and linked with Android's C library: on arm64 the types are the same but
   for the few below. (-include, before everything) */
#pragma once
#define _GNU_SOURCE
#include <errno.h>
#undef errno
extern int *__errno(void);
#define errno (*__errno())
#include <netdb.h>
struct iw_addrinfo {           /* Android's has the name before the address */
    int ai_flags, ai_family, ai_socktype, ai_protocol;
    socklen_t ai_addrlen;
    char *ai_canonname;
    struct sockaddr *ai_addr;
    struct iw_addrinfo *ai_next;
};
int iw_getaddrinfo(const char *, const char *, const struct iw_addrinfo *, struct iw_addrinfo **) __asm__("getaddrinfo");
void iw_freeaddrinfo(struct iw_addrinfo *) __asm__("freeaddrinfo");
#define addrinfo iw_addrinfo
#define getaddrinfo iw_getaddrinfo
#define freeaddrinfo iw_freeaddrinfo
