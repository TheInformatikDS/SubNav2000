/*
 * ui_wmp7.c — Interfaccia SubNav 2000 identica allo screenshot Windows Media Player 7 (2000)
 *
 * Rendering 100% Win32 GDI puro (CreateCompatibleBitmap + BitBlt + Gradient fill manuale):
 *  - Scocca grigio-argento spazzolato con rilievi chiari/scuri
 *  - Vaschetta superiore destra con 3 pulsanti tondi metallici + combo "All Audio"
 *  - Taskbar verticale sinistra a 7 tessere con scheda attiva blu reale e icone incise
 *  - Viewport nero incassato con titolo bianco, visualizzatore "Ambience: Swirl"
 *    (esplosione cobalto + onde blu su fondo bianco-ghiaccio) e riga verde fosforo
 *  - Barra trasporto scolpita: badge angolare "SubNav 2000", orb Play/Pausa gigante,
 *    pillola Stop, seek bar bianca con cursore quadrato, volume a cuneo e mini-player
 */
#include "ui_wmp7.h"
#include "resource.h"
#include "config.h"
#include <commctrl.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

#define APP_WND_CLASS "SubNav2000Wmp7Wnd"
#define IDC_COMBO_FILTER 2040

/* ---------- Helper grafici GDI puri ---------- */

static void fill_vgrad(HDC hdc, const RECT *r, COLORREF c1, COLORREF c2) {
    int h = r->bottom - r->top;
    int y;
    int r1 = GetRValue(c1), g1 = GetGValue(c1), b1 = GetBValue(c1);
    int r2 = GetRValue(c2), g2 = GetGValue(c2), b2 = GetBValue(c2);
    COLORREF prev_bk;
    if (h <= 0 || r->right <= r->left) return;
    prev_bk = SetBkColor(hdc, c1);
    for (y = 0; y < h; ++y) {
        int rr = r1 + ((r2 - r1) * y) / h;
        int gg = g1 + ((g2 - g1) * y) / h;
        int bb = b1 + ((b2 - b1) * y) / h;
        RECT row = { r->left, r->top + y, r->right, r->top + y + 1 };
        SetBkColor(hdc, RGB(rr, gg, bb));
        ExtTextOutA(hdc, 0, 0, ETO_OPAQUE, &row, "", 0, NULL);
    }
    SetBkColor(hdc, prev_bk);
}

static void fill_solid(HDC hdc, const RECT *r, COLORREF c) {
    HBRUSH br = CreateSolidBrush(c);
    FillRect(hdc, r, br);
    DeleteObject(br);
}

static void draw_bevel(HDC hdc, const RECT *r, COLORREF tl, COLORREF br_col, int thick) {
    HPEN pTL = CreatePen(PS_SOLID, 1, tl);
    HPEN pBR = CreatePen(PS_SOLID, 1, br_col);
    HPEN old = (HPEN)SelectObject(hdc, pTL);
    int i;
    for (i = 0; i < thick; ++i) {
        SelectObject(hdc, pTL);
        MoveToEx(hdc, r->left + i, r->bottom - 1 - i, NULL);
        LineTo(hdc, r->left + i, r->top + i);
        LineTo(hdc, r->right - i, r->top + i);
        SelectObject(hdc, pBR);
        MoveToEx(hdc, r->right - 1 - i, r->top + i, NULL);
        LineTo(hdc, r->right - 1 - i, r->bottom - 1 - i);
        LineTo(hdc, r->left + i - 1, r->bottom - 1 - i);
    }
    SelectObject(hdc, old);
    DeleteObject(pTL);
    DeleteObject(pBR);
}

static void draw_round_button(HDC hdc, const RECT *r, int active, int kind) {
    COLORREF outer = active ? RGB(15, 36, 108) : RGB(80, 84, 92);
    COLORREF fill  = active ? RGB(42, 86, 204) : RGB(204, 208, 214);
    COLORREF shine = active ? RGB(106, 146, 245) : RGB(240, 242, 246);
    HBRUSH br = CreateSolidBrush(fill);
    HPEN pen = CreatePen(PS_SOLID, 1, outer);
    HBRUSH oldB = (HBRUSH)SelectObject(hdc, br);
    HPEN oldP = (HPEN)SelectObject(hdc, pen);
    int cx = (r->left + r->right) / 2;
    int cy = (r->top + r->bottom) / 2;

    Ellipse(hdc, r->left, r->top, r->right, r->bottom);
    /* Riflesso superiore */
    {
        HBRUSH sb = CreateSolidBrush(shine);
        HPEN sp = CreatePen(PS_NULL, 0, 0);
        SelectObject(hdc, sb);
        SelectObject(hdc, sp);
        Ellipse(hdc, r->left + 4, r->top + 2, r->right - 6, r->top + (r->bottom - r->top) / 2 + 1);
        DeleteObject(sb);
        DeleteObject(sp);
    }
    /* Icona interna */
    {
        HPEN ip = CreatePen(PS_SOLID, 2, active ? RGB(255, 255, 255) : RGB(40, 44, 52));
        SelectObject(hdc, ip);
        if (kind == 0) {
            /* Barre EQ */
            MoveToEx(hdc, cx - 5, cy + 5, NULL); LineTo(hdc, cx - 5, cy - 2);
            MoveToEx(hdc, cx,     cy + 5, NULL); LineTo(hdc, cx,     cy - 6);
            MoveToEx(hdc, cx + 5, cy + 5, NULL); LineTo(hdc, cx + 5, cy - 1);
        } else if (kind == 1) {
            /* Lista / Coda */
            MoveToEx(hdc, cx - 5, cy - 4, NULL); LineTo(hdc, cx + 5, cy - 4);
            MoveToEx(hdc, cx - 5, cy,     NULL); LineTo(hdc, cx + 5, cy);
            MoveToEx(hdc, cx - 5, cy + 4, NULL); LineTo(hdc, cx + 5, cy + 4);
        } else {
            /* Shuffle */
            MoveToEx(hdc, cx - 5, cy - 3, NULL); LineTo(hdc, cx + 5, cy + 3);
            MoveToEx(hdc, cx - 5, cy + 3, NULL); LineTo(hdc, cx + 5, cy - 3);
        }
        DeleteObject(ip);
    }
    SelectObject(hdc, oldB);
    SelectObject(hdc, oldP);
    DeleteObject(br);
    DeleteObject(pen);
}

static void draw_task_watermark(HDC hdc, const RECT *r, int idx) {
    HPEN p = CreatePen(PS_SOLID, 1, RGB(230, 236, 248));
    HPEN oldP = (HPEN)SelectObject(hdc, p);
    HBRUSH oldB = (HBRUSH)SelectObject(hdc, GetStockObject(NULL_BRUSH));
    int lx = r->left + 10;
    int cy = (r->top + r->bottom) / 2;

    switch (idx) {
    case 0: /* Now Playing */
        Rectangle(hdc, lx, cy - 11, lx + 28, cy + 10);
        MoveToEx(hdc, lx + 4, cy - 4, NULL); LineTo(hdc, lx + 24, cy - 4);
        MoveToEx(hdc, lx + 4, cy + 1, NULL); LineTo(hdc, lx + 24, cy + 1);
        Ellipse(hdc, lx + 8, cy - 3, lx + 16, cy + 5);
        break;
    case 1: /* Media Library */
        MoveToEx(hdc, lx + 14, cy - 11, NULL);
        LineTo(hdc, lx + 28, cy - 4);
        LineTo(hdc, lx + 14, cy + 3);
        LineTo(hdc, lx, cy - 4);
        LineTo(hdc, lx + 14, cy - 11);
        MoveToEx(hdc, lx, cy + 1, NULL); LineTo(hdc, lx + 14, cy + 8); LineTo(hdc, lx + 28, cy + 1);
        MoveToEx(hdc, lx, cy + 6, NULL); LineTo(hdc, lx + 14, cy + 13); LineTo(hdc, lx + 28, cy + 6);
        break;
    case 2: /* Artisti */
        Ellipse(hdc, lx + 1, cy - 12, lx + 25, cy + 12);
        Ellipse(hdc, lx + 10, cy - 3, lx + 16, cy + 3);
        break;
    case 3: /* Album */
        Rectangle(hdc, lx, cy - 10, lx + 18, cy + 8);
        Ellipse(hdc, lx + 10, cy - 6, lx + 28, cy + 12);
        break;
    case 4: /* Playlist */
        Ellipse(hdc, lx + 2, cy - 11, lx + 20, cy + 11);
        MoveToEx(hdc, lx + 11, cy - 11, NULL); LineTo(hdc, lx + 26, cy - 6);
        LineTo(hdc, lx + 26, cy + 6); LineTo(hdc, lx + 11, cy + 11);
        break;
    case 5: /* Coda Attiva */
        Rectangle(hdc, lx + 2, cy - 12, lx + 22, cy + 12);
        Rectangle(hdc, lx + 6, cy - 8, lx + 18, cy + 2);
        Ellipse(hdc, lx + 10, cy + 5, lx + 14, cy + 9);
        break;
    case 6: /* Server Login */
        Ellipse(hdc, lx + 1, cy - 9, lx + 25, cy + 9);
        Ellipse(hdc, lx + 9, cy - 4, lx + 17, cy + 4);
        break;
    }
    SelectObject(hdc, oldP);
    SelectObject(hdc, oldB);
    DeleteObject(p);
}

/* Visualizzatore "Ambience: Swirl" fedele allo screenshot */
static void draw_ambience_swirl(HDC hdc, const RECT *r, float phase, int playing) {
    int w = r->right - r->left;
    int h = r->bottom - r->top;
    int cx = r->left + w / 2;
    int cy = r->top + h / 2;
    int base_r = (w < h ? w : h) * 42 / 100;
    POINT pts[96], wave1[65], wave2[65], wave3[65], wave4[65];
    int i;
    HRGN clip;

    fill_solid(hdc, r, RGB(242, 244, 250));
    clip = CreateRectRgn(r->left, r->top, r->right, r->bottom);
    SelectClipRgn(hdc, clip);

    /* Linee geometriche sottili di sfondo */
    {
        HPEN gp = CreatePen(PS_SOLID, 1, RGB(205, 212, 236));
        HPEN old = (HPEN)SelectObject(hdc, gp);
        MoveToEx(hdc, r->left, r->top + 16 + (int)(sin(phase * 0.6) * 4), NULL);
        LineTo(hdc, r->right, r->top + 28 - (int)(cos(phase * 0.5) * 4));
        MoveToEx(hdc, r->left, r->bottom - 24 - (int)(cos(phase * 0.6) * 4), NULL);
        LineTo(hdc, r->right, r->bottom - 10 + (int)(sin(phase * 0.4) * 4));
        SelectObject(hdc, old);
        DeleteObject(gp);
    }

    /* Esplosione radiale esterna blu notte */
    for (i = 0; i < 96; ++i) {
        double ang = (i * 2.0 * M_PI) / 96.0;
        double jit = 0.80 + 0.16 * sin(ang * 7.0 + phase * 1.9)
                          + 0.11 * cos(ang * 13.0 - phase * 2.5)
                          + 0.08 * sin(ang * 23.0 + phase * 3.8);
        double rr = base_r * 1.07 * jit;
        pts[i].x = cx + (int)(cos(ang) * rr * 1.15);
        pts[i].y = cy + (int)(sin(ang) * rr);
    }
    {
        HBRUSH b1 = CreateSolidBrush(RGB(28, 42, 108));
        HPEN   p1 = CreatePen(PS_SOLID, 1, RGB(20, 30, 82));
        HBRUSH ob = (HBRUSH)SelectObject(hdc, b1);
        HPEN   op = (HPEN)SelectObject(hdc, p1);
        Polygon(hdc, pts, 96);

        /* Corpo principale cobalto */
        for (i = 0; i < 96; ++i) {
            double ang = (i * 2.0 * M_PI) / 96.0;
            double jit = 0.78 + 0.16 * sin(ang * 7.0 + phase * 1.9)
                              + 0.11 * cos(ang * 13.0 - phase * 2.5);
            double rr = base_r * 0.94 * jit;
            pts[i].x = cx + (int)(cos(ang) * rr * 1.12);
            pts[i].y = cy + (int)(sin(ang) * rr);
        }
        {
            HBRUSH b2 = CreateSolidBrush(RGB(52, 86, 206));
            HPEN   p2 = CreatePen(PS_SOLID, 1, RGB(40, 68, 172));
            SelectObject(hdc, b2);
            SelectObject(hdc, p2);
            Polygon(hdc, pts, 96);
            SelectObject(hdc, ob);
            SelectObject(hdc, op);
            DeleteObject(b2);
            DeleteObject(p2);
        }
        DeleteObject(b1);
        DeleteObject(p1);
    }

    /* Raggi sottili interni */
    {
        HPEN rp = CreatePen(PS_SOLID, 1, RGB(128, 162, 255));
        HPEN op = (HPEN)SelectObject(hdc, rp);
        for (i = 0; i < 28; ++i) {
            double ang = (i * 2.0 * M_PI) / 28.0 + phase * 0.1;
            double rr = base_r * (0.35 + 0.25 * sin(ang * 6.0 + phase));
            MoveToEx(hdc, cx, cy, NULL);
            LineTo(hdc, cx + (int)(cos(ang) * rr * 1.05), cy + (int)(sin(ang) * rr));
        }
        SelectObject(hdc, op);
        DeleteObject(rp);
    }

    /* 4 onde stereo orizzontali */
    {
        double amp = playing ? 7.0 : 1.5;
        HPEN wdark  = CreatePen(PS_SOLID, 1, RGB(28, 42, 98));
        HPEN wlight = CreatePen(PS_SOLID, 1, RGB(88, 122, 245));
        HPEN op = (HPEN)SelectObject(hdc, wdark);
        for (i = 0; i < 65; ++i) {
            double nx = i / 64.0;
            int x = r->left + (int)(nx * w);
            wave1[i].x = x; wave1[i].y = r->top + (int)(h * 0.24 + sin(nx * 16.0 + phase * 3.1) * amp + cos(nx * 29.0 - phase) * (amp * 0.4));
            wave2[i].x = x; wave2[i].y = r->top + (int)(h * 0.29 + sin(nx * 21.0 + phase * 2.4) * (amp * 0.8));
            wave3[i].x = x; wave3[i].y = r->top + (int)(h * 0.72 + sin(nx * 18.0 - phase * 2.8) * amp);
            wave4[i].x = x; wave4[i].y = r->top + (int)(h * 0.77 + cos(nx * 24.0 + phase * 2.1) * (amp * 0.75));
        }
        Polyline(hdc, wave1, 65);
        Polyline(hdc, wave3, 65);
        SelectObject(hdc, wlight);
        Polyline(hdc, wave2, 65);
        Polyline(hdc, wave4, 65);
        SelectObject(hdc, op);
        DeleteObject(wdark);
        DeleteObject(wlight);
    }

    SelectClipRgn(hdc, NULL);
    DeleteObject(clip);
    draw_bevel(hdc, r, RGB(44, 50, 66), RGB(110, 120, 145), 1);
}

static void draw_spectrum_bars(HDC hdc, const RECT *r, float phase, int playing) {
    int w = r->right - r->left;
    int h = r->bottom - r->top;
    int bars = 24, gap = 4;
    int bw = (w - gap * (bars + 1)) / bars;
    int i;
    fill_solid(hdc, r, RGB(7, 11, 20));
    if (bw < 2) bw = 2;
    for (i = 0; i < bars; ++i) {
        double a = playing ? (0.20 + 0.72 * fabs(sin(phase * 1.9 + i * 0.45) * cos(phase * 1.1 - i * 0.2))) : 0.06;
        int bh = (int)(a * (h - 24));
        RECT br;
        if (bh < 4) bh = 4;
        br.left   = r->left + gap + i * (bw + gap);
        br.right  = br.left + bw;
        br.bottom = r->bottom - 10;
        br.top    = br.bottom - bh;
        fill_vgrad(hdc, &br, RGB(96, 168, 255), RGB(40, 224, 96));
    }
    draw_bevel(hdc, r, RGB(44, 50, 66), RGB(110, 120, 145), 1);
}

static void fill_auth_from_settings(NaviApp *app, NaviAuth *auth) {
    ZeroMemory(auth, sizeof(*auth));
    strncpy(auth->server_url, app->settings.server_url, sizeof(auth->server_url) - 1);
    strncpy(auth->username,   app->settings.username,   sizeof(auth->username) - 1);
    strncpy(auth->password,   app->settings.password,   sizeof(auth->password) - 1);
    auth->transcode_kbps = app->settings.transcode_kbps;
}

static void ensure_backbuffer(NaviApp *app, HDC hdc, int w, int h) {
    if (w < 1) w = 1;
    if (h < 1) h = 1;
    if (app->mem_dc && app->bmp_w == w && app->bmp_h == h) return;
    if (app->mem_dc) {
        SelectObject(app->mem_dc, app->old_bmp);
        DeleteObject(app->back_bmp);
    } else {
        app->mem_dc = CreateCompatibleDC(hdc);
    }
    app->back_bmp = CreateCompatibleBitmap(hdc, w, h);
    app->old_bmp = (HBITMAP)SelectObject(app->mem_dc, app->back_bmp);
    app->bmp_w = w;
    app->bmp_h = h;
}

static void set_list_columns(NaviApp *app, int kind) {
    LVCOLUMNA col;
    ZeroMemory(&col, sizeof(col));
    col.mask = LVCF_TEXT;
    if (kind == 1) {
        col.pszText = "Album";    ListView_SetColumn(app->list_tracks, 0, &col);
        col.pszText = "Artista";  ListView_SetColumn(app->list_tracks, 1, &col);
        col.pszText = "Anno";     ListView_SetColumn(app->list_tracks, 2, &col);
        col.pszText = "Brani";    ListView_SetColumn(app->list_tracks, 3, &col);
    } else if (kind == 2) {
        col.pszText = "Playlist"; ListView_SetColumn(app->list_tracks, 0, &col);
        col.pszText = "Tipo";     ListView_SetColumn(app->list_tracks, 1, &col);
        col.pszText = "Durata";   ListView_SetColumn(app->list_tracks, 2, &col);
        col.pszText = "Brani";    ListView_SetColumn(app->list_tracks, 3, &col);
    } else if (kind == 3) {
        col.pszText = "Artista";  ListView_SetColumn(app->list_tracks, 0, &col);
        col.pszText = "Tipo";     ListView_SetColumn(app->list_tracks, 1, &col);
        col.pszText = "Album";    ListView_SetColumn(app->list_tracks, 2, &col);
        col.pszText = "";         ListView_SetColumn(app->list_tracks, 3, &col);
    } else {
        col.pszText = "Titolo";   ListView_SetColumn(app->list_tracks, 0, &col);
        col.pszText = "Artista";  ListView_SetColumn(app->list_tracks, 1, &col);
        col.pszText = "Album";    ListView_SetColumn(app->list_tracks, 2, &col);
        col.pszText = "Durata";   ListView_SetColumn(app->list_tracks, 3, &col);
    }
}

static void populate_listview_tracks(NaviApp *app) {
    int i;
    char buf[32];
    LVITEMA lvi;
    app->list_view_kind = 0;
    set_list_columns(app, 0);
    SendMessageA(app->list_tracks, WM_SETREDRAW, FALSE, 0);
    ListView_DeleteAllItems(app->list_tracks);
    for (i = 0; i < app->track_count; ++i) {
        NaviTrack *t = &app->tracks[i];
        ZeroMemory(&lvi, sizeof(lvi));
        lvi.mask = LVIF_TEXT | LVIF_PARAM;
        lvi.iItem = i;
        lvi.pszText = t->title;
        lvi.lParam = i;
        ListView_InsertItem(app->list_tracks, &lvi);
        ListView_SetItemText(app->list_tracks, i, 1, t->artist);
        ListView_SetItemText(app->list_tracks, i, 2, t->album);
        _snprintf(buf, sizeof(buf), "%02d:%02d", t->duration_sec / 60, t->duration_sec % 60);
        ListView_SetItemText(app->list_tracks, i, 3, buf);
    }
    SendMessageA(app->list_tracks, WM_SETREDRAW, TRUE, 0);
    InvalidateRect(app->list_tracks, NULL, TRUE);
}

static void populate_listview_albums(NaviApp *app) {
    int i;
    char buf[32];
    LVITEMA lvi;
    app->list_view_kind = 1;
    set_list_columns(app, 1);
    SendMessageA(app->list_tracks, WM_SETREDRAW, FALSE, 0);
    ListView_DeleteAllItems(app->list_tracks);
    for (i = 0; i < app->album_count; ++i) {
        NaviAlbum *a = &app->albums[i];
        ZeroMemory(&lvi, sizeof(lvi));
        lvi.mask = LVIF_TEXT | LVIF_PARAM;
        lvi.iItem = i;
        lvi.pszText = a->name;
        lvi.lParam = i;
        ListView_InsertItem(app->list_tracks, &lvi);
        ListView_SetItemText(app->list_tracks, i, 1, a->artist);
        _snprintf(buf, sizeof(buf), "%d", a->year);
        ListView_SetItemText(app->list_tracks, i, 2, a->year ? buf : "");
        _snprintf(buf, sizeof(buf), "%d brani", a->song_count);
        ListView_SetItemText(app->list_tracks, i, 3, buf);
    }
    SendMessageA(app->list_tracks, WM_SETREDRAW, TRUE, 0);
    InvalidateRect(app->list_tracks, NULL, TRUE);
}

static void populate_listview_playlists(NaviApp *app) {
    int i;
    char buf[32];
    LVITEMA lvi;
    app->list_view_kind = 2;
    set_list_columns(app, 2);
    SendMessageA(app->list_tracks, WM_SETREDRAW, FALSE, 0);
    ListView_DeleteAllItems(app->list_tracks);
    for (i = 0; i < app->playlist_count; ++i) {
        NaviPlaylist *p = &app->playlists[i];
        ZeroMemory(&lvi, sizeof(lvi));
        lvi.mask = LVIF_TEXT | LVIF_PARAM;
        lvi.iItem = i;
        lvi.pszText = p->name;
        lvi.lParam = i;
        ListView_InsertItem(app->list_tracks, &lvi);
        ListView_SetItemText(app->list_tracks, i, 1, "Playlist");
        _snprintf(buf, sizeof(buf), "%02d:%02d", p->duration_sec / 60, p->duration_sec % 60);
        ListView_SetItemText(app->list_tracks, i, 2, buf);
        _snprintf(buf, sizeof(buf), "%d brani", p->song_count);
        ListView_SetItemText(app->list_tracks, i, 3, buf);
    }
    SendMessageA(app->list_tracks, WM_SETREDRAW, TRUE, 0);
    InvalidateRect(app->list_tracks, NULL, TRUE);
}

static void populate_listview_artists(NaviApp *app) {
    int i;
    char buf[32];
    LVITEMA lvi;
    app->list_view_kind = 3;
    set_list_columns(app, 3);
    SendMessageA(app->list_tracks, WM_SETREDRAW, FALSE, 0);
    ListView_DeleteAllItems(app->list_tracks);
    for (i = 0; i < app->artist_count; ++i) {
        NaviArtist *ar = &app->artists[i];
        ZeroMemory(&lvi, sizeof(lvi));
        lvi.mask = LVIF_TEXT | LVIF_PARAM;
        lvi.iItem = i;
        lvi.pszText = ar->name;
        lvi.lParam = i;
        ListView_InsertItem(app->list_tracks, &lvi);
        ListView_SetItemText(app->list_tracks, i, 1, "Artista");
        _snprintf(buf, sizeof(buf), "%d album", ar->album_count);
        ListView_SetItemText(app->list_tracks, i, 2, buf);
        ListView_SetItemText(app->list_tracks, i, 3, "");
    }
    SendMessageA(app->list_tracks, WM_SETREDRAW, TRUE, 0);
    InvalidateRect(app->list_tracks, NULL, TRUE);
}

static void load_full_library(NaviApp *app) {
    NaviAuth auth;
    NaviSubsonicStatus st;
    HCURSOR old_cur;
    int n;
    if (!app->settings.username[0]) return;
    old_cur = SetCursor(LoadCursorA(NULL, IDC_WAIT));
    fill_auth_from_settings(app, &auth);
    n = navi_subsonic_get_all_songs(&auth, app->tracks, NAVI98_MAX_TRACKS, &st);
    SetCursor(old_cur);
    if (n >= 0) {
        app->track_count = n;
        app->tracks_is_library = 1;
    }
    populate_listview_tracks(app);
}

static void populate_combo_filter(NaviApp *app) {
    int i;
    char item[160];
    SendMessageA(app->combo_filter, CB_RESETCONTENT, 0, 0);
    SendMessageA(app->combo_filter, CB_ADDSTRING, 0, (LPARAM)"All Audio");
    SendMessageA(app->combo_filter, CB_ADDSTRING, 0, (LPARAM)"Coda Attiva");
    for (i = 0; i < app->album_count && i < 25; ++i) {
        _snprintf(item, sizeof(item) - 1, "Album: %s", app->albums[i].name);
        item[sizeof(item) - 1] = '\0';
        SendMessageA(app->combo_filter, CB_ADDSTRING, 0, (LPARAM)item);
    }
    SendMessageA(app->combo_filter, CB_SETCURSEL, 0, 0);
}

void navi_ui_refresh_library(NaviApp *app) {
    NaviAuth auth;
    NaviSubsonicStatus st;
    HCURSOR old_cur;
    int n;
    if (!app->settings.username[0]) return;

    old_cur = SetCursor(LoadCursorA(NULL, IDC_WAIT));
    fill_auth_from_settings(app, &auth);
    app->album_count = navi_subsonic_get_album_list2(&auth, "newest", 60,
                                                     app->albums, NAVI98_MAX_ALBUMS, &st);
    if (app->album_count < 0) app->album_count = 0;
    app->artist_count = navi_subsonic_get_artists(&auth, app->artists,
                                                  NAVI98_MAX_ARTISTS, &st);
    if (app->artist_count < 0) app->artist_count = 0;
    app->playlist_count = navi_subsonic_get_playlists(&auth, app->playlists,
                                                      NAVI98_MAX_PLAYLISTS, &st);
    if (app->playlist_count < 0) app->playlist_count = 0;

    n = navi_subsonic_get_all_songs(&auth, app->tracks, NAVI98_MAX_TRACKS, &st);
    if (n >= 0) {
        app->track_count = n;
        app->tracks_is_library = 1;
    } else if (app->album_count > 0) {
        n = navi_subsonic_get_album(&auth, app->albums[0].id, app->tracks, NAVI98_MAX_TRACKS, &st);
        if (n >= 0) {
            app->track_count = n;
            app->tracks_is_library = 0;
        }
    }
    SetCursor(old_cur);

    populate_combo_filter(app);
    if (app->active_task == TASK_ARTISTS) {
        populate_listview_artists(app);
    } else if (app->active_task == TASK_ALBUMS) {
        populate_listview_albums(app);
    } else if (app->active_task == TASK_PLAYLISTS) {
        populate_listview_playlists(app);
    } else {
        populate_listview_tracks(app);
    }
    InvalidateRect(app->hwnd, NULL, FALSE);
}

static void play_track_index(NaviApp *app, int idx) {
    NaviAuth auth;
    char url[NAVI98_MAX_URL_LEN];
    if (idx < 0 || idx >= app->track_count) return;

    fill_auth_from_settings(app, &auth);
    if (app->queue_count == 0 || app->list_view_kind == 0) {
        int copy = app->track_count < NAVI98_MAX_QUEUE ? app->track_count : NAVI98_MAX_QUEUE;
        memcpy(app->queue, app->tracks, sizeof(NaviTrack) * (size_t)copy);
        app->queue_count = copy;
    }
    app->queue_pos = idx;
    app->scrobble_sent = 0;

    navi_subsonic_build_stream_url(&auth, app->tracks[idx].id, url, sizeof(url));
    navi_audio_play_url(app->player, url, app->tracks[idx].duration_sec);
    InvalidateRect(app->hwnd, NULL, FALSE);
}

static void trigger_play_or_toggle(NaviApp *app) {
    NaviPlayerInfo info;
    navi_audio_get_info(app->player, &info);
    if (info.state == PLAYER_PLAYING || info.state == PLAYER_PAUSED) {
        navi_audio_pause_toggle(app->player);
    } else {
        /* Avvia la traccia selezionata o il primo brano in coda/libreria */
        int sel = ListView_GetNextItem(app->list_tracks, -1, LVNI_SELECTED);
        if (app->list_view_kind == 0 && sel >= 0 && sel < app->track_count) {
            play_track_index(app, sel);
        } else if (app->queue_pos >= 0 && app->queue_pos < app->queue_count) {
            play_track_index(app, app->queue_pos);
        } else if (app->track_count > 0) {
            play_track_index(app, 0);
        } else {
            MessageBoxA(app->hwnd,
                        "Nessun brano caricato. Apri 'Server Login' per connetterti a Navidrome.",
                        NAVI98_APP_NAME, MB_ICONINFORMATION);
        }
    }
    InvalidateRect(app->hwnd, NULL, FALSE);
}

static void compute_layout(NaviApp *app, int w, int h) {
    NaviHitRects *hr = &app->rc;
    int i, bot_h = 84, top_h = 34, left_w = 114;

    ZeroMemory(hr, sizeof(*hr));

    if (app->mini_mode) {
        SetRect(&hr->viewport, 10, 8, w - 10, h - bot_h - 2);
        SetRect(&hr->green_bar, hr->viewport.left + 8, hr->viewport.bottom - 22, hr->viewport.right - 8, hr->viewport.bottom - 4);
        SetRect(&hr->play_orb, 14, h - 72, 74, h - 12);
        SetRect(&hr->stop_pill, 82, h - 62, 116, h - 22);
        SetRect(&hr->seek_bar, 130, h - 64, w - 54, h - 46);
        SetRect(&hr->vol_mute, 130, h - 38, 152, h - 16);
        SetRect(&hr->vol_bar, 156, h - 38, 240, h - 18);
        SetRect(&hr->tr_prev, w - 150, h - 38, w - 126, h - 16);
        SetRect(&hr->tr_rew,  w - 124, h - 38, w - 100, h - 16);
        SetRect(&hr->tr_play, w - 98,  h - 38, w - 74,  h - 16);
        SetRect(&hr->tr_next, w - 72,  h - 38, w - 48,  h - 16);
        SetRect(&hr->mini_btn, w - 40, h - 42, w - 12, h - 14);
        ShowWindow(app->combo_filter, SW_HIDE);
        ShowWindow(app->list_tracks, SW_HIDE);
        ShowWindow(app->edit_search, SW_HIDE);
        ShowWindow(app->btn_search, SW_HIDE);
        return;
    }

    /* Vaschetta superiore destra */
    SetRect(&hr->round_btn[0], w - 278, 5, w - 254, 29);
    SetRect(&hr->round_btn[1], w - 248, 5, w - 224, 29);
    SetRect(&hr->round_btn[2], w - 218, 5, w - 194, 29);
    ShowWindow(app->combo_filter, SW_SHOW);
    MoveWindow(app->combo_filter, w - 186, 6, 172, 180, TRUE);

    /* Viewport nero principale */
    SetRect(&hr->viewport, left_w + 2, top_h + 6, w - 14, h - bot_h - 4);
    SetRect(&hr->green_bar, hr->viewport.left + 8, hr->viewport.bottom - 26, hr->viewport.right - 8, hr->viewport.bottom - 4);
    SetRect(&hr->viz_canvas, hr->viewport.left + 22, hr->viewport.top + 46, hr->viewport.right - 22, hr->green_bar.top - 30);
    SetRect(&hr->viz_prev, hr->viz_canvas.left, hr->viz_canvas.bottom + 6, hr->viz_canvas.left + 20, hr->viz_canvas.bottom + 24);
    SetRect(&hr->viz_next, hr->viz_prev.right + 4, hr->viz_prev.top, hr->viz_prev.right + 24, hr->viz_prev.bottom);

    /* 7 pulsanti taskbar verticali a sinistra */
    {
        int vp_h = hr->viewport.bottom - hr->viewport.top;
        int tile_h = (vp_h - 24) / 7;
        int start_y = hr->viewport.top + 12;
        if (tile_h > 56) tile_h = 56;
        if (tile_h < 38) tile_h = 38;
        for (i = 0; i < 7; ++i) {
            SetRect(&hr->task_btn[i], 4, start_y + i * tile_h, left_w + 2, start_y + (i + 1) * tile_h);
        }
    }

    /* Controlli figli visibili solo in modalita' lista */
    if (app->active_task == TASK_NOW_PLAYING) {
        ShowWindow(app->list_tracks, SW_HIDE);
        ShowWindow(app->edit_search, SW_HIDE);
        ShowWindow(app->btn_search, SW_HIDE);
    } else {
        int vx = hr->viewport.left + 12;
        int vy = hr->viewport.top + 38;
        int vw = (hr->viewport.right - hr->viewport.left) - 24;
        int vh = (hr->green_bar.top - vy) - 8;
        ShowWindow(app->edit_search, SW_SHOW);
        ShowWindow(app->btn_search, SW_SHOW);
        ShowWindow(app->list_tracks, SW_SHOW);
        MoveWindow(app->edit_search, hr->viewport.right - 224, hr->viewport.top + 10, 156, 22, TRUE);
        MoveWindow(app->btn_search,  hr->viewport.right - 64,  hr->viewport.top + 10, 52, 22, TRUE);
        MoveWindow(app->list_tracks, vx, vy, vw, vh > 60 ? vh : 60, TRUE);
    }

    /* Barra trasporto inferiore */
    SetRect(&hr->corner_badge, 2, h - bot_h + 6, 120, h - 2);
    SetRect(&hr->play_orb, 134, h - 74, 198, h - 10);
    SetRect(&hr->stop_pill, 206, h - 63, 242, h - 21);
    SetRect(&hr->seek_bar, 260, h - 62, w - 58, h - 44);
    SetRect(&hr->vol_mute, 260, h - 36, 282, h - 14);
    SetRect(&hr->vol_bar, 288, h - 34, 384, h - 16);
    SetRect(&hr->tr_prev, w - 180, h - 36, w - 154, h - 14);
    SetRect(&hr->tr_rew,  w - 150, h - 36, w - 124, h - 14);
    SetRect(&hr->tr_play, w - 120, h - 36, w - 94,  h - 14);
    SetRect(&hr->tr_next, w - 90,  h - 36, w - 64,  h - 14);
    SetRect(&hr->mini_btn, w - 46, h - 44, w - 14, h - 12);
}

static void toggle_mini_mode(NaviApp *app) {
    app->mini_mode = !app->mini_mode;
    if (app->mini_mode) {
        SetWindowPos(app->hwnd, HWND_TOPMOST, 0, 0, 520, 186, SWP_NOMOVE);
    } else {
        SetWindowPos(app->hwnd, HWND_NOTOPMOST, 0, 0, 820, 580, SWP_NOMOVE);
    }
    InvalidateRect(app->hwnd, NULL, TRUE);
}

/* ---------- Dialogo Login con selettori Bitrate / Senza Decodifica e Buffer ---------- */

static const int BITRATE_VALUES[5] = { 128, 160, 192, 320, 0 };
static const char *BITRATE_LABELS[5] = {
    "MP3 128 kbps (PIII 450-550 MHz)",
    "MP3 160 kbps (Pentium III cons.)",
    "MP3 192 kbps (PIII 800 MHz+)",
    "MP3 320 kbps (CPU moderna)",
    "Senza decodifica / Originale (raw)"
};

static const int BUFFER_VALUES[5] = { 64, 128, 256, 512, 1024 };
static const char *BUFFER_LABELS[5] = {
    "64 KB (minimo)",
    "128 KB",
    "256 KB (default)",
    "512 KB (LAN)",
    "1024 KB (512 MB+)"
};

static void read_login_combos(HWND dlg, int *out_kbps, int *out_buf) {
    int bi = (int)SendDlgItemMessageA(dlg, IDC_BITRATE_COMBO, CB_GETCURSEL, 0, 0);
    int ui = (int)SendDlgItemMessageA(dlg, IDC_BUFFER_COMBO,  CB_GETCURSEL, 0, 0);
    if (bi < 0 || bi >= 5) bi = 1;
    if (ui < 0 || ui >= 5) ui = 2;
    *out_kbps = BITRATE_VALUES[bi];
    *out_buf  = BUFFER_VALUES[ui];
}

static INT_PTR CALLBACK LoginDlgProc(HWND dlg, UINT msg, WPARAM wParam, LPARAM lParam) {
    NaviApp *app = (NaviApp *)GetWindowLongPtrA(dlg, GWLP_USERDATA);
    switch (msg) {
    case WM_INITDIALOG: {
        int i, sel_br = 1, sel_bf = 2;
        app = (NaviApp *)lParam;
        SetWindowLongPtrA(dlg, GWLP_USERDATA, (LONG_PTR)app);
        SetDlgItemTextA(dlg, IDC_SERVER_URL, app->settings.server_url);
        SetDlgItemTextA(dlg, IDC_USERNAME,   app->settings.username);
        SetDlgItemTextA(dlg, IDC_PASSWORD,   app->settings.password);
        CheckDlgButton(dlg, IDC_SAVE_CREDS, app->settings.save_creds ? BST_CHECKED : BST_UNCHECKED);

        for (i = 0; i < 5; ++i) {
            SendDlgItemMessageA(dlg, IDC_BITRATE_COMBO, CB_ADDSTRING, 0, (LPARAM)BITRATE_LABELS[i]);
            if (BITRATE_VALUES[i] == app->settings.transcode_kbps) sel_br = i;
        }
        SendDlgItemMessageA(dlg, IDC_BITRATE_COMBO, CB_SETCURSEL, (WPARAM)sel_br, 0);

        for (i = 0; i < 5; ++i) {
            SendDlgItemMessageA(dlg, IDC_BUFFER_COMBO, CB_ADDSTRING, 0, (LPARAM)BUFFER_LABELS[i]);
            if (BUFFER_VALUES[i] == app->settings.buffer_kb) sel_bf = i;
        }
        SendDlgItemMessageA(dlg, IDC_BUFFER_COMBO, CB_SETCURSEL, (WPARAM)sel_bf, 0);

        SetDlgItemTextA(dlg, IDC_SECURITY_WARN,
            app->settings.dpapi_available
            ? "DPAPI rilevato (Windows 2000/XP+): le credenziali verranno cifrate con CryptProtectData."
            : "ATTENZIONE Win98/Me: DPAPI assente. Salvataggio credenziali con offuscamento base locale.");
        return TRUE;
    }
    case WM_COMMAND:
        if (LOWORD(wParam) == IDC_TEST_BTN || LOWORD(wParam) == IDOK) {
            NaviAuth auth;
            NaviSubsonicStatus st;
            int sel_kbps = 160, sel_buf = 256;
            ZeroMemory(&auth, sizeof(auth));
            GetDlgItemTextA(dlg, IDC_SERVER_URL, auth.server_url, sizeof(auth.server_url));
            GetDlgItemTextA(dlg, IDC_USERNAME,   auth.username,   sizeof(auth.username));
            GetDlgItemTextA(dlg, IDC_PASSWORD,   auth.password,   sizeof(auth.password));
            read_login_combos(dlg, &sel_kbps, &sel_buf);
            auth.transcode_kbps = sel_kbps;

            SetDlgItemTextA(dlg, IDC_LOGIN_STATUS, "Verifica connessione in corso...");
            UpdateWindow(dlg);
            if (navi_subsonic_ping(&auth, &st) == 0) {
                strncpy(app->settings.server_url, auth.server_url, sizeof(app->settings.server_url) - 1);
                strncpy(app->settings.username,   auth.username,   sizeof(app->settings.username) - 1);
                strncpy(app->settings.password,   auth.password,   sizeof(app->settings.password) - 1);
                app->settings.save_creds     = (IsDlgButtonChecked(dlg, IDC_SAVE_CREDS) == BST_CHECKED);
                app->settings.transcode_kbps = sel_kbps;
                app->settings.buffer_kb      = sel_buf;
                if (app->player) navi_audio_set_buffer_kb(app->player, sel_buf);
                navi_settings_save(&app->settings, app->exe_dir);
                SetDlgItemTextA(dlg, IDC_LOGIN_STATUS, "Connessione riuscita!");
                if (LOWORD(wParam) == IDOK) EndDialog(dlg, IDOK);
            } else {
                SetDlgItemTextA(dlg, IDC_LOGIN_STATUS, st.error_msg);
            }
            return TRUE;
        }
        if (LOWORD(wParam) == IDCANCEL) {
            EndDialog(dlg, IDCANCEL);
            return TRUE;
        }
        break;
    }
    return FALSE;
}

BOOL navi_ui_show_login_dialog(NaviApp *app, HWND parent) {
    return DialogBoxParamA(app->hinst, MAKEINTRESOURCEA(IDD_LOGIN),
                           parent, LoginDlgProc, (LPARAM)app) == IDOK;
}

/* ---------- Painting principale WMP 7 ---------- */

static void paint_ui(NaviApp *app, HDC hdc, int w, int h) {
    NaviHitRects *hr = &app->rc;
    NaviPlayerInfo info;
    RECT rcAll = { 0, 0, w, h };
    RECT tray;
    static const char *TASK_LABELS[7] = {
        "Now\nPlaying", "Media\nLibrary", "Artisti", "Album",
        "Playlist", "Coda\nAttiva", "Server\nLogin"
    };
    int i;
    char title_buf[260], green_buf[180], time_buf[32];

    if (app->player) navi_audio_get_info(app->player, &info);
    else ZeroMemory(&info, sizeof(info));

    /* Scocca grigio-argento spazzolato */
    fill_vgrad(hdc, &rcAll, RGB(194, 197, 203), RGB(122, 128, 138));
    draw_bevel(hdc, &rcAll, RGB(236, 238, 242), RGB(58, 62, 70), 2);

    if (!app->mini_mode) {
        /* Vaschetta superiore destra con stondatura in basso a sinistra */
        {
            HRGN rgnTray;
            HPEN pOuter, pInner, oldP;
            HBRUSH oldB;
            SetRect(&tray, w - 294, 0, w - 2, 35);
            rgnTray = CreateRoundRectRgn(tray.left, tray.top - 22, tray.right + 22, tray.bottom, 34, 34);
            SelectClipRgn(hdc, rgnTray);
            fill_vgrad(hdc, &tray, RGB(212, 215, 220), RGB(154, 159, 168));
            SelectClipRgn(hdc, NULL);
            DeleteObject(rgnTray);

            oldB = (HBRUSH)SelectObject(hdc, GetStockObject(NULL_BRUSH));
            pInner = CreatePen(PS_SOLID, 1, RGB(242, 244, 248));
            pOuter = CreatePen(PS_SOLID, 1, RGB(96, 102, 112));
            oldP = (HPEN)SelectObject(hdc, pInner);
            RoundRect(hdc, tray.left + 1, tray.top - 22, tray.right + 22, tray.bottom - 1, 32, 32);
            SelectObject(hdc, pOuter);
            RoundRect(hdc, tray.left, tray.top - 22, tray.right + 22, tray.bottom, 34, 34);
            SelectObject(hdc, oldP);
            SelectObject(hdc, oldB);
            DeleteObject(pInner);
            DeleteObject(pOuter);
        }

        draw_round_button(hdc, &hr->round_btn[0], app->active_task == TASK_NOW_PLAYING, 0);
        draw_round_button(hdc, &hr->round_btn[1], app->active_task == TASK_QUEUE, 1);
        draw_round_button(hdc, &hr->round_btn[2], app->settings.shuffle, 2);

        /* Taskbar verticale sinistra a 7 tessere con testo centrato verticalmente */
        for (i = 0; i < 7; ++i) {
            int active = ((int)app->active_task == i);
            RECT *tr = &hr->task_btn[i];
            if (active) {
                fill_vgrad(hdc, tr, RGB(78, 120, 238), RGB(12, 36, 118));
                draw_bevel(hdc, tr, RGB(144, 178, 255), RGB(8, 24, 78), 1);
            } else {
                fill_vgrad(hdc, tr, RGB(206, 210, 216), RGB(144, 149, 158));
                draw_bevel(hdc, tr, RGB(236, 239, 244), RGB(76, 80, 88), 1);
            }
            draw_task_watermark(hdc, tr, i);
            SetBkMode(hdc, TRANSPARENT);
            SelectObject(hdc, app->font_task);
            {
                RECT calc = *tr;
                RECT tx = *tr;
                int th;
                calc.right -= 8;
                DrawTextA(hdc, TASK_LABELS[i], -1, &calc, DT_RIGHT | DT_CALCRECT);
                th = calc.bottom - calc.top;
                tx.right -= 8;
                tx.top = tr->top + ((tr->bottom - tr->top) - th) / 2;
                tx.bottom = tx.top + th + 2;
                /* Ombra nera testo */
                OffsetRect(&tx, 1, 1);
                SetTextColor(hdc, RGB(16, 20, 28));
                DrawTextA(hdc, TASK_LABELS[i], -1, &tx, DT_RIGHT | DT_TOP);
                OffsetRect(&tx, -1, -1);
                SetTextColor(hdc, RGB(255, 255, 255));
                DrawTextA(hdc, TASK_LABELS[i], -1, &tx, DT_RIGHT | DT_TOP);
            }
        }
    }

    /* Viewport nero incassato */
    fill_solid(hdc, &hr->viewport, RGB(0, 0, 0));
    draw_bevel(hdc, &hr->viewport, RGB(50, 54, 62), RGB(204, 208, 214), 2);

    /* Titolo brano corrente */
    if (app->queue_pos >= 0 && app->queue_pos < app->queue_count) {
        _snprintf(title_buf, sizeof(title_buf) - 1, "%s - %s",
                  app->queue[app->queue_pos].artist, app->queue[app->queue_pos].title);
    } else {
        strcpy(title_buf, "SubNav 2000 - Nessun brano in coda");
    }
    title_buf[sizeof(title_buf) - 1] = '\0';

    SetBkMode(hdc, TRANSPARENT);
    if (app->mini_mode) {
        RECT t = { hr->viewport.left + 10, hr->viewport.top + 8, hr->viewport.right - 10, hr->green_bar.top - 2 };
        SelectObject(hdc, app->font_title);
        SetTextColor(hdc, RGB(255, 255, 255));
        DrawTextA(hdc, title_buf, -1, &t, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    } else if (app->active_task == TASK_NOW_PLAYING) {
        RECT t = { hr->viewport.left + 22, hr->viewport.top + 10, hr->viewport.right - 22, hr->viewport.top + 40 };
        SelectObject(hdc, app->font_title);
        SetTextColor(hdc, RGB(255, 255, 255));
        DrawTextA(hdc, title_buf, -1, &t, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);

        if (app->viz_mode == VIZ_AMBIENCE_SWIRL) {
            draw_ambience_swirl(hdc, &hr->viz_canvas, app->viz_phase, info.state == PLAYER_PLAYING);
        } else if (app->viz_mode == VIZ_SPECTRUM_BARS) {
            draw_spectrum_bars(hdc, &hr->viz_canvas, app->viz_phase, info.state == PLAYER_PLAYING);
        } else {
            RECT d = hr->viz_canvas;
            char det[512];
            fill_solid(hdc, &d, RGB(12, 16, 26));
            draw_bevel(hdc, &d, RGB(44, 50, 66), RGB(110, 120, 145), 1);
            InflateRect(&d, -20, -20);
            _snprintf(det, sizeof(det) - 1,
                      "Server: %s\nModalita' stream: %s\nBuffer: %d KB\nBackend audio: %s\nStato: %s",
                      app->settings.server_url,
                      app->settings.transcode_kbps > 0 ? "Transcoding MP3" : "Senza decodifica (raw)",
                      app->settings.buffer_kb,
                      info.using_bass ? "BASS legacy" : "ACM MP3 / waveOut integrato",
                      info.status_text);
            SelectObject(hdc, app->font_small);
            SetTextColor(hdc, RGB(220, 232, 248));
            DrawTextA(hdc, det, -1, &d, DT_LEFT | DT_TOP | DT_WORDBREAK);
        }

        /* Pulsanti < > e nome visualizzazione */
        fill_solid(hdc, &hr->viz_prev, RGB(212, 208, 200));
        draw_bevel(hdc, &hr->viz_prev, RGB(255, 255, 255), RGB(64, 64, 64), 1);
        fill_solid(hdc, &hr->viz_next, RGB(212, 208, 200));
        draw_bevel(hdc, &hr->viz_next, RGB(255, 255, 255), RGB(64, 64, 64), 1);
        SelectObject(hdc, app->font_small);
        SetTextColor(hdc, RGB(0, 0, 0));
        DrawTextA(hdc, "<", -1, &hr->viz_prev, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        DrawTextA(hdc, ">", -1, &hr->viz_next, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        {
            RECT lbl = { hr->viz_next.right + 10, hr->viz_next.top, hr->viz_canvas.right, hr->viz_next.bottom };
            const char *vname = app->viz_mode == VIZ_AMBIENCE_SWIRL ? "Ambience: Swirl"
                              : app->viz_mode == VIZ_SPECTRUM_BARS  ? "Analizzatore Spettro"
                                                                    : "Dettagli Stream";
            SetTextColor(hdc, RGB(230, 233, 239));
            DrawTextA(hdc, vname, -1, &lbl, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        }
    } else {
        RECT t = { hr->viewport.left + 12, hr->viewport.top + 8, hr->viewport.right - 230, hr->viewport.top + 32 };
        const char *hdr = app->active_task == TASK_ALBUMS    ? "Album"
                        : app->active_task == TASK_PLAYLISTS ? "Playlist"
                        : app->active_task == TASK_ARTISTS   ? "Artisti"
                        : app->active_task == TASK_QUEUE     ? "Coda di riproduzione"
                                                             : "Media Library";
        SelectObject(hdc, app->font_title);
        SetTextColor(hdc, RGB(255, 255, 255));
        DrawTextA(hdc, hdr, -1, &t, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    }

    /* Riga verde fosforo sul fondo del viewport nero */
    {
        RECT orb = { hr->green_bar.left + 2, hr->green_bar.top + 4, hr->green_bar.left + 16, hr->green_bar.top + 18 };
        HBRUSH ob = CreateSolidBrush(info.state == PLAYER_PLAYING ? RGB(68, 92, 224) : RGB(96, 100, 108));
        HPEN   op = CreatePen(PS_SOLID, 1, RGB(24, 34, 80));
        HBRUSH oldB = (HBRUSH)SelectObject(hdc, ob);
        HPEN   oldP = (HPEN)SelectObject(hdc, op);
        RECT txtR = { orb.right + 8, hr->green_bar.top, hr->green_bar.right - 64, hr->green_bar.bottom };
        RECT timR = { hr->green_bar.right - 60, hr->green_bar.top, hr->green_bar.right - 2, hr->green_bar.bottom };

        Ellipse(hdc, orb.left, orb.top, orb.right, orb.bottom);
        SelectObject(hdc, oldB);
        SelectObject(hdc, oldP);
        DeleteObject(ob);
        DeleteObject(op);

        if (info.state == PLAYER_PLAYING) {
            _snprintf(green_buf, sizeof(green_buf) - 1, "%s", info.status_text);
        } else {
            _snprintf(green_buf, sizeof(green_buf) - 1, "%s", info.status_text[0] ? info.status_text : "Stopped");
        }
        green_buf[sizeof(green_buf) - 1] = '\0';
        _snprintf(time_buf, sizeof(time_buf), "%02d:%02d", info.position_sec / 60, info.position_sec % 60);

        SelectObject(hdc, app->font_green);
        SetTextColor(hdc, RGB(76, 255, 76));
        DrawTextA(hdc, green_buf, -1, &txtR, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        DrawTextA(hdc, time_buf,  -1, &timR, DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
    }

    /* Badge angolare "SubNav 2000" in basso a sinistra con stondatura in alto a destra */
    if (!app->mini_mode) {
        RECT *cb = &hr->corner_badge;
        HRGN rgnBadge = CreateRoundRectRgn(cb->left - 24, cb->top, cb->right, cb->bottom + 24, 42, 42);
        HPEN pOuter, pInner, oldP;
        HBRUSH oldB;
        SelectClipRgn(hdc, rgnBadge);
        fill_vgrad(hdc, cb, RGB(96, 106, 124), RGB(28, 38, 58));
        SelectClipRgn(hdc, NULL);
        DeleteObject(rgnBadge);

        oldB = (HBRUSH)SelectObject(hdc, GetStockObject(NULL_BRUSH));
        pInner = CreatePen(PS_SOLID, 1, RGB(204, 210, 222));
        pOuter = CreatePen(PS_SOLID, 1, RGB(46, 52, 64));
        oldP = (HPEN)SelectObject(hdc, pInner);
        RoundRect(hdc, cb->left - 24, cb->top, cb->right, cb->bottom + 24, 42, 42);
        SelectObject(hdc, pOuter);
        RoundRect(hdc, cb->left - 24, cb->top + 1, cb->right - 1, cb->bottom + 24, 40, 40);

        SelectObject(hdc, oldP);
        SelectObject(hdc, oldB);
        DeleteObject(pInner);
        DeleteObject(pOuter);

        if (app->app_icon) {
            DrawIconEx(hdc, cb->left + 12, cb->bottom - 54, app->app_icon, 32, 32, 0, NULL, DI_NORMAL);
        }

        SelectObject(hdc, app->font_brand);
        SetTextColor(hdc, RGB(240, 245, 255));
        {
            RECT br = *cb;
            br.left += 11; br.bottom -= 9;
            DrawTextA(hdc, "SubNav 2000", -1, &br, DT_LEFT | DT_BOTTOM | DT_SINGLELINE);
        }
    }

    /* Pulsante circolare Play/Pausa gigante */
    {
        RECT *p = &hr->play_orb;
        int cx = (p->left + p->right) / 2;
        int cy = (p->top + p->bottom) / 2;
        HBRUSH br = CreateSolidBrush(RGB(198, 202, 208));
        HPEN   pn = CreatePen(PS_SOLID, 2, RGB(82, 86, 94));
        HBRUSH ob = (HBRUSH)SelectObject(hdc, br);
        HPEN   op = (HPEN)SelectObject(hdc, pn);
        Ellipse(hdc, p->left, p->top, p->right, p->bottom);
        {
            HBRUSH sb = CreateSolidBrush(RGB(238, 240, 244));
            HPEN   sp = CreatePen(PS_NULL, 0, 0);
            SelectObject(hdc, sb); SelectObject(hdc, sp);
            Ellipse(hdc, p->left + 8, p->top + 5, p->right - 14, p->top + 28);
            DeleteObject(sb); DeleteObject(sp);
        }
        {
            HBRUSH ib = CreateSolidBrush(RGB(74, 78, 86));
            HPEN   ip = CreatePen(PS_SOLID, 1, RGB(46, 50, 58));
            SelectObject(hdc, ib); SelectObject(hdc, ip);
            if (info.state == PLAYER_PLAYING) {
                Rectangle(hdc, cx - 9, cy - 11, cx - 3, cy + 11);
                Rectangle(hdc, cx + 3, cy - 11, cx + 9, cy + 11);
            } else {
                POINT tri[3] = { { cx - 7, cy - 12 }, { cx + 12, cy }, { cx - 7, cy + 12 } };
                Polygon(hdc, tri, 3);
            }
            DeleteObject(ib); DeleteObject(ip);
        }
        SelectObject(hdc, ob);
        SelectObject(hdc, op);
        DeleteObject(br);
        DeleteObject(pn);
    }

    /* Pillola Stop */
    {
        RECT *s = &hr->stop_pill;
        int cx = (s->left + s->right) / 2;
        int cy = (s->top + s->bottom) / 2;
        HBRUSH br = CreateSolidBrush(RGB(204, 208, 214));
        HPEN   pn = CreatePen(PS_SOLID, 2, RGB(90, 94, 102));
        HBRUSH ob = (HBRUSH)SelectObject(hdc, br);
        HPEN   op = (HPEN)SelectObject(hdc, pn);
        RoundRect(hdc, s->left, s->top, s->right, s->bottom, 18, 18);
        {
            HBRUSH ib = CreateSolidBrush(RGB(82, 86, 94));
            SelectObject(hdc, ib);
            Rectangle(hdc, cx - 6, cy - 6, cx + 6, cy + 6);
            DeleteObject(ib);
        }
        SelectObject(hdc, ob); SelectObject(hdc, op);
        DeleteObject(br); DeleteObject(pn);
    }

    /* Seek bar bianca con cursore quadrato smussato */
    {
        RECT track = { hr->seek_bar.left, (hr->seek_bar.top + hr->seek_bar.bottom) / 2 - 2,
                       hr->seek_bar.right, (hr->seek_bar.top + hr->seek_bar.bottom) / 2 + 3 };
        int tw = track.right - track.left - 12;
        int tx = track.left;
        RECT thumb;
        fill_solid(hdc, &track, RGB(244, 245, 248));
        draw_bevel(hdc, &track, RGB(92, 96, 104), RGB(224, 226, 232), 1);
        if (info.duration_sec > 0 && tw > 0) {
            int pos = info.position_sec;
            if (pos > info.duration_sec) pos = info.duration_sec;
            tx = track.left + (pos * tw) / info.duration_sec;
        }
        SetRect(&thumb, tx, track.top - 5, tx + 13, track.bottom + 5);
        fill_vgrad(hdc, &thumb, RGB(238, 240, 244), RGB(176, 180, 188));
        draw_bevel(hdc, &thumb, RGB(255, 255, 255), RGB(68, 72, 80), 2);
    }

    /* Icona Mute */
    SelectObject(hdc, app->font_small);
    SetTextColor(hdc, app->muted ? RGB(176, 40, 40) : RGB(44, 48, 56));
    DrawTextA(hdc, app->muted ? "X" : "Vol", -1, &hr->vol_mute, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

    /* Volume a cuneo triangolare + cursore verticale */
    {
        RECT *vr = &hr->vol_bar;
        POINT tri[3] = {
            { vr->left, vr->bottom - 2 },
            { vr->right, vr->top + 2 },
            { vr->right, vr->bottom - 2 }
        };
        int vx = vr->left + ((vr->right - vr->left - 10) * (app->muted ? 0 : app->settings.volume)) / 100;
        RECT th = { vx, vr->top - 1, vx + 10, vr->bottom + 1 };
        HBRUSH br = CreateSolidBrush(RGB(174, 178, 186));
        HPEN   pn = CreatePen(PS_SOLID, 1, RGB(78, 82, 90));
        HBRUSH ob = (HBRUSH)SelectObject(hdc, br);
        HPEN   op = (HPEN)SelectObject(hdc, pn);
        Polygon(hdc, tri, 3);
        SelectObject(hdc, ob); SelectObject(hdc, op);
        DeleteObject(br); DeleteObject(pn);
        fill_vgrad(hdc, &th, RGB(242, 244, 248), RGB(178, 182, 190));
        draw_bevel(hdc, &th, RGB(255, 255, 255), RGB(64, 68, 76), 1);
    }

    /* Frecce trasporto metalliche |< << > >| */
    SelectObject(hdc, app->font_small);
    SetTextColor(hdc, RGB(44, 48, 56));
    DrawTextA(hdc, "|<", -1, &hr->tr_prev, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    DrawTextA(hdc, "<<", -1, &hr->tr_rew,  DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    DrawTextA(hdc, ">",  -1, &hr->tr_play, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    DrawTextA(hdc, ">|", -1, &hr->tr_next, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

    /* Pulsante Mini-Player in basso a destra */
    fill_vgrad(hdc, &hr->mini_btn, RGB(218, 222, 228), RGB(154, 159, 168));
    draw_bevel(hdc, &hr->mini_btn, RGB(246, 248, 250), RGB(72, 76, 84), 1);
    SelectObject(hdc, app->font_small);
    SetTextColor(hdc, RGB(32, 36, 44));
    DrawTextA(hdc, app->mini_mode ? "[]" : "_", -1, &hr->mini_btn, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
}

/* ---------- Gestione click e drag sui controlli GDI ---------- */

static void handle_mouse_seek(NaviApp *app, int x) {
    NaviPlayerInfo info;
    int tw = app->rc.seek_bar.right - app->rc.seek_bar.left - 12;
    if (tw <= 0) return;
    navi_audio_get_info(app->player, &info);
    if (info.duration_sec > 0) {
        int rel = x - app->rc.seek_bar.left;
        if (rel < 0) rel = 0;
        if (rel > tw) rel = tw;
        navi_audio_seek_sec(app->player, (rel * info.duration_sec) / tw);
        InvalidateRect(app->hwnd, &app->rc.seek_bar, FALSE);
    }
}

static void handle_mouse_vol(NaviApp *app, int x) {
    int tw = app->rc.vol_bar.right - app->rc.vol_bar.left - 10;
    int rel = x - app->rc.vol_bar.left;
    int vol;
    if (tw <= 0) return;
    if (rel < 0) rel = 0;
    if (rel > tw) rel = tw;
    vol = (rel * 100) / tw;
    app->settings.volume = vol;
    app->muted = (vol == 0);
    navi_audio_set_volume(app->player, vol);
    navi_audio_set_mute(app->player, app->muted);
    InvalidateRect(app->hwnd, &app->rc.vol_bar, FALSE);
}

static void switch_task(NaviApp *app, NaviTaskTab tab) {
    RECT rc;
    NaviAuth auth;
    NaviSubsonicStatus st;
    if (tab == TASK_SERVER) {
        if (navi_ui_show_login_dialog(app, app->hwnd)) {
            navi_ui_refresh_library(app);
        }
        return;
    }
    app->active_task = tab;
    if (tab == TASK_ALBUMS) {
        if (app->album_count == 0 && app->settings.username[0]) {
            fill_auth_from_settings(app, &auth);
            app->album_count = navi_subsonic_get_album_list2(&auth, "newest", 60,
                                                             app->albums, NAVI98_MAX_ALBUMS, &st);
            if (app->album_count < 0) app->album_count = 0;
        }
        populate_listview_albums(app);
    } else if (tab == TASK_PLAYLISTS) {
        if (app->playlist_count == 0 && app->settings.username[0]) {
            fill_auth_from_settings(app, &auth);
            app->playlist_count = navi_subsonic_get_playlists(&auth, app->playlists,
                                                              NAVI98_MAX_PLAYLISTS, &st);
            if (app->playlist_count < 0) app->playlist_count = 0;
        }
        populate_listview_playlists(app);
    } else if (tab == TASK_ARTISTS) {
        if (app->artist_count == 0 && app->settings.username[0]) {
            HCURSOR old_cur = SetCursor(LoadCursorA(NULL, IDC_WAIT));
            fill_auth_from_settings(app, &auth);
            app->artist_count = navi_subsonic_get_artists(&auth, app->artists,
                                                          NAVI98_MAX_ARTISTS, &st);
            SetCursor(old_cur);
            if (app->artist_count < 0) app->artist_count = 0;
        }
        populate_listview_artists(app);
    } else if (tab == TASK_QUEUE) {
        if (app->queue_count > 0) {
            memcpy(app->tracks, app->queue, sizeof(NaviTrack) * (size_t)app->queue_count);
            app->track_count = app->queue_count;
            app->tracks_is_library = 0;
        }
        populate_listview_tracks(app);
    } else if (tab == TASK_LIBRARY) {
        if ((!app->tracks_is_library || app->track_count == 0) && app->settings.username[0]) {
            load_full_library(app);
        } else {
            populate_listview_tracks(app);
        }
    }

    GetClientRect(app->hwnd, &rc);
    compute_layout(app, rc.right, rc.bottom);
    InvalidateRect(app->hwnd, NULL, FALSE);
}

static LRESULT CALLBACK MainWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    NaviApp *app = (NaviApp *)GetWindowLongPtrA(hwnd, GWLP_USERDATA);

    switch (msg) {
    case WM_CREATE: {
        LPCREATESTRUCTA cs = (LPCREATESTRUCTA)lParam;
        LVCOLUMNA col;
        app = (NaviApp *)cs->lpCreateParams;
        SetWindowLongPtrA(hwnd, GWLP_USERDATA, (LONG_PTR)app);
        app->hwnd = hwnd;

        app->font_title = CreateFontA(20, 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, DEFAULT_QUALITY, 0, "Tahoma");
        app->font_task  = CreateFontA(13, 0, 0, 0, FW_BOLD,   0, 0, 0, DEFAULT_CHARSET, 0, 0, DEFAULT_QUALITY, 0, "Tahoma");
        app->font_small = CreateFontA(12, 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, DEFAULT_QUALITY, 0, "Tahoma");
        app->font_brand = CreateFontA(12, 0, 0, 0, FW_BOLD,   0, 0, 0, DEFAULT_CHARSET, 0, 0, DEFAULT_QUALITY, 0, "Tahoma");
        app->font_green = CreateFontA(13, 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, DEFAULT_QUALITY, FIXED_PITCH, "Courier New");
        app->app_icon   = (HICON)LoadImageA(app->hinst, MAKEINTRESOURCEA(IDI_APP_ICON), IMAGE_ICON, 32, 32, LR_DEFAULTCOLOR);
        if (app->app_icon) {
            HICON sm = (HICON)LoadImageA(app->hinst, MAKEINTRESOURCEA(IDI_APP_ICON), IMAGE_ICON, 16, 16, LR_DEFAULTCOLOR);
            SendMessageA(hwnd, WM_SETICON, ICON_BIG, (LPARAM)app->app_icon);
            if (sm) SendMessageA(hwnd, WM_SETICON, ICON_SMALL, (LPARAM)sm);
        }

        app->combo_filter = CreateWindowA("COMBOBOX", "", WS_CHILD | WS_VISIBLE | CBS_DROPDOWNLIST | WS_VSCROLL,
                                          0, 0, 160, 180, hwnd, (HMENU)IDC_COMBO_FILTER, app->hinst, NULL);
        SendMessageA(app->combo_filter, WM_SETFONT, (WPARAM)app->font_small, TRUE);
        SendMessageA(app->combo_filter, CB_ADDSTRING, 0, (LPARAM)"All Audio");
        SendMessageA(app->combo_filter, CB_SETCURSEL, 0, 0);

        app->edit_search = CreateWindowExA(WS_EX_CLIENTEDGE, "EDIT", "", WS_CHILD | ES_AUTOHSCROLL,
                                           0, 0, 150, 22, hwnd, (HMENU)IDC_EDIT_SEARCH, app->hinst, NULL);
        SendMessageA(app->edit_search, WM_SETFONT, (WPARAM)app->font_small, TRUE);

        app->btn_search = CreateWindowA("BUTTON", "Cerca", WS_CHILD,
                                        0, 0, 52, 22, hwnd, (HMENU)IDC_BTN_SEARCH, app->hinst, NULL);
        SendMessageA(app->btn_search, WM_SETFONT, (WPARAM)app->font_small, TRUE);

        app->list_tracks = CreateWindowExA(WS_EX_CLIENTEDGE, WC_LISTVIEWA, "",
                                           WS_CHILD | LVS_REPORT | LVS_SINGLESEL | LVS_SHOWSELALWAYS,
                                           0, 0, 300, 200, hwnd, (HMENU)IDC_LIST_TRACKS, app->hinst, NULL);
        ListView_SetExtendedListViewStyle(app->list_tracks, LVS_EX_FULLROWSELECT);
        ListView_SetBkColor(app->list_tracks, RGB(10, 14, 22));
        ListView_SetTextBkColor(app->list_tracks, RGB(10, 14, 22));
        ListView_SetTextColor(app->list_tracks, RGB(214, 226, 244));
        ZeroMemory(&col, sizeof(col));
        col.mask = LVCF_TEXT | LVCF_WIDTH;
        col.pszText = "Titolo";  col.cx = 220; ListView_InsertColumn(app->list_tracks, 0, &col);
        col.pszText = "Artista"; col.cx = 160; ListView_InsertColumn(app->list_tracks, 1, &col);
        col.pszText = "Album";   col.cx = 150; ListView_InsertColumn(app->list_tracks, 2, &col);
        col.pszText = "Durata";  col.cx = 72;  ListView_InsertColumn(app->list_tracks, 3, &col);

        SetTimer(hwnd, IDT_UI_REFRESH, 80, NULL);
        return 0;
    }

    case WM_SIZE:
        if (app) {
            compute_layout(app, LOWORD(lParam), HIWORD(lParam));
            InvalidateRect(hwnd, NULL, FALSE);
        }
        return 0;

    case WM_LBUTTONDOWN:
        if (app) {
            POINT pt = { (short)LOWORD(lParam), (short)HIWORD(lParam) };
            int i;
            if (!app->mini_mode) {
                for (i = 0; i < 7; ++i) {
                    if (PtInRect(&app->rc.task_btn[i], pt)) {
                        switch_task(app, (NaviTaskTab)i);
                        return 0;
                    }
                }
                if (PtInRect(&app->rc.round_btn[0], pt)) {
                    app->viz_mode = (NaviVizMode)((app->viz_mode + 1) % 3);
                    switch_task(app, TASK_NOW_PLAYING);
                    return 0;
                }
                if (PtInRect(&app->rc.round_btn[1], pt)) {
                    switch_task(app, app->active_task == TASK_QUEUE ? TASK_NOW_PLAYING : TASK_QUEUE);
                    return 0;
                }
                if (PtInRect(&app->rc.round_btn[2], pt)) {
                    app->settings.shuffle = !app->settings.shuffle;
                    InvalidateRect(hwnd, &app->rc.round_btn[2], FALSE);
                    return 0;
                }
                if (PtInRect(&app->rc.corner_badge, pt)) {
                    switch_task(app, TASK_SERVER);
                    return 0;
                }
                if (app->active_task == TASK_NOW_PLAYING && PtInRect(&app->rc.viz_prev, pt)) {
                    app->viz_mode = (NaviVizMode)((app->viz_mode + 2) % 3);
                    InvalidateRect(hwnd, &app->rc.viewport, FALSE);
                    return 0;
                }
                if (app->active_task == TASK_NOW_PLAYING && PtInRect(&app->rc.viz_next, pt)) {
                    app->viz_mode = (NaviVizMode)((app->viz_mode + 1) % 3);
                    InvalidateRect(hwnd, &app->rc.viewport, FALSE);
                    return 0;
                }
            }
            if (PtInRect(&app->rc.play_orb, pt) || PtInRect(&app->rc.tr_play, pt)) {
                trigger_play_or_toggle(app);
                return 0;
            }
            if (PtInRect(&app->rc.stop_pill, pt)) {
                navi_audio_stop(app->player);
                InvalidateRect(hwnd, NULL, FALSE);
                return 0;
            }
            if (PtInRect(&app->rc.tr_prev, pt)) {
                if (app->queue_pos > 0) play_track_index(app, app->queue_pos - 1);
                return 0;
            }
            if (PtInRect(&app->rc.tr_rew, pt)) {
                NaviPlayerInfo info;
                navi_audio_get_info(app->player, &info);
                navi_audio_seek_sec(app->player, info.position_sec > 10 ? info.position_sec - 10 : 0);
                return 0;
            }
            if (PtInRect(&app->rc.tr_next, pt)) {
                if (app->queue_pos + 1 < app->queue_count) play_track_index(app, app->queue_pos + 1);
                return 0;
            }
            if (PtInRect(&app->rc.vol_mute, pt)) {
                app->muted = !app->muted;
                navi_audio_set_mute(app->player, app->muted);
                InvalidateRect(hwnd, &app->rc.vol_mute, FALSE);
                InvalidateRect(hwnd, &app->rc.vol_bar, FALSE);
                return 0;
            }
            if (PtInRect(&app->rc.mini_btn, pt)) {
                toggle_mini_mode(app);
                return 0;
            }
            if (PtInRect(&app->rc.seek_bar, pt)) {
                app->drag_seek = 1;
                SetCapture(hwnd);
                handle_mouse_seek(app, pt.x);
                return 0;
            }
            if (PtInRect(&app->rc.vol_bar, pt)) {
                app->drag_vol = 1;
                SetCapture(hwnd);
                handle_mouse_vol(app, pt.x);
                return 0;
            }
        }
        return 0;

    case WM_MOUSEMOVE:
        if (app && (app->drag_seek || app->drag_vol)) {
            int x = (short)LOWORD(lParam);
            if (app->drag_seek) handle_mouse_seek(app, x);
            if (app->drag_vol)  handle_mouse_vol(app, x);
        }
        return 0;

    case WM_LBUTTONUP:
        if (app && (app->drag_seek || app->drag_vol)) {
            app->drag_seek = 0;
            app->drag_vol  = 0;
            ReleaseCapture();
        }
        return 0;

    case WM_TIMER:
        if (wParam == IDT_UI_REFRESH && app && app->player) {
            NaviPlayerInfo info;
            navi_audio_get_info(app->player, &info);
            if (info.state == PLAYER_PLAYING) {
                app->viz_phase += 0.085f;
                /* Scrobble automatico */
                if (!app->scrobble_sent && app->queue_pos >= 0 && info.duration_sec >= NAVI98_SCROBBLE_MIN_SEC) {
                    int target = (int)(info.duration_sec * NAVI98_SCROBBLE_RATIO);
                    if (target > NAVI98_SCROBBLE_MAX_SEC) target = NAVI98_SCROBBLE_MAX_SEC;
                    if (info.position_sec >= target) {
                        NaviAuth auth;
                        NaviSubsonicStatus st;
                        fill_auth_from_settings(app, &auth);
                        navi_subsonic_scrobble(&auth, app->queue[app->queue_pos].id, 1, &st);
                        app->scrobble_sent = 1;
                    }
                }
            }
            /* Dirty rect ridisegna solo visualizzatore/barra verde/seek */
            if (app->active_task == TASK_NOW_PLAYING && !app->mini_mode) {
                InvalidateRect(hwnd, &app->rc.viz_canvas, FALSE);
            }
            InvalidateRect(hwnd, &app->rc.green_bar, FALSE);
            InvalidateRect(hwnd, &app->rc.seek_bar, FALSE);
        }
        return 0;

    case WM_NOTIFY:
        if (app) {
            LPNMHDR nm = (LPNMHDR)lParam;
            if (nm->hwndFrom == app->list_tracks && nm->code == NM_DBLCLK) {
                int sel = ListView_GetNextItem(app->list_tracks, -1, LVNI_SELECTED);
                NaviAuth auth;
                NaviSubsonicStatus st;
                if (sel >= 0) {
                    fill_auth_from_settings(app, &auth);
                    if (app->list_view_kind == 1 && sel < app->album_count) {
                        HCURSOR old_cur = SetCursor(LoadCursorA(NULL, IDC_WAIT));
                        int n = navi_subsonic_get_album(&auth, app->albums[sel].id, app->tracks, NAVI98_MAX_TRACKS, &st);
                        SetCursor(old_cur);
                        if (n >= 0) {
                            app->track_count = n;
                            app->tracks_is_library = 0;
                            populate_listview_tracks(app);
                        }
                    } else if (app->list_view_kind == 2 && sel < app->playlist_count) {
                        HCURSOR old_cur = SetCursor(LoadCursorA(NULL, IDC_WAIT));
                        int n = navi_subsonic_get_playlist(&auth, app->playlists[sel].id, app->tracks, NAVI98_MAX_TRACKS, &st);
                        SetCursor(old_cur);
                        if (n >= 0) {
                            app->track_count = n;
                            app->tracks_is_library = 0;
                            populate_listview_tracks(app);
                        }
                    } else if (app->list_view_kind == 3 && sel < app->artist_count) {
                        HCURSOR old_cur = SetCursor(LoadCursorA(NULL, IDC_WAIT));
                        int n = navi_subsonic_get_artist_tracks(&auth, app->artists[sel].id, app->artists[sel].name,
                                                                app->tracks, NAVI98_MAX_TRACKS, &st);
                        SetCursor(old_cur);
                        if (n >= 0) {
                            app->track_count = n;
                            app->tracks_is_library = 0;
                            populate_listview_tracks(app);
                        }
                    } else if (app->list_view_kind == 0 && sel < app->track_count) {
                        play_track_index(app, sel);
                    }
                }
            }
        }
        return 0;

    case WM_COMMAND:
        if (app) {
            WORD id = LOWORD(wParam);
            if (id == IDC_COMBO_FILTER && HIWORD(wParam) == CBN_SELCHANGE) {
                int sel = (int)SendMessageA(app->combo_filter, CB_GETCURSEL, 0, 0);
                NaviAuth auth;
                NaviSubsonicStatus st;
                fill_auth_from_settings(app, &auth);
                if (sel == 1) {
                    switch_task(app, TASK_QUEUE);
                } else if (sel >= 2 && (sel - 2) < app->album_count) {
                    int n = navi_subsonic_get_album(&auth, app->albums[sel - 2].id, app->tracks, NAVI98_MAX_TRACKS, &st);
                    if (n >= 0) {
                        app->track_count = n;
                        app->tracks_is_library = 0;
                        populate_listview_tracks(app);
                    }
                    app->active_task = TASK_LIBRARY;
                    InvalidateRect(app->hwnd, NULL, FALSE);
                } else {
                    load_full_library(app);
                    app->active_task = TASK_LIBRARY;
                    InvalidateRect(app->hwnd, NULL, FALSE);
                }
                return 0;
            }
            switch (id) {
            case IDC_BTN_SEARCH: {
                char q[128];
                NaviAuth auth;
                NaviSubsonicStatus st;
                GetWindowTextA(app->edit_search, q, sizeof(q));
                fill_auth_from_settings(app, &auth);
                if (q[0]) {
                    int n = navi_subsonic_search3(&auth, q, app->tracks, NAVI98_MAX_TRACKS, &st);
                    if (n >= 0) {
                        app->track_count = n;
                        app->tracks_is_library = 0;
                        populate_listview_tracks(app);
                    }
                } else {
                    load_full_library(app);
                }
                break;
            }
            case IDM_FILE_CONNECT:     switch_task(app, TASK_SERVER); break;
            case IDM_FILE_REFRESH:     navi_ui_refresh_library(app); break;
            case IDM_FILE_CLEAR_CACHE: navi_cache_clear(&app->cache); break;
            case IDM_FILE_EXIT:        DestroyWindow(hwnd); break;
            case IDM_VIEW_NOWPLAYING:  switch_task(app, TASK_NOW_PLAYING); break;
            case IDM_VIEW_LIBRARY:     switch_task(app, TASK_LIBRARY); break;
            case IDM_VIEW_MINI:        toggle_mini_mode(app); break;
            case IDM_PLAY_PLAYPAUSE:   trigger_play_or_toggle(app); break;
            case IDM_PLAY_STOP:        navi_audio_stop(app->player); InvalidateRect(hwnd, NULL, FALSE); break;
            case IDM_PLAY_NEXT:        if (app->queue_pos + 1 < app->queue_count) play_track_index(app, app->queue_pos + 1); break;
            case IDM_PLAY_PREV:        if (app->queue_pos > 0) play_track_index(app, app->queue_pos - 1); break;
            case IDM_HELP_ABOUT:
                MessageBoxA(hwnd,
                            "SubNav 2000\nClient Navidrome/Subsonic leggero per Windows 98 FE/SE+ e Pentium III.\n"
                            "Audio: BASS legacy dinamico oppure ACM MP3 / waveOut integrato.",
                            "Informazioni su SubNav 2000", MB_ICONINFORMATION);
                break;
            }
        }
        return 0;

    case WM_ERASEBKGND:
        return 1;

    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(hwnd, &ps);
        RECT rc;
        GetClientRect(hwnd, &rc);
        ensure_backbuffer(app, hdc, rc.right, rc.bottom);
        paint_ui(app, app->mem_dc, rc.right, rc.bottom);
        BitBlt(hdc, ps.rcPaint.left, ps.rcPaint.top,
               ps.rcPaint.right - ps.rcPaint.left,
               ps.rcPaint.bottom - ps.rcPaint.top,
               app->mem_dc, ps.rcPaint.left, ps.rcPaint.top, SRCCOPY);
        EndPaint(hwnd, &ps);
        return 0;
    }

    case WM_DESTROY:
        KillTimer(hwnd, IDT_UI_REFRESH);
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcA(hwnd, msg, wParam, lParam);
}

BOOL navi_ui_register(HINSTANCE hinst) {
    WNDCLASSEXA wc;
    ZeroMemory(&wc, sizeof(wc));
    wc.cbSize        = sizeof(wc);
    wc.lpfnWndProc   = MainWndProc;
    wc.hInstance     = hinst;
    wc.hIcon         = (HICON)LoadImageA(hinst, MAKEINTRESOURCEA(IDI_APP_ICON), IMAGE_ICON, 32, 32, LR_DEFAULTCOLOR);
    wc.hIconSm       = (HICON)LoadImageA(hinst, MAKEINTRESOURCEA(IDI_APP_ICON), IMAGE_ICON, 16, 16, LR_DEFAULTCOLOR);
    wc.hCursor       = LoadCursorA(NULL, IDC_ARROW);
    wc.hbrBackground = NULL;
    wc.lpszClassName = APP_WND_CLASS;
    wc.lpszMenuName  = MAKEINTRESOURCEA(IDM_MAIN);
    return RegisterClassExA(&wc) != 0;
}

HWND navi_ui_create_main(NaviApp *app) {
    return CreateWindowExA(0, APP_WND_CLASS, "SubNav 2000",
                           WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN,
                           CW_USEDEFAULT, CW_USEDEFAULT, 820, 580,
                           NULL, NULL, app->hinst, app);
}

void navi_ui_cleanup(NaviApp *app) {
    if (app->mem_dc) {
        SelectObject(app->mem_dc, app->old_bmp);
        DeleteObject(app->back_bmp);
        DeleteDC(app->mem_dc);
    }
    if (app->font_title) DeleteObject(app->font_title);
    if (app->font_task)  DeleteObject(app->font_task);
    if (app->font_small) DeleteObject(app->font_small);
    if (app->font_brand) DeleteObject(app->font_brand);
    if (app->font_green) DeleteObject(app->font_green);
    if (app->app_icon)   DestroyIcon(app->app_icon);
}
