/*
 * http_win98.h — Client HTTP leggero su Winsock 2 (compatibile Win98 SE/FE+)
 * Nota TLS: Windows 98/Me/2000 non supportano TLS 1.2/1.3 moderni.
 * Per server remoti HTTPS usare stunnel o un reverse proxy HTTP sulla LAN locale.
 */
#ifndef NAVI98_HTTP_WIN98_H
#define NAVI98_HTTP_WIN98_H

#include <stddef.h>
#include "config.h"
#include <winsock2.h>

typedef enum {
    NAVI_HTTP_OK             = 0,
    NAVI_HTTP_ERR_WSA        = -1,
    NAVI_HTTP_ERR_BAD_URL    = -2,
    NAVI_HTTP_ERR_TLS_UNSUPP = -3, /* URL https:// su OS privo di TLS 1.2/1.3 */
    NAVI_HTTP_ERR_DNS        = -4,
    NAVI_HTTP_ERR_CONNECT    = -5,
    NAVI_HTTP_ERR_TIMEOUT    = -6,
    NAVI_HTTP_ERR_IO         = -7,
    NAVI_HTTP_ERR_TOO_LARGE  = -8
} NaviHttpErr;

typedef struct {
    char scheme[16];
    char host[160];
    int  port;
    char path[768];
} NaviParsedUrl;

typedef int (*NaviHttpWriteCb)(const unsigned char *data, size_t len, void *user);

int navi_http_init(void);
void navi_http_shutdown(void);
int navi_http_parse_url(const char *url, NaviParsedUrl *out);
const char *navi_http_strerror(int err);

/* Esegue HTTP GET caricando il body in memoria (*out_body da liberare con free()). */
int navi_http_get_buffer(const char *url, int timeout_ms, char **out_body,
                         size_t *out_len, int *out_status);

/* Esegue HTTP GET in streaming verso una callback (copertine su disco o ring buffer audio). */
int navi_http_get_stream(const char *url, int timeout_ms, NaviHttpWriteCb cb,
                         void *user, int *out_status, const volatile int *cancel_flag);

#endif /* NAVI98_HTTP_WIN98_H */
