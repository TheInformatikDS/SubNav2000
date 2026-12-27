/*
 * json_mini.h — Parser JSON minimalista a basso consumo di RAM (zero dipendenze)
 * Progettato per risposte Subsonic / Navidrome su Pentium III (128-512 MB RAM).
 */
#ifndef NAVI98_JSON_MINI_H
#define NAVI98_JSON_MINI_H

#include <stddef.h>

typedef enum {
    JTOK_UNDEFINED = 0,
    JTOK_OBJECT    = 1,
    JTOK_ARRAY     = 2,
    JTOK_STRING    = 3,
    JTOK_PRIMITIVE = 4
} NaviJsonType;

typedef struct {
    NaviJsonType type;
    int start;
    int end;
    int size;
    int parent;
} NaviJsonTok;

/* Esegue la tokenizzazione in un array fornito dal chiamante (nessuna malloc interna).
 * Ritorna il numero di token oppure < 0 su errore/overflow. */
int navi_json_parse(const char *js, size_t len, NaviJsonTok *tokens, int max_tokens);

/* Confronta una chiave stringa JSON con una stringa C ASCII */
int navi_json_eq(const char *js, const NaviJsonTok *tok, const char *s);

/* Copia e decodifica escape base (\n, \", \\, \/) di un token stringa */
void navi_json_copy_str(const char *js, const NaviJsonTok *tok, char *out, size_t out_sz);

/* Converte un token primitivo numerico in intero */
int navi_json_to_int(const char *js, const NaviJsonTok *tok, int fallback);

/* Trova il valore associato a "key" tra i figli diretti dell'oggetto obj_idx.
 * Ritorna l'indice del token valore oppure -1 se non trovato. */
int navi_json_obj_get(const char *js, const NaviJsonTok *tokens, int count, int obj_idx, const char *key);

/* Ritorna l'indice del token successivo al sottoalbero di idx (skip ricorsivo O(N)). */
int navi_json_skip(const NaviJsonTok *tokens, int count, int idx);

#endif /* NAVI98_JSON_MINI_H */
