/*
 * settings.c — Persistenza credenziali con avviso esplicito assenza DPAPI su Win98/Me
 * Su Windows 2000/XP/Vista+ carica dinamicamente CryptProtectData da crypt32.dll.
 * Su Windows 98/Me salva solo se l'utente accetta esplicitamente con offuscamento base.
 */
#include "settings.h"
#include "config.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    DWORD cbData;
    BYTE *pbData;
} NAVI_DATA_BLOB;

typedef BOOL (WINAPI *PFN_CRYPTPROTECT)(NAVI_DATA_BLOB*, LPCWSTR, NAVI_DATA_BLOB*,
                                        PVOID, PVOID, DWORD, NAVI_DATA_BLOB*);
typedef BOOL (WINAPI *PFN_CRYPTUNPROTECT)(NAVI_DATA_BLOB*, LPWSTR*, NAVI_DATA_BLOB*,
                                          PVOID, PVOID, DWORD, NAVI_DATA_BLOB*);

static const unsigned char OBF_KEY = 0x5A; /* Non e' cifratura forte: solo anti-lettura banale su Win98 */

static void hex_encode(const unsigned char *in, size_t len, char *out, size_t out_sz) {
    static const char H[] = "0123456789ABCDEF";
    size_t i, j = 0;
    for (i = 0; i < len && j + 2 < out_sz; ++i) {
        out[j++] = H[(in[i] >> 4) & 0xF];
        out[j++] = H[in[i] & 0xF];
    }
    out[j] = '\0';
}

static size_t hex_decode(const char *hex, unsigned char *out, size_t out_sz) {
    size_t len = strlen(hex), i, n = 0;
    for (i = 0; i + 1 < len && n < out_sz; i += 2) {
        unsigned int v = 0;
        sscanf(hex + i, "%2X", &v);
        out[n++] = (unsigned char)v;
    }
    return n;
}

int navi_settings_detect_dpapi(void) {
    OSVERSIONINFOA osvi;
    HMODULE hCrypt;
    ZeroMemory(&osvi, sizeof(osvi));
    osvi.dwOSVersionInfoSize = sizeof(osvi);
    if (!GetVersionExA(&osvi)) return 0;
    /* Win95/98/Me usano VER_PLATFORM_WIN32_WINDOWS e non dispongono di DPAPI */
    if (osvi.dwPlatformId != VER_PLATFORM_WIN32_NT || osvi.dwMajorVersion < 5) return 0;
    hCrypt = LoadLibraryA("crypt32.dll");
    if (!hCrypt) return 0;
    {
        FARPROC p1 = GetProcAddress(hCrypt, "CryptProtectData");
        FARPROC p2 = GetProcAddress(hCrypt, "CryptUnprotectData");
        FreeLibrary(hCrypt);
        return (p1 && p2) ? 1 : 0;
    }
}

void navi_settings_defaults(NaviSettings *s) {
    memset(s, 0, sizeof(*s));
    strcpy(s->server_url, "http://192.168.1.10:4533");
    s->save_creds      = 0;
    s->transcode_kbps  = TRANSCODE_P3_BAL; /* 160 kbps MP3: equilibrio ideale su Pentium III */
    s->buffer_kb       = NAVI98_BUF_DEFAULT_KB;
    s->cache_max_mb    = NAVI98_CACHE_DEFAULT_MB;
    s->volume          = 80;
    s->shuffle         = 0;
    s->repeat_mode     = 0;
    s->audio_backend   = AUDIO_BACKEND_AUTO;
    s->dpapi_available = navi_settings_detect_dpapi();
}

static void ini_path(const char *exe_dir, char out[MAX_PATH]) {
    _snprintf(out, MAX_PATH - 1, "%s\\%s", exe_dir, NAVI98_INI_FILENAME);
    out[MAX_PATH - 1] = '\0';
}

static void load_password(const char *ini, NaviSettings *s) {
    char stored[512];
    GetPrivateProfileStringA("Auth", "PasswordEnc", "", stored, sizeof(stored), ini);
    if (!stored[0]) return;

    if (strncmp(stored, "dpapi:", 6) == 0 && s->dpapi_available) {
        HMODULE hCrypt = LoadLibraryA("crypt32.dll");
        if (hCrypt) {
            PFN_CRYPTUNPROTECT fn = (PFN_CRYPTUNPROTECT)(void (*)(void))GetProcAddress(hCrypt, "CryptUnprotectData");
            unsigned char raw[256];
            size_t rlen = hex_decode(stored + 6, raw, sizeof(raw));
            if (fn && rlen > 0) {
                NAVI_DATA_BLOB in_b = { (DWORD)rlen, raw };
                NAVI_DATA_BLOB out_b = { 0, NULL };
                if (fn(&in_b, NULL, NULL, NULL, NULL, 0, &out_b)) {
                    size_t copy = out_b.cbData < sizeof(s->password) - 1 ? out_b.cbData : sizeof(s->password) - 1;
                    memcpy(s->password, out_b.pbData, copy);
                    s->password[copy] = '\0';
                    LocalFree(out_b.pbData);
                }
            }
            FreeLibrary(hCrypt);
        }
    } else if (strncmp(stored, "obf98:", 6) == 0) {
        unsigned char raw[128];
        size_t rlen = hex_decode(stored + 6, raw, sizeof(raw));
        size_t i, copy = rlen < sizeof(s->password) - 1 ? rlen : sizeof(s->password) - 1;
        for (i = 0; i < copy; ++i) s->password[i] = (char)(raw[i] ^ OBF_KEY);
        s->password[copy] = '\0';
    }
}

static void save_password(const char *ini, const NaviSettings *s) {
    char encoded[520];
    if (!s->save_creds || !s->password[0]) {
        WritePrivateProfileStringA("Auth", "PasswordEnc", "", ini);
        return;
    }

    if (s->dpapi_available) {
        HMODULE hCrypt = LoadLibraryA("crypt32.dll");
        if (hCrypt) {
            PFN_CRYPTPROTECT fn = (PFN_CRYPTPROTECT)(void (*)(void))GetProcAddress(hCrypt, "CryptProtectData");
            if (fn) {
                NAVI_DATA_BLOB in_b = { (DWORD)strlen(s->password), (BYTE *)s->password };
                NAVI_DATA_BLOB out_b = { 0, NULL };
                if (fn(&in_b, L"SubNav2000", NULL, NULL, NULL, 0, &out_b)) {
                    strcpy(encoded, "dpapi:");
                    hex_encode(out_b.pbData, out_b.cbData, encoded + 6, sizeof(encoded) - 6);
                    LocalFree(out_b.pbData);
                    WritePrivateProfileStringA("Auth", "PasswordEnc", encoded, ini);
                    FreeLibrary(hCrypt);
                    return;
                }
            }
            FreeLibrary(hCrypt);
        }
    }

    /* Fallback Win98/Me: avvisato esplicitamente nella schermata Login */
    {
        unsigned char tmp[128];
        size_t n = strlen(s->password), i;
        if (n > sizeof(tmp)) n = sizeof(tmp);
        for (i = 0; i < n; ++i) tmp[i] = ((unsigned char)s->password[i]) ^ OBF_KEY;
        strcpy(encoded, "obf98:");
        hex_encode(tmp, n, encoded + 6, sizeof(encoded) - 6);
        WritePrivateProfileStringA("Auth", "PasswordEnc", encoded, ini);
    }
}

void navi_settings_load(NaviSettings *s, const char *exe_dir) {
    char ini[MAX_PATH];
    navi_settings_defaults(s);
    ini_path(exe_dir, ini);

    GetPrivateProfileStringA("Auth", "ServerUrl", s->server_url, s->server_url, sizeof(s->server_url), ini);
    GetPrivateProfileStringA("Auth", "Username", "", s->username, sizeof(s->username), ini);
    s->save_creds     = GetPrivateProfileIntA("Auth", "SaveCreds", 0, ini);
    s->transcode_kbps = GetPrivateProfileIntA("Audio", "TranscodeKbps", TRANSCODE_P3_BAL, ini);
    s->buffer_kb      = GetPrivateProfileIntA("Audio", "BufferKB", NAVI98_BUF_DEFAULT_KB, ini);
    s->cache_max_mb   = GetPrivateProfileIntA("Cache", "MaxMB", NAVI98_CACHE_DEFAULT_MB, ini);
    s->volume         = GetPrivateProfileIntA("Audio", "Volume", 80, ini);
    s->shuffle        = GetPrivateProfileIntA("Audio", "Shuffle", 0, ini);
    s->repeat_mode    = GetPrivateProfileIntA("Audio", "Repeat", 0, ini);
    s->audio_backend  = GetPrivateProfileIntA("Audio", "Backend", AUDIO_BACKEND_AUTO, ini);

    if (s->buffer_kb < NAVI98_BUF_MIN_KB) s->buffer_kb = NAVI98_BUF_MIN_KB;
    if (s->buffer_kb > NAVI98_BUF_MAX_KB) s->buffer_kb = NAVI98_BUF_MAX_KB;
    if (s->volume < 0) s->volume = 0;
    if (s->volume > 100) s->volume = 100;
    if (s->save_creds) load_password(ini, s);
}

void navi_settings_save(const NaviSettings *s, const char *exe_dir) {
    char ini[MAX_PATH], num[32];
    ini_path(exe_dir, ini);

    WritePrivateProfileStringA("Auth", "ServerUrl", s->server_url, ini);
    WritePrivateProfileStringA("Auth", "Username", s->save_creds ? s->username : "", ini);
    _snprintf(num, sizeof(num), "%d", s->save_creds ? 1 : 0);
    WritePrivateProfileStringA("Auth", "SaveCreds", num, ini);
    save_password(ini, s);

    _snprintf(num, sizeof(num), "%d", s->transcode_kbps);
    WritePrivateProfileStringA("Audio", "TranscodeKbps", num, ini);
    _snprintf(num, sizeof(num), "%d", s->buffer_kb);
    WritePrivateProfileStringA("Audio", "BufferKB", num, ini);
    _snprintf(num, sizeof(num), "%d", s->cache_max_mb);
    WritePrivateProfileStringA("Cache", "MaxMB", num, ini);
    _snprintf(num, sizeof(num), "%d", s->volume);
    WritePrivateProfileStringA("Audio", "Volume", num, ini);
    _snprintf(num, sizeof(num), "%d", s->shuffle);
    WritePrivateProfileStringA("Audio", "Shuffle", num, ini);
    _snprintf(num, sizeof(num), "%d", s->repeat_mode);
    WritePrivateProfileStringA("Audio", "Repeat", num, ini);
    _snprintf(num, sizeof(num), "%d", s->audio_backend);
    WritePrivateProfileStringA("Audio", "Backend", num, ini);
}
