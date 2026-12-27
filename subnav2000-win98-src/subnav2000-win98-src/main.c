/*
 * main.c — Entry point Win32 compatibile Windows 98 FE/SE fino a Windows 11 x86
 */
#include "config.h"
#include "http_win98.h"
#include <windows.h>
#include <commctrl.h>
#include <stdlib.h>
#include <string.h>
#include "settings.h"
#include "cache_fat32.h"
#include "audio_player.h"
#include "ui_wmp7.h"

static void get_exe_dir(char out[MAX_PATH]) {
    char *slash;
    GetModuleFileNameA(NULL, out, MAX_PATH);
    slash = strrchr(out, '\\');
    if (slash) *slash = '\0';
}

int WINAPI WinMain(HINSTANCE hInst, HINSTANCE hPrev, LPSTR lpCmdLine, int nShow) {
    INITCOMMONCONTROLSEX icc;
    NaviApp *app;
    MSG msg;

    (void)hPrev;
    (void)lpCmdLine;

    icc.dwSize = sizeof(icc);
    icc.dwICC = ICC_TREEVIEW_CLASSES | ICC_LISTVIEW_CLASSES | ICC_BAR_CLASSES;
    InitCommonControlsEx(&icc);

    if (navi_http_init() != NAVI_HTTP_OK) {
        MessageBoxA(NULL, "Impossibile inizializzare Winsock 2 / 1.1.", NAVI98_APP_NAME, MB_ICONERROR);
        return 1;
    }

    app = (NaviApp *)calloc(1, sizeof(NaviApp));
    if (!app) {
        navi_http_shutdown();
        return 1;
    }
    app->hinst = hInst;
    app->active_task = TASK_NOW_PLAYING;
    app->queue_pos   = -1;
    get_exe_dir(app->exe_dir);

    app->albums    = (NaviAlbum *)calloc(NAVI98_MAX_ALBUMS, sizeof(NaviAlbum));
    app->artists   = (NaviArtist *)calloc(NAVI98_MAX_ARTISTS, sizeof(NaviArtist));
    app->playlists = (NaviPlaylist *)calloc(NAVI98_MAX_PLAYLISTS, sizeof(NaviPlaylist));
    app->tracks    = (NaviTrack *)calloc(NAVI98_MAX_TRACKS, sizeof(NaviTrack));
    app->queue     = (NaviTrack *)calloc(NAVI98_MAX_QUEUE, sizeof(NaviTrack));

    navi_settings_load(&app->settings, app->exe_dir);
    navi_cache_init(&app->cache, app->exe_dir, app->settings.cache_max_mb, NAVI98_CACHE_TTL_DAYS);

    if (!navi_ui_register(hInst)) {
        MessageBoxA(NULL, "Errore registrazione classe finestra Win32.", NAVI98_APP_NAME, MB_ICONERROR);
        return 1;
    }

    app->hwnd = navi_ui_create_main(app);
    if (!app->hwnd) return 1;

    app->player = navi_audio_create(app->hwnd, app->settings.audio_backend, app->settings.buffer_kb);
    navi_audio_set_volume(app->player, app->settings.volume);

    ShowWindow(app->hwnd, nShow);
    UpdateWindow(app->hwnd);

    /* Apre login se non ci sono credenziali salvate, altrimenti carica la libreria */
    if (!app->settings.username[0]) {
        if (navi_ui_show_login_dialog(app, app->hwnd)) {
            navi_ui_refresh_library(app);
        }
    } else {
        navi_ui_refresh_library(app);
    }

    while (GetMessageA(&msg, NULL, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageA(&msg);
    }

    navi_settings_save(&app->settings, app->exe_dir);
    navi_audio_destroy(app->player);
    navi_ui_cleanup(app);
    free(app->albums);
    free(app->artists);
    free(app->playlists);
    free(app->tracks);
    free(app->queue);
    free(app);
    navi_http_shutdown();
    return (int)msg.wParam;
}
