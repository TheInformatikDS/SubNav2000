/*
 * ui_wmp7.h — Interfaccia SubNav 2000 fedele allo screenshot Windows Media Player 7
 * Disegnata interamente con Win32 GDI puro + backbuffer BitBlt (zero GDI+, zero UpdateLayeredWindow).
 */
#ifndef NAVI98_UI_WMP7_H
#define NAVI98_UI_WMP7_H

#include <windows.h>
#include "settings.h"
#include "subsonic.h"
#include "cache_fat32.h"
#include "audio_player.h"

typedef enum {
    TASK_NOW_PLAYING = 0,
    TASK_LIBRARY     = 1,
    TASK_ARTISTS     = 2,
    TASK_ALBUMS      = 3,
    TASK_PLAYLISTS   = 4,
    TASK_QUEUE       = 5,
    TASK_SERVER      = 6
} NaviTaskTab;

typedef enum {
    VIZ_AMBIENCE_SWIRL = 0,
    VIZ_SPECTRUM_BARS  = 1,
    VIZ_TRACK_DETAILS  = 2
} NaviVizMode;

/* Rettangoli sensibili calcolati ad ogni layout/paint */
typedef struct {
    RECT task_btn[7];
    RECT round_btn[3];   /* 0=Viz, 1=Queue, 2=Shuffle */
    RECT corner_badge;
    RECT play_orb;
    RECT stop_pill;
    RECT seek_bar;
    RECT vol_mute;
    RECT vol_bar;
    RECT tr_prev;
    RECT tr_rew;
    RECT tr_play;
    RECT tr_next;
    RECT mini_btn;
    RECT viz_prev;
    RECT viz_next;
    RECT viewport;
    RECT viz_canvas;
    RECT green_bar;
} NaviHitRects;

typedef struct {
    HWND              hwnd;
    HINSTANCE         hinst;
    char              exe_dir[MAX_PATH];
    NaviSettings      settings;
    NaviCache         cache;
    NaviAudioPlayer  *player;
    NaviTaskTab       active_task;
    NaviVizMode       viz_mode;
    int               mini_mode;

    /* Stato libreria e coda (non viene azzerato riaprendo il Login!) */
    NaviAlbum        *albums;
    int               album_count;
    NaviArtist       *artists;
    int               artist_count;
    NaviPlaylist     *playlists;
    int               playlist_count;
    NaviTrack        *tracks;
    int               track_count;
    int               tracks_is_library;
    NaviTrack        *queue;
    int               queue_count;
    int               queue_pos;
    int               scrobble_sent;
    int               list_view_kind;  /* 0=tracks, 1=albums, 2=playlists, 3=artists */
    int               muted;

    /* Stato visualizzatore e interazione mouse */
    float             viz_phase;
    int               drag_seek;
    int               drag_vol;
    NaviHitRects      rc;

    /* Superficie offscreen per doppia bufferizzazione via BitBlt */
    HDC               mem_dc;
    HBITMAP           back_bmp;
    HBITMAP           old_bmp;
    int               bmp_w;
    int               bmp_h;
    HFONT             font_title;
    HFONT             font_task;
    HFONT             font_small;
    HFONT             font_green;
    HFONT             font_brand;
    HICON             app_icon;

    /* Controlli figli essenziali (nascosti in Now Playing / Mini) */
    HWND              combo_filter;
    HWND              list_tracks;
    HWND              edit_search;
    HWND              btn_search;
} NaviApp;

BOOL navi_ui_register(HINSTANCE hinst);
HWND navi_ui_create_main(NaviApp *app);
BOOL navi_ui_show_login_dialog(NaviApp *app, HWND parent);
void navi_ui_refresh_library(NaviApp *app);
void navi_ui_cleanup(NaviApp *app);

#endif /* NAVI98_UI_WMP7_H */
