// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// Westwood's DDRAW.CPP part of game.exe 1.006 (Video.h): creating the
// DirectDraw object and setting the display mode. The DirectDraw error
// message boxes ("DDRAW.DLL Error code = %08X") are logged instead.

#include "Video.h"

#include "Dsurface.h"
#include "ra2_platform.h"

#include <ddraw.h>
#include <stdlib.h>
#include <string.h>

int VideoWidth = 0;          // 0x008523E0
int VideoHeight = 0;         // 0x008523E4
int VideoBitsPerPixel = 0;   // 0x008523E8

extern bool Windowed;        // 0x00851CB0

static IDirectDrawPalette *PalettePtr = 0;   // 0x00851FC8
static PALETTEENTRY PaletteEntries[256];     // 0x00851FCC

static void DD_Error(HRESULT result)
{
    RA2LogAlways("DDRAW.DLL Error code = %08X", (unsigned)result);
}

// game.exe 0x00495970
void Prep_Direct_Draw(void)
{
    RA2Log("Prep direct draw.");
    if (DirectDrawObject != 0)
        return;
    HRESULT result = DirectDrawCreate(NULL, &DirectDrawObject, NULL);
    if (result != DD_OK) {
        DD_Error(result);
        RA2Log("DirectDrawCreate failed.");
        return;
    }
    extern HWND MainWindow;
    result = DirectDrawObject->SetCooperativeLevel(MainWindow, Windowed ? DDSCL_NORMAL
                                                                        : DDSCL_EXCLUSIVE | DDSCL_FULLSCREEN);
    if (result != DD_OK)
        DD_Error(result);
}

// game.exe 0x00495C90
bool Set_Video_Mode(HWND window, int width, int height, int bitsperpixel)
{
    RA2Log("Prep direct draw.");
    if (DirectDrawObject == 0) {
        HRESULT result = DirectDrawCreate(NULL, &DirectDrawObject, NULL);
        if (result == DD_OK) {
            result = DirectDrawObject->SetCooperativeLevel(window, Windowed ? DDSCL_NORMAL
                                                                            : DDSCL_EXCLUSIVE | DDSCL_FULLSCREEN);
            if (result != DD_OK)
                DD_Error(result);
        } else {
            DD_Error(result);
            RA2Log("DirectDrawCreate failed.");
        }
    }
    RA2Log("SetDisplayMode: %dx%dx%d", width, height, bitsperpixel);
    if (DirectDrawObject->SetDisplayMode(width, height, bitsperpixel, 0, 0) != DD_OK) {
        RA2Log("SetDisplayMode failed.");
        return false;
    }
    VideoHeight = height;
    VideoBitsPerPixel = bitsperpixel;
    VideoWidth = width;
    if (bitsperpixel == 8) {
        RA2Log("CreatePalette");
        HRESULT result = DirectDrawObject->CreatePalette(DDPCAPS_8BIT | DDPCAPS_ALLOW256, PaletteEntries,
                                                         &PalettePtr, NULL);
        if (result != DD_OK) {
            DD_Error(result);
            RA2Log("CreatePalette failed.");
            return false;
        }
    }
    Check_Overlapped_Blit_Capability();
    RA2Log("Display mode set");
    return true;
}

// game.exe 0x00495A60
void Reset_Video_Mode(void)
{
    if (DirectDrawObject == 0)
        return;
    HRESULT result = DirectDrawObject->RestoreDisplayMode();
    if (result != DD_OK)
        DD_Error(result);
    DirectDrawObject = 0;
}

// game.exe 0x004957E0: probes a 64x64 DSurface whether DirectDraw colour
// fills and overlapping blits work (fill, read back a pixel; blit the
// surface onto itself one line down). Not ported: the pixel reads need
// XSurface::Get_Pixel. The port's DirectDraw does both correctly, which
// is what the probe would find, so the flags keep their defaults.
void Check_Overlapped_Blit_Capability(void)
{
    RA2Log("unported: Check_Overlapped_Blit_Capability (0x004957E0); fills %s, overlapped blits %s",
           AllowHardwareBlitFills ? "on" : "off", OverlappedVideoBlits ? "on" : "off");
}

namespace {

// The descriptions EnumDisplayModes reports, copied (the exe keeps
// new'd copies in a DynamicVectorClass that grows by 10).
struct ModeCollection
{
    DDSURFACEDESC *Modes;
    int Count;
    int Size;
};

// game.exe 0x004961F0 (the EnumDisplayModes callback)
HRESULT CALLBACK Collect_Mode(LPDDSURFACEDESC desc, LPVOID context)
{
    ModeCollection *collection = (ModeCollection *)context;
    if (collection->Count >= collection->Size) {
        int size = collection->Size + 10;
        DDSURFACEDESC *modes = (DDSURFACEDESC *)realloc(collection->Modes, sizeof(DDSURFACEDESC) * (size_t)size);
        if (modes == 0)
            return DDENUMRET_OK;
        collection->Modes = modes;
        collection->Size = size;
    }
    collection->Modes[collection->Count++] = *desc;
    return DDENUMRET_OK;
}

// game.exe 0x00496260 (the qsort compare): by width, then height.
int Compare_Modes(void const *left, void const *right)
{
    int const *a = (int const *)left;
    int const *b = (int const *)right;
    if (b[0] > a[0])
        return -1;
    if (b[0] < a[0])
        return 1;
    if (a[1] < b[1])
        return -1;
    return b[1] < a[1] ? 1 : 0;
}

} // namespace

// game.exe 0x004962A0 (inferred name; __fastcall minwidth, minheight;
// stack maxwidth, maxheight, bits): the display modes from minwidth x
// minheight to maxwidth x maxheight with `bits` per pixel, as a new[]
// list of (width, height) pairs sorted by width and height and ended by
// a (0, 0) pair; NULL when there is none or no DirectDraw object.
int *Get_Video_Modes(int minwidth, int minheight, int maxwidth, int maxheight, int bits)
{
    if (DirectDrawObject == 0)
        return 0;
    ModeCollection collection = {0, 0, 0};
    if (DirectDrawObject->EnumDisplayModes(0, NULL, &collection, (void *)Collect_Mode) != DD_OK ||
        collection.Count == 0) {
        free(collection.Modes);
        return 0;
    }
    int *list = new int[collection.Count * 2 + 1];
    memset(list, 0, sizeof(int) * (size_t)(collection.Count * 2 + 1));
    int found = 0;
    for (int i = 0; i < collection.Count; i++) {
        DDSURFACEDESC const &desc = collection.Modes[i];
        if ((unsigned)desc.dwWidth <= (unsigned)maxwidth && (unsigned)desc.dwHeight <= (unsigned)maxheight &&
            (unsigned)desc.dwWidth >= (unsigned)minwidth && (unsigned)desc.dwHeight >= (unsigned)minheight &&
            (int)desc.ddpfPixelFormat.dwRGBBitCount == bits) {
            list[found * 2] = (int)desc.dwWidth;
            list[found * 2 + 1] = (int)desc.dwHeight;
            found++;
        }
    }
    free(collection.Modes);
    if (found == 0) {
        delete[] list;
        return 0;
    }
    qsort(list, (size_t)found, sizeof(int) * 2, Compare_Modes);
    return list;
}
