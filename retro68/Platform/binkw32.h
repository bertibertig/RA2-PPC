/* RA2 PPC, GNU General Public License version 3 (LICENSE). */
#ifndef RA2_BINKW32_H
#define RA2_BINKW32_H

/* RA2 PPC: BINKW32.DLL, the RAD Bink player game.exe imports (13 functions,
 * IAT 0x0079A584..0x0079A5B4, all __stdcall; docs/findings.md "Movies in
 * the front end"), on the port's Bink decoder (third_party/bink, from
 * FFmpeg, LGPL 2.1+). Only what the game uses: the BINK fields it reads,
 * 16-bit surfaces (RGB565 and RGB555), audio through the DirectSound
 * object handed to BinkSetSoundSystem, timing by the millisecond clock. */

#include "win32.h"

#ifdef __cplusplus
extern "C" {
#endif

/* The start of the SDK's BINK structure: the fields game.exe reads. */
typedef struct BINK {
    DWORD Width;        /* +0x00 */
    DWORD Height;       /* +0x04 */
    DWORD Frames;       /* +0x08 */
    DWORD FrameNum;     /* +0x0C current frame, 1-based */
    DWORD LastFrameNum; /* +0x10 */
    DWORD FrameRate;    /* +0x14 */
    DWORD FrameRateDiv; /* +0x18 */
} BINK, *HBINK;

/* BinkOpen flags */
#define BINKFILEHANDLE 0x00800000UL
/* BinkCopyToBuffer flags (surface types: SDK values) */
#define BINKSURFACE555 9
#define BINKSURFACE565 10
#define BINKSURFACEMASK 15
#define BINKCOPYALL 0x80000000UL
#define BINKGOTOQUICK 1

typedef void *(*BINKSNDSYSOPEN)(DWORD param);

HBINK BinkOpen(const char *name, DWORD flags);
void BinkClose(HBINK bink);
const char *BinkGetError(void);
int BinkSetSoundSystem(BINKSNDSYSOPEN open, DWORD param);
void *BinkOpenDirectSound(DWORD param);
void BinkSetVolume(HBINK bink, LONG volume);
LONG BinkDDSurfaceType(void *surface); /* IDirectDrawSurface* */
void BinkGoto(HBINK bink, DWORD frame, LONG flags);
int BinkPause(HBINK bink, int pause);
void BinkNextFrame(HBINK bink);
int BinkCopyToBuffer(HBINK bink, void *dest, LONG pitch, DWORD height, DWORD x, DWORD y, DWORD flags);
int BinkDoFrame(HBINK bink);
int BinkWait(HBINK bink);

#ifdef __cplusplus
}
#endif

#endif
