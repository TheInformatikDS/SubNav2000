/*
 * config.h — Costanti di configurazione e profili hardware per SubNav 2000
 * Target: Windows 98 FE/SE, Me, 2000, XP, Vista/7/10/11 (x86)
 * CPU minima: Intel Pentium III (i686, FPU pipelined, MMX; NO SSE2/AVX)
 */
#ifndef NAVI98_CONFIG_H
#define NAVI98_CONFIG_H

/* Forza API baseline Windows 98 / NT 4.0 SP3: blocca accidentalmente API XP/Vista */
#ifndef WINVER
#define WINVER 0x0400
#endif
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0400
#endif
#ifndef _WIN32_IE
#define _WIN32_IE 0x0400
#endif
#define WIN32_LEAN_AND_MEAN

/* Identita' client Subsonic / Navidrome */
#define NAVI98_APP_NAME        "SubNav 2000"
#define NAVI98_CLIENT_ID       "SubNav2000"
#define NAVI98_SUBSONIC_VER    "1.16.1"
#define NAVI98_APP_VERSION     "1.0.0"

/* Limiti di rete e buffer di streaming (calibrati per 128-512 MB di RAM) */
#define NAVI98_HTTP_TIMEOUT_MS     8000
#define NAVI98_HTTP_HDR_MAX        8192
#define NAVI98_MAX_URL_LEN         1024
#define NAVI98_MAX_RESPONSE_BYTES  (2 * 1024 * 1024) /* 2 MB tetto sicurezza JSON */

#define NAVI98_BUF_MIN_KB          64
#define NAVI98_BUF_DEFAULT_KB      256   /* PIII 450-800 MHz / 128-256 MB RAM */
#define NAVI98_BUF_MAX_KB          1024  /* LAN stabile / 512+ MB RAM */

/* Cache locale copertine compatibile FAT32 */
#define NAVI98_CACHE_DIR_NAME      "cache"
#define NAVI98_CACHE_DEFAULT_MB    48    /* 32-64 MB consigliati su dischi FAT32 */
#define NAVI98_CACHE_TTL_DAYS      14
#define NAVI98_CACHE_MAX_FILES     600   /* Evita directory FAT32 troppo affollate */
#define NAVI98_COVER_REQ_SIZE      128   /* px richiesti al server (risparmio RAM/DIB) */

/* Limiti collezioni in memoria (target RAM complessivo 15-45 MB) */
#define NAVI98_MAX_TRACKS          512
#define NAVI98_MAX_ALBUMS          256
#define NAVI98_MAX_ARTISTS         256
#define NAVI98_MAX_PLAYLISTS       64
#define NAVI98_MAX_QUEUE           256
#define NAVI98_STR_SHORT           96
#define NAVI98_STR_MED             160

/* Intervalli timer UI (throttling per non saturare CPU Pentium III) */
#define NAVI98_UI_TIMER_MS         200   /* 5 Hz: cursore/tempo/volume */
#define NAVI98_SCROBBLE_RATIO      0.50f /* Scrobble a meta' brano o 240s */
#define NAVI98_SCROBBLE_MIN_SEC    30
#define NAVI98_SCROBBLE_MAX_SEC    240

/* Preset transcoding lato server Navidrome */
typedef enum {
    TRANSCODE_P3_ECO     = 128, /* MP3 128 kbps CBR/VBR: PIII 450-550 MHz, 128 MB */
    TRANSCODE_P3_BAL     = 160, /* MP3 160 kbps: PIII 600-866 MHz, LAN 100 Mbps */
    TRANSCODE_P3_HIGH    = 192, /* MP3 192 kbps: PIII 800 MHz-1.4 GHz */
    TRANSCODE_MODERN_320 = 320, /* MP3 320 kbps: Core/Pentium 4+ */
    TRANSCODE_RAW        = 0    /* Lossless / originale (solo CPU moderne e LAN stabile) */
} NaviTranscodePreset;

/* File INI portabile nella directory dell'eseguibile */
#define NAVI98_INI_FILENAME    "subnav2000.ini"

#endif /* NAVI98_CONFIG_H */
