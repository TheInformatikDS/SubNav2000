/*
 * settings.h — Persistenza portabile INI e gestione credenziali sicura per OS
 */
#ifndef NAVI98_SETTINGS_H
#define NAVI98_SETTINGS_H

#include <windows.h>

typedef enum {
    AUDIO_BACKEND_AUTO    = 0, /* Prova bass.dll legacy, altrimenti waveOut */
    AUDIO_BACKEND_BASS    = 1,
    AUDIO_BACKEND_WAVEOUT = 2
} NaviAudioBackend;

typedef struct {
    char server_url[256];
    char username[64];
    char password[64];
    int  save_creds;
    int  transcode_kbps;   /* 128, 160, 192, 320, 0 */
    int  buffer_kb;        /* 64 - 1024 */
    int  cache_max_mb;     /* 32 - 64 consigliato FAT32 */
    int  volume;           /* 0 - 100 */
    int  shuffle;
    int  repeat_mode;      /* 0=Off, 1=All, 2=One */
    int  audio_backend;
    int  dpapi_available;  /* 1 solo su Windows 2000/XP+ (crypt32.dll CryptProtectData) */
} NaviSettings;

void navi_settings_defaults(NaviSettings *s);
int  navi_settings_detect_dpapi(void);
void navi_settings_load(NaviSettings *s, const char *exe_dir);
void navi_settings_save(const NaviSettings *s, const char *exe_dir);

#endif /* NAVI98_SETTINGS_H */
