/*
 * subsonic.h — Client API Subsonic / Navidrome con autenticazione token MD5
 */
#ifndef NAVI98_SUBSONIC_H
#define NAVI98_SUBSONIC_H

#include <stddef.h>
#include "config.h"

typedef struct {
    char server_url[256];
    char username[64];
    char password[64];
    int  transcode_kbps; /* 0 = originale/lossless, 128/160/192/320 = MP3 */
} NaviAuth;

typedef struct {
    char id[64];
    char title[NAVI98_STR_MED];
    char artist[NAVI98_STR_SHORT];
    char album[NAVI98_STR_SHORT];
    char cover_id[64];
    int  duration_sec;
    int  bit_rate;
    int  track_no;
} NaviTrack;

typedef struct {
    char id[64];
    char name[NAVI98_STR_MED];
    char artist[NAVI98_STR_SHORT];
    char cover_id[64];
    int  song_count;
    int  year;
} NaviAlbum;

typedef struct {
    char id[64];
    char name[NAVI98_STR_SHORT];
    int  album_count;
} NaviArtist;

typedef struct {
    char id[64];
    char name[NAVI98_STR_SHORT];
    int  song_count;
    int  duration_sec;
} NaviPlaylist;

typedef struct {
    int  ok;
    int  error_code;      /* Codici Subsonic: 40=credenziali, 20/30=mismatch versione */
    char error_msg[192];
    char server_ver[32];
} NaviSubsonicStatus;

void navi_subsonic_url_encode(const char *src, char *dst, size_t dst_sz);

/* Costruisce URL autenticato con u, t=md5(password+salt), s, v=1.16.1, c, f=json */
int navi_subsonic_build_url(const NaviAuth *auth, const char *endpoint,
                            const char *extra_query, char *out_url, size_t out_sz);

int navi_subsonic_ping(const NaviAuth *auth, NaviSubsonicStatus *status);
int navi_subsonic_get_album_list2(const NaviAuth *auth, const char *type, int size,
                                  NaviAlbum *out_albums, int max_albums,
                                  NaviSubsonicStatus *status);
int navi_subsonic_get_album(const NaviAuth *auth, const char *album_id,
                            NaviTrack *out_tracks, int max_tracks,
                            NaviSubsonicStatus *status);
int navi_subsonic_get_artists(const NaviAuth *auth, NaviArtist *out_artists,
                              int max_artists, NaviSubsonicStatus *status);
int navi_subsonic_get_artist_tracks(const NaviAuth *auth, const char *artist_id,
                                    const char *artist_name,
                                    NaviTrack *out_tracks, int max_tracks,
                                    NaviSubsonicStatus *status);
int navi_subsonic_get_all_songs(const NaviAuth *auth, NaviTrack *out_tracks,
                                int max_tracks, NaviSubsonicStatus *status);
int navi_subsonic_get_playlists(const NaviAuth *auth, NaviPlaylist *out_lists,
                                int max_lists, NaviSubsonicStatus *status);
int navi_subsonic_get_playlist(const NaviAuth *auth, const char *playlist_id,
                               NaviTrack *out_tracks, int max_tracks,
                               NaviSubsonicStatus *status);
int navi_subsonic_search3(const NaviAuth *auth, const char *query,
                          NaviTrack *out_tracks, int max_tracks,
                          NaviSubsonicStatus *status);

int navi_subsonic_build_stream_url(const NaviAuth *auth, const char *song_id,
                                   char *out_url, size_t out_sz);
int navi_subsonic_build_cover_url(const NaviAuth *auth, const char *cover_id,
                                  int size_px, char *out_url, size_t out_sz);
int navi_subsonic_scrobble(const NaviAuth *auth, const char *song_id,
                           int submission, NaviSubsonicStatus *status);

#endif /* NAVI98_SUBSONIC_H */
