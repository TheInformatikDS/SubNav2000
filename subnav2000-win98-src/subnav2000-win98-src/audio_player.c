/*
 * audio_player.c — Motore audio retro-compatibile funzionante SUBITO senza DLL esterne!
 *
 * Strategia dual-backend per Windows 98 FE/SE fino a Windows 11 x86:
 *  1. BASS legacy (bass.dll 2.3/2.4 x86) caricata dinamicamente se presente accanto all'exe:
 *     gestisce nativamente MP3, OGG, FLAC e seek.
 *  2. Fallback integrato ZERO-DIPENDENZE: Windows ACM MP3 Decoder (msacm32.dll / l3codeca.acm)
 *     + waveOutOpen/waveOutWrite (winmm.dll) con 4 buffer rotanti e CALLBACK_EVENT.
 *     Salta automaticamente eventuali tag ID3v2, rileva il primo frame MP3 valido,
 *     converte in streaming verso PCM 44100/48000 Hz stereo e supporta Pausa/Stop/Volume/Mute!
 *     Supporta anche stream WAV PCM non compressi in modalita' "Senza decodifica / raw".
 */
#include "http_win98.h"
#include "audio_player.h"
#include "settings.h"
#include <mmsystem.h>
#include <mmreg.h>
#include <msacm.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifndef WAVE_FORMAT_MPEGLAYER3
#define WAVE_FORMAT_MPEGLAYER3 0x0055
#endif
#ifndef MPEGLAYER3_WFX_EXTRA_BYTES
#define MPEGLAYER3_WFX_EXTRA_BYTES 12
#endif
#ifndef MPEGLAYER3_ID_MPEG
#define MPEGLAYER3_ID_MPEG 1
#endif
#ifndef MPEGLAYER3_FLAG_PADDING_OFF
#define MPEGLAYER3_FLAG_PADDING_OFF 2
#endif

/* Struttura ABI MPEGLAYER3WAVEFORMAT (compatibile Win98-Win11) */
#pragma pack(push, 1)
typedef struct {
    WAVEFORMATEX wfx;
    WORD         wID;
    DWORD        fdwFlags;
    WORD         nBlockSize;
    WORD         nFramesPerBlock;
    WORD         nCodecDelay;
} NAVI_MP3_WFX;
#pragma pack(pop)

/* Costanti ABI BASS 2.4 compatibili */
#define BASS_CONFIG_BUFFER     0
#define BASS_CONFIG_NET_BUFFER 12
#define BASS_STREAM_AUTOFREE   0x40000
#define BASS_ATTRIB_VOL        2
#define BASS_ACTIVE_PLAYING    1
#define BASS_ACTIVE_STALLED    2
#define BASS_ACTIVE_PAUSED     3

typedef DWORD HSTREAM;
typedef BOOL   (WINAPI *PFN_BASS_Init)(int, DWORD, DWORD, HWND, const void*);
typedef BOOL   (WINAPI *PFN_BASS_Free)(void);
typedef BOOL   (WINAPI *PFN_BASS_SetConfig)(DWORD, DWORD);
typedef HSTREAM(WINAPI *PFN_BASS_StreamCreateURL)(const char*, DWORD, DWORD, void*, void*);
typedef BOOL   (WINAPI *PFN_BASS_StreamFree)(HSTREAM);
typedef BOOL   (WINAPI *PFN_BASS_ChannelPlay)(DWORD, BOOL);
typedef BOOL   (WINAPI *PFN_BASS_ChannelPause)(DWORD);
typedef BOOL   (WINAPI *PFN_BASS_ChannelStop)(DWORD);
typedef DWORD  (WINAPI *PFN_BASS_ChannelIsActive)(DWORD);
typedef BOOL   (WINAPI *PFN_BASS_ChannelSetAttribute)(DWORD, DWORD, float);
typedef double (WINAPI *PFN_BASS_ChannelBytes2Seconds)(DWORD, unsigned __int64);
typedef unsigned __int64 (WINAPI *PFN_BASS_ChannelSeconds2Bytes)(DWORD, double);
typedef unsigned __int64 (WINAPI *PFN_BASS_ChannelGetPosition)(DWORD, DWORD);
typedef BOOL   (WINAPI *PFN_BASS_ChannelSetPosition)(DWORD, unsigned __int64, DWORD);

typedef struct {
    HMODULE mod;
    PFN_BASS_Init                 init;
    PFN_BASS_Free                 free_lib;
    PFN_BASS_SetConfig            set_cfg;
    PFN_BASS_StreamCreateURL      create_url;
    PFN_BASS_StreamFree           stream_free;
    PFN_BASS_ChannelPlay          play;
    PFN_BASS_ChannelPause         pause;
    PFN_BASS_ChannelStop          stop;
    PFN_BASS_ChannelIsActive      is_active;
    PFN_BASS_ChannelSetAttribute  set_attr;
    PFN_BASS_ChannelBytes2Seconds bytes2sec;
    PFN_BASS_ChannelSeconds2Bytes sec2bytes;
    PFN_BASS_ChannelGetPosition   get_pos;
    PFN_BASS_ChannelSetPosition   set_pos;
    HSTREAM                       stream;
} BassApi;

/* Buffer PCM rotanti waveOut */
#define WO_NUM_BUFS 4
#define WO_BUF_SIZE 16384
#define MP3_IN_CAP  32768

typedef struct {
    HWAVEOUT     hwo;
    HANDLE       evt;
    WAVEHDR      hdr[WO_NUM_BUFS];
    BYTE        *pcm_buf[WO_NUM_BUFS];
    int          next_hdr;
    int          pcm_rate;
    int          pcm_ch;
    int          pcm_bits;
    DWORD        bytes_per_sec;
    HACMSTREAM   has;
    int          acm_open;
    int          wav_mode;
    int          wav_skip;
    int          in_error;
    BYTE         in_buf[MP3_IN_CAP];
    DWORD        in_len;
    DWORD        id3_skip;
    int          header_checked;
    int          stream_kbps;
} AcmPlayer;

struct NaviAudioPlayer {
    HWND             notify_hwnd;
    int              buffer_kb;
    int              volume;
    int              muted;
    int              using_bass;
    BassApi          bass;
    NaviPlayerState  state;
    int              duration_sec;
    int              position_sec;
    int              buffer_pct;
    int              stream_kbps;
    char             status_text[128];
    char             current_url[1024];
    volatile int     cancel_flag;
    HANDLE           worker;
    AcmPlayer        acm;
    CRITICAL_SECTION state_lock;
};

/* ---------- Parser minimo header MP3 (MPEG1/2/2.5 Layer III) ---------- */
static const int MP3_BR_V1_L3[16] = { 0,32,40,48,56,64,80,96,112,128,160,192,224,256,320,0 };
static const int MP3_BR_V2_L3[16] = { 0,8,16,24,32,40,48,56,64,80,96,112,128,144,160,0 };
static const int MP3_SR_V1[4]     = { 44100, 48000, 32000, 0 };
static const int MP3_SR_V2[4]     = { 22050, 24000, 16000, 0 };
static const int MP3_SR_V25[4]    = { 11025, 12000, 8000, 0 };

static int parse_mp3_frame_hdr(const BYTE *b, int *out_sr, int *out_ch, int *out_kbps, int *out_fsize) {
    int ver_id, layer, br_idx, sr_idx, pad, ch_mode;
    int br = 0, sr = 0, fsize = 0;

    if (b[0] != 0xFF || (b[1] & 0xE0) != 0xE0) return 0;
    ver_id  = (b[1] >> 3) & 3;
    layer   = (b[1] >> 1) & 3;
    br_idx  = (b[2] >> 4) & 15;
    sr_idx  = (b[2] >> 2) & 3;
    pad     = (b[2] >> 1) & 1;
    ch_mode = (b[3] >> 6) & 3;

    if (ver_id == 1 || layer != 1) return 0; /* Solo Layer III */
    if (br_idx == 0 || br_idx == 15 || sr_idx == 3) return 0;

    if (ver_id == 3) {
        br = MP3_BR_V1_L3[br_idx];
        sr = MP3_SR_V1[sr_idx];
        fsize = (144 * br * 1000) / sr + pad;
    } else if (ver_id == 2) {
        br = MP3_BR_V2_L3[br_idx];
        sr = MP3_SR_V2[sr_idx];
        fsize = (72 * br * 1000) / sr + pad;
    } else {
        br = MP3_BR_V2_L3[br_idx];
        sr = MP3_SR_V25[sr_idx];
        fsize = (72 * br * 1000) / sr + pad;
    }
    if (fsize < 24 || fsize > 2000) return 0;

    *out_sr    = sr;
    *out_ch    = (ch_mode == 3) ? 1 : 2;
    *out_kbps  = br;
    *out_fsize = fsize;
    return 1;
}

static void acm_close_all(AcmPlayer *a) {
    int i;
    if (a->hwo) {
        waveOutReset(a->hwo);
        for (i = 0; i < WO_NUM_BUFS; ++i) {
            if (a->hdr[i].dwFlags & WHDR_PREPARED) {
                waveOutUnprepareHeader(a->hwo, &a->hdr[i], sizeof(WAVEHDR));
            }
        }
        waveOutClose(a->hwo);
        a->hwo = NULL;
    }
    if (a->has) {
        acmStreamClose(a->has, 0);
        a->has = NULL;
    }
    a->acm_open = 0;
    a->wav_mode = 0;
    for (i = 0; i < WO_NUM_BUFS; ++i) {
        free(a->pcm_buf[i]);
        a->pcm_buf[i] = NULL;
        memset(&a->hdr[i], 0, sizeof(WAVEHDR));
    }
    if (a->evt) {
        CloseHandle(a->evt);
        a->evt = NULL;
    }
}

static int wo_open_pcm(AcmPlayer *a, int sr, int ch, int bits) {
    WAVEFORMATEX wf;
    int i;
    memset(&wf, 0, sizeof(wf));
    wf.wFormatTag      = WAVE_FORMAT_PCM;
    wf.nChannels       = (WORD)ch;
    wf.nSamplesPerSec  = (DWORD)sr;
    wf.wBitsPerSample  = (WORD)bits;
    wf.nBlockAlign     = (WORD)((ch * bits) / 8);
    wf.nAvgBytesPerSec = wf.nSamplesPerSec * wf.nBlockAlign;

    a->evt = CreateEventA(NULL, FALSE, TRUE, NULL);
    if (waveOutOpen(&a->hwo, WAVE_MAPPER, &wf, (DWORD_PTR)a->evt, 0, CALLBACK_EVENT) != MMSYSERR_NOERROR) {
        CloseHandle(a->evt);
        a->evt = NULL;
        return 0;
    }
    a->pcm_rate = sr;
    a->pcm_ch   = ch;
    a->pcm_bits = bits;
    a->bytes_per_sec = wf.nAvgBytesPerSec;
    a->next_hdr = 0;

    for (i = 0; i < WO_NUM_BUFS; ++i) {
        a->pcm_buf[i] = (BYTE *)malloc(WO_BUF_SIZE);
        memset(&a->hdr[i], 0, sizeof(WAVEHDR));
        a->hdr[i].lpData = (LPSTR)a->pcm_buf[i];
        a->hdr[i].dwBufferLength = WO_BUF_SIZE;
        waveOutPrepareHeader(a->hwo, &a->hdr[i], sizeof(WAVEHDR));
        a->hdr[i].dwFlags |= WHDR_DONE;
    }
    return 1;
}

static void apply_pcm_volume(BYTE *pcm, DWORD len, int vol, int muted) {
    if (muted || vol <= 0) {
        memset(pcm, 0, len);
    } else if (vol < 100) {
        short *s = (short *)pcm;
        DWORD n = len / 2, i;
        for (i = 0; i < n; ++i) {
            s[i] = (short)((s[i] * vol) / 100);
        }
    }
}

static void wo_submit_pcm(NaviAudioPlayer *p, const BYTE *data, DWORD len) {
    AcmPlayer *a = &p->acm;
    DWORD off = 0;
    while (off < len && !p->cancel_flag && a->hwo) {
        WAVEHDR *h = &a->hdr[a->next_hdr];
        DWORD chunk;
        while (!(h->dwFlags & WHDR_DONE) && !p->cancel_flag) {
            WaitForSingleObject(a->evt, 50);
        }
        if (p->cancel_flag) break;
        /* Aspetta se in pausa */
        while (p->state == PLAYER_PAUSED && !p->cancel_flag) {
            Sleep(40);
        }
        if (p->cancel_flag) break;

        chunk = len - off;
        if (chunk > WO_BUF_SIZE) chunk = WO_BUF_SIZE;
        memcpy(a->pcm_buf[a->next_hdr], data + off, chunk);
        if (a->pcm_bits == 16) {
            apply_pcm_volume(a->pcm_buf[a->next_hdr], chunk, p->volume, p->muted);
        }
        h->dwBufferLength = chunk;
        h->dwFlags &= ~WHDR_DONE;
        waveOutWrite(a->hwo, h, sizeof(WAVEHDR));
        a->next_hdr = (a->next_hdr + 1) % WO_NUM_BUFS;
        off += chunk;
    }
}

static int acm_open_mp3(AcmPlayer *a, int sr, int ch, int kbps, int fsize) {
    NAVI_MP3_WFX mp3;
    WAVEFORMATEX pcm;
    MMRESULT mr;

    memset(&mp3, 0, sizeof(mp3));
    mp3.wfx.wFormatTag      = WAVE_FORMAT_MPEGLAYER3;
    mp3.wfx.nChannels       = (WORD)ch;
    mp3.wfx.nSamplesPerSec  = (DWORD)sr;
    mp3.wfx.nAvgBytesPerSec = (DWORD)(kbps * 125);
    mp3.wfx.nBlockAlign     = 1;
    mp3.wfx.wBitsPerSample  = 0;
    mp3.wfx.cbSize          = MPEGLAYER3_WFX_EXTRA_BYTES;
    mp3.wID                 = MPEGLAYER3_ID_MPEG;
    mp3.fdwFlags            = MPEGLAYER3_FLAG_PADDING_OFF;
    mp3.nBlockSize          = (WORD)fsize;
    mp3.nFramesPerBlock     = 1;
    mp3.nCodecDelay         = 0;

    memset(&pcm, 0, sizeof(pcm));
    pcm.wFormatTag      = WAVE_FORMAT_PCM;
    pcm.nChannels       = (WORD)ch;
    pcm.nSamplesPerSec  = (DWORD)sr;
    pcm.wBitsPerSample  = 16;
    pcm.nBlockAlign     = (WORD)(ch * 2);
    pcm.nAvgBytesPerSec = pcm.nSamplesPerSec * pcm.nBlockAlign;

    mr = acmStreamOpen(&a->has, NULL, &mp3.wfx, &pcm, NULL, 0, 0, ACM_STREAMOPENF_NONREALTIME);
    if (mr != 0) {
        /* Fallback stereo 44100 Hz */
        pcm.nChannels = 2;
        pcm.nSamplesPerSec = 44100;
        pcm.nBlockAlign = 4;
        pcm.nAvgBytesPerSec = 44100 * 4;
        mr = acmStreamOpen(&a->has, NULL, &mp3.wfx, &pcm, NULL, 0, 0, ACM_STREAMOPENF_NONREALTIME);
        if (mr != 0) return 0;
    }

    if (!wo_open_pcm(a, (int)pcm.nSamplesPerSec, (int)pcm.nChannels, 16)) {
        acmStreamClose(a->has, 0);
        a->has = NULL;
        return 0;
    }
    a->stream_kbps = kbps;
    a->acm_open = 1;
    return 1;
}

static int acm_stream_cb(const unsigned char *data, size_t len, void *user) {
    NaviAudioPlayer *p = (NaviAudioPlayer *)user;
    AcmPlayer *a = &p->acm;
    size_t pos = 0;

    while (pos < len && !p->cancel_flag && !a->in_error) {
        /* Copia nel buffer di lavoro */
        DWORD space = MP3_IN_CAP - a->in_len;
        size_t take = (len - pos) < (size_t)space ? (len - pos) : (size_t)space;
        if (take > 0) {
            memcpy(a->in_buf + a->in_len, data + pos, take);
            a->in_len += (DWORD)take;
            pos += take;
        }

        /* Rileva e salta eventuale tag ID3v2 iniziale */
        if (a->id3_skip > 0) {
            DWORD drop = a->in_len < a->id3_skip ? a->in_len : a->id3_skip;
            a->id3_skip -= drop;
            memmove(a->in_buf, a->in_buf + drop, a->in_len - drop);
            a->in_len -= drop;
            if (a->id3_skip > 0) continue;
        }

        if (!a->header_checked) {
            if (a->in_len < 12) continue;
            if (memcmp(a->in_buf, "ID3", 3) == 0) {
                DWORD sz = ((DWORD)(a->in_buf[6] & 0x7F) << 21) |
                           ((DWORD)(a->in_buf[7] & 0x7F) << 14) |
                           ((DWORD)(a->in_buf[8] & 0x7F) << 7)  |
                           ((DWORD)(a->in_buf[9] & 0x7F));
                a->id3_skip = 10 + sz;
                continue;
            }
            if (memcmp(a->in_buf, "RIFF", 4) == 0 && a->in_len >= 44 && memcmp(a->in_buf + 8, "WAVE", 4) == 0) {
                WORD ch = *(const WORD *)(a->in_buf + 22);
                DWORD sr = *(const DWORD *)(a->in_buf + 24);
                WORD bits = *(const WORD *)(a->in_buf + 34);
                if (wo_open_pcm(a, (int)sr, (int)ch, (int)bits)) {
                    a->wav_mode = 1;
                    a->header_checked = 1;
                    a->stream_kbps = (int)((sr * ch * bits) / 1000);
                    memmove(a->in_buf, a->in_buf + 44, a->in_len - 44);
                    a->in_len -= 44;
                    EnterCriticalSection(&p->state_lock);
                    p->state = PLAYER_PLAYING;
                    p->stream_kbps = a->stream_kbps;
                    strcpy(p->status_text, "Playing WAV (waveOut)");
                    LeaveCriticalSection(&p->state_lock);
                } else {
                    a->in_error = 1;
                    EnterCriticalSection(&p->state_lock);
                    p->state = PLAYER_ERROR;
                    strcpy(p->status_text, "Formato WAV non supportato da waveOut");
                    LeaveCriticalSection(&p->state_lock);
                    return -1;
                }
                continue;
            }
            if (memcmp(a->in_buf, "fLaC", 4) == 0 || memcmp(a->in_buf, "OggS", 4) == 0) {
                a->in_error = 1;
                EnterCriticalSection(&p->state_lock);
                p->state = PLAYER_ERROR;
                strcpy(p->status_text, "FLAC/OGG raw richiede bass.dll oppure transcoding MP3");
                LeaveCriticalSection(&p->state_lock);
                return -1;
            }
            /* Cerca il primo header MP3 valido */
            {
                DWORD i;
                int found = 0;
                for (i = 0; i + 4 <= a->in_len; ++i) {
                    int sr = 0, ch = 0, kbps = 0, fsize = 0;
                    if (parse_mp3_frame_hdr(a->in_buf + i, &sr, &ch, &kbps, &fsize)) {
                        if (acm_open_mp3(a, sr, ch, kbps, fsize)) {
                            memmove(a->in_buf, a->in_buf + i, a->in_len - i);
                            a->in_len -= i;
                            a->header_checked = 1;
                            found = 1;
                            EnterCriticalSection(&p->state_lock);
                            p->state = PLAYER_PLAYING;
                            p->stream_kbps = kbps;
                            _snprintf(p->status_text, sizeof(p->status_text) - 1,
                                      "Playing: %d K bits/second", kbps);
                            LeaveCriticalSection(&p->state_lock);
                        } else {
                            a->in_error = 1;
                            EnterCriticalSection(&p->state_lock);
                            p->state = PLAYER_ERROR;
                            strcpy(p->status_text, "Codec ACM MP3 non disponibile (copia bass.dll)");
                            LeaveCriticalSection(&p->state_lock);
                            return -1;
                        }
                        break;
                    }
                }
                if (!found) {
                    if (a->in_len >= MP3_IN_CAP - 1024) {
                        /* Scarta dati iniziali spazzatura */
                        memmove(a->in_buf, a->in_buf + a->in_len - 16, 16);
                        a->in_len = 16;
                    }
                    continue;
                }
            }
        }

        if (a->wav_mode && a->in_len > 0) {
            wo_submit_pcm(p, a->in_buf, a->in_len);
            a->in_len = 0;
        } else if (a->acm_open && a->in_len >= 4096) {
            BYTE pcm_out[WO_BUF_SIZE];
            ACMSTREAMHEADER ash;
            memset(&ash, 0, sizeof(ash));
            ash.cbStruct    = sizeof(ash);
            ash.pbSrc       = a->in_buf;
            ash.cbSrcLength = a->in_len;
            ash.pbDst       = pcm_out;
            ash.cbDstLength = sizeof(pcm_out);

            if (acmStreamPrepareHeader(a->has, &ash, 0) == 0) {
                MMRESULT mr = acmStreamConvert(a->has, &ash, ACM_STREAMCONVERTF_BLOCKALIGN);
                if (mr == 0 && ash.cbDstLengthUsed > 0) {
                    wo_submit_pcm(p, pcm_out, ash.cbDstLengthUsed);
                }
                acmStreamUnprepareHeader(a->has, &ash, 0);
                if (ash.cbSrcLengthUsed > 0 && ash.cbSrcLengthUsed <= a->in_len) {
                    memmove(a->in_buf, a->in_buf + ash.cbSrcLengthUsed, a->in_len - ash.cbSrcLengthUsed);
                    a->in_len -= ash.cbSrcLengthUsed;
                } else {
                    /* Evita loop infinito su byte corrotti */
                    memmove(a->in_buf, a->in_buf + 1, a->in_len - 1);
                    a->in_len -= 1;
                }
            } else {
                a->in_len = 0;
            }
        }
        EnterCriticalSection(&p->state_lock);
        p->buffer_pct = (int)((a->in_len * 100) / MP3_IN_CAP);
        LeaveCriticalSection(&p->state_lock);
    }
    return (p->cancel_flag || a->in_error) ? -1 : 0;
}

static int load_bass(BassApi *b, HWND hwnd, int buffer_kb) {
    memset(b, 0, sizeof(*b));
    b->mod = LoadLibraryA("bass.dll");
    if (!b->mod) return 0;

    b->init        = (PFN_BASS_Init)(void (*)(void))GetProcAddress(b->mod, "BASS_Init");
    b->free_lib    = (PFN_BASS_Free)(void (*)(void))GetProcAddress(b->mod, "BASS_Free");
    b->set_cfg     = (PFN_BASS_SetConfig)(void (*)(void))GetProcAddress(b->mod, "BASS_SetConfig");
    b->create_url  = (PFN_BASS_StreamCreateURL)(void (*)(void))GetProcAddress(b->mod, "BASS_StreamCreateURL");
    b->stream_free = (PFN_BASS_StreamFree)(void (*)(void))GetProcAddress(b->mod, "BASS_StreamFree");
    b->play        = (PFN_BASS_ChannelPlay)(void (*)(void))GetProcAddress(b->mod, "BASS_ChannelPlay");
    b->pause       = (PFN_BASS_ChannelPause)(void (*)(void))GetProcAddress(b->mod, "BASS_ChannelPause");
    b->stop        = (PFN_BASS_ChannelStop)(void (*)(void))GetProcAddress(b->mod, "BASS_ChannelStop");
    b->is_active   = (PFN_BASS_ChannelIsActive)(void (*)(void))GetProcAddress(b->mod, "BASS_ChannelIsActive");
    b->set_attr    = (PFN_BASS_ChannelSetAttribute)(void (*)(void))GetProcAddress(b->mod, "BASS_ChannelSetAttribute");
    b->bytes2sec   = (PFN_BASS_ChannelBytes2Seconds)(void (*)(void))GetProcAddress(b->mod, "BASS_ChannelBytes2Seconds");
    b->sec2bytes   = (PFN_BASS_ChannelSeconds2Bytes)(void (*)(void))GetProcAddress(b->mod, "BASS_ChannelSeconds2Bytes");
    b->get_pos     = (PFN_BASS_ChannelGetPosition)(void (*)(void))GetProcAddress(b->mod, "BASS_ChannelGetPosition");
    b->set_pos     = (PFN_BASS_ChannelSetPosition)(void (*)(void))GetProcAddress(b->mod, "BASS_ChannelSetPosition");

    if (!b->init || !b->free_lib || !b->create_url || !b->play || !b->stop) {
        FreeLibrary(b->mod);
        memset(b, 0, sizeof(*b));
        return 0;
    }

    if (!b->init(-1, 44100, 0, hwnd, NULL)) {
        FreeLibrary(b->mod);
        memset(b, 0, sizeof(*b));
        return 0;
    }

    if (b->set_cfg) {
        DWORD net_ms = (DWORD)(buffer_kb * 20);
        if (net_ms < 2000) net_ms = 2000;
        if (net_ms > 15000) net_ms = 15000;
        b->set_cfg(BASS_CONFIG_BUFFER, 500);
        b->set_cfg(BASS_CONFIG_NET_BUFFER, net_ms);
    }
    return 1;
}

static int parse_url_bitrate(const char *url) {
    const char *m = strstr(url, "maxBitRate=");
    if (m) {
        int kb = atoi(m + 11);
        if (kb > 0) return kb;
    }
    return 0;
}

static DWORD WINAPI stream_worker(LPVOID arg) {
    NaviAudioPlayer *p = (NaviAudioPlayer *)arg;
    if (p->using_bass) {
        HSTREAM st;
        int req_kbps;
        EnterCriticalSection(&p->state_lock);
        p->state = PLAYER_BUFFERING;
        req_kbps = parse_url_bitrate(p->current_url);
        p->stream_kbps = req_kbps;
        strcpy(p->status_text, "Buffering stream HTTP (BASS)...");
        LeaveCriticalSection(&p->state_lock);

        st = p->bass.create_url(p->current_url, 0, BASS_STREAM_AUTOFREE, NULL, NULL);
        if (p->cancel_flag) {
            if (st && p->bass.stream_free) p->bass.stream_free(st);
            return 0;
        }
        if (!st) {
            EnterCriticalSection(&p->state_lock);
            p->state = PLAYER_ERROR;
            strcpy(p->status_text, "Errore apertura stream (verifica server HTTP / codec)");
            LeaveCriticalSection(&p->state_lock);
            return 0;
        }
        EnterCriticalSection(&p->state_lock);
        p->bass.stream = st;
        if (p->bass.set_attr) {
            float v = p->muted ? 0.0f : (p->volume / 100.0f);
            p->bass.set_attr(st, BASS_ATTRIB_VOL, v);
        }
        p->bass.play(st, FALSE);
        p->state = PLAYER_PLAYING;
        p->buffer_pct = 100;
        if (p->stream_kbps > 0) {
            _snprintf(p->status_text, sizeof(p->status_text) - 1,
                      "Playing: %d K bits/second", p->stream_kbps);
        } else {
            strcpy(p->status_text, "Playing: Original raw stream (BASS)");
        }
        p->status_text[sizeof(p->status_text) - 1] = '\0';
        LeaveCriticalSection(&p->state_lock);
    } else {
        int status = 0;
        int err;
        memset(&p->acm, 0, sizeof(p->acm));

        EnterCriticalSection(&p->state_lock);
        p->state = PLAYER_BUFFERING;
        strcpy(p->status_text, "Buffering stream MP3 (ACM/waveOut)...");
        LeaveCriticalSection(&p->state_lock);

        err = navi_http_get_stream(p->current_url, 12000, acm_stream_cb, p, &status, &p->cancel_flag);
        /* Attende svuotamento ultimi buffer waveOut se finito regolarmente */
        if (!p->cancel_flag && err == NAVI_HTTP_OK && status >= 200 && status < 300 && p->acm.hwo) {
            int i, wait_ms = 0;
            while (wait_ms < 2500 && !p->cancel_flag) {
                int busy = 0;
                for (i = 0; i < WO_NUM_BUFS; ++i) {
                    if (!(p->acm.hdr[i].dwFlags & WHDR_DONE)) busy = 1;
                }
                if (!busy) break;
                Sleep(40);
                wait_ms += 40;
            }
        }

        EnterCriticalSection(&p->state_lock);
        if (p->cancel_flag) {
            p->state = PLAYER_STOPPED;
        } else if (err != NAVI_HTTP_OK) {
            p->state = PLAYER_ERROR;
            strncpy(p->status_text, navi_http_strerror(err), sizeof(p->status_text) - 1);
        } else if (status >= 400) {
            p->state = PLAYER_ERROR;
            _snprintf(p->status_text, sizeof(p->status_text) - 1, "Errore HTTP %d dallo stream", status);
        } else if (!p->acm.in_error) {
            p->state = PLAYER_STOPPED;
            strcpy(p->status_text, "Stopped");
        }
        LeaveCriticalSection(&p->state_lock);

        acm_close_all(&p->acm);
    }
    return 0;
}

NaviAudioPlayer *navi_audio_create(HWND notify_hwnd, int backend_pref, int buffer_kb) {
    NaviAudioPlayer *p = (NaviAudioPlayer *)calloc(1, sizeof(NaviAudioPlayer));
    if (!p) return NULL;
    p->notify_hwnd = notify_hwnd;
    p->buffer_kb   = buffer_kb >= 64 ? buffer_kb : 256;
    p->volume      = 80;
    InitializeCriticalSection(&p->state_lock);

    if (backend_pref != AUDIO_BACKEND_WAVEOUT) {
        p->using_bass = load_bass(&p->bass, notify_hwnd, p->buffer_kb);
    }
    strcpy(p->status_text, p->using_bass ? "Pronto (BASS)" : "Pronto (ACM/waveOut)");
    return p;
}

void navi_audio_stop(NaviAudioPlayer *p) {
    if (!p) return;
    p->cancel_flag = 1;
    if (p->acm.hwo) waveOutReset(p->acm.hwo);
    if (p->worker) {
        WaitForSingleObject(p->worker, 2500);
        CloseHandle(p->worker);
        p->worker = NULL;
    }
    EnterCriticalSection(&p->state_lock);
    if (p->using_bass && p->bass.stream) {
        p->bass.stop(p->bass.stream);
        if (p->bass.stream_free) p->bass.stream_free(p->bass.stream);
        p->bass.stream = 0;
    }
    p->state = PLAYER_STOPPED;
    p->position_sec = 0;
    p->buffer_pct = 0;
    strcpy(p->status_text, "Stopped");
    LeaveCriticalSection(&p->state_lock);
}

void navi_audio_destroy(NaviAudioPlayer *p) {
    if (!p) return;
    navi_audio_stop(p);
    if (p->using_bass && p->bass.mod) {
        p->bass.free_lib();
        FreeLibrary(p->bass.mod);
    }
    acm_close_all(&p->acm);
    DeleteCriticalSection(&p->state_lock);
    free(p);
}

int navi_audio_play_url(NaviAudioPlayer *p, const char *url, int duration_sec) {
    DWORD tid = 0;
    if (!p || !url || !url[0]) return -1;
    navi_audio_stop(p);

    EnterCriticalSection(&p->state_lock);
    strncpy(p->current_url, url, sizeof(p->current_url) - 1);
    p->current_url[sizeof(p->current_url) - 1] = '\0';
    p->duration_sec = duration_sec;
    p->position_sec = 0;
    p->cancel_flag  = 0;
    p->state        = PLAYER_BUFFERING;
    strcpy(p->status_text, "Connessione allo stream...");
    LeaveCriticalSection(&p->state_lock);

    p->worker = CreateThread(NULL, 96 * 1024, stream_worker, p, 0, &tid);
    return p->worker ? 0 : -1;
}

void navi_audio_pause_toggle(NaviAudioPlayer *p) {
    if (!p) return;
    EnterCriticalSection(&p->state_lock);
    if (p->using_bass && p->bass.stream) {
        if (p->state == PLAYER_PLAYING) {
            if (p->bass.pause) p->bass.pause(p->bass.stream);
            p->state = PLAYER_PAUSED;
            strcpy(p->status_text, "Paused");
        } else if (p->state == PLAYER_PAUSED) {
            p->bass.play(p->bass.stream, FALSE);
            p->state = PLAYER_PLAYING;
            if (p->stream_kbps > 0) {
                _snprintf(p->status_text, sizeof(p->status_text) - 1,
                          "Playing: %d K bits/second", p->stream_kbps);
            } else {
                strcpy(p->status_text, "Playing: Original raw stream (BASS)");
            }
            p->status_text[sizeof(p->status_text) - 1] = '\0';
        }
    } else if (p->acm.hwo) {
        if (p->state == PLAYER_PLAYING) {
            waveOutPause(p->acm.hwo);
            p->state = PLAYER_PAUSED;
            strcpy(p->status_text, "Paused");
        } else if (p->state == PLAYER_PAUSED) {
            waveOutRestart(p->acm.hwo);
            p->state = PLAYER_PLAYING;
            _snprintf(p->status_text, sizeof(p->status_text) - 1,
                      "Playing: %d K bits/second", p->acm.stream_kbps);
        }
    }
    LeaveCriticalSection(&p->state_lock);
}

void navi_audio_seek_sec(NaviAudioPlayer *p, int sec) {
    if (!p || !p->using_bass || !p->bass.stream || !p->bass.sec2bytes || !p->bass.set_pos) return;
    if (sec < 0) sec = 0;
    EnterCriticalSection(&p->state_lock);
    {
        unsigned __int64 bpos = p->bass.sec2bytes(p->bass.stream, (double)sec);
        p->bass.set_pos(p->bass.stream, bpos, 0);
        p->position_sec = sec;
    }
    LeaveCriticalSection(&p->state_lock);
}

void navi_audio_set_volume(NaviAudioPlayer *p, int vol_0_100) {
    if (!p) return;
    if (vol_0_100 < 0) vol_0_100 = 0;
    if (vol_0_100 > 100) vol_0_100 = 100;
    EnterCriticalSection(&p->state_lock);
    p->volume = vol_0_100;
    if (p->using_bass && p->bass.stream && p->bass.set_attr) {
        p->bass.set_attr(p->bass.stream, BASS_ATTRIB_VOL, p->muted ? 0.0f : (vol_0_100 / 100.0f));
    }
    LeaveCriticalSection(&p->state_lock);
    if (!p->using_bass) {
        WORD v = (WORD)((p->muted ? 0 : vol_0_100) * 65535 / 100);
        waveOutSetVolume(0, MAKELONG(v, v));
    }
}

void navi_audio_set_mute(NaviAudioPlayer *p, int muted) {
    if (!p) return;
    p->muted = muted ? 1 : 0;
    navi_audio_set_volume(p, p->volume);
}

void navi_audio_set_buffer_kb(NaviAudioPlayer *p, int buffer_kb) {
    if (!p) return;
    if (buffer_kb < 64) buffer_kb = 64;
    if (buffer_kb > 1024) buffer_kb = 1024;
    p->buffer_kb = buffer_kb;
    if (p->using_bass && p->bass.set_cfg) {
        p->bass.set_cfg(BASS_CONFIG_NET_BUFFER, (DWORD)(buffer_kb * 20));
    }
}

void navi_audio_get_info(NaviAudioPlayer *p, NaviPlayerInfo *out) {
    if (!p || !out) return;
    EnterCriticalSection(&p->state_lock);
    if (p->using_bass && p->bass.stream && p->bass.get_pos && p->bass.bytes2sec) {
        DWORD act = p->bass.is_active ? p->bass.is_active(p->bass.stream) : BASS_ACTIVE_PLAYING;
        unsigned __int64 bpos = p->bass.get_pos(p->bass.stream, 0);
        p->position_sec = (int)p->bass.bytes2sec(p->bass.stream, bpos);
        if (act == BASS_ACTIVE_STALLED) {
            p->state = PLAYER_BUFFERING;
            strcpy(p->status_text, "Re-buffering stream...");
        } else if (act == 0 && p->state == PLAYER_PLAYING) {
            p->state = PLAYER_STOPPED;
        }
    } else if (!p->using_bass && p->acm.hwo && p->acm.bytes_per_sec > 0) {
        MMTIME mmt;
        memset(&mmt, 0, sizeof(mmt));
        mmt.wType = TIME_BYTES;
        if (waveOutGetPosition(p->acm.hwo, &mmt, sizeof(mmt)) == MMSYSERR_NOERROR) {
            p->position_sec = (int)(mmt.u.cb / p->acm.bytes_per_sec);
        }
    }
    out->state        = p->state;
    out->position_sec = p->position_sec;
    out->duration_sec = p->duration_sec;
    out->buffer_pct   = p->buffer_pct;
    out->volume       = p->volume;
    out->muted        = p->muted;
    out->using_bass   = p->using_bass;
    strncpy(out->status_text, p->status_text, sizeof(out->status_text) - 1);
    out->status_text[sizeof(out->status_text) - 1] = '\0';
    LeaveCriticalSection(&p->state_lock);
}
