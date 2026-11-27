/* RA2 PPC, GNU General Public License version 3 (LICENSE). */
#ifndef RA2_DSOUND_H
#define RA2_DSOUND_H

/* RA2 PPC: DirectSound (DirectX 6), taken over from Siedler 4 PPC, as C++
 * COM interfaces in the SDK's vtable order (dsound.cpp). Each playing
 * secondary buffer gets a Sound Manager channel on the Mac (16 at most);
 * volume (hundredths of a dB, 0 to -10000) and pan map to the channel's
 * left/right volume. The primary buffer only keeps its format and volume.
 * The host build plays silently, by the clock. */

#include "win32.h"

/* The wave format (mmsystem.h on Windows). */
typedef struct {
    WORD wFormatTag;
    WORD nChannels;
    DWORD nSamplesPerSec;
    DWORD nAvgBytesPerSec;
    WORD nBlockAlign;
    WORD wBitsPerSample;
    WORD cbSize;
} WAVEFORMATEX, *LPWAVEFORMATEX;
#define WAVE_FORMAT_PCM 1
#define WAVE_FORMAT_IMA_ADPCM 0x11

#define DS_OK S_OK
#define DSERR_GENERIC E_FAIL
#define DSERR_INVALIDPARAM ((HRESULT)0x80070057L)
#define DSERR_OUTOFMEMORY ((HRESULT)0x8007000EL)
#define DSERR_UNSUPPORTED ((HRESULT)0x80004001L)
#define DSERR_BUFFERLOST ((HRESULT)0x88780096L)
#define DSERR_ALLOCATED ((HRESULT)0x8878000AL)
#define DSERR_INVALIDCALL ((HRESULT)0x88780032L)

#define DSSCL_NORMAL 1
#define DSSCL_PRIORITY 2
#define DSSCL_EXCLUSIVE 3

#define DSBCAPS_PRIMARYBUFFER 0x00000001
#define DSBCAPS_STATIC 0x00000002
#define DSBCAPS_LOCHARDWARE 0x00000004
#define DSBCAPS_LOCSOFTWARE 0x00000008
#define DSBCAPS_CTRLFREQUENCY 0x00000020
#define DSBCAPS_CTRLPAN 0x00000040
#define DSBCAPS_CTRLVOLUME 0x00000080
#define DSBCAPS_GETCURRENTPOSITION2 0x00010000

#define DSBPLAY_LOOPING 0x00000001
#define DSBSTATUS_PLAYING 0x00000001
#define DSBSTATUS_BUFFERLOST 0x00000002
#define DSBSTATUS_LOOPING 0x00000004
#define DSBLOCK_FROMWRITECURSOR 0x00000001
#define DSBLOCK_ENTIREBUFFER 0x00000002

#define DSBVOLUME_MIN (-10000)
#define DSBVOLUME_MAX 0
#define DSBPAN_LEFT (-10000)
#define DSBPAN_RIGHT 10000

typedef struct {
    DWORD dwSize;
    DWORD dwFlags;
    DWORD dwBufferBytes;
    DWORD dwReserved;
    WAVEFORMATEX *lpwfxFormat;
} DSBUFFERDESC, *LPDSBUFFERDESC;

typedef struct {
    DWORD dwSize;
    DWORD dwFlags;
    DWORD dwBufferBytes;
    DWORD dwUnlockTransferRate;
    DWORD dwPlayCpuOverhead;
} DSBCAPS, *LPDSBCAPS;

typedef struct {
    DWORD dwSize;
    DWORD dwFlags;
    DWORD rest[22];
} DSCAPS, *LPDSCAPS;

#ifdef __cplusplus

#include "ddraw.h" /* IUnknown */

struct IDirectSoundBuffer : public IUnknown {
    virtual HRESULT GetCaps(LPDSBCAPS caps) = 0;                                       /* 0x0C */
    virtual HRESULT GetCurrentPosition(LPDWORD play, LPDWORD write) = 0;               /* 0x10 */
    virtual HRESULT GetFormat(WAVEFORMATEX *format, DWORD size, LPDWORD written) = 0;  /* 0x14 */
    virtual HRESULT GetVolume(LPLONG volume) = 0;                                      /* 0x18 */
    virtual HRESULT GetPan(LPLONG pan) = 0;                                            /* 0x1C */
    virtual HRESULT GetFrequency(LPDWORD frequency) = 0;                               /* 0x20 */
    virtual HRESULT GetStatus(LPDWORD status) = 0;                                     /* 0x24 */
    virtual HRESULT Initialize(void *directSound, LPDSBUFFERDESC desc) = 0;           /* 0x28 */
    virtual HRESULT Lock(DWORD offset, DWORD bytes, LPVOID *audio1, LPDWORD bytes1, LPVOID *audio2,
                         LPDWORD bytes2, DWORD flags) = 0;                             /* 0x2C */
    virtual HRESULT Play(DWORD reserved1, DWORD reserved2, DWORD flags) = 0;          /* 0x30 */
    virtual HRESULT SetCurrentPosition(DWORD position) = 0;                            /* 0x34 */
    virtual HRESULT SetFormat(const WAVEFORMATEX *format) = 0;                         /* 0x38 */
    virtual HRESULT SetVolume(LONG volume) = 0;                                        /* 0x3C */
    virtual HRESULT SetPan(LONG pan) = 0;                                              /* 0x40 */
    virtual HRESULT SetFrequency(DWORD frequency) = 0;                                 /* 0x44 */
    virtual HRESULT Stop() = 0;                                                        /* 0x48 */
    virtual HRESULT Unlock(LPVOID audio1, DWORD bytes1, LPVOID audio2, DWORD bytes2) = 0; /* 0x4C */
    virtual HRESULT Restore() = 0;                                                     /* 0x50 */
};
typedef IDirectSoundBuffer *LPDIRECTSOUNDBUFFER;

struct IDirectSound : public IUnknown {
    virtual HRESULT CreateSoundBuffer(LPDSBUFFERDESC desc, IDirectSoundBuffer **buffer, IUnknown *outer) = 0; /* 0x0C */
    virtual HRESULT GetCaps(LPDSCAPS caps) = 0;                                        /* 0x10 */
    virtual HRESULT DuplicateSoundBuffer(IDirectSoundBuffer *original, IDirectSoundBuffer **duplicate) = 0; /* 0x14 */
    virtual HRESULT SetCooperativeLevel(HWND window, DWORD level) = 0;                 /* 0x18 */
    virtual HRESULT Compact() = 0;                                                     /* 0x1C */
    virtual HRESULT GetSpeakerConfig(LPDWORD config) = 0;                              /* 0x20 */
    virtual HRESULT SetSpeakerConfig(DWORD config) = 0;                                /* 0x24 */
    virtual HRESULT Initialize(GUID *guid) = 0;                                        /* 0x28 */
};
typedef IDirectSound *LPDIRECTSOUND;

extern "C" {
HRESULT WINAPI DirectSoundCreate(GUID *guid, IDirectSound **directSound, IUnknown *outer);
#endif

#ifdef __cplusplus
}
#endif

#endif
