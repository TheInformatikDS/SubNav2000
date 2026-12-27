@echo off
REM build_win98.bat — Compilazione rapida per Windows 98 FE/SE+ su host Windows
REM Richiede MinGW32 (gcc + windres) oppure Open Watcom C/C++ nel PATH.

setlocal
echo === SubNav 2000 — Build x86 Pentium III (NO SSE2/AVX) ===

where gcc >nul 2>nul
if %ERRORLEVEL%==0 (
    echo [MinGW] Compilazione risorse Win32...
    windres app.rc -o res.o
    if errorlevel 1 goto fail

    echo [MinGW] Compilazione sorgenti (-march=i686 -mtune=pentium3 -mno-sse2)...
    gcc -std=c99 -Os -pipe -march=i686 -mtune=pentium3 -mno-sse2 ^
        -DWINVER=0x0400 -D_WIN32_WINNT=0x0400 -D_WIN32_IE=0x0400 ^
        main.c md5.c json_mini.c http_win98.c subsonic.c cache_fat32.c ^
        settings.c audio_player.c ui_wmp7.c res.o ^
        -o subnav2000.exe ^
        -mwindows -static-libgcc -Wl,--subsystem,windows:4.00 -s ^
        -lws2_32 -lwinmm -lmsacm32 -lcomctl32 -lgdi32 -luser32 -lkernel32 -ladvapi32 -lm
    if errorlevel 1 goto fail

    echo OK: subnav2000.exe generato (Subsystem 4.00, compatibile Win98 SE/FE+).
    goto end
)

echo ERRORE: gcc non trovato nel PATH. Installa MinGW32 (MSVCRT, non UCRT)
echo oppure usa Open Watcom:
echo   wrc -bt=nt app.rc
echo   wcl386 -bt=nt -6r -os -zq -l=nt_win -fm main.c md5.c json_mini.c http_win98.c subsonic.c cache_fat32.c settings.c audio_player.c ui_wmp7.c ws2_32.lib winmm.lib comctl32.lib

:fail
echo Build fallita.
exit /b 1

:end
endlocal
