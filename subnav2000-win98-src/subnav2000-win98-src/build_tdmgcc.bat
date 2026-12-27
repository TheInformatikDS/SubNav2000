@echo off
REM ===========================================================================
REM  build_tdmgcc.bat — Compilazione SubNav 2000 con TDM-GCC (32-bit x86)
REM  Target: Windows 98 FE/SE, Me, 2000, XP, Vista/7/10/11 (x86)
REM  CPU minima: Intel Pentium III (NO SSE2 / NO AVX)
REM
REM  Uso:
REM    build_tdmgcc.bat         -> build base sicura (-march=i686 -mno-sse2)
REM    build_tdmgcc.bat sse     -> variante SSE per PIII / Athlon XP (-msse)
REM    build_tdmgcc.bat clean   -> rimuove cartella build ed eseguibile
REM ===========================================================================

setlocal EnableExtensions
title SubNav 2000 - Build TDM-GCC

if /I "%~1"=="clean" (
    if exist build rmdir /s /q build
    if exist subnav2000.exe del /q subnav2000.exe
    echo Pulizia completata.
    goto end
)

REM --- 1. Individuazione automatica TDM-GCC (32-bit o 64-bit multilib) ---
set "TDM_BIN="
if exist "C:\TDM-GCC-32\bin\gcc.exe" set "TDM_BIN=C:\TDM-GCC-32\bin"
if not defined TDM_BIN if exist "C:\TDM-GCC-64\bin\gcc.exe" set "TDM_BIN=C:\TDM-GCC-64\bin"

if defined TDM_BIN (
    set "PATH=%TDM_BIN%;%PATH%"
    echo [OK] TDM-GCC trovato in: %TDM_BIN%
) else (
    where gcc.exe >nul 2>nul
    if errorlevel 1 (
        echo [ERRORE] TDM-GCC non trovato!
        echo Installa TDM-GCC in C:\TDM-GCC-32 oppure C:\TDM-GCC-64,
        echo oppure aggiungilo alla variabile d'ambiente PATH.
        goto fail
    )
    echo [OK] Uso gcc.exe presente nel PATH.
)

where windres.exe >nul 2>nul
if errorlevel 1 (
    echo [ERRORE] windres.exe non trovato accanto a gcc.exe.
    goto fail
)

echo.
gcc --version | findstr /R /C:"gcc"
echo.

REM --- 2. Selezione flag CPU (base sicura vs variante SSE) ---
set "CPU_FLAGS=-march=i686 -mtune=pentium3 -mno-sse2 -mno-avx"
set "BUILD_MODE=Base i686 / Pentium III (NO SSE2/AVX)"
if /I "%~1"=="sse" (
    set "CPU_FLAGS=-march=pentium3 -mtune=pentium3 -msse -mfpmath=sse -mno-sse2 -mno-avx"
    set "BUILD_MODE=Variante SSE (solo PIII / Athlon XP, NO SSE2/AVX)"
)

echo Modalita' build: %BUILD_MODE%
echo.

REM --- 3. Flag retro-compatibilita' Windows 98 FE/SE (Subsystem 4.00) ---
set "CFLAGS=-m32 -std=c99 -Os -pipe -Wall -Wextra -Wno-cast-function-type %CPU_FLAGS% -DWINVER=0x0400 -D_WIN32_WINNT=0x0400 -D_WIN32_IE=0x0400"
set "LDFLAGS=-m32 -mwindows -static -static-libgcc -Wl,--subsystem,windows:4.00 -s"
set "LIBS=-lws2_32 -lwinmm -lmsacm32 -lcomctl32 -lgdi32 -luser32 -lkernel32 -ladvapi32 -lm"

if not exist build mkdir build

REM --- 4. Compilazione risorse Win32 (app.rc -> build\res.o) ---
echo [1/3] Compilazione risorse Win32 (app.rc)...
windres -F pe-i386 app.rc -o build\res.o
if errorlevel 1 goto fail

REM --- 5. Compilazione moduli sorgenti C ---
echo [2/3] Compilazione moduli C...
for %%F in (main md5 json_mini http_win98 subsonic cache_fat32 settings audio_player ui_wmp7) do (
    echo   - %%F.c
    gcc %CFLAGS% -c %%F.c -o build\%%F.o
    if errorlevel 1 goto fail
)

REM --- 6. Linking statico eseguibile Windows 98+ ---
echo [3/3] Linking subnav2000.exe (Subsystem 4.00)...
gcc build\main.o build\md5.o build\json_mini.o build\http_win98.o ^
    build\subsonic.o build\cache_fat32.o build\settings.o ^
    build\audio_player.o build\ui_wmp7.o build\res.o ^
    -o subnav2000.exe %LDFLAGS% %LIBS%
if errorlevel 1 goto fail

echo.
echo ===========================================================================
echo  BUILD COMPLETATA: subnav2000.exe
echo  Target: x86 32-bit, Subsystem 4.00 (Windows 98 FE/SE+)
echo  Nota: per massima compatibilita' Win98 SE/FE e' consigliato TDM-GCC 4.7-5.1
echo        (le release 9+/10+ possono importare simboli assenti su Win98).
echo ===========================================================================
goto end

:fail
echo.
echo [ERRORE] Compilazione fallita. Controlla i messaggi sopra.
echo.
pause
exit /b 1

:end
echo.
pause
endlocal
