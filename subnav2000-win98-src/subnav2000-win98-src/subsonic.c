/*
 * subsonic.c — Implementazione client Navidrome / Subsonic API (f=json)
 * Autenticazione token MD5: t = md5(password + salt) + u + s + v + c + f=json.
 */
#include "subsonic.h"
#include "md5.h"
#include "http_win98.h"
#include "json_mini.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_JSON_TOKENS 12288

void navi_subsonic_url_encode(const char *src, char *dst, size_t dst_sz) {
    static const char HEX[] = "0123456789ABCDEF";
    size_t j = 0;
    const unsigned char *p = (const unsigned char *)src;
    while (*p && j + 4 < dst_sz) {
        unsigned char c = *p++;
        if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
            (c >= '0' && c <= '9') || c == '-' || c == '_' || c == '.' || c == '~') {
            dst[j++] = (char)c;
        } else {
            dst[j++] = '%';
            dst[j++] = HEX[(c >> 4) & 0x0F];
            dst[j++] = HEX[c & 0x0F];
        }
    }
    dst[j] = '\0';
}

int navi_subsonic_build_url(const NaviAuth *auth, const char *endpoint,
                            const char *extra_query, char *out_url, size_t out_sz) {
    char base[256];
    char salt[17];
    char combined[160];
    char token[33];
    char u_enc[160];
    size_t blen;

    strncpy(base, auth->server_url, sizeof(base) - 1);
    base[sizeof(base) - 1] = '\0';
    blen = strlen(base);
    while (blen > 0 && base[blen - 1] == '/') base[--blen] = '\0';

    navi_subsonic_make_salt(salt);
    _snprintf(combined, sizeof(combined) - 1, "%s%s", auth->password, salt);
    combined[sizeof(combined) - 1] = '\0';
    navi_md5_hex(combined, token);
    navi_subsonic_url_encode(auth->username, u_enc, sizeof(u_enc));

    _snprintf(out_url, out_sz - 1,
              "%s/rest/%s?u=%s&t=%s&s=%s&v=%s&c=%s&f=json%s%s",
              base, endpoint, u_enc, token, salt,
              NAVI98_SUBSONIC_VER, NAVI98_CLIENT_ID,
              (extra_query && extra_query[0]) ? "&" : "",
              (extra_query && extra_query[0]) ? extra_query : "");
    out_url[out_sz - 1] = '\0';
    return 0;
}

static int parse_root(const char *body, size_t len, NaviJsonTok **out_toks,
                      int *out_cnt, int *out_resp_idx, NaviSubsonicStatus *st) {
    NaviJsonTok *toks = (NaviJsonTok *)malloc(sizeof(NaviJsonTok) * MAX_JSON_TOKENS);
    int cnt, resp, status_tok, ver_tok, err_tok;
    char sbuf[32];

    memset(st, 0, sizeof(*st));
    if (!toks) {
        strncpy(st->error_msg, "Memoria insufficiente per il parser JSON", sizeof(st->error_msg) - 1);
        return -1;
    }

    cnt = navi_json_parse(body, len, toks, MAX_JSON_TOKENS);
    if (cnt <= 0) {
        free(toks);
        strncpy(st->error_msg, "Risposta server non JSON o troncata", sizeof(st->error_msg) - 1);
        return -1;
    }

    resp = navi_json_obj_get(body, toks, cnt, 0, "subsonic-response");
    if (resp < 0) {
        free(toks);
        strncpy(st->error_msg, "Endpoint non compatibile Subsonic API", sizeof(st->error_msg) - 1);
        return -1;
    }

    ver_tok = navi_json_obj_get(body, toks, cnt, resp, "version");
    if (ver_tok >= 0) navi_json_copy_str(body, &toks[ver_tok], st->server_ver, sizeof(st->server_ver));

    status_tok = navi_json_obj_get(body, toks, cnt, resp, "status");
    navi_json_copy_str(body, &toks[status_tok], sbuf, sizeof(sbuf));
    if (strcmp(sbuf, "ok") == 0) {
        st->ok = 1;
    } else {
        st->ok = 0;
        err_tok = navi_json_obj_get(body, toks, cnt, resp, "error");
        if (err_tok >= 0) {
            int code_t = navi_json_obj_get(body, toks, cnt, err_tok, "code");
            int msg_t  = navi_json_obj_get(body, toks, cnt, err_tok, "message");
            st->error_code = navi_json_to_int(body, &toks[code_t], -1);
            navi_json_copy_str(body, &toks[msg_t], st->error_msg, sizeof(st->error_msg));
            if (st->error_code == 40) {
                strncpy(st->error_msg, "Username o password errati (Subsonic 40)", sizeof(st->error_msg) - 1);
            } else if (st->error_code == 20 || st->error_code == 30) {
                strncpy(st->error_msg, "Mismatch versione protocollo Subsonic", sizeof(st->error_msg) - 1);
            }
        } else {
            strncpy(st->error_msg, "Errore generico dal server Navidrome", sizeof(st->error_msg) - 1);
        }
    }

    *out_toks = toks;
    *out_cnt = cnt;
    *out_resp_idx = resp;
    return 0;
}

static void read_song_obj(const char *js, const NaviJsonTok *toks, int cnt, int obj, NaviTrack *t) {
    int k;
    memset(t, 0, sizeof(*t));
    if ((k = navi_json_obj_get(js, toks, cnt, obj, "id")) >= 0)
        navi_json_copy_str(js, &toks[k], t->id, sizeof(t->id));
    if ((k = navi_json_obj_get(js, toks, cnt, obj, "title")) >= 0)
        navi_json_copy_str(js, &toks[k], t->title, sizeof(t->title));
    if ((k = navi_json_obj_get(js, toks, cnt, obj, "artist")) >= 0)
        navi_json_copy_str(js, &toks[k], t->artist, sizeof(t->artist));
    if ((k = navi_json_obj_get(js, toks, cnt, obj, "album")) >= 0)
        navi_json_copy_str(js, &toks[k], t->album, sizeof(t->album));
    if ((k = navi_json_obj_get(js, toks, cnt, obj, "coverArt")) >= 0)
        navi_json_copy_str(js, &toks[k], t->cover_id, sizeof(t->cover_id));
    if ((k = navi_json_obj_get(js, toks, cnt, obj, "duration")) >= 0)
        t->duration_sec = navi_json_to_int(js, &toks[k], 0);
    if ((k = navi_json_obj_get(js, toks, cnt, obj, "bitRate")) >= 0)
        t->bit_rate = navi_json_to_int(js, &toks[k], 0);
    if ((k = navi_json_obj_get(js, toks, cnt, obj, "track")) >= 0)
        t->track_no = navi_json_to_int(js, &toks[k], 0);
}

int navi_subsonic_ping(const NaviAuth *auth, NaviSubsonicStatus *status) {
    char url[NAVI98_MAX_URL_LEN];
    char *body = NULL;
    size_t len = 0;
    int http_st = 0, err;
    NaviJsonTok *toks = NULL;
    int cnt = 0, resp = -1;

    memset(status, 0, sizeof(*status));
    navi_subsonic_build_url(auth, "ping.view", NULL, url, sizeof(url));
    err = navi_http_get_buffer(url, NAVI98_HTTP_TIMEOUT_MS, &body, &len, &http_st);
    if (err != NAVI_HTTP_OK) {
        strncpy(status->error_msg, navi_http_strerror(err), sizeof(status->error_msg) - 1);
        return -1;
    }
    if (http_st >= 400) {
        _snprintf(status->error_msg, sizeof(status->error_msg) - 1, "Errore HTTP %d dal server", http_st);
        free(body);
        return -1;
    }
    parse_root(body, len, &toks, &cnt, &resp, status);
    free(toks);
    free(body);
    return status->ok ? 0 : -1;
}

int navi_subsonic_get_album_list2(const NaviAuth *auth, const char *type, int size,
                                  NaviAlbum *out_albums, int max_albums,
                                  NaviSubsonicStatus *status) {
    char q[96], url[NAVI98_MAX_URL_LEN];
    char *body = NULL;
    size_t len = 0;
    int err, http_st = 0, cnt = 0, resp = -1, list_idx, arr_idx, i, count = 0;
    NaviJsonTok *toks = NULL;

    _snprintf(q, sizeof(q) - 1, "type=%s&size=%d", type ? type : "alphabeticalByName", size);
    q[sizeof(q) - 1] = '\0';
    navi_subsonic_build_url(auth, "getAlbumList2.view", q, url, sizeof(url));
    err = navi_http_get_buffer(url, NAVI98_HTTP_TIMEOUT_MS, &body, &len, &http_st);
    if (err != NAVI_HTTP_OK) {
        strncpy(status->error_msg, navi_http_strerror(err), sizeof(status->error_msg) - 1);
        return -1;
    }
    if (parse_root(body, len, &toks, &cnt, &resp, status) == 0 && status->ok) {
        list_idx = navi_json_obj_get(body, toks, cnt, resp, "albumList2");
        arr_idx = (list_idx >= 0) ? navi_json_obj_get(body, toks, cnt, list_idx, "album") : -1;
        if (arr_idx >= 0 && toks[arr_idx].type == JTOK_ARRAY) {
            for (i = arr_idx + 1; i < cnt && count < max_albums; ++i) {
                if (toks[i].parent == arr_idx && toks[i].type == JTOK_OBJECT) {
                    NaviAlbum *a = &out_albums[count++];
                    int k;
                    memset(a, 0, sizeof(*a));
                    if ((k = navi_json_obj_get(body, toks, cnt, i, "id")) >= 0)
                        navi_json_copy_str(body, &toks[k], a->id, sizeof(a->id));
                    if ((k = navi_json_obj_get(body, toks, cnt, i, "name")) >= 0)
                        navi_json_copy_str(body, &toks[k], a->name, sizeof(a->name));
                    if ((k = navi_json_obj_get(body, toks, cnt, i, "artist")) >= 0)
                        navi_json_copy_str(body, &toks[k], a->artist, sizeof(a->artist));
                    if ((k = navi_json_obj_get(body, toks, cnt, i, "coverArt")) >= 0)
                        navi_json_copy_str(body, &toks[k], a->cover_id, sizeof(a->cover_id));
                    if ((k = navi_json_obj_get(body, toks, cnt, i, "songCount")) >= 0)
                        a->song_count = navi_json_to_int(body, &toks[k], 0);
                    if ((k = navi_json_obj_get(body, toks, cnt, i, "year")) >= 0)
                        a->year = navi_json_to_int(body, &toks[k], 0);
                }
            }
        }
    }
    free(toks);
    free(body);
    return status->ok ? count : -1;
}

int navi_subsonic_get_album(const NaviAuth *auth, const char *album_id,
                            NaviTrack *out_tracks, int max_tracks,
                            NaviSubsonicStatus *status) {
    char id_enc[96], q[128], url[NAVI98_MAX_URL_LEN];
    char *body = NULL;
    size_t len = 0;
    int err, http_st = 0, cnt = 0, resp = -1, alb_idx, arr_idx, i, count = 0;
    NaviJsonTok *toks = NULL;

    navi_subsonic_url_encode(album_id, id_enc, sizeof(id_enc));
    _snprintf(q, sizeof(q) - 1, "id=%s", id_enc);
    q[sizeof(q) - 1] = '\0';
    navi_subsonic_build_url(auth, "getAlbum.view", q, url, sizeof(url));
    err = navi_http_get_buffer(url, NAVI98_HTTP_TIMEOUT_MS, &body, &len, &http_st);
    if (err != NAVI_HTTP_OK) {
        strncpy(status->error_msg, navi_http_strerror(err), sizeof(status->error_msg) - 1);
        return -1;
    }
    if (parse_root(body, len, &toks, &cnt, &resp, status) == 0 && status->ok) {
        alb_idx = navi_json_obj_get(body, toks, cnt, resp, "album");
        arr_idx = (alb_idx >= 0) ? navi_json_obj_get(body, toks, cnt, alb_idx, "song") : -1;
        if (arr_idx >= 0 && toks[arr_idx].type == JTOK_ARRAY) {
            for (i = arr_idx + 1; i < cnt && count < max_tracks; ++i) {
                if (toks[i].parent == arr_idx && toks[i].type == JTOK_OBJECT) {
                    read_song_obj(body, toks, cnt, i, &out_tracks[count++]);
                }
            }
        }
    }
    free(toks);
    free(body);
    return status->ok ? count : -1;
}

int navi_subsonic_get_playlists(const NaviAuth *auth, NaviPlaylist *out_lists,
                                int max_lists, NaviSubsonicStatus *status) {
    char url[NAVI98_MAX_URL_LEN];
    char *body = NULL;
    size_t len = 0;
    int err, http_st = 0, cnt = 0, resp = -1, pls_idx, arr_idx, i, count = 0;
    NaviJsonTok *toks = NULL;

    navi_subsonic_build_url(auth, "getPlaylists.view", NULL, url, sizeof(url));
    err = navi_http_get_buffer(url, NAVI98_HTTP_TIMEOUT_MS, &body, &len, &http_st);
    if (err != NAVI_HTTP_OK) {
        strncpy(status->error_msg, navi_http_strerror(err), sizeof(status->error_msg) - 1);
        return -1;
    }
    if (parse_root(body, len, &toks, &cnt, &resp, status) == 0 && status->ok) {
        pls_idx = navi_json_obj_get(body, toks, cnt, resp, "playlists");
        arr_idx = (pls_idx >= 0) ? navi_json_obj_get(body, toks, cnt, pls_idx, "playlist") : -1;
        if (arr_idx >= 0 && toks[arr_idx].type == JTOK_ARRAY) {
            for (i = arr_idx + 1; i < cnt && count < max_lists; ++i) {
                if (toks[i].parent == arr_idx && toks[i].type == JTOK_OBJECT) {
                    NaviPlaylist *p = &out_lists[count++];
                    int k;
                    memset(p, 0, sizeof(*p));
                    if ((k = navi_json_obj_get(body, toks, cnt, i, "id")) >= 0)
                        navi_json_copy_str(body, &toks[k], p->id, sizeof(p->id));
                    if ((k = navi_json_obj_get(body, toks, cnt, i, "name")) >= 0)
                        navi_json_copy_str(body, &toks[k], p->name, sizeof(p->name));
                    if ((k = navi_json_obj_get(body, toks, cnt, i, "songCount")) >= 0)
                        p->song_count = navi_json_to_int(body, &toks[k], 0);
                    if ((k = navi_json_obj_get(body, toks, cnt, i, "duration")) >= 0)
                        p->duration_sec = navi_json_to_int(body, &toks[k], 0);
                }
            }
        }
    }
    free(toks);
    free(body);
    return status->ok ? count : -1;
}

int navi_subsonic_get_playlist(const NaviAuth *auth, const char *playlist_id,
                               NaviTrack *out_tracks, int max_tracks,
                               NaviSubsonicStatus *status) {
    char id_enc[96], q[128], url[NAVI98_MAX_URL_LEN];
    char *body = NULL;
    size_t len = 0;
    int err, http_st = 0, cnt = 0, resp = -1, pl_idx, arr_idx, i, count = 0;
    NaviJsonTok *toks = NULL;

    navi_subsonic_url_encode(playlist_id, id_enc, sizeof(id_enc));
    _snprintf(q, sizeof(q) - 1, "id=%s", id_enc);
    q[sizeof(q) - 1] = '\0';
    navi_subsonic_build_url(auth, "getPlaylist.view", q, url, sizeof(url));
    err = navi_http_get_buffer(url, NAVI98_HTTP_TIMEOUT_MS, &body, &len, &http_st);
    if (err != NAVI_HTTP_OK) {
        strncpy(status->error_msg, navi_http_strerror(err), sizeof(status->error_msg) - 1);
        return -1;
    }
    if (parse_root(body, len, &toks, &cnt, &resp, status) == 0 && status->ok) {
        pl_idx = navi_json_obj_get(body, toks, cnt, resp, "playlist");
        arr_idx = (pl_idx >= 0) ? navi_json_obj_get(body, toks, cnt, pl_idx, "entry") : -1;
        if (arr_idx >= 0 && toks[arr_idx].type == JTOK_ARRAY) {
            for (i = arr_idx + 1; i < cnt && count < max_tracks; ++i) {
                if (toks[i].parent == arr_idx && toks[i].type == JTOK_OBJECT) {
                    read_song_obj(body, toks, cnt, i, &out_tracks[count++]);
                }
            }
        }
    }
    free(toks);
    free(body);
    return status->ok ? count : -1;
}

int navi_subsonic_search3(const NaviAuth *auth, const char *query,
                          NaviTrack *out_tracks, int max_tracks,
                          NaviSubsonicStatus *status) {
    char q_enc[160], q[256], url[NAVI98_MAX_URL_LEN];
    char *body = NULL;
    size_t len = 0;
    int err, http_st = 0, cnt = 0, resp = -1, sr_idx, arr_idx, i, count = 0;
    NaviJsonTok *toks = NULL;

    navi_subsonic_url_encode(query ? query : "", q_enc, sizeof(q_enc));
    _snprintf(q, sizeof(q) - 1, "query=%s&artistCount=0&albumCount=0&songCount=%d", q_enc, max_tracks);
    q[sizeof(q) - 1] = '\0';
    navi_subsonic_build_url(auth, "search3.view", q, url, sizeof(url));
    err = navi_http_get_buffer(url, NAVI98_HTTP_TIMEOUT_MS, &body, &len, &http_st);
    if (err != NAVI_HTTP_OK) {
        strncpy(status->error_msg, navi_http_strerror(err), sizeof(status->error_msg) - 1);
        return -1;
    }
    if (parse_root(body, len, &toks, &cnt, &resp, status) == 0 && status->ok) {
        sr_idx = navi_json_obj_get(body, toks, cnt, resp, "searchResult3");
        arr_idx = (sr_idx >= 0) ? navi_json_obj_get(body, toks, cnt, sr_idx, "song") : -1;
        if (arr_idx >= 0 && toks[arr_idx].type == JTOK_ARRAY) {
            for (i = arr_idx + 1; i < cnt && count < max_tracks; ++i) {
                if (toks[i].parent == arr_idx && toks[i].type == JTOK_OBJECT) {
                    read_song_obj(body, toks, cnt, i, &out_tracks[count++]);
                }
            }
        }
    }
    free(toks);
    free(body);
    return status->ok ? count : -1;
}

int navi_subsonic_get_artists(const NaviAuth *auth, NaviArtist *out_artists,
                              int max_artists, NaviSubsonicStatus *status) {
    char url[NAVI98_MAX_URL_LEN];
    char *body = NULL;
    size_t len = 0;
    int err, http_st = 0, cnt = 0, resp = -1, root_idx, idx_arr, i, j, count = 0;
    NaviJsonTok *toks = NULL;

    navi_subsonic_build_url(auth, "getArtists.view", NULL, url, sizeof(url));
    err = navi_http_get_buffer(url, NAVI98_HTTP_TIMEOUT_MS, &body, &len, &http_st);
    if (err != NAVI_HTTP_OK) {
        strncpy(status->error_msg, navi_http_strerror(err), sizeof(status->error_msg) - 1);
        return -1;
    }
    if (parse_root(body, len, &toks, &cnt, &resp, status) == 0 && status->ok) {
        root_idx = navi_json_obj_get(body, toks, cnt, resp, "artists");
        idx_arr = (root_idx >= 0) ? navi_json_obj_get(body, toks, cnt, root_idx, "index") : -1;
        if (idx_arr >= 0 && toks[idx_arr].type == JTOK_ARRAY) {
            for (i = idx_arr + 1; i < cnt && count < max_artists; ++i) {
                if (toks[i].parent == idx_arr && toks[i].type == JTOK_OBJECT) {
                    int art_arr = navi_json_obj_get(body, toks, cnt, i, "artist");
                    if (art_arr >= 0 && toks[art_arr].type == JTOK_ARRAY) {
                        for (j = art_arr + 1; j < cnt && count < max_artists; ++j) {
                            if (toks[j].parent == art_arr && toks[j].type == JTOK_OBJECT) {
                                NaviArtist *ar = &out_artists[count++];
                                int k;
                                memset(ar, 0, sizeof(*ar));
                                if ((k = navi_json_obj_get(body, toks, cnt, j, "id")) >= 0)
                                    navi_json_copy_str(body, &toks[k], ar->id, sizeof(ar->id));
                                if ((k = navi_json_obj_get(body, toks, cnt, j, "name")) >= 0)
                                    navi_json_copy_str(body, &toks[k], ar->name, sizeof(ar->name));
                                if ((k = navi_json_obj_get(body, toks, cnt, j, "albumCount")) >= 0)
                                    ar->album_count = navi_json_to_int(body, &toks[k], 0);
                            }
                        }
                    }
                }
            }
        }
    }
    free(toks);
    free(body);
    return status->ok ? count : -1;
}

int navi_subsonic_get_artist_tracks(const NaviAuth *auth, const char *artist_id,
                                    const char *artist_name,
                                    NaviTrack *out_tracks, int max_tracks,
                                    NaviSubsonicStatus *status) {
    char id_enc[96], q[128], url[NAVI98_MAX_URL_LEN];
    char *body = NULL;
    size_t len = 0;
    int err, http_st = 0, cnt = 0, resp = -1, art_idx, arr_idx, i, total = 0;
    NaviJsonTok *toks = NULL;
    char alb_ids[16][64];
    int alb_n = 0;

    if (!artist_id || !artist_id[0]) {
        return navi_subsonic_search3(auth, artist_name ? artist_name : "", out_tracks, max_tracks, status);
    }

    navi_subsonic_url_encode(artist_id, id_enc, sizeof(id_enc));
    _snprintf(q, sizeof(q) - 1, "id=%s", id_enc);
    q[sizeof(q) - 1] = '\0';
    navi_subsonic_build_url(auth, "getArtist.view", q, url, sizeof(url));
    err = navi_http_get_buffer(url, NAVI98_HTTP_TIMEOUT_MS, &body, &len, &http_st);
    if (err != NAVI_HTTP_OK) {
        return navi_subsonic_search3(auth, artist_name ? artist_name : "", out_tracks, max_tracks, status);
    }
    if (parse_root(body, len, &toks, &cnt, &resp, status) == 0 && status->ok) {
        art_idx = navi_json_obj_get(body, toks, cnt, resp, "artist");
        arr_idx = (art_idx >= 0) ? navi_json_obj_get(body, toks, cnt, art_idx, "album") : -1;
        if (arr_idx >= 0 && toks[arr_idx].type == JTOK_ARRAY) {
            for (i = arr_idx + 1; i < cnt && alb_n < 16; ++i) {
                if (toks[i].parent == arr_idx && toks[i].type == JTOK_OBJECT) {
                    int k = navi_json_obj_get(body, toks, cnt, i, "id");
                    if (k >= 0) {
                        navi_json_copy_str(body, &toks[k], alb_ids[alb_n], sizeof(alb_ids[alb_n]));
                        if (alb_ids[alb_n][0]) alb_n++;
                    }
                }
            }
        }
    }
    free(toks);
    free(body);

    for (i = 0; i < alb_n && total < max_tracks; ++i) {
        NaviSubsonicStatus st_alb;
        int n = navi_subsonic_get_album(auth, alb_ids[i], out_tracks + total, max_tracks - total, &st_alb);
        if (n > 0) total += n;
    }
    if (total == 0 && artist_name && artist_name[0]) {
        return navi_subsonic_search3(auth, artist_name, out_tracks, max_tracks, status);
    }
    memset(status, 0, sizeof(*status));
    status->ok = 1;
    return total;
}

int navi_subsonic_get_all_songs(const NaviAuth *auth, NaviTrack *out_tracks,
                                int max_tracks, NaviSubsonicStatus *status) {
    int n = navi_subsonic_search3(auth, "", out_tracks, max_tracks, status);
    if (n > 0) return n;

    /* Fallback getRandomSongs per server Subsonic che ignorano query="" */
    {
        char q[64], url[NAVI98_MAX_URL_LEN];
        char *body = NULL;
        size_t len = 0;
        int err, http_st = 0, cnt = 0, resp = -1, rs_idx, arr_idx, i, count = 0;
        NaviJsonTok *toks = NULL;
        int req_sz = max_tracks < 200 ? max_tracks : 200;

        _snprintf(q, sizeof(q) - 1, "size=%d", req_sz);
        q[sizeof(q) - 1] = '\0';
        navi_subsonic_build_url(auth, "getRandomSongs.view", q, url, sizeof(url));
        err = navi_http_get_buffer(url, NAVI98_HTTP_TIMEOUT_MS, &body, &len, &http_st);
        if (err != NAVI_HTTP_OK) {
            strncpy(status->error_msg, navi_http_strerror(err), sizeof(status->error_msg) - 1);
            return -1;
        }
        if (parse_root(body, len, &toks, &cnt, &resp, status) == 0 && status->ok) {
            rs_idx = navi_json_obj_get(body, toks, cnt, resp, "randomSongs");
            arr_idx = (rs_idx >= 0) ? navi_json_obj_get(body, toks, cnt, rs_idx, "song") : -1;
            if (arr_idx >= 0 && toks[arr_idx].type == JTOK_ARRAY) {
                for (i = arr_idx + 1; i < cnt && count < max_tracks; ++i) {
                    if (toks[i].parent == arr_idx && toks[i].type == JTOK_OBJECT) {
                        read_song_obj(body, toks, cnt, i, &out_tracks[count++]);
                    }
                }
            }
        }
        free(toks);
        free(body);
        return status->ok ? count : -1;
    }
}

int navi_subsonic_build_stream_url(const NaviAuth *auth, const char *song_id,
                                   char *out_url, size_t out_sz) {
    char id_enc[96], q[160];
    navi_subsonic_url_encode(song_id, id_enc, sizeof(id_enc));
    if (auth->transcode_kbps > 0) {
        _snprintf(q, sizeof(q) - 1, "id=%s&format=mp3&maxBitRate=%d", id_enc, auth->transcode_kbps);
    } else {
        _snprintf(q, sizeof(q) - 1, "id=%s&format=raw", id_enc);
    }
    q[sizeof(q) - 1] = '\0';
    return navi_subsonic_build_url(auth, "stream.view", q, out_url, out_sz);
}

int navi_subsonic_build_cover_url(const NaviAuth *auth, const char *cover_id,
                                  int size_px, char *out_url, size_t out_sz) {
    char id_enc[96], q[128];
    navi_subsonic_url_encode(cover_id, id_enc, sizeof(id_enc));
    _snprintf(q, sizeof(q) - 1, "id=%s&size=%d", id_enc, size_px > 0 ? size_px : NAVI98_COVER_REQ_SIZE);
    q[sizeof(q) - 1] = '\0';
    return navi_subsonic_build_url(auth, "getCoverArt.view", q, out_url, out_sz);
}

int navi_subsonic_scrobble(const NaviAuth *auth, const char *song_id,
                           int submission, NaviSubsonicStatus *status) {
    char id_enc[96], q[128], url[NAVI98_MAX_URL_LEN];
    char *body = NULL;
    size_t len = 0;
    int http_st = 0, err, cnt = 0, resp = -1;
    NaviJsonTok *toks = NULL;

    navi_subsonic_url_encode(song_id, id_enc, sizeof(id_enc));
    _snprintf(q, sizeof(q) - 1, "id=%s&submission=%s", id_enc, submission ? "true" : "false");
    q[sizeof(q) - 1] = '\0';
    navi_subsonic_build_url(auth, "scrobble.view", q, url, sizeof(url));
    err = navi_http_get_buffer(url, NAVI98_HTTP_TIMEOUT_MS, &body, &len, &http_st);
    if (err != NAVI_HTTP_OK) return -1;
    parse_root(body, len, &toks, &cnt, &resp, status);
    free(toks);
    free(body);
    return status->ok ? 0 : -1;
}
