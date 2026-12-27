/*
 * md5.c — Implementazione RFC 1321 MD5 compatibile ANSI C89/C99 e Win98 FE/SE
 * Nessun uso di SSE2, BCrypt o CryptoAPI moderne.
 */
#include "md5.h"
#include "config.h"
#include <windows.h>
#include <string.h>
#include <stdio.h>

static unsigned int rotl32(unsigned int x, unsigned int n) {
    return (x << n) | (x >> (32U - n));
}

static const unsigned int K[64] = {
    0xd76aa478U,0xe8c7b756U,0x242070dbU,0xc1bdceeeU,
    0xf57c0fafU,0x4787c62aU,0xa8304613U,0xfd469501U,
    0x698098d8U,0x8b44f7afU,0xffff5bb1U,0x895cd7beU,
    0x6b901122U,0xfd987193U,0xa679438eU,0x49b40821U,
    0xf61e2562U,0xc040b340U,0x265e5a51U,0xe9b6c7aaU,
    0xd62f105dU,0x02441453U,0xd8a1e681U,0xe7d3fbc8U,
    0x21e1cde6U,0xc33707d6U,0xf4d50d87U,0x455a14edU,
    0xa9e3e905U,0xfcefa3f8U,0x676f02d9U,0x8d2a4c8aU,
    0xfffa3942U,0x8771f681U,0x6d9d6122U,0xfde5380cU,
    0xa4beea44U,0x4bdecfa9U,0xf6bb4b60U,0xbebfbc70U,
    0x289b7ec6U,0xeaa127faU,0xd4ef3085U,0x04881d05U,
    0xd9d4d039U,0xe6db99e5U,0x1fa27cf8U,0xc4ac5665U,
    0xf4292244U,0x432aff97U,0xab9423a7U,0xfc93a039U,
    0x655b59c3U,0x8f0ccc92U,0xffeff47dU,0x85845dd1U,
    0x6fa87e4fU,0xfe2ce6e0U,0xa3014314U,0x4e0811a1U,
    0xf7537e82U,0xbd3af235U,0x2ad7d2bbU,0xeb86d391U
};

static const unsigned int R[64] = {
    7,12,17,22, 7,12,17,22, 7,12,17,22, 7,12,17,22,
    5, 9,14,20, 5, 9,14,20, 5, 9,14,20, 5, 9,14,20,
    4,11,16,23, 4,11,16,23, 4,11,16,23, 4,11,16,23,
    6,10,15,21, 6,10,15,21, 6,10,15,21, 6,10,15,21
};

static void md5_transform(unsigned int state[4], const unsigned char block[64]) {
    unsigned int m[16];
    unsigned int a = state[0], b = state[1], c = state[2], d = state[3];
    unsigned int i, f, g, temp;

    for (i = 0; i < 16; ++i) {
        m[i] = ((unsigned int)block[i * 4]) |
               ((unsigned int)block[i * 4 + 1] << 8) |
               ((unsigned int)block[i * 4 + 2] << 16) |
               ((unsigned int)block[i * 4 + 3] << 24);
    }

    for (i = 0; i < 64; ++i) {
        if (i < 16) {
            f = (b & c) | ((~b) & d);
            g = i;
        } else if (i < 32) {
            f = (d & b) | ((~d) & c);
            g = (5 * i + 1) & 15;
        } else if (i < 48) {
            f = b ^ c ^ d;
            g = (3 * i + 5) & 15;
        } else {
            f = c ^ (b | (~d));
            g = (7 * i) & 15;
        }
        temp = d;
        d = c;
        c = b;
        b = b + rotl32(a + f + K[i] + m[g], R[i]);
        a = temp;
    }

    state[0] += a;
    state[1] += b;
    state[2] += c;
    state[3] += d;
}

void navi_md5_init(NaviMD5Ctx *ctx) {
    ctx->count[0] = 0;
    ctx->count[1] = 0;
    ctx->state[0] = 0x67452301U;
    ctx->state[1] = 0xefcdab89U;
    ctx->state[2] = 0x98badcfeU;
    ctx->state[3] = 0x10325476U;
}

void navi_md5_update(NaviMD5Ctx *ctx, const unsigned char *data, size_t len) {
    size_t idx = (size_t)((ctx->count[0] >> 3) & 0x3FU);
    size_t part = 64U - idx;
    size_t i = 0;

    ctx->count[0] += (unsigned int)(len << 3);
    if (ctx->count[0] < (unsigned int)(len << 3)) {
        ctx->count[1]++;
    }
    ctx->count[1] += (unsigned int)(len >> 29);

    if (len >= part) {
        memcpy(&ctx->buffer[idx], data, part);
        md5_transform(ctx->state, ctx->buffer);
        for (i = part; i + 63 < len; i += 64) {
            md5_transform(ctx->state, &data[i]);
        }
        idx = 0;
    }
    if (i < len) {
        memcpy(&ctx->buffer[idx], &data[i], len - i);
    }
}

void navi_md5_final(NaviMD5Ctx *ctx, unsigned char digest[16]) {
    static const unsigned char pad[64] = { 0x80 };
    unsigned char bits[8];
    size_t idx, pad_len;
    unsigned int i;

    for (i = 0; i < 4; ++i) {
        bits[i]     = (unsigned char)((ctx->count[0] >> (i * 8)) & 0xFFU);
        bits[i + 4] = (unsigned char)((ctx->count[1] >> (i * 8)) & 0xFFU);
    }
    idx = (size_t)((ctx->count[0] >> 3) & 0x3FU);
    pad_len = (idx < 56U) ? (56U - idx) : (120U - idx);
    navi_md5_update(ctx, pad, pad_len);
    navi_md5_update(ctx, bits, 8);

    for (i = 0; i < 4; ++i) {
        digest[i * 4]     = (unsigned char)(ctx->state[i] & 0xFFU);
        digest[i * 4 + 1] = (unsigned char)((ctx->state[i] >> 8) & 0xFFU);
        digest[i * 4 + 2] = (unsigned char)((ctx->state[i] >> 16) & 0xFFU);
        digest[i * 4 + 3] = (unsigned char)((ctx->state[i] >> 24) & 0xFFU);
    }
    memset(ctx, 0, sizeof(*ctx));
}

void navi_md5_hex(const char *input, char out_hex[33]) {
    static const char HEX[] = "0123456789abcdef";
    NaviMD5Ctx ctx;
    unsigned char digest[16];
    int i;

    navi_md5_init(&ctx);
    navi_md5_update(&ctx, (const unsigned char *)input, strlen(input));
    navi_md5_final(&ctx, digest);

    for (i = 0; i < 16; ++i) {
        out_hex[i * 2]     = HEX[(digest[i] >> 4) & 0x0F];
        out_hex[i * 2 + 1] = HEX[digest[i] & 0x0F];
    }
    out_hex[32] = '\0';
}

/* Caricamento dinamico opzionale di RtlGenRandom (presente da Windows XP in poi) */
typedef BOOLEAN (WINAPI *PFN_RTLGENRANDOM)(PVOID RandomBuffer, ULONG RandomBufferLength);

void navi_subsonic_make_salt(char out_salt[17]) {
    static const char ALNUM[] = "0123456789abcdef";
    unsigned char rnd[8];
    int ok = 0;
    int i;
    HMODULE hAdv = GetModuleHandleA("advapi32.dll");

    if (hAdv) {
        PFN_RTLGENRANDOM pfn = (PFN_RTLGENRANDOM)(void (*)(void))GetProcAddress(hAdv, "SystemFunction036");
        if (pfn && pfn(rnd, sizeof(rnd))) {
            ok = 1;
        }
    }

    if (!ok) {
        /* Fallback Win98/Me: mixer leggero di tick, PID, cursore e ora locale */
        POINT pt;
        SYSTEMTIME st;
        unsigned int seed;
        GetCursorPos(&pt);
        GetLocalTime(&st);
        seed = (unsigned int)GetTickCount()
             ^ ((unsigned int)GetCurrentProcessId() << 7)
             ^ ((unsigned int)pt.x * 2654435761U)
             ^ ((unsigned int)pt.y ^ (unsigned int)st.wMilliseconds);
        for (i = 0; i < 8; ++i) {
            seed = seed * 1664525U + 1013904223U;
            rnd[i] = (unsigned char)((seed >> 16) & 0xFFU);
        }
    }

    for (i = 0; i < 8; ++i) {
        out_salt[i * 2]     = ALNUM[(rnd[i] >> 4) & 0x0F];
        out_salt[i * 2 + 1] = ALNUM[rnd[i] & 0x0F];
    }
    out_salt[16] = '\0';
}
