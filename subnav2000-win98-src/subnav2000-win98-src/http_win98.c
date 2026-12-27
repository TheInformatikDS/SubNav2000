/*
 * http_win98.c — Client HTTP/1.0-1.1 minimale basato su Winsock 2
 * Compatibile Windows 98 FE/SE (usa gethostbyname e select, evita getaddrinfo solo XP+).
 * Supporta Transfer-Encoding: chunked e redirect HTTP 301/302/307.
 */
#include "http_win98.h"
#include "config.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

static int g_wsa_ready = 0;

int navi_http_init(void) {
    WSADATA wsa;
    if (g_wsa_ready) return NAVI_HTTP_OK;
    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) {
        if (WSAStartup(MAKEWORD(1, 1), &wsa) != 0) {
            return NAVI_HTTP_ERR_WSA;
        }
    }
    g_wsa_ready = 1;
    return NAVI_HTTP_OK;
}

void navi_http_shutdown(void) {
    if (g_wsa_ready) {
        WSACleanup();
        g_wsa_ready = 0;
    }
}

const char *navi_http_strerror(int err) {
    switch (err) {
    case NAVI_HTTP_OK:             return "OK";
    case NAVI_HTTP_ERR_WSA:        return "Impossibile inizializzare Winsock";
    case NAVI_HTTP_ERR_BAD_URL:    return "URL server non valido";
    case NAVI_HTTP_ERR_TLS_UNSUPP: return "HTTPS non supportato su Win98/Me/2000 (usa stunnel o proxy HTTP LAN)";
    case NAVI_HTTP_ERR_DNS:        return "Impossibile risolvere l'host server";
    case NAVI_HTTP_ERR_CONNECT:    return "Connessione rifiutata o server irraggiungibile";
    case NAVI_HTTP_ERR_TIMEOUT:    return "Timeout di connessione o risposta server";
    case NAVI_HTTP_ERR_IO:         return "Errore di rete durante il trasferimento";
    case NAVI_HTTP_ERR_TOO_LARGE:  return "Risposta server oltre il limite di sicurezza RAM";
    default:                       return "Errore HTTP sconosciuto";
    }
}

int navi_http_parse_url(const char *url, NaviParsedUrl *out) {
    const char *p, *host_start, *host_end, *colon, *slash;
    size_t slen, hlen;

    if (!url || !out) return NAVI_HTTP_ERR_BAD_URL;
    memset(out, 0, sizeof(*out));

    p = strstr(url, "://");
    if (!p) return NAVI_HTTP_ERR_BAD_URL;
    slen = (size_t)(p - url);
    if (slen == 0 || slen >= sizeof(out->scheme)) return NAVI_HTTP_ERR_BAD_URL;
    memcpy(out->scheme, url, slen);
    out->scheme[slen] = '\0';

    if (_stricmp(out->scheme, "https") == 0) {
        return NAVI_HTTP_ERR_TLS_UNSUPP;
    }
    if (_stricmp(out->scheme, "http") != 0) {
        return NAVI_HTTP_ERR_BAD_URL;
    }

    host_start = p + 3;
    slash = strchr(host_start, '/');
    host_end = slash ? slash : (host_start + strlen(host_start));
    colon = (const char *)memchr(host_start, ':', (size_t)(host_end - host_start));

    if (colon) {
        hlen = (size_t)(colon - host_start);
        out->port = atoi(colon + 1);
    } else {
        hlen = (size_t)(host_end - host_start);
        out->port = 80;
    }

    if (hlen == 0 || hlen >= sizeof(out->host) || out->port <= 0 || out->port > 65535) {
        return NAVI_HTTP_ERR_BAD_URL;
    }
    memcpy(out->host, host_start, hlen);
    out->host[hlen] = '\0';

    if (slash) {
        strncpy(out->path, slash, sizeof(out->path) - 1);
        out->path[sizeof(out->path) - 1] = '\0';
    } else {
        strcpy(out->path, "/");
    }
    return NAVI_HTTP_OK;
}

static SOCKET connect_with_timeout(const char *host, int port, int timeout_ms, int *err_out) {
    struct sockaddr_in addr;
    unsigned long ip_addr;
    unsigned long nonblock = 1;
    SOCKET s;
    fd_set wfds, efds;
    struct timeval tv;
    int rc, so_err = 0, so_len = sizeof(so_err);

    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_port = htons((unsigned short)port);

    ip_addr = inet_addr(host);
    if (ip_addr != INADDR_NONE) {
        addr.sin_addr.s_addr = ip_addr;
    } else {
        struct hostent *he = gethostbyname(host);
        if (!he || !he->h_addr_list || !he->h_addr_list[0]) {
            *err_out = NAVI_HTTP_ERR_DNS;
            return INVALID_SOCKET;
        }
        memcpy(&addr.sin_addr, he->h_addr_list[0], (size_t)he->h_length);
    }

    s = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (s == INVALID_SOCKET) {
        *err_out = NAVI_HTTP_ERR_CONNECT;
        return INVALID_SOCKET;
    }

    ioctlsocket(s, FIONBIO, &nonblock);
    rc = connect(s, (struct sockaddr *)&addr, sizeof(addr));
    if (rc == SOCKET_ERROR && WSAGetLastError() != WSAEWOULDBLOCK) {
        closesocket(s);
        *err_out = NAVI_HTTP_ERR_CONNECT;
        return INVALID_SOCKET;
    }

    if (rc != 0) {
        FD_ZERO(&wfds); FD_SET(s, &wfds);
        FD_ZERO(&efds); FD_SET(s, &efds);
        tv.tv_sec  = timeout_ms / 1000;
        tv.tv_usec = (timeout_ms % 1000) * 1000;
        rc = select(0, NULL, &wfds, &efds, &tv);
        if (rc == 0) {
            closesocket(s);
            *err_out = NAVI_HTTP_ERR_TIMEOUT;
            return INVALID_SOCKET;
        }
        if (rc < 0 || FD_ISSET(s, &efds)) {
            closesocket(s);
            *err_out = NAVI_HTTP_ERR_CONNECT;
            return INVALID_SOCKET;
        }
        getsockopt(s, SOL_SOCKET, SO_ERROR, (char *)&so_err, &so_len);
        if (so_err != 0) {
            closesocket(s);
            *err_out = NAVI_HTTP_ERR_CONNECT;
            return INVALID_SOCKET;
        }
    }

    nonblock = 0;
    ioctlsocket(s, FIONBIO, &nonblock);
    {
        DWORD to = (DWORD)timeout_ms;
        setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, (const char *)&to, sizeof(to));
        setsockopt(s, SOL_SOCKET, SO_SNDTIMEO, (const char *)&to, sizeof(to));
    }
    return s;
}

static int parse_status_code(const char *headers) {
    const char *sp = strchr(headers, ' ');
    return sp ? atoi(sp + 1) : 0;
}

static int find_header_value(const char *headers, const char *name, char *out, size_t out_sz) {
    size_t nlen = strlen(name);
    const char *p = headers;
    while (*p) {
        if (_strnicmp(p, name, nlen) == 0 && p[nlen] == ':') {
            const char *v = p + nlen + 1;
            size_t j = 0;
            while (*v == ' ' || *v == '\t') ++v;
            while (*v && *v != '\r' && *v != '\n' && j + 1 < out_sz) {
                out[j++] = *v++;
            }
            out[j] = '\0';
            return 1;
        }
        while (*p && *p != '\n') ++p;
        if (*p == '\n') ++p;
    }
    return 0;
}

static int is_chunked_encoding(const char *headers) {
    char val[64];
    if (!find_header_value(headers, "Transfer-Encoding", val, sizeof(val))) return 0;
    return (strstr(val, "chunked") != NULL || strstr(val, "CHUNKED") != NULL);
}

/* Decoder minimale per body HTTP Transfer-Encoding: chunked */
typedef struct {
    int             state;      /* 0=size line, 1=data, 2=crlf after data, 3=done */
    size_t          remaining;
    char            line[64];
    size_t          line_len;
    NaviHttpWriteCb cb;
    void           *user;
    int             abort_cb;
} ChunkDec;

static int chunk_feed(ChunkDec *cd, const unsigned char *data, size_t len) {
    size_t i = 0;
    while (i < len && cd->state != 3 && !cd->abort_cb) {
        if (cd->state == 0) {
            unsigned char c = data[i++];
            if (c == '\n') {
                char *semi = strchr(cd->line, ';');
                unsigned long sz = 0;
                cd->line[cd->line_len] = '\0';
                if (semi) *semi = '\0';
                sz = strtoul(cd->line, NULL, 16);
                cd->line_len = 0;
                if (sz == 0) {
                    cd->state = 3;
                } else {
                    cd->remaining = (size_t)sz;
                    cd->state = 1;
                }
            } else if (c != '\r' && cd->line_len + 1 < sizeof(cd->line)) {
                cd->line[cd->line_len++] = (char)c;
            }
        } else if (cd->state == 1) {
            size_t avail = len - i;
            size_t take = avail < cd->remaining ? avail : cd->remaining;
            if (cd->cb && cd->cb(data + i, take, cd->user) != 0) {
                cd->abort_cb = 1;
                return -1;
            }
            i += take;
            cd->remaining -= take;
            if (cd->remaining == 0) cd->state = 2;
        } else {
            unsigned char c = data[i++];
            if (c == '\n') cd->state = 0;
        }
    }
    return cd->abort_cb ? -1 : 0;
}

static int http_get_stream_impl(const char *url, int timeout_ms, NaviHttpWriteCb cb,
                                void *user, int *out_status, const volatile int *cancel_flag,
                                int redirects_left) {
    NaviParsedUrl u;
    SOCKET s;
    char req[1280];
    char hdr[NAVI98_HTTP_HDR_MAX];
    char loc[NAVI98_MAX_URL_LEN];
    int hdr_len = 0, err = NAVI_HTTP_OK, n, body_off = -1, status = 0;
    char *split;
    unsigned char buf[8192];
    int chunked = 0;
    ChunkDec cd;

    if (out_status) *out_status = 0;
    err = navi_http_parse_url(url, &u);
    if (err != NAVI_HTTP_OK) return err;

    s = connect_with_timeout(u.host, u.port, timeout_ms, &err);
    if (s == INVALID_SOCKET) return err;

    _snprintf(req, sizeof(req) - 1,
              "GET %s HTTP/1.0\r\n"
              "Host: %s:%d\r\n"
              "User-Agent: %s/%s (Win98-x86)\r\n"
              "Accept: */*\r\n"
              "Connection: close\r\n\r\n",
              u.path, u.host, u.port, NAVI98_CLIENT_ID, NAVI98_APP_VERSION);
    req[sizeof(req) - 1] = '\0';

    if (send(s, req, (int)strlen(req), 0) <= 0) {
        closesocket(s);
        return NAVI_HTTP_ERR_IO;
    }

    while (hdr_len < NAVI98_HTTP_HDR_MAX - 1) {
        if (cancel_flag && *cancel_flag) { closesocket(s); return NAVI_HTTP_OK; }
        n = recv(s, hdr + hdr_len, NAVI98_HTTP_HDR_MAX - 1 - hdr_len, 0);
        if (n <= 0) { closesocket(s); return NAVI_HTTP_ERR_TIMEOUT; }
        hdr_len += n;
        hdr[hdr_len] = '\0';
        split = strstr(hdr, "\r\n\r\n");
        if (split) {
            body_off = (int)((split + 4) - hdr);
            *split = '\0';
            break;
        }
    }
    if (body_off < 0) { closesocket(s); return NAVI_HTTP_ERR_IO; }

    status = parse_status_code(hdr);
    if (out_status) *out_status = status;

    /* Gestione redirect 301/302/307 (proxy LAN) */
    if ((status == 301 || status == 302 || status == 307 || status == 308) && redirects_left > 0) {
        if (find_header_value(hdr, "Location", loc, sizeof(loc))) {
            closesocket(s);
            if (loc[0] == '/') {
                char full_loc[NAVI98_MAX_URL_LEN];
                _snprintf(full_loc, sizeof(full_loc) - 1, "http://%s:%d%s", u.host, u.port, loc);
                full_loc[sizeof(full_loc) - 1] = '\0';
                return http_get_stream_impl(full_loc, timeout_ms, cb, user, out_status, cancel_flag, redirects_left - 1);
            }
            return http_get_stream_impl(loc, timeout_ms, cb, user, out_status, cancel_flag, redirects_left - 1);
        }
    }

    chunked = is_chunked_encoding(hdr);
    memset(&cd, 0, sizeof(cd));
    cd.cb = cb;
    cd.user = user;

    if (hdr_len > body_off && cb) {
        if (chunked) {
            if (chunk_feed(&cd, (const unsigned char *)(hdr + body_off), (size_t)(hdr_len - body_off)) != 0) {
                closesocket(s);
                return NAVI_HTTP_OK;
            }
        } else if (cb((const unsigned char *)(hdr + body_off), (size_t)(hdr_len - body_off), user) != 0) {
            closesocket(s);
            return NAVI_HTTP_OK;
        }
    }

    while ((!cancel_flag || !*cancel_flag) && (!chunked || cd.state != 3)) {
        n = recv(s, (char *)buf, sizeof(buf), 0);
        if (n == 0) break;
        if (n < 0) {
            err = (WSAGetLastError() == WSAETIMEDOUT) ? NAVI_HTTP_ERR_TIMEOUT : NAVI_HTTP_ERR_IO;
            break;
        }
        if (cb) {
            if (chunked) {
                if (chunk_feed(&cd, buf, (size_t)n) != 0) break;
            } else if (cb(buf, (size_t)n, user) != 0) {
                break;
            }
        }
    }

    closesocket(s);
    return err;
}

int navi_http_get_stream(const char *url, int timeout_ms, NaviHttpWriteCb cb,
                         void *user, int *out_status, const volatile int *cancel_flag) {
    return http_get_stream_impl(url, timeout_ms, cb, user, out_status, cancel_flag, 2);
}

typedef struct {
    char  *data;
    size_t len;
    size_t cap;
    int    overflow;
} MemWriter;

static int mem_write_cb(const unsigned char *data, size_t len, void *user) {
    MemWriter *w = (MemWriter *)user;
    if (w->len + len + 1 > NAVI98_MAX_RESPONSE_BYTES) {
        w->overflow = 1;
        return -1;
    }
    if (w->len + len + 1 > w->cap) {
        size_t ncap = w->cap ? w->cap * 2 : 16384;
        char *nb;
        while (ncap < w->len + len + 1) ncap *= 2;
        nb = (char *)realloc(w->data, ncap);
        if (!nb) { w->overflow = 1; return -1; }
        w->data = nb;
        w->cap = ncap;
    }
    memcpy(w->data + w->len, data, len);
    w->len += len;
    w->data[w->len] = '\0';
    return 0;
}

int navi_http_get_buffer(const char *url, int timeout_ms, char **out_body,
                         size_t *out_len, int *out_status) {
    MemWriter w;
    int err;
    memset(&w, 0, sizeof(w));
    *out_body = NULL;
    if (out_len) *out_len = 0;

    err = navi_http_get_stream(url, timeout_ms, mem_write_cb, &w, out_status, NULL);
    if (w.overflow) {
        free(w.data);
        return NAVI_HTTP_ERR_TOO_LARGE;
    }
    if (err != NAVI_HTTP_OK) {
        free(w.data);
        return err;
    }
    *out_body = w.data ? w.data : _strdup("");
    if (out_len) *out_len = w.len;
    return NAVI_HTTP_OK;
}
