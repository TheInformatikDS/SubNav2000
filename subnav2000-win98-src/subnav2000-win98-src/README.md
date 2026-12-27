# SubNav 2000 — Client Navidrome/Subsonic per Windows 98 SE/FE+ e Pentium III

Client nativo leggero in **C / Win32 API**, senza runtime pesanti (.NET, WinRT, VCRuntime recenti), compatibile da **Windows 98 (FE/SE)** fino a **Windows 10/11 x86**.

## 1. Architettura scelta e accortezze Win98+

- **API baseline `WINVER=0x0400`**: impedisce l'uso involontario di API esclusive XP/Vista (`getaddrinfo`, `UpdateLayeredWindow`, GDI+, `CryptProtectData` statico).
- **Networking (`http_win98.c`)**: basato su Winsock 2 (`gethostbyname` + `select` con timeout, fallback automatico a Winsock 1.1).
- **HTTPS / TLS 1.2–1.3**: Windows 98, Me e 2000 **non supportano TLS 1.2/1.3 moderni**. Per collegarsi a un Navidrome remoto protetto da HTTPS usare `stunnel` in locale (es. `127.0.0.1:4533 -> server:443`) oppure un reverse proxy HTTP sulla LAN fidata.
- **Autenticazione (`md5.c` + `subsonic.c`)**: RFC 1321 MD5 autonomo (`t = md5(password + salt)` + `u`, `s`, `v=1.16.1`, `c=SubNav2000`, `f=json`). Salt generato con mixer Win98 (`GetTickCount`, PID, cursore) o `RtlGenRandom` caricato dinamicamente su XP+.
- **Credenziali (`settings.c`)**: su Windows 2000/XP+ utilizza `CryptProtectData` (DPAPI) caricato via `GetProcAddress("crypt32.dll")`. Su Windows 98/Me mostra un avviso esplicito sull'assenza di DPAPI prima di salvare con offuscamento base nel file `subnav2000.ini`.
- **Cache copertine FAT32 (`cache_fat32.c`)**: nomi file 8.3 sicuri (`<8hex>.cov`), tetto 32–64 MB, TTL 14 giorni, eviction LRU e scrittura atomica tramite `DeleteFileA + MoveFileA` (evita `MOVEFILE_REPLACE_EXISTING` assente su Win98).
- **Audio (`audio_player.c`)**: caricamento dinamico opzionale di `bass.dll` legacy (2.3/2.4 x86) con fallback `waveOut` + ring buffer singolo da 64–1024 KB.
- **UI WMP 7 (`ui_wmp7.c`)**: GDI puro con `CreateCompatibleBitmap` + `BitBlt`, bordi smussati 9-slice, dirty rects sul display LCD e throttling timer a 200 ms.

## 2. Perche' il Pentium III e' molto piu' fluido dei K6-2/III

- **FPU pipelined**: la decodifica MP3 software (IMDCT e synthesis filterbank) beneficia enormemente della FPU pipelined x87 del PIII rispetto alla FPU non pipelined dei K6.
- **Cache L2 integrata / full-speed (Coppermine)**: latenza bassissima sui coefficienti e sul ring buffer audio.
- **Bus FSB 100/133 MHz**: migliore banda per streaming LAN + redraw GDI rispetto ai bus 66–100 MHz dei sistemi Super Socket 7.
- **Istruzioni**: build base compilata con `-march=i686 -mtune=pentium3 -mno-sse2 -mno-avx`; variante opzionale `-msse -mfpmath=sse` solo per PIII/Athlon XP. **Mai SSE2/AVX**.

### Profili di transcoding consigliati su Navidrome
- **PIII 450–550 MHz / 128 MB RAM**: `format=mp3&maxBitRate=128`, buffer `256 KB`.
- **PIII 600–866 MHz / 256 MB RAM**: `format=mp3&maxBitRate=160` (default), buffer `256 KB`.
- **PIII 800 MHz–1.4 GHz / 512 MB RAM**: `format=mp3&maxBitRate=192`, buffer `384 KB`.
- **CPU moderne (Core/P4+) in LAN stabile**: `format=raw` (lossless) o `320 kbps`, buffer `512–1024 KB`.

## 3. Compilazione

### MinGW32 / Cross-compile Linux -> Win98 (MSVCRT, NO UCRT)
```bash
make release-p3       # Build base sicura (-march=i686 -mtune=pentium3 -mno-sse2)
make release-p3-sse   # Variante opzionale SSE (-msse -mfpmath=sse -mno-sse2)
```
### Windows (Batch / Open Watcom)
```bat
build_win98.bat
```
Per MSVC 6.0 / Legacy usare runtime statico (`/MT`) e `/SUBSYSTEM:WINDOWS,4.00`.

## 4. Checklist di test pratici

1. Login valido su Navidrome HTTP LAN con `ping.view` e verifica errore leggibile su password errata (codice 40) e URL `https://`.
2. Riapertura dialogo Server/Login durante la riproduzione verificando che la coda non vada persa.
3. Streaming MP3 128/160/192 kbps su Pentium III reale/emulato (86Box) monitorando uso CPU e assenza di stutter.
4. Confronto opzionale con `format=raw` (FLAC/alto bitrate) su OS moderno.
5. Verifica memoria in riproduzione continua per 30 minuti (target 15–45 MB).
6. Fallback copertina mancante / timeout `getCoverArt` senza blocchi UI e verifica pruning cache FAT32 (< 64 MB).
7. Smoke test binario su Windows 98 SE (verifica import table priva di simboli XP/UCRT) e su Windows XP / 10 / 11 x86.
