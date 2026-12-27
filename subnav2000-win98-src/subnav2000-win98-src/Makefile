# Makefile — Build retro-compatibile Windows 98 FE/SE+ (x86 32-bit, Pentium III+)
# Compiler consigliato: MinGW32 / i686-w64-mingw32-gcc (MSVCRT, NO UCRT)

CC      ?= i686-w64-mingw32-gcc
WINDRES ?= i686-w64-mingw32-windres

TARGET  = subnav2000.exe
SRCS    = main.c md5.c json_mini.c http_win98.c subsonic.c cache_fat32.c settings.c audio_player.c ui_wmp7.c
OBJS    = $(SRCS:.c=.o) res.o

# Flag base PRUDENTI: i686 + tuning Pentium III, NESSUN SSE2/AVX
CFLAGS_BASE = -std=c99 -Os -pipe -Wall -Wextra \
              -march=i686 -mtune=pentium3 -mno-sse2 -mno-avx \
              -DWINVER=0x0400 -D_WIN32_WINNT=0x0400 -D_WIN32_IE=0x0400

# Variante opzionale SSE (solo Pentium III / Athlon XP; esclude K6 e Pentium II)
CFLAGS_SSE  = -std=c99 -Os -pipe -Wall -Wextra \
              -march=pentium3 -mtune=pentium3 -msse -mfpmath=sse -mno-sse2 -mno-avx \
              -DWINVER=0x0400 -D_WIN32_WINNT=0x0400 -D_WIN32_IE=0x0400

# Subsystem 4.00 obbligatorio per Windows 98 FE/SE e NT 4.0!
LDFLAGS = -mwindows -static-libgcc -Wl,--subsystem,windows:4.00 -s
LIBS    = -lws2_32 -lwinmm -lmsacm32 -lcomctl32 -lgdi32 -luser32 -lkernel32 -ladvapi32 -lm

.PHONY: all release-p3 release-p3-sse release-i586 clean

all: release-p3

release-p3: CFLAGS = $(CFLAGS_BASE)
release-p3: $(TARGET)

release-p3-sse: CFLAGS = $(CFLAGS_SSE)
release-p3-sse: $(TARGET)

release-i586: CFLAGS = -std=c99 -Os -march=i586 -mno-sse -mno-sse2 -DWINVER=0x0400 -D_WIN32_WINNT=0x0400
release-i586: $(TARGET)

$(TARGET): $(OBJS)
	$(CC) $(OBJS) -o $@ $(LDFLAGS) $(LIBS)

%.o: %.c
	$(CC) $(CFLAGS) -c $< -o $@

res.o: app.rc resource.h subnav2000.ico
	$(WINDRES) app.rc -o res.o

clean:
	rm -f $(OBJS) $(TARGET)
