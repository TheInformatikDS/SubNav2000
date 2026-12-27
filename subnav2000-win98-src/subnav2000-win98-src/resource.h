/*
 * resource.h — Identificativi risorse Win32 (menu, dialoghi, controlli)
 */
#ifndef NAVI98_RESOURCE_H
#define NAVI98_RESOURCE_H

#define IDI_APP_ICON           101
#define IDD_LOGIN              201
#define IDD_ABOUT              202

/* Controlli dialogo Login / Connessione */
#define IDC_SERVER_URL         1001
#define IDC_USERNAME           1002
#define IDC_PASSWORD           1003
#define IDC_SAVE_CREDS         1004
#define IDC_BITRATE_COMBO      1005
#define IDC_BUFFER_COMBO       1006
#define IDC_CACHE_MB_EDIT      1007
#define IDC_TEST_BTN           1008
#define IDC_LOGIN_STATUS       1009
#define IDC_SECURITY_WARN      1010
#define IDC_AUDIO_BACKEND      1011

/* Controlli finestra principale WMP 7 */
#define IDC_BTN_MODE_NOW       2001
#define IDC_BTN_MODE_LIB       2002
#define IDC_BTN_MODE_MINI      2003
#define IDC_BTN_SETTINGS       2004
#define IDC_TREE_NAV           2010
#define IDC_LIST_TRACKS        2011
#define IDC_EDIT_SEARCH        2012
#define IDC_BTN_SEARCH         2013
#define IDC_BTN_PREV           2020
#define IDC_BTN_PLAY           2021
#define IDC_BTN_PAUSE          2022
#define IDC_BTN_STOP           2023
#define IDC_BTN_NEXT           2024
#define IDC_BTN_MUTE           2025
#define IDC_BTN_SHUFFLE        2026
#define IDC_BTN_REPEAT         2027
#define IDC_SLIDER_SEEK        2030
#define IDC_SLIDER_VOL         2031

/* Menu */
#define IDM_MAIN               301
#define IDM_FILE_CONNECT       3001
#define IDM_FILE_REFRESH       3002
#define IDM_FILE_CLEAR_CACHE   3003
#define IDM_FILE_EXIT          3004
#define IDM_VIEW_NOWPLAYING    3010
#define IDM_VIEW_LIBRARY       3011
#define IDM_VIEW_MINI          3012
#define IDM_PLAY_PLAYPAUSE     3020
#define IDM_PLAY_STOP          3021
#define IDM_PLAY_NEXT          3022
#define IDM_PLAY_PREV          3023
#define IDM_HELP_ABOUT         3030

/* Timer */
#define IDT_UI_REFRESH         4001

#endif /* NAVI98_RESOURCE_H */
