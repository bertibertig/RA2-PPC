// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// DSurface of game.exe 1.006 (Dsurface.h), reconstructed from the exe.
// The lost-surface handling (IsLost/Restore) is kept although the Mac's
// DirectDraw never loses a surface.

#include "Dsurface.h"

#include "ra2_platform.h"

#include <string.h>
#include "Dirtyrec.h"  // port (Phase 8 spike): render_dirty

IDirectDraw *DirectDrawObject = 0;       // 0x008523CC
IDirectDrawSurface *PaletteSurface = 0;  // 0x008523D8
IDirectDrawClipper *PrimaryClipper = 0;  // 0x00852FB4

int DSurface_RedLeft = 0;     // 0x00852FB8
int DSurface_RedRight = 0;    // 0x00852FBC
int DSurface_BlueLeft = 0;    // 0x00852FC0
int DSurface_BlueRight = 0;   // 0x00852FC4
int DSurface_GreenLeft = 0;   // 0x00852FC8
int DSurface_GreenRight = 0;  // 0x00852FCC
unsigned short DSurface_ColorMask7F = 0;  // 0x00852FD0
unsigned short DSurface_ColorMask3F = 0;  // 0x00852FD2
unsigned short DSurface_ColorMask1F = 0;  // 0x00852FD4
int DSurface_PixelFormat = -1;            // 0x007D6290

bool AllowStretchBlits = false;      // 0x00852FD6
bool UseVideoMemory = false;         // 0x00852FD7
bool AllowHardwareBlitFills = true;  // 0x007D6294
bool OverlappedVideoBlits = true;    // 0x007D6295

// Windowed mode (0x00851CB0, the -WINDOWED/debug switch) and "the game
// window is active" (0x00A40D28, set by the window procedure). Defined in
// the start-up code.
extern bool Windowed;
extern bool GameInFocus;

namespace {

void Clear_Description(DDSURFACEDESC *desc)
{
    memset(desc, 0, sizeof(*desc));
    desc->dwSize = sizeof(*desc);
}

// The DirectDraw call that fails with a message box (0x00495770).
void Process_DD_Result(HRESULT result)
{
    if (result != DD_OK)
        RA2Log("DDRAW.DLL Error code = %08X", (unsigned)result);
}

// Shift of the lowest set bit and 8 - the number of set bits of a colour
// mask, as Create_Primary computes them (both loops capped like the exe).
void Mask_Shifts(unsigned mask, int &left, int &right)
{
    left = 0;
    while (left < 16 && (mask & 1) == 0) {
        mask >>= 1;
        left++;
    }
    right = 0;
    while (right < 8 && (mask & 0x80) == 0) {
        mask <<= 1;
        right++;
    }
}

} // namespace

// game.exe 0x004AA4A0
DSurface::DSurface(int width, int height, bool system) :
    XSurface(width, height),
    BufferPtr(0),
    IsPrimary(false),
    InVideoRam(false),
    VideoSurfacePtr(0),
    Description(0)
{
    BytesPerPixel = 0;
    Description = new DDSURFACEDESC;
    Clear_Description(Description);
    Description->dwFlags = DDSD_CAPS | DDSD_HEIGHT | DDSD_WIDTH;
    Description->dwWidth = width;
    Description->dwHeight = height;
    if (system)
        Description->ddsCaps.dwCaps |= DDSCAPS_SYSTEMMEMORY;
    if (UseVideoMemory)
        Description->ddsCaps.dwCaps = DDSCAPS_VIDEOMEMORY | DDSCAPS_OFFSCREENPLAIN;
    DirectDrawObject->CreateSurface(Description, &VideoSurfacePtr, NULL);
    if (VideoSurfacePtr != 0) {
        Clear_Description(Description);
        VideoSurfacePtr->GetSurfaceDesc(Description);
        BytesPerPixel = (Description->ddpfPixelFormat.dwRGBBitCount + 7) >> 3;
        InVideoRam = ((Description->ddsCaps.dwCaps >> 14) & 1) != 0;
    }
}

// game.exe 0x004AAB60
DSurface::DSurface(IDirectDrawSurface *surface) :
    XSurface(0, 0),
    BufferPtr(0),
    IsPrimary(false),
    InVideoRam(false),
    VideoSurfacePtr(surface),
    Description(0)
{
    BytesPerPixel = 0;
    if (surface != 0) {
        Description = new DDSURFACEDESC;
        Clear_Description(Description);
        if (surface->GetSurfaceDesc(Description) == DD_OK) {
            BytesPerPixel = (Description->ddpfPixelFormat.dwRGBBitCount + 7) >> 3;
            InVideoRam = ((Description->ddsCaps.dwCaps >> 14) & 1) != 0;
            Width = Description->dwWidth;
            Height = Description->dwHeight;
        }
    }
}

// game.exe 0x004B14F0 (0x004AA5A0 without the delete)
DSurface::~DSurface(void)
{
    if (IsPrimary && VideoSurfacePtr != 0 && PrimaryClipper != 0) {
        VideoSurfacePtr->SetClipper(0);
        PrimaryClipper->Release();
        PrimaryClipper = 0;
    }
    delete Description;
    Description = 0;
    if (VideoSurfacePtr != 0)
        VideoSurfacePtr->Release();
    VideoSurfacePtr = 0;
}

// game.exe 0x00495FC0: the DirectDraw capability bits the game asks for
// (0x40 stretch blits, 0x10 colour fills, ...).
static unsigned char Get_Video_Hardware_Capabilities(void)
{
    if (DirectDrawObject == 0)
        return 0;
    DDCAPS caps;
    memset(&caps, 0, sizeof(caps));
    caps.dwSize = sizeof(caps);
    HRESULT result = DirectDrawObject->GetCaps(&caps, NULL);
    if (result != DD_OK) {
        Process_DD_Result(result);
        return 0;
    }
    unsigned char bits = (caps.dwCaps & 0x40) != 0;  // DDCAPS_BLT
    if (caps.dwCaps & 0x80)        // DDCAPS_BLTQUEUE
        bits |= 2;
    if (caps.dwCaps & 0x10000)     // DDCAPS_GDI
        bits |= 4;
    if (caps.dwCaps & 0x8000000)   // DDCAPS_NOHARDWARE
        bits |= 8;
    if (caps.dwCaps & 0x4000000)   // DDCAPS_BLTCOLORFILL
        bits |= 0x10;
    if (caps.dwCaps & 0x2000000)   // DDCAPS_BANKSWITCHED
        bits |= 0x20;
    if (caps.dwCaps & 0x200)       // DDCAPS_BLTSTRETCH
        bits |= 0x40;
    return bits;
}

// game.exe 0x004AA660
DSurface *DSurface::Create_Primary(DSurface **backbuffer)
{
    RA2Log("DSurface::Create_Primary");
    unsigned char caps = Get_Video_Hardware_Capabilities();
    AllowStretchBlits = (caps & 0x40) != 0;
    RA2Log("DSurface::AllowStretchBlits = %s", AllowStretchBlits ? "true" : "false");
    if ((caps & 0x10) == 0)
        AllowHardwareBlitFills = false;
    RA2Log("DSurface::AllowHWFill = %s", AllowHardwareBlitFills ? "true" : "false");

    DSurface *surface = new DSurface((IDirectDrawSurface *)0);
    surface->Description = new DDSURFACEDESC;
    Clear_Description(surface->Description);
    bool wantback = backbuffer != 0;
    surface->Description->dwFlags = DDSD_CAPS;
    surface->Description->ddsCaps.dwCaps = UseVideoMemory ? 0x2200 : DDSCAPS_PRIMARYSURFACE;
    if (wantback) {
        surface->Description->ddsCaps.dwCaps |= DDSCAPS_FLIP | DDSCAPS_COMPLEX;
        surface->Description->dwFlags |= DDSD_BACKBUFFERCOUNT;
        surface->Description->dwBackBufferCount = 1;
    }
    RA2Log("DSurface::Create_Primary - Creating surface");
    HRESULT result = DirectDrawObject->CreateSurface(surface->Description, &surface->VideoSurfacePtr, NULL);
    if (result != DD_OK) {
        Process_DD_Result(result);
        RA2Log("CreateSurface failed with error code %08X", (unsigned)result);
        delete surface;
        return 0;
    }
    RA2Log("CreateSurface OK");
    if (wantback) {
        DDSCAPS backcaps;
        backcaps.dwCaps = DDSCAPS_BACKBUFFER;
        IDirectDrawSurface2 *back = 0;
        if (surface->VideoSurfacePtr->GetAttachedSurface(&backcaps, &back) == DD_OK)
            *backbuffer = new DSurface(static_cast<IDirectDrawSurface *>(back));
    }

    Clear_Description(surface->Description);
    if (surface->VideoSurfacePtr->GetSurfaceDesc(surface->Description) != DD_OK)
        RA2Log("Failed to get description of primary surface");
    DDSURFACEDESC *desc = surface->Description;
    surface->BytesPerPixel = (desc->ddpfPixelFormat.dwRGBBitCount + 7) >> 3;
    surface->IsPrimary = true;
    surface->InVideoRam = ((desc->ddsCaps.dwCaps >> 14) & 1) != 0;
    surface->Width = desc->dwWidth;
    PaletteSurface = surface->VideoSurfacePtr;
    surface->Height = desc->dwHeight;

    if (DirectDrawObject->CreateClipper(0, &PrimaryClipper, NULL) == DD_OK) {
        if (PrimaryClipper->SetHWnd(0, GetActiveWindow()) == DD_OK)
            surface->VideoSurfacePtr->SetClipper(PrimaryClipper);
    }

    if (surface->Get_Bytes_Per_Pixel() == 2) {
        DDPIXELFORMAT const &format = desc->ddpfPixelFormat;
        Mask_Shifts(format.dwRBitMask, DSurface_RedLeft, DSurface_RedRight);
        Mask_Shifts(format.dwGBitMask, DSurface_GreenLeft, DSurface_GreenRight);
        Mask_Shifts(format.dwBBitMask, DSurface_BlueLeft, DSurface_BlueRight);
        DSurface_PixelFormat = -1;
        DSurface_ColorMask7F = (unsigned short)(((0x7F >> DSurface_BlueRight) << DSurface_BlueLeft)
                                                | ((0x7F >> DSurface_GreenRight) << DSurface_GreenLeft)
                                                | ((0x7F >> DSurface_RedRight) << DSurface_RedLeft));
        DSurface_ColorMask3F = (unsigned short)(((0x3F >> DSurface_BlueRight) << DSurface_BlueLeft)
                                                | ((0x3F >> DSurface_GreenRight) << DSurface_GreenLeft)
                                                | ((0x3F >> DSurface_RedRight) << DSurface_RedLeft));
        DSurface_ColorMask1F = (unsigned short)(((0x1F >> DSurface_BlueRight) << DSurface_BlueLeft)
                                                | ((0x1F >> DSurface_GreenRight) << DSurface_GreenLeft)
                                                | ((0x1F >> DSurface_RedRight) << DSurface_RedLeft));
        // Blue must be at bit 0; then 555, 565 or 556 are recognised.
        if (DSurface_BlueLeft == 0) {
            if (DSurface_BlueRight == 3) {
                if (DSurface_GreenLeft == 5 && DSurface_GreenRight == 3 && DSurface_RedLeft == 10
                    && DSurface_RedRight == 3)
                    DSurface_PixelFormat = 0;
                else if (DSurface_GreenLeft == 5 && DSurface_GreenRight == 2 && DSurface_RedLeft == 11
                         && DSurface_RedRight == 3)
                    DSurface_PixelFormat = 1;
            } else if (DSurface_BlueRight == 2 && DSurface_GreenLeft == 6 && DSurface_GreenRight == 3
                       && DSurface_RedLeft == 11 && DSurface_RedRight == 3) {
                DSurface_PixelFormat = 2;
            }
        }
    }
    RA2Log("DSurface::Create_Primary done");
    return surface;
}

// The lost-surface check at the top of most DSurface functions: restore
// the surface and re-lock it as often as it was locked.
void DSurface::Restore_Check(void)
{
    if (VideoSurfacePtr == 0 || VideoSurfacePtr->IsLost() != DDERR_SURFACELOST)
        return;
    if (VideoSurfacePtr->Restore() != DD_OK)
        return;
    if (VideoSurfacePtr->IsLost() != DD_OK)
        return;
    int level = LockLevel;
    if (level > 0) {
        LockLevel = 0;
        Lock();
        LockLevel++;
        Unlock();
        LockLevel = level;
    }
}

// game.exe 0x004B14C0
bool DSurface::Copy_From(Surface &source, bool trans, bool blit)
{
    return XSurface::Copy_From(source, trans, blit);
}

// game.exe 0x004AAF80
bool DSurface::Copy_From(Rect const &torect, Surface &source, Rect const &fromrect, bool trans, bool blit)
{
    return Copy_From(Get_Rect(), torect, source, source.Get_Rect(), fromrect, trans, blit);
}

// game.exe 0x004AAFD0: a DirectDraw blit when both are DirectDraw surfaces
// of the same depth and no colour key is wanted, else the software copy.
bool DSurface::Copy_From(Rect const &toarea, Rect const &torect, Surface &source, Rect const &fromarea,
                         Rect const &fromrect, bool trans, bool blit)
{
    if (!toarea.Is_Valid() || !fromarea.Is_Valid() || !torect.Is_Valid() || !fromrect.Is_Valid())
        return false;
    if (Dirty_Target == this) {
        // port (render_dirty): at most the destination inside its area
        Rect box = Intersect(Intersect(toarea, torect), Get_Rect());
        if (box.Is_Valid())
            Dirty_Note(this, box.X, box.Y, box.Width, box.Height);
    }

    bool software = false;
    if (!source.Is_Direct_Draw() || source.Is_Locked() || trans
        || source.Get_Bytes_Per_Pixel() != Get_Bytes_Per_Pixel())
        software = true;

    bool preferblit = (IsPrimary && Windowed) ? false : blit;
    if (!software && preferblit) {
        DSurface &dsource = (DSurface &)source;
        bool skip = InVideoRam && !(dsource.Is_Direct_Draw() && !dsource.InVideoRam);
        if (!skip && fromrect.Width == torect.Width && fromrect.Height == torect.Height)
            software = true;
    }

    if (!Windowed && !GameInFocus)
        return false;
    Restore_Check();

    if (software && IsPrimary && !trans && source.Is_Direct_Draw() && Get_Bytes_Per_Pixel() == 2
        && source.Get_Bytes_Per_Pixel() == 2 && !source.Is_Locked()) {
        // Port: the software copy into the primary, clipped as
        // XSurface::Copy_From and Bit_Blit clip it, through the platform's
        // compare-and-copy (only what changed is written and presented).
        Rect drect = torect;
        Rect srect = fromrect;
        if (!Blit_Clip(drect, toarea, srect, fromarea))
            return false;
        Rect dwindow = Get_Rect();
        Rect swindow = source.Get_Rect();
        if (drect.Width > 0 && drect.Height > 0 && srect.Width > 0 && srect.Height > 0
            && Blit_Clip(drect, dwindow, srect, swindow)) {
            int width = drect.Width < srect.Width ? drect.Width : srect.Width;
            int height = drect.Height < srect.Height ? drect.Height : srect.Height;
            RECT dest;
            dest.left = drect.X;
            dest.top = drect.Y;
            dest.right = drect.X + width;
            dest.bottom = drect.Y + height;
            if (RA2DDrawCopyChanged(VideoSurfacePtr, &dest, ((DSurface &)source).VideoSurfacePtr,
                                    srect.X, srect.Y))
                return true;
        }
    }
    if (software)
        return XSurface::Copy_From(toarea, torect, source, fromarea, fromrect, trans, true);

    Rect dwindow = Intersect(Get_Rect(), toarea);
    Rect swindow = Intersect(source.Get_Rect(), fromarea);
    Rect drect = torect;
    Rect srect = fromrect;
    if (!Blit_Clip(drect, dwindow, srect, swindow))
        return false;
    RECT dest;
    dest.left = dwindow.X + drect.X;
    dest.top = dwindow.Y + drect.Y;
    dest.right = dest.left + drect.Width;
    dest.bottom = dest.top + drect.Height;
    RECT from;
    from.left = swindow.X + srect.X;
    from.top = swindow.Y + srect.Y;
    from.right = from.left + srect.Width;
    from.bottom = from.top + srect.Height;
    HRESULT result = VideoSurfacePtr->Blt(&dest, ((DSurface &)source).VideoSurfacePtr, &from, DDBLT_WAIT, NULL);
    return result == DD_OK;
}

// game.exe 0x004AB520: a DirectDraw colour fill when allowed, else the
// software fill.
bool DSurface::Fill_Rect(Rect const &area, Rect const &fillrect, unsigned color)
{
    if (VideoSurfacePtr == 0 || !fillrect.Is_Valid())
        return false;
    if (AllowHardwareBlitFills && !Is_Locked() && VideoSurfacePtr->GetBltStatus(DDGBS_CANBLT) == DD_OK) {
        if (!Windowed && !GameInFocus)
            return false;
        Restore_Check();
        Rect window = Intersect(Get_Rect(), area);
        Rect moved = Make_Rect(area.X + fillrect.X, area.Y + fillrect.Y, fillrect.Width, fillrect.Height);
        Rect rect = Intersect(window, moved);
        if (!rect.Is_Valid())
            return false;
        Dirty_Note(this, rect.X, rect.Y, rect.Width, rect.Height);  // port
        RECT dest;
        dest.left = rect.X;
        dest.top = rect.Y;
        dest.right = rect.X + rect.Width;
        dest.bottom = rect.Y + rect.Height;
        DDBLTFX fx;
        memset(&fx, 0, sizeof(fx));
        fx.dwSize = sizeof(fx);
        fx.dwFillColor = color;
        return VideoSurfacePtr->Blt(&dest, NULL, NULL, DDBLT_WAIT | DDBLT_COLORFILL, &fx) == DD_OK;
    }
    return XSurface::Fill_Rect(area, fillrect, color);
}

// game.exe 0x004AB4F0
bool DSurface::Fill_Rect(Rect const &fillrect, unsigned color)
{
    return Fill_Rect(Get_Rect(), fillrect, color);
}

// game.exe 0x004AAC80
void *DSurface::Lock(int x, int y)
{
    if (!Windowed && !GameInFocus)
        return 0;
    Restore_Check();
    if (x < 0 || y < 0)
        return 0;
    if (LockLevel == 0) {
        DDSURFACEDESC desc;
        Clear_Description(&desc);
        if (VideoSurfacePtr->Lock(NULL, &desc, DDLOCK_WAIT, NULL) != DD_OK)
            return 0;
        *Description = desc;
        BytesPerPixel = (Description->ddpfPixelFormat.dwRGBBitCount + 7) >> 3;
        InVideoRam = ((Description->ddsCaps.dwCaps >> 14) & 1) != 0;
        BufferPtr = Description->lpSurface;
    }
    LockLevel++;
    return (char *)BufferPtr + Get_Pitch() * y + Get_Bytes_Per_Pixel() * x;
}

// game.exe 0x004AAE40
bool DSurface::Unlock(void)
{
    if (Windowed || GameInFocus)
        Restore_Check();
    if (LockLevel < 1)
        return false;
    if (--LockLevel == 0) {
        VideoSurfacePtr->Unlock(BufferPtr);
        BufferPtr = 0;
    }
    return true;
}

// game.exe 0x004AADC0: whether a lock would succeed now (no wait).
bool DSurface::Can_Lock(int x, int y) const
{
    (void)x;
    (void)y;
    if (LockLevel == 0) {
        DDSURFACEDESC desc;
        Clear_Description(&desc);
        if (VideoSurfacePtr->Lock(NULL, &desc, 0, NULL) != DD_OK)
            return false;
        VideoSurfacePtr->Unlock(desc.lpSurface);
    }
    return true;
}
