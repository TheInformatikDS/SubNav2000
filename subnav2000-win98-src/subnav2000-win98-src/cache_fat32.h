/*
 * cache_fat32.h — Cache disco copertine sicura per FAT32 (32-64 MB, TTL, LRU)
 */
#ifndef NAVI98_CACHE_FAT32_H
#define NAVI98_CACHE_FAT32_H

#include <stddef.h>
#include <windows.h>

typedef struct {
    char  dir_path[MAX_PATH];
    DWORD max_bytes;
    DWORD ttl_seconds;
} NaviCache;

int  navi_cache_init(NaviCache *c, const char *base_dir, int max_mb, int ttl_days);

/* Genera nome file 8.3 sicuro per FAT32 (8 hex + ".cov", nessun carattere vietato) */
void navi_cache_key_filename(const char *cover_id, char out_name[16]);

/* Restituisce 1 se la cover e' in cache ed e' entro TTL; scrive il path completo. */
int  navi_cache_lookup(const NaviCache *c, const char *cover_id, char out_path[MAX_PATH]);

/* Salva atomicamente (su Win98 usa DeleteFileA + MoveFileA, evita MOVEFILE_REPLACE_EXISTING) */
int  navi_cache_put(const NaviCache *c, const char *cover_id, const unsigned char *data, size_t len);

/* Applica limite dimensione e numero file eliminando le voci piu' vecchie */
void navi_cache_prune(const NaviCache *c);

/* Svuota completamente la cache */
void navi_cache_clear(const NaviCache *c);

#endif /* NAVI98_CACHE_FAT32_H */
