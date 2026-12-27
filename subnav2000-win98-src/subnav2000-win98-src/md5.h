/*
 * md5.h — RFC 1321 MD5 autonomo (zero dipendenze CryptoAPI/BCrypt su Win98)
 */
#ifndef NAVI98_MD5_H
#define NAVI98_MD5_H

#include <stddef.h>

typedef struct {
    unsigned int   state[4];
    unsigned int   count[2];
    unsigned char  buffer[64];
} NaviMD5Ctx;

void navi_md5_init(NaviMD5Ctx *ctx);
void navi_md5_update(NaviMD5Ctx *ctx, const unsigned char *data, size_t len);
void navi_md5_final(NaviMD5Ctx *ctx, unsigned char digest[16]);

/* Calcola direttamente il digest esadecimale minuscolo (32 char + '\0') */
void navi_md5_hex(const char *input, char out_hex[33]);

/* Genera salt alfanumerico per Subsonic (compatibile Win98 + opzionale RtlGenRandom su XP+) */
void navi_subsonic_make_salt(char out_salt[17]);

#endif /* NAVI98_MD5_H */
