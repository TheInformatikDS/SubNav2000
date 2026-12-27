<div align="center">

<img src="subnav2000.ico" alt="SubNav 2000 Logo" width="72" height="72" />

# SubNav 2000

**Client desktop leggero per Navidrome / Subsonic API in puro C99 + Win32 API**, con interfaccia fedele a **Windows Media Player 7 (2000)**, compatibile da **Windows 98 (FE/SE)** fino a **Windows 10/11 x86**.

![Platform](https://img.shields.io/badge/Platform-Win98%20FE%2FSE%20%E2%86%92%20Win11%20x86-0078D6?style=flat-square)
![CPU](https://img.shields.io/badge/CPU-Pentium%20III%20(i686%2C%20no%20SSE2)-2ea44f?style=flat-square)
![Language](https://img.shields.io/badge/Language-ANSI%20C99%20%2F%20Win32%20GDI-555555?style=flat-square)
![API](https://img.shields.io/badge/API-Subsonic%201.16.1%20%2F%20Navidrome-3b5cd4?style=flat-square)

</div>

---

## Caratteristiche principali

- **Zero runtime pesanti**: nessun .NET, nessun WinRT, nessun VCRuntime recente, nessuna GDI+ (`WINVER=0x0400`, Subsystem `4.00`).
- **Interfaccia Windows Media Player 7 in GDI puro** (`ui_wmp7.c`):
  - Scocca grigio-argento spazzolato con **vaschetta superiore destra stondata** e **badge inferiore sinistro stondato** (*SubNav 2000* con icona integrata).
  - Barra laterale verticale a 7 schede centrate verticalmente: **Now Playing**, **Media Library**, **Artisti**, **Album**, **Playlist**, **Coda Attiva**, **Server Login**.
  - Viewport nero incassato con visualizzatore **Ambience: Swirl**, **Analizzatore Spettro** e **Dettagli Stream**.
  - Orb Play/Pausa circolare, pillola Stop, seek bar trascinabile, volume a cuneo, barra verde fosforo e **Modalità Compatta (Mini-Player)**.
  - Doppio buffering offscreen (`CreateCompatibleBitmap` + `BitBlt`) senza allocazioni GDI superflue (`ExtTextOutA(ETO_OPAQUE)`).
- **Audio streaming pronto all'uso senza DLL esterne** (`audio_player.c`):
  - **Decoder MP3 integrato** tramite Windows ACM (`msacm32.dll` / `l3codeca.acm`) + `waveOutOpen`/`waveOutWrite` (`CALLBACK_EVENT`, 4 buffer rotanti).
  - Salta automaticamente eventuali tag ID3v2, supporta Pausa/Ripresa, Stop, Volume/Mute software e avanzamento tempo reale (`TIME_BYTES`).
  - Supporto **WAV PCM raw** nativo in modalità *Senza decodifica / Originale (raw)*.
  - Caricamento dinamico opzionale di **`bass.dll` legacy (2.3/2.4 x86)**: se presente accanto a `subnav2000.exe`, abilita decodifica nativa FLAC/OGG *raw* e seek completo.
- **Compatibilità piena Navidrome / Subsonic API** (`subsonic.c`):
  - Autenticazione con token MD5 autonomo RFC 1321 (`t = md5(password + salt)`, `u`, `s`, `v=1.16.1`, `c=SubNav2000`, `f=json`).
  - Endpoint implementati: `ping`, `getAlbumList2`, `getAlbum`, `getArtists`, `getArtist`, `getPlaylists`, `getPlaylist`, `search3`, `getRandomSongs` (fallback libreria completa), `stream`, `getCoverArt`, `scrobble`.
  - Menu a tendina nella finestra di Login per scegliere **bitrate transcoding** (`128 / 160 / 192 / 320 kbps` oppure **Senza decodifica / Originale (raw)**) e **dimensione buffer** (`64–1024 KB`).
- **Rete Winsock 2 retro-compatibile** (`http_win98.c`):
  - `gethostbyname` + `select` con timeout, fallback automatico a Winsock 1.1.
  - Supporto **`Transfer-Encoding: chunked`** e redirect HTTP (`301`/`302`/`307`/`308`) per reverse proxy LAN.
- **Icona nativa Windows 98–11** (`subnav2000.ico`):
  - Multi-size **BMP/DIB** (`48×48`, `32×32`, `16×16`, 32 bpp) — senza compressione PNG interna, così Windows 98/Me/2000/XP la visualizzano correttamente in Explorer, taskbar, Alt-Tab e barra del titolo.
- **Cache copertine FAT32-safe** (`cache_fat32.c`):
  - Nomi file 8.3 (`<8hex>.cov`), tetto configurabile 32–64 MB, TTL 14 giorni, eviction LRU e scrittura atomica con `DeleteFileA + MoveFileA`.

---

## Requisiti hardware e sistemi operativi

| Componente | Requisito minimo | Consigliato |
| --- | --- | --- |
| **OS** | Windows 98 FE / SE (32-bit) | Win98 SE, Me, 2000, XP, Vista/7/10/11 (x86) |
| **CPU** | Intel Pentium III (`i686`, FPU pipelined, MMX) | PIII 600+ MHz o successivo (**no SSE2/AVX**) |
| **RAM** | 128 MB (target app: 15–45 MB) | 256–512+ MB |
| **Rete** | Ethernet 10/100 Mbps / LAN HTTP | LAN cablata 100 Mbps |
| **Audio** | Scheda audio con driver Wave/ACM | Qualsiasi scheda audio Win98+ (`bass.dll` opzionale) |

### Profili transcoding consigliati lato server Navidrome

| Hardware | Qualità / Bitrate | Buffer streaming |
| --- | --- | --- |
| Pentium III 450–550 MHz / 128 MB | `MP3 128 kbps` | `256 KB` |
| Pentium III 600–866 MHz / 256 MB | `MP3 160 kbps` (default) | `256 KB` |
| Pentium III 800 MHz–1.4 GHz / 512 MB | `MP3 192 kbps` | `256–512 KB` |
| CPU moderna / LAN stabile | `MP3 320 kbps` o `Originale (raw)`* | `512–1024 KB` |

*\*Per FLAC/OGG raw senza transcoding lato server è consigliato affiancare `bass.dll` x86 a `subnav2000.exe`.*

---

## Sicurezza: HTTPS/TLS e credenziali su OS legacy

- **HTTPS / TLS 1.2–1.3**: Windows 98, Me e 2000 **non supportano nativamente TLS 1.2/1.3 moderni**. Per connettersi a un server Navidrome remoto esposto in HTTPS è necessario:
  - usare **[stunnel](https://www.stunnel.org/)** in locale (es. `127.0.0.1:4533 → server:443`), oppure
  - usare un **reverse proxy HTTP** sulla LAN locale fidata.
- **Salvataggio credenziali (`settings.c`)**:
  - Su **Windows 2000/XP+**, le credenziali vengono cifrate con **DPAPI** (`CryptProtectData` caricato dinamicamente da `crypt32.dll`).
  - Su **Windows 98/Me** DPAPI non esiste: la finestra di Login mostra un avviso esplicito e salva le credenziali in `subnav2000.ini` solo con offuscamento locale di base.

---

## Compilazione

### Windows con TDM-GCC (consigliato per test rapidi)

Funziona sia con **TDM-GCC 32-bit** (`C:\TDM-GCC-32`) sia con **TDM-GCC 64-bit multilib** (`C:\TDM-GCC-64`, flag `-m32`):

```bat
build_tdmgcc.bat         :: Build base sicura (-march=i686 -mtune=pentium3 -mno-sse2 -mno-avx)
build_tdmgcc.bat sse     :: Variante opzionale SSE (solo Pentium III / Athlon XP, no SSE2/AVX)
build_tdmgcc.bat clean   :: Rimuove cartella build e subnav2000.exe
```

> **Nota compatibilità Win98 reale**: per la massima compatibilità con la import table di Windows 98 FE/SE su hardware reale è consigliato **TDM-GCC 4.7–5.1** o **MinGW32/MSVCRT** (senza UCRT).

### Cross-compile Linux → Windows (`Makefile`)

```bash
make release-p3       # Build base sicura (-march=i686 -mtune=pentium3 -mno-sse2 -mno-avx)
make release-p3-sse   # Variante opzionale SSE (-msse -mfpmath=sse -mno-sse2 -mno-avx)
make release-i586     # Variante prudente i586 senza SSE
make clean
```

### Flag chiave di retro-compatibilità

```text
CFLAGS : -m32 -std=c99 -Os -pipe -march=i686 -mtune=pentium3 -mno-sse2 -mno-avx
         -DWINVER=0x0400 -D_WIN32_WINNT=0x0400 -D_WIN32_IE=0x0400
LDFLAGS: -m32 -mwindows -static -static-libgcc -Wl,--subsystem,windows:4.00 -s
LIBS   : -lws2_32 -lwinmm -lmsacm32 -lcomctl32 -lgdi32 -luser32 -lkernel32 -ladvapi32 -lm
```

---

## Struttura del progetto

```text
subnav2000-win98-src/
├── main.c              # Entry point WinMain, ciclo messaggi e caricamento libreria iniziale
├── config.h            # Baseline WINVER=0x0400, limiti memoria/cache e profili bitrate
├── resource.h          # ID risorse Win32 (menu, dialoghi, controlli, timer)
├── app.rc              # Risorse Win32: menu, dialogo Login con Bitrate/Buffer, icona app
├── subnav2000.ico      # Icona BMP/DIB multi-size 48/32/16 compatibile Win98–Win11
├── ui_wmp7.h / .c      # Interfaccia WMP 7 GDI pura, stondature, Ambience: Swirl, ListView, mini-player
├── audio_player.h / .c # Engine dual-backend: bass.dll dinamico + ACM MP3 / waveOut integrato
├── http_win98.h / .c   # Client HTTP Winsock 2 (timeout select, chunked, redirect)
├── subsonic.h / .c     # Client API Subsonic/Navidrome (auth token MD5, libreria, artisti, stream)
├── md5.h / .c          # RFC 1321 MD5 autonomo e generatore salt compatibile Win98/XP+
├── json_mini.h / .c    # Parser JSON tokenizzato a bassissimo consumo RAM
├── cache_fat32.h / .c  # Cache disco copertine 8.3 per FAT32 con LRU e TTL 14 giorni
├── settings.h / .c     # Configurazione portabile subnav2000.ini + rilevamento dinamico DPAPI
├── build_tdmgcc.bat    # Script build automatico TDM-GCC (32-bit / multilib)
├── build_win98.bat     # Script build MinGW32 / Open Watcom
└── Makefile            # Build cross-compile Linux → Win98
```

---

## Checklist di test consigliata

1. Connessione HTTP LAN a Navidrome (`ping.view`), errore leggibile con credenziali errate (Subsonic `40`) e blocco esplicito su `https://`.
2. Riapertura del dialogo **Server Login** durante la riproduzione senza perdere la coda attiva.
3. Cambio tra **Media Library**, **Artisti**, **Album**, **Playlist** e filtro rapido **All Audio**.
4. Riproduzione MP3 `128 / 160 / 192 kbps` con ACM/waveOut integrato su Pentium III reale o emulato (86Box / PCem) verificando CPU e fluidità.
5. Riproduzione *Originale (raw)* con `bass.dll` opzionale (FLAC/OGG) o WAV PCM.
6. Smoke test su Windows 98 SE e Windows 10/11 x86 verificando visualizzazione dell'icona, stondature e memoria stabile (15–45 MB).

---

## Licenza

Progetto distribuito per uso personale ed educativo. I riferimenti estetici a Windows Media Player 7 sono puramente stilistici; nessun asset proprietario Microsoft è incluso nel repository.
