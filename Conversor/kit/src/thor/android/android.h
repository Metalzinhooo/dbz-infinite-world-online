/* What Android's Java does for the runtime (app_android.c, java/.../Net.java). */
#pragma once
#include <stddef.h>
int android_wss(const char *host);                                    /* a socket joined to wss://host/, -1: no */
int android_seal(const char *text, char *out, size_t max);            /* ciphered by the phone, in hexadecimal. 1: done */
int android_unseal(const char *hex, char *out, size_t max);
