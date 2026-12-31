#pragma once
#define EX_OK 0
#define EX_USAGE 64
#define EX_DATAERR 65
#define EX_NOINPUT 66
#define EX_NOUSER 67
#define EX_NOHOST 68
#define EX_UNAVAILABLE 69
#define EX_SOFTWARE 70
#define EX_OSERR 71
#define EX_OSFILE 72
#define EX_CANTCREAT 73
#define EX_IOERR 74
#define EX_TEMPFAIL 75
#define EX_PROTOCOL 76
#define EX_NOPERM 77
#define EX_CONFIG 78
#ifndef __ASSEMBLER__
/* Faltas do newlib, incluidas em todo arquivo. */
#define _POSIX_ARG_MAX 4096
#define SA_NODEFER 0
#define SA_RESETHAND 0
#ifndef SA_ONSTACK
#define SA_ONSTACK 0
#endif
#endif
