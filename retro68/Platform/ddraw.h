/* RA2 PPC, GNU General Public License version 3 (LICENSE). */
#ifndef RA2_DDRAW_H
#define RA2_DDRAW_H

/* RA2 PPC: a software DirectDraw for the game (ddraw.cpp), taken over
 * from Siedler 4 PPC.
 *
 * game.exe imports only DirectDrawCreate and calls DirectDraw through COM
 * vtables (Westwood's DDRAW.CPP and DSurface; the exe also carries the
 * IIDs of IDirectDraw2 and IDirectDrawSurface2/3), so the interfaces are
 * C++ classes with every method in the vtable order of the DirectX 6 SDK;
 * the reconstructed code calls them as the original did (p->Blt(...)).
 * Which methods and IIDs game.exe really uses is checked as WWLib's
 * DSurface is reconstructed (docs/todo.md); Siedler 4's DirectDraw 7 face
 * is not taken over (game.exe has no IID_IDirectDraw7).
 *
 * Surfaces are blocks of memory, 16 bits per pixel: RGB565 (the format a
 * Windows display in "High Color" reported), or RGB555 when the shell
 * says the Mac screen is 555 (RA2DDrawSetRGB555), so the present step
 * only copies. The game reads the masks with GetPixelFormat and draws
 * either format (Westwood's code builds its colour tables from the
 * masks). The primary surface is shown by the shell: every change to it
 * is collected as a dirty rectangle and RA2DDrawPresent hands the pixels
 * to the present hook, which the message pump calls once per pass of the
 * game's main loop. */

#include "win32.h"

#define DD_OK S_OK
#define DD_FALSE S_FALSE
#define DDERR_GENERIC E_FAIL
#define DDERR_INVALIDPARAMS ((HRESULT)0x80070057L)
#define DDERR_OUTOFMEMORY ((HRESULT)0x8007000EL)
#define DDERR_UNSUPPORTED ((HRESULT)0x80004001L)
#define DDERR_INVALIDRECT ((HRESULT)0x88760096L)
#define DDERR_NOCLIPPERATTACHED ((HRESULT)0x887600CDL)
#define DDERR_NOPALETTEATTACHED ((HRESULT)0x88760167L)
#define DDERR_NOTFOUND ((HRESULT)0x887600FFL)
#define DDERR_NOTFLIPPABLE ((HRESULT)0x887600E6L)
#define DDERR_SURFACELOST ((HRESULT)0x887601C2L)
#define DDERR_WASSTILLDRAWING ((HRESULT)0x8876021CL)
#define DDERR_NOBLTHW ((HRESULT)0x8876023FL)

/* What an enumeration callback returns. */
#define DDENUMRET_CANCEL 0
#define DDENUMRET_OK 1

#define DDSD_CAPS 0x00000001UL
#define DDSD_HEIGHT 0x00000002UL
#define DDSD_WIDTH 0x00000004UL
#define DDSD_PITCH 0x00000008UL
#define DDSD_REFRESHRATE 0x00020000UL
#define DDSD_BACKBUFFERCOUNT 0x00000020UL
#define DDSD_CKSRCBLT 0x00010000UL
#define DDSD_PIXELFORMAT 0x00001000UL
#define DDSD_LPSURFACE 0x00000800UL

#define DDSCAPS_BACKBUFFER 0x00000004UL
#define DDSCAPS_COMPLEX 0x00000008UL
#define DDSCAPS_FLIP 0x00000010UL
#define DDSCAPS_OFFSCREENPLAIN 0x00000040UL
#define DDSCAPS_PRIMARYSURFACE 0x00000200UL
#define DDSCAPS_SYSTEMMEMORY 0x00000800UL
#define DDSCAPS_VIDEOMEMORY 0x00004000UL

#define DDPF_RGB 0x00000040UL

#define DDSCL_FULLSCREEN 0x00000001UL
#define DDSCL_NORMAL 0x00000008UL
#define DDSCL_EXCLUSIVE 0x00000010UL

#define DDLOCK_WAIT 0x00000001UL
#define DDFLIP_WAIT 0x00000001UL

#define DDBLT_COLORFILL 0x00000400UL
#define DDBLT_DDFX 0x00000800UL
#define DDBLT_KEYSRC 0x00008000UL
#define DDBLT_WAIT 0x01000000UL

#define DDBLTFAST_NOCOLORKEY 0x00000000UL
#define DDBLTFAST_SRCCOLORKEY 0x00000001UL
#define DDBLTFAST_DESTCOLORKEY 0x00000002UL
#define DDBLTFAST_WAIT 0x00000010UL

#define DDCKEY_SRCBLT 0x00000008UL
#define DDGBS_CANBLT 0x00000001UL
#define DDGBS_ISBLTDONE 0x00000002UL
#define DDPCAPS_8BIT 0x00000004UL
#define DDPCAPS_ALLOW256 0x00000040UL

typedef struct {
    DWORD dwColorSpaceLowValue;
    DWORD dwColorSpaceHighValue;
} DDCOLORKEY, *LPDDCOLORKEY;

typedef struct {
    DWORD dwCaps;
} DDSCAPS, *LPDDSCAPS;

typedef struct {
    DWORD dwSize;
    DWORD dwFlags;
    DWORD dwFourCC;
    DWORD dwRGBBitCount;
    DWORD dwRBitMask;
    DWORD dwGBitMask;
    DWORD dwBBitMask;
    DWORD dwRGBAlphaBitMask;
} DDPIXELFORMAT, *LPDDPIXELFORMAT;

/* 0x6C bytes, as the game clears and sizes it. */
typedef struct {
    DWORD dwSize;                  /* +0x00 */
    DWORD dwFlags;                 /* +0x04 */
    DWORD dwHeight;                /* +0x08 */
    DWORD dwWidth;                 /* +0x0C */
    LONG lPitch;                   /* +0x10 */
    DWORD dwBackBufferCount;       /* +0x14 */
    DWORD dwRefreshRate;           /* +0x18 */
    DWORD dwAlphaBitDepth;         /* +0x1C */
    DWORD dwReserved;              /* +0x20 */
    LPVOID lpSurface;              /* +0x24 */
    DDCOLORKEY ddckCKDestOverlay;  /* +0x28 */
    DDCOLORKEY ddckCKDestBlt;      /* +0x30 */
    DDCOLORKEY ddckCKSrcOverlay;   /* +0x38 */
    DDCOLORKEY ddckCKSrcBlt;       /* +0x40 */
    DDPIXELFORMAT ddpfPixelFormat; /* +0x48 */
    DDSCAPS ddsCaps;               /* +0x68 */
} DDSURFACEDESC, *LPDDSURFACEDESC;

/* 0x64 bytes. */
typedef struct {
    DWORD dwSize;
    DWORD dwDDFX;
    DWORD dwROP;
    DWORD dwDDRop;
    DWORD dwRotationAngle;
    DWORD dwZBufferOpCode;
    DWORD dwZBufferLow;
    DWORD dwZBufferHigh;
    DWORD dwZBufferBaseDest;
    DWORD dwZDestConstBitDepth;
    DWORD dwZDestConst;
    DWORD dwZSrcConstBitDepth;
    DWORD dwZSrcConst;
    DWORD dwAlphaEdgeBlendBitDepth;
    DWORD dwAlphaEdgeBlend;
    DWORD dwReserved;
    DWORD dwAlphaDestConstBitDepth;
    DWORD dwAlphaDestConst;
    DWORD dwAlphaSrcConstBitDepth;
    DWORD dwAlphaSrcConst;
    DWORD dwFillColor;             /* +0x50 */
    DDCOLORKEY ddckDestColorkey;
    DDCOLORKEY ddckSrcColorkey;
} DDBLTFX, *LPDDBLTFX;

typedef struct {
    BYTE peRed;
    BYTE peGreen;
    BYTE peBlue;
    BYTE peFlags;
} PALETTEENTRY, *LPPALETTEENTRY;

typedef struct {
    DWORD dwSize;
    DWORD dwCaps;
    DWORD rest[0x150 / 4 - 2];
} DDCAPS, *LPDDCAPS;

typedef struct {
    DWORD rdh[8];
    char Buffer[1];
} RGNDATA, *LPRGNDATA;

extern const IID IID_IDirectDraw;
extern const IID IID_IDirectDraw2;
extern const IID IID_IDirectDraw4;
extern const IID IID_IDirectDrawSurface;
extern const IID IID_IDirectDrawSurface2;

#ifdef __cplusplus

struct IDirectDrawSurface;
struct IDirectDrawSurface2;
struct IDirectDrawPalette;
struct IDirectDrawClipper;

struct IUnknown {
    virtual HRESULT QueryInterface(REFIID iid, void **object) = 0;
    virtual ULONG AddRef() = 0;
    virtual ULONG Release() = 0;
};

/* IDirectDraw / IDirectDraw2 (the game only calls the methods of the
   first, which share the vtable layout). */
struct IDirectDraw2 : public IUnknown {
    virtual HRESULT Compact() = 0;                                                   /* 0x0C */
    virtual HRESULT CreateClipper(DWORD flags, IDirectDrawClipper **clipper, IUnknown *outer) = 0; /* 0x10 */
    virtual HRESULT CreatePalette(DWORD flags, LPPALETTEENTRY entries, IDirectDrawPalette **palette,
                                  IUnknown *outer) = 0;                              /* 0x14 */
    virtual HRESULT CreateSurface(LPDDSURFACEDESC desc, IDirectDrawSurface **surface, IUnknown *outer) = 0; /* 0x18 */
    virtual HRESULT DuplicateSurface(IDirectDrawSurface *surface, IDirectDrawSurface **copy) = 0; /* 0x1C */
    virtual HRESULT EnumDisplayModes(DWORD flags, LPDDSURFACEDESC desc, LPVOID context, void *callback) = 0;
    virtual HRESULT EnumSurfaces(DWORD flags, LPDDSURFACEDESC desc, LPVOID context, void *callback) = 0;
    virtual HRESULT FlipToGDISurface() = 0;                                          /* 0x28 */
    virtual HRESULT GetCaps(LPDDCAPS driverCaps, LPDDCAPS emulatedCaps) = 0;         /* 0x2C */
    virtual HRESULT GetDisplayMode(LPDDSURFACEDESC desc) = 0;                        /* 0x30 */
    virtual HRESULT GetFourCCCodes(LPDWORD count, LPDWORD codes) = 0;
    virtual HRESULT GetGDISurface(IDirectDrawSurface **surface) = 0;
    virtual HRESULT GetMonitorFrequency(LPDWORD frequency) = 0;
    virtual HRESULT GetScanLine(LPDWORD line) = 0;
    virtual HRESULT GetVerticalBlankStatus(BOOL *inBlank) = 0;
    virtual HRESULT Initialize(GUID *guid) = 0;
    virtual HRESULT RestoreDisplayMode() = 0;                                        /* 0x4C */
    virtual HRESULT SetCooperativeLevel(HWND window, DWORD flags) = 0;               /* 0x50 */
    virtual HRESULT SetDisplayMode(DWORD width, DWORD height, DWORD bpp, DWORD refresh, DWORD flags) = 0; /* 0x54 */
    virtual HRESULT WaitForVerticalBlank(DWORD flags, HANDLE event) = 0;             /* 0x58 */
    virtual HRESULT GetAvailableVidMem(LPDDSCAPS caps, LPDWORD total, LPDWORD free) = 0; /* 0x5C */
};
typedef IDirectDraw2 IDirectDraw;
typedef IDirectDraw2 *LPDIRECTDRAW, *LPDIRECTDRAW2;

/* IDirectDrawSurface / IDirectDrawSurface2. */
struct IDirectDrawSurface2 : public IUnknown {
    virtual HRESULT AddAttachedSurface(IDirectDrawSurface2 *surface) = 0;           /* 0x0C */
    virtual HRESULT AddOverlayDirtyRect(LPRECT rect) = 0;                            /* 0x10 */
    virtual HRESULT Blt(LPRECT destRect, IDirectDrawSurface2 *source, LPRECT sourceRect, DWORD flags,
                        LPDDBLTFX fx) = 0;                                           /* 0x14 */
    virtual HRESULT BltBatch(void *batch, DWORD count, DWORD flags) = 0;             /* 0x18 */
    virtual HRESULT BltFast(DWORD x, DWORD y, IDirectDrawSurface2 *source, LPRECT sourceRect,
                            DWORD flags) = 0;                                        /* 0x1C */
    virtual HRESULT DeleteAttachedSurface(DWORD flags, IDirectDrawSurface2 *surface) = 0;
    virtual HRESULT EnumAttachedSurfaces(LPVOID context, void *callback) = 0;
    virtual HRESULT EnumOverlayZOrders(DWORD flags, LPVOID context, void *callback) = 0;
    virtual HRESULT Flip(IDirectDrawSurface2 *target, DWORD flags) = 0;              /* 0x2C */
    virtual HRESULT GetAttachedSurface(LPDDSCAPS caps, IDirectDrawSurface2 **surface) = 0; /* 0x30 */
    virtual HRESULT GetBltStatus(DWORD flags) = 0;                                   /* 0x34 */
    virtual HRESULT GetCaps(LPDDSCAPS caps) = 0;                                     /* 0x38 */
    virtual HRESULT GetClipper(IDirectDrawClipper **clipper) = 0;                    /* 0x3C */
    virtual HRESULT GetColorKey(DWORD flags, LPDDCOLORKEY key) = 0;                  /* 0x40 */
    virtual HRESULT GetDC(HDC *dc) = 0;                                              /* 0x44 */
    virtual HRESULT GetFlipStatus(DWORD flags) = 0;                                  /* 0x48 */
    virtual HRESULT GetOverlayPosition(LPLONG x, LPLONG y) = 0;                      /* 0x4C */
    virtual HRESULT GetPalette(IDirectDrawPalette **palette) = 0;                    /* 0x50 */
    virtual HRESULT GetPixelFormat(LPDDPIXELFORMAT format) = 0;                      /* 0x54 */
    virtual HRESULT GetSurfaceDesc(LPDDSURFACEDESC desc) = 0;                        /* 0x58 */
    virtual HRESULT Initialize(IDirectDraw2 *directDraw, LPDDSURFACEDESC desc) = 0;  /* 0x5C */
    virtual HRESULT IsLost() = 0;                                                    /* 0x60 */
    virtual HRESULT Lock(LPRECT rect, LPDDSURFACEDESC desc, DWORD flags, HANDLE event) = 0; /* 0x64 */
    virtual HRESULT ReleaseDC(HDC dc) = 0;                                           /* 0x68 */
    virtual HRESULT Restore() = 0;                                                   /* 0x6C */
    virtual HRESULT SetClipper(IDirectDrawClipper *clipper) = 0;                     /* 0x70 */
    virtual HRESULT SetColorKey(DWORD flags, LPDDCOLORKEY key) = 0;                  /* 0x74 */
    virtual HRESULT SetOverlayPosition(LONG x, LONG y) = 0;                          /* 0x78 */
    virtual HRESULT SetPalette(IDirectDrawPalette *palette) = 0;                     /* 0x7C */
    virtual HRESULT Unlock(LPVOID data) = 0;                                         /* 0x80 */
    virtual HRESULT UpdateOverlay(LPRECT sourceRect, IDirectDrawSurface2 *dest, LPRECT destRect, DWORD flags,
                                  void *fx) = 0;                                     /* 0x84 */
    virtual HRESULT UpdateOverlayDisplay(DWORD flags) = 0;                           /* 0x88 */
    virtual HRESULT UpdateOverlayZOrder(DWORD flags, IDirectDrawSurface2 *reference) = 0; /* 0x8C */
    virtual HRESULT GetDDInterface(LPVOID *directDraw) = 0;                          /* 0x90 */
    virtual HRESULT PageLock(DWORD flags) = 0;                                       /* 0x94 */
    virtual HRESULT PageUnlock(DWORD flags) = 0;                                     /* 0x98 */
};
struct IDirectDrawSurface : public IDirectDrawSurface2 {
};
typedef IDirectDrawSurface *LPDIRECTDRAWSURFACE;
typedef IDirectDrawSurface2 *LPDIRECTDRAWSURFACE2;

struct IDirectDrawPalette : public IUnknown {
    virtual HRESULT GetCaps(LPDWORD caps) = 0;
    virtual HRESULT GetEntries(DWORD flags, DWORD base, DWORD count, LPPALETTEENTRY entries) = 0;
    virtual HRESULT Initialize(IDirectDraw2 *directDraw, DWORD flags, LPPALETTEENTRY entries) = 0;
    virtual HRESULT SetEntries(DWORD flags, DWORD start, DWORD count, LPPALETTEENTRY entries) = 0;
};
typedef IDirectDrawPalette *LPDIRECTDRAWPALETTE;

struct IDirectDrawClipper : public IUnknown {
    virtual HRESULT GetClipList(LPRECT rect, LPRGNDATA list, LPDWORD size) = 0;      /* 0x0C */
    virtual HRESULT GetHWnd(HWND *window) = 0;                                       /* 0x10 */
    virtual HRESULT Initialize(IDirectDraw2 *directDraw, DWORD flags) = 0;          /* 0x14 */
    virtual HRESULT IsClipListChanged(BOOL *changed) = 0;                            /* 0x18 */
    virtual HRESULT SetClipList(LPRGNDATA list, DWORD flags) = 0;                    /* 0x1C */
    virtual HRESULT SetHWnd(DWORD flags, HWND window) = 0;                           /* 0x20 */
};
typedef IDirectDrawClipper *LPDIRECTDRAWCLIPPER;

extern "C" {
#endif

HRESULT WINAPI DirectDrawCreate(GUID *guid,
#ifdef __cplusplus
                                IDirectDraw **directDraw,
#else
                                void **directDraw,
#endif
                                void *outer);

/* Port side. The shell installs the present hook: pixels of the primary
   surface (RGB565 or RGB555, see RA2DDrawIsRGB555; pitch in bytes), its size, and the rectangles changed
   since the last present (count 0 with rects NULL: all of it). */
typedef void (*RA2DDPresentProc)(const unsigned short *pixels, unsigned int pitch, unsigned int width,
                                  unsigned int height, const RECT *rects, unsigned int count);
extern RA2DDPresentProc gpRA2DDPresent;
/* Display mode changes (SetDisplayMode, or the window size in windowed
   mode) reach the shell here. */
typedef void (*RA2DDModeProc)(unsigned int width, unsigned int height);
extern RA2DDModeProc gpRA2DDSetMode;
/* Memory for the primary surface from the shell: its window buffer when
   that has the game's size and pixel format, so presenting needs no copy
   (NULL: the primary gets memory of its own). */
typedef void *(*RA2DDPrimaryMemoryProc)(unsigned int width, unsigned int height, unsigned int *pitch);
extern RA2DDPrimaryMemoryProc gpRA2DDPrimaryMemory;
/* Presents the primary surface's dirty rectangles; called by the pump. */
void RA2DDrawPresent(void);
/* The next present shows the whole picture (the screen was covered). */
void RA2DDrawInvalidate(void);
/* The pixel format of all surfaces: set by the shell before the game
   starts (1 = RGB555, 0 = RGB565). */
void RA2DDrawSetRGB555(int rgb555);
int RA2DDrawIsRGB555(void);
/* A plain copy of the rectangle `dest` from (sx, sy) of `source` into
   the primary that writes and marks dirty only what changed; 0 when it
   cannot (not the primary, a flip chain, misaligned rows, outside a
   surface): the caller copies as usual then. */
#ifdef __cplusplus
int RA2DDrawCopyChanged(IDirectDrawSurface *dest, const RECT *rect, IDirectDrawSurface *source, LONG sx, LONG sy);
#endif
/* The primary surface's pixels (for screenshots); NULL before one exists. */
const unsigned short *RA2DDrawPrimary(unsigned int *width, unsigned int *height, unsigned int *pitch);

#ifdef __cplusplus
}
#endif

#endif
