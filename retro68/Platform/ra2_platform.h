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

/* The switches GetCommandLineA returns after "game.exe" (win32_file.c). */
void RA2SetCommandLine(const char *arguments);
/* WinMain's lpCmdLine (GetCommandLineA without the program name). */
char *RA2WinMainArguments(void);

/* CloseHandle on a file mapping (win32_mapping.c); 0 if it is none. */
int RA2CloseMapping(void *handle);

/* Shell (sdl.c / host.c). */
int RA2PlatformInitialize(void);
void RA2PlatformShutdown(void);
/* Game picture coordinates to window coordinates (the autotest's mouse). */
void RA2ShellGameToWindow(int *x, int *y);

#ifdef __cplusplus
}
#endif

#endif
