// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// DSurface of game.exe 1.006 (vtable 0x007A0BE4): an XSurface on a
// DirectDraw surface, and the display globals that come with it (the
// DirectDraw object, the primary's pixel format). The functions creating
// the DirectDraw object and setting the mode live in Startup/video code
// (Video.cpp).

#ifndef WWLIB_DSURFACE_H
#define WWLIB_DSURFACE_H

#include "Surface.h"

#include <windows.h>
#include <ddraw.h>

class DSurface : public XSurface
{
public:
    // game.exe 0x004AA4A0: an off-screen surface; `system` asks for system
    // memory (DDSCAPS_SYSTEMMEMORY).
    DSurface(int width, int height, bool system);
    // game.exe 0x004AAB60: wraps an existing DirectDraw surface.
    DSurface(IDirectDrawSurface *surface);
    virtual ~DSurface(void);  // 0x004B14F0

    // game.exe 0x004AA660: the primary surface (with a back buffer when
    // `backbuffer` is set), also determines the pixel format globals.
    static DSurface *Create_Primary(DSurface **backbuffer = 0);

    virtual bool Copy_From(Surface &source, bool trans = false, bool blit = false);                 // 0x004B14C0
    virtual bool Copy_From(Rect const &toarea, Surface &source, Rect const &fromarea,
                           bool trans = false, bool blit = false);                                  // 0x004AAF80
    virtual bool Copy_From(Rect const &toarea, Rect const &torect, Surface &source,
                           Rect const &fromarea, Rect const &fromrect, bool trans = false,
                           bool blit = false);                                                      // 0x004AAFD0
    virtual bool Fill_Rect(Rect const &area, Rect const &fillrect, unsigned color);                 // 0x004AB520
    virtual bool Fill_Rect(Rect const &fillrect, unsigned color);                                   // 0x004AB4F0
    virtual void *Lock(int x = 0, int y = 0);                                                       // 0x004AAC80
    virtual bool Unlock(void);                                                                      // 0x004AAE40
    virtual bool Can_Lock(int x = 0, int y = 0) const;                                              // 0x004AADC0
    virtual int Get_Bytes_Per_Pixel(void) const { return BytesPerPixel; }                          // 0x004AAC60
    virtual int Get_Pitch(void) const { return (int)Description->lPitch; }                         // 0x004AAC70
    virtual bool Is_Direct_Draw(void) const { return true; }                                       // 0x004B14E0

    IDirectDrawSurface *Get_DD_Surface(void) const { return VideoSurfacePtr; }
    bool Is_Video_Memory(void) const { return InVideoRam; }

private:
    void Restore_Check(void);

    void *BufferPtr;                   // +0x14 the locked address
    bool IsPrimary;                    // +0x18
    bool InVideoRam;                   // +0x19
    IDirectDrawSurface *VideoSurfacePtr;  // +0x1C
    DDSURFACEDESC *Description;        // +0x20
};

// The DirectDraw object (0x008523CC) and the primary's IDirectDrawSurface
// (0x008523D8), the clipper of the primary (0x00852FB4).
extern IDirectDraw *DirectDrawObject;
extern IDirectDrawSurface *PaletteSurface;
extern IDirectDrawClipper *PrimaryClipper;

// Pixel format of the primary (DSurface::Create_Primary): shift of each
// colour's lowest bit and 8 - its width (0x00852FB8/0x00852FBC red,
// 0x00852FC8/0x00852FCC green, 0x00852FC0/0x00852FC4 blue).
extern int DSurface_RedLeft;
extern int DSurface_RedRight;
extern int DSurface_GreenLeft;
extern int DSurface_GreenRight;
extern int DSurface_BlueLeft;
extern int DSurface_BlueRight;
// Masks for halving/quartering colours (0x00852FD0, 0x00852FD2, 0x00852FD4)
// and the recognised format (0x007D6290: 0 = 555, 1 = 565, 2 = 556, -1 other).
extern unsigned short DSurface_ColorMask7F;
extern unsigned short DSurface_ColorMask3F;
extern unsigned short DSurface_ColorMask1F;
extern int DSurface_PixelFormat;

// The DirectDraw capability flags (0x00852FD6 stretch blits, 0x00852FD7
// "use video memory everywhere", 0x007D6294 hardware fills, 0x007D6295
// overlapped blits).
extern bool AllowStretchBlits;
extern bool UseVideoMemory;
extern bool AllowHardwareBlitFills;
extern bool OverlappedVideoBlits;

#endif
