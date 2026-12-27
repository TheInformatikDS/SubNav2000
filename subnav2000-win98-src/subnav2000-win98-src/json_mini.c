/*
 * json_mini.c — Implementazione parser JSON ultra-leggero (stile jsmn + helper Subsonic)
 */
#include "json_mini.h"
#include <stdlib.h>
#include <string.h>

static int alloc_tok(NaviJsonTok *tokens, int *pos, int max_tokens, NaviJsonType type, int start, int parent) {
    if (*pos >= max_tokens) return -1;
    tokens[*pos].type   = type;
    tokens[*pos].start  = start;
    tokens[*pos].end    = -1;
    tokens[*pos].size   = 0;
    tokens[*pos].parent = parent;
    return (*pos)++;
}

int navi_json_parse(const char *js, size_t len, NaviJsonTok *tokens, int max_tokens) {
    int pos = 0;
    int toksuper = -1;
    size_t i;

    for (i = 0; i < len && js[i] != '\0'; ++i) {
        char c = js[i];
        int tok;

        switch (c) {
        case '{':
        case '[':
            tok = alloc_tok(tokens, &pos, max_tokens,
                            c == '{' ? JTOK_OBJECT : JTOK_ARRAY, (int)i, toksuper);
            if (tok < 0) return -1;
            if (toksuper != -1) tokens[toksuper].size++;
            toksuper = tok;
            break;

        case '}':
        case ']': {
            NaviJsonType match = (c == '}') ? JTOK_OBJECT : JTOK_ARRAY;
            int k;
            if (pos == 0) return -2;
            for (k = pos - 1; k >= 0; --k) {
                if (tokens[k].start != -1 && tokens[k].end == -1) {
                    if (tokens[k].type != match) return -3;
                    tokens[k].end = (int)i + 1;
                    toksuper = tokens[k].parent;
                    break;
                }
            }
            if (k < 0) return -3;
            break;
        }

        case '"': {
            int start = (int)i + 1;
            ++i;
            while (i < len && js[i] != '\0') {
                if (js[i] == '\\' && i + 1 < len) {
                    i += 2;
                    continue;
                }
                if (js[i] == '"') break;
                ++i;
            }
            if (i >= len || js[i] != '"') return -4;
            tok = alloc_tok(tokens, &pos, max_tokens, JTOK_STRING, start, toksuper);
            if (tok < 0) return -1;
            tokens[tok].end = (int)i;
            if (toksuper != -1) tokens[toksuper].size++;
            break;
        }

        case '\t': case '\r': case '\n': case ' ':
        case ':': case ',':
            break;

        default: {
            int start = (int)i;
            while (i < len && js[i] != '\0') {
                char d = js[i];
                if (d == '\t' || d == '\r' || d == '\n' || d == ' ' ||
                    d == ',' || d == ']' || d == '}' || d == ':') {
                    --i;
                    break;
                }
                ++i;
            }
            tok = alloc_tok(tokens, &pos, max_tokens, JTOK_PRIMITIVE, start, toksuper);
            if (tok < 0) return -1;
            tokens[tok].end = (int)i + 1;
            if (toksuper != -1) tokens[toksuper].size++;
            break;
        }
        }
    }
    return pos;
}

int navi_json_eq(const char *js, const NaviJsonTok *tok, const char *s) {
    int len;
    if (!tok || tok->type != JTOK_STRING) return 0;
    len = tok->end - tok->start;
    return ((int)strlen(s) == len && strncmp(js + tok->start, s, (size_t)len) == 0);
}

void navi_json_copy_str(const char *js, const NaviJsonTok *tok, char *out, size_t out_sz) {
    size_t j = 0;
    int i;
    if (!out || out_sz == 0) return;
    out[0] = '\0';
    if (!tok || tok->start < 0 || tok->end < tok->start) return;

    for (i = tok->start; i < tok->end && j + 1 < out_sz; ++i) {
        if (js[i] == '\\' && i + 1 < tok->end) {
            char n = js[++i];
            if (n == 'n') out[j++] = '\n';
            else if (n == 'r') out[j++] = '\r';
            else if (n == 't') out[j++] = '\t';
            else if (n == '"') out[j++] = '"';
            else if (n == '\\') out[j++] = '\\';
            else if (n == '/') out[j++] = '/';
            else if (n == 'u' && i + 4 < tok->end) {
                /* Conversione semplificata UTF-16 BMP -> Latin-1 / Windows-1252 per Win98 ANSI */
                char hex[5];
                unsigned long cp;
                hex[0] = js[i+1]; hex[1] = js[i+2]; hex[2] = js[i+3]; hex[3] = js[i+4]; hex[4] = '\0';
                cp = strtoul(hex, NULL, 16);
                out[j++] = (cp >= 32 && cp <= 255) ? (char)cp : '?';
                i += 4;
            } else {
                out[j++] = n;
            }
        } else {
            out[j++] = js[i];
        }
    }
    out[j] = '\0';
}

int navi_json_to_int(const char *js, const NaviJsonTok *tok, int fallback) {
    char buf[32];
    int len;
    if (!tok || tok->type != JTOK_PRIMITIVE) return fallback;
    len = tok->end - tok->start;
    if (len <= 0 || len >= (int)sizeof(buf)) return fallback;
    memcpy(buf, js + tok->start, (size_t)len);
    buf[len] = '\0';
    return atoi(buf);
}

int navi_json_skip(const NaviJsonTok *tokens, int count, int idx) {
    int next = idx + 1;
    while (next < count && tokens[next].parent >= idx) {
        int p = tokens[next].parent;
        int is_desc = 0;
        while (p >= idx) {
            if (p == idx) { is_desc = 1; break; }
            p = tokens[p].parent;
        }
        if (!is_desc) break;
        next++;
    }
    return next;
}

int navi_json_obj_get(const char *js, const NaviJsonTok *tokens, int count, int obj_idx, const char *key) {
    int i;
    if (obj_idx < 0 || obj_idx >= count || tokens[obj_idx].type != JTOK_OBJECT) return -1;
    for (i = obj_idx + 1; i < count; ++i) {
        if (tokens[i].parent == obj_idx && tokens[i].type == JTOK_STRING) {
            if (navi_json_eq(js, &tokens[i], key)) {
                return (i + 1 < count) ? (i + 1) : -1;
            }
            if (i + 1 < count) {
                i = navi_json_skip(tokens, count, i + 1) - 1;
            }
        } else if (tokens[i].parent < obj_idx) {
            break;
        }
    }
    return -1;
}
