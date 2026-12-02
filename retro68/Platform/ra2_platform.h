/* RA2 PPC, GNU General Public License version 3 (LICENSE). */
#ifndef RA2_PLATFORM_H
#define RA2_PLATFORM_H

/* RA2 PPC: port helpers shared by the platform layer and the
 * reconstructed game code: the debug log, little-endian field access for
 * on-disk formats, the MSVC runtime functions whose exact behaviour the
 * game depends on, and the shell entry points (sdl.c on the Mac, host.c
 * on the Linux host build). */

#include <stdio.h>
#include <stddef.h>

#include "win32.h"

#ifdef __cplusplus
extern "C" {
#endif

/* RA2PPC-Debug.log next to the application (stderr on the host). Only
   written in RA2_DEBUG_BUILD builds, except RA2LogAlways. */
void RA2Log(const char *format, ...);
void RA2LogAlways(const char *format, ...);
/* perf (Phase 5): the Mac log is buffered; the shell's idle wait (Sleep)
   calls this to write pending lines (sdl.c). */
void RA2LogIdle(void);
/* One log line with the free memory and, on the Mac, the allocator pool's
   use (mac_alloc.cpp; the host: glibc's mallinfo2). */
void RA2LogMemory(const char *where);

/* Little-endian fields of the game's data files and save games. */
static inline unsigned short RA2ReadLE16(const void *source)
{
    const unsigned char *bytes = (const unsigned char *)source;

    return (unsigned short)(bytes[0] | (bytes[1] << 8));
}

static inline unsigned int RA2ReadLE32(const void *source)
{
    const unsigned char *bytes = (const unsigned char *)source;

    return (unsigned int)bytes[0] | ((unsigned int)bytes[1] << 8) |
           ((unsigned int)bytes[2] << 16) | ((unsigned int)bytes[3] << 24);
}

static inline void RA2WriteLE16(void *destination, unsigned short value)
{
    unsigned char *bytes = (unsigned char *)destination;

    bytes[0] = (unsigned char)value;
    bytes[1] = (unsigned char)(value >> 8);
}

static inline void RA2WriteLE32(void *destination, unsigned int value)
{
    unsigned char *bytes = (unsigned char *)destination;

    bytes[0] = (unsigned char)value;
    bytes[1] = (unsigned char)(value >> 8);
    bytes[2] = (unsigned char)(value >> 16);
    bytes[3] = (unsigned char)(value >> 24);
}

/* MSVC 6 runtime rand() (LCG, RAND_MAX 0x7fff) and qsort() (not stable;
   equal keys must end up in the order Windows produced). */
int RA2Rand(void);
void RA2Srand(unsigned int seed);
void RA2Qsort(void *base, size_t count, size_t width,
               int (*compare)(const void *, const void *));

/* fopen with a Windows path, mapped like CreateFileA. */
FILE *RA2FOpen(const char *windowsPath, const char *mode);
/* Size of the file at a Windows path, -1 when it does not exist (the
   game's _access/_stat checks). */
long RA2FileSize(const char *windowsPath);

/* Audio teardown for the shell's shutdown (dsound.cpp): Sound Manager
   channels must not outlive the application. */
void RA2DSoundShutdown(void);
void RA2DSoundHeartbeat(void); /* debug builds: a log line every 2 s */

/* Port test settings (RA2_SEED, RA2_AI_COUNTRY, RA2_START_CHECK, ...):
   a value set by the autotest command "env NAME VALUE" (host and Mac),
   else the process environment (host; Retro68 has none). NULL when unset
   (win32_misc.c). */
const char *RA2GetEnv(const char *name);
void RA2SetEnv(const char *name, const char *value);

/* The switches GetCommandLineA returns after "game.exe" (win32_file.c). */
void RA2SetCommandLine(const char *arguments);
/* WinMain's lpCmdLine (GetCommandLineA without the program name). */
char *RA2WinMainArguments(void);

/* CloseHandle on a file mapping (win32_mapping.c); 0 if it is none. */
int RA2CloseMapping(void *handle);

/* The Windows pointer in software (cursor.c): whether it is shown, whether
   its shape or visibility changed since the last call, and drawing it with
   its hot spot at x, y into a 16-bit picture (the covered pixels are kept
   until RA2CursorUndraw; `area` gets the square drawn). */
int RA2CursorVisible(void);
int RA2CursorTakeChange(void);
int RA2CursorBounds(int x, int y, int width, int height, RECT *area);
int RA2CursorDraw(unsigned short *pixels, unsigned int pitch, int width, int height, int x, int y,
                  RECT *area);
void RA2CursorUndraw(unsigned short *pixels, unsigned int pitch);

/* Shell (sdl.c / host.c). */
int RA2PlatformInitialize(void);
void RA2PlatformShutdown(void);
/* Game picture coordinates to window coordinates (the autotest's mouse). */
void RA2ShellGameToWindow(int *x, int *y);
/* Port only: lets other Mac processes run during a long stretch without
   the message pump (start-up, the scenario load): a WaitNextEvent that
   takes no event, at most every load_yield_ticks (options.cfg, default
   12 ticks) after the last pump or yield. Cheap enough for the file layer
   and loader loops to call often; input stays queued for the game. A
   no-op on the host. */
void RA2LoadYield(void);
/* perf (Phase 5): starts reading `length` bytes at the file pointer of a
   file opened read-only (CreateFileA) in the background (Mac:
   PBReadAsync on a second access path); a later ReadFile of the same
   file at that offset takes them, waiting if the read still runs. The
   game reads exactly what it read before, the disk time moves out of the
   frame. 1 when started or already running; a no-op (0) on the host.
   Up to 4 read-aheads; the oldest untaken one is dropped for a new one. */
int RA2PrefetchFile(HANDLE handle, unsigned long length);
/* Port only (m5.1): a microsecond clock for the logic timing in the frame
   log (Microseconds on the Mac, CLOCK_MONOTONIC on the host; wraps). */
unsigned long RA2Microseconds(void);

#ifdef __cplusplus
}
#endif

#endif
