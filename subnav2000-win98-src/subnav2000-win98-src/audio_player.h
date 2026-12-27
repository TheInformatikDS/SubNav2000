/*
 * audio_player.h — Backend audio retro-compatibile (BASS legacy dinamico + waveOut)
 * Progettato per ridurre i thread attivi (1 thread streaming/audio) e la RAM su PIII.
 */
#ifndef NAVI98_AUDIO_PLAYER_H
#define NAVI98_AUDIO_PLAYER_H

#include <windows.h>

typedef enum {
    PLAYER_STOPPED   = 0,
    PLAYER_BUFFERING = 1,
    PLAYER_PLAYING   = 2,
    PLAYER_PAUSED    = 3,
    PLAYER_ERROR     = 4
} NaviPlayerState;

typedef struct {
    NaviPlayerState state;
    int             position_sec;
    int             duration_sec;
    int             buffer_pct;    /* 0 - 100 */
    int             volume;        /* 0 - 100 */
    int             muted;
    int             using_bass;    /* 1 se bass.dll legacy caricata, 0 se fallback waveOut */
    char            status_text[128];
} NaviPlayerInfo;

typedef struct NaviAudioPlayer NaviAudioPlayer;

NaviAudioPlayer *navi_audio_create(HWND notify_hwnd, int backend_pref, int buffer_kb);
void             navi_audio_destroy(NaviAudioPlayer *p);

int  navi_audio_play_url(NaviAudioPlayer *p, const char *url, int duration_sec);
void navi_audio_pause_toggle(NaviAudioPlayer *p);
void navi_audio_stop(NaviAudioPlayer *p);
void navi_audio_seek_sec(NaviAudioPlayer *p, int sec);
void navi_audio_set_volume(NaviAudioPlayer *p, int vol_0_100);
void navi_audio_set_mute(NaviAudioPlayer *p, int muted);
void navi_audio_set_buffer_kb(NaviAudioPlayer *p, int buffer_kb);
void navi_audio_get_info(NaviAudioPlayer *p, NaviPlayerInfo *out);

#endif /* NAVI98_AUDIO_PLAYER_H */
