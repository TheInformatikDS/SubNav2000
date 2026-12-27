/*
 * cache_fat32.c — Gestione cache copertine progettata per FAT32 e Windows 98 FE/SE
 * Evita nomi lunghi con caratteri illegali, rispetta tetto MB/file e TTL.
 */
#include "cache_fat32.h"
#include "md5.h"
#include "config.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    char          name[MAX_PATH];
    DWORD         size;
    FILETIME      mtime;
} CacheEntry;

static ULONGLONG ft_to_u64(FILETIME ft) {
    ULARGE_INTEGER ui;
    ui.LowPart = ft.dwLowDateTime;
    ui.HighPart = ft.dwHighDateTime;
    return ui.QuadPart;
}

static int cmp_entry_oldest(const void *a, const void *b) {
    const CacheEntry *ea = (const CacheEntry *)a;
    const CacheEntry *eb = (const CacheEntry *)b;
    ULONGLONG ta = ft_to_u64(ea->mtime);
    ULONGLONG tb = ft_to_u64(eb->mtime);
    if (ta < tb) return -1;
    if (ta > tb) return 1;
    return 0;
}

int navi_cache_init(NaviCache *c, const char *base_dir, int max_mb, int ttl_days) {
    if (max_mb < 4) max_mb = 4;
    if (max_mb > 256) max_mb = 256;
    if (ttl_days < 1) ttl_days = NAVI98_CACHE_TTL_DAYS;

    _snprintf(c->dir_path, MAX_PATH - 1, "%s\\%s", base_dir, NAVI98_CACHE_DIR_NAME);
    c->dir_path[MAX_PATH - 1] = '\0';
    c->max_bytes = (DWORD)max_mb * 1024U * 1024U;
    c->ttl_seconds = (DWORD)ttl_days * 86400U;

    CreateDirectoryA(c->dir_path, NULL);
    return 0;
}

void navi_cache_key_filename(const char *cover_id, char out_name[16]) {
    char hex[33];
    navi_md5_hex(cover_id ? cover_id : "empty", hex);
    /* Formato 8.3 rigoroso per compatibilita' FAT16/FAT32 e scan directory rapido */
    memcpy(out_name, hex, 8);
    strcpy(out_name + 8, ".cov");
}

static void build_path(const NaviCache *c, const char *name, char out_path[MAX_PATH]) {
    _snprintf(out_path, MAX_PATH - 1, "%s\\%s", c->dir_path, name);
    out_path[MAX_PATH - 1] = '\0';
}

int navi_cache_lookup(const NaviCache *c, const char *cover_id, char out_path[MAX_PATH]) {
    char fname[16];
    WIN32_FIND_DATAA fd;
    HANDLE hFind;
    FILETIME now_ft;
    ULONGLONG age_100ns, max_100ns;

    navi_cache_key_filename(cover_id, fname);
    build_path(c, fname, out_path);

    hFind = FindFirstFileA(out_path, &fd);
    if (hFind == INVALID_HANDLE_VALUE) return 0;
    FindClose(hFind);

    GetSystemTimeAsFileTime(&now_ft);
    age_100ns = ft_to_u64(now_ft) - ft_to_u64(fd.ftLastWriteTime);
    max_100ns = (ULONGLONG)c->ttl_seconds * 10000000ULL;
    if (age_100ns > max_100ns) {
        DeleteFileA(out_path);
        return 0;
    }
    return 1;
}

int navi_cache_put(const NaviCache *c, const char *cover_id, const unsigned char *data, size_t len) {
    char fname[16], tmp_name[16];
    char final_path[MAX_PATH], tmp_path[MAX_PATH];
    HANDLE hFile;
    DWORD written = 0;

    if (!data || len == 0 || len > 512 * 1024) return -1;
    navi_cache_key_filename(cover_id, fname);
    memcpy(tmp_name, fname, 8);
    strcpy(tmp_name + 8, ".tmp");

    build_path(c, fname, final_path);
    build_path(c, tmp_name, tmp_path);

    hFile = CreateFileA(tmp_path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (hFile == INVALID_HANDLE_VALUE) return -1;
    WriteFile(hFile, data, (DWORD)len, &written, NULL);
    CloseHandle(hFile);

    if (written != (DWORD)len) {
        DeleteFileA(tmp_path);
        return -1;
    }

    /* Win98 non supporta MoveFileEx(MOVEFILE_REPLACE_EXISTING): usiamo Delete + MoveFileA */
    DeleteFileA(final_path);
    if (!MoveFileA(tmp_path, final_path)) {
        DeleteFileA(tmp_path);
        return -1;
    }

    navi_cache_prune(c);
    return 0;
}

void navi_cache_prune(const NaviCache *c) {
    char pattern[MAX_PATH], full[MAX_PATH];
    WIN32_FIND_DATAA fd;
    HANDLE hFind;
    CacheEntry *entries = (CacheEntry *)malloc(sizeof(CacheEntry) * (NAVI98_CACHE_MAX_FILES + 64));
    int count = 0, i;
    DWORD total = 0;

    if (!entries) return;
    _snprintf(pattern, MAX_PATH - 1, "%s\\*.cov", c->dir_path);
    pattern[MAX_PATH - 1] = '\0';

    hFind = FindFirstFileA(pattern, &fd);
    if (hFind == INVALID_HANDLE_VALUE) {
        free(entries);
        return;
    }
    do {
        if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) {
            if (count < NAVI98_CACHE_MAX_FILES + 64) {
                strncpy(entries[count].name, fd.cFileName, MAX_PATH - 1);
                entries[count].name[MAX_PATH - 1] = '\0';
                entries[count].size = fd.nFileSizeLow;
                entries[count].mtime = fd.ftLastWriteTime;
                total += fd.nFileSizeLow;
                count++;
            }
        }
    } while (FindNextFileA(hFind, &fd));
    FindClose(hFind);

    if (total > c->max_bytes || count > NAVI98_CACHE_MAX_FILES) {
        qsort(entries, (size_t)count, sizeof(CacheEntry), cmp_entry_oldest);
        for (i = 0; i < count && (total > c->max_bytes || (count - i) > NAVI98_CACHE_MAX_FILES); ++i) {
            build_path(c, entries[i].name, full);
            if (DeleteFileA(full)) {
                total = (total >= entries[i].size) ? (total - entries[i].size) : 0;
            }
        }
    }
    free(entries);
}

void navi_cache_clear(const NaviCache *c) {
    char pattern[MAX_PATH], full[MAX_PATH];
    WIN32_FIND_DATAA fd;
    HANDLE hFind;

    _snprintf(pattern, MAX_PATH - 1, "%s\\*.*", c->dir_path);
    pattern[MAX_PATH - 1] = '\0';
    hFind = FindFirstFileA(pattern, &fd);
    if (hFind == INVALID_HANDLE_VALUE) return;
    do {
        if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) {
            build_path(c, fd.cFileName, full);
            DeleteFileA(full);
        }
    } while (FindNextFileA(hFind, &fd));
    FindClose(hFind);
}
