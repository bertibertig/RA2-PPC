// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// Westwood's DDRAW.CPP part of game.exe 1.006 (Video.h): creating the
// DirectDraw object and setting the display mode. The DirectDraw error
// message boxes ("DDRAW.DLL Error code = %08X") are logged instead.

#include "Video.h"

#include "Dsurface.h"
#include "ra2_platform.h"

#include <ddraw.h>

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
