// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// PLACEHOLDER (Phase 1 stub): stands in for the reconstructed WinMain
// (game.exe 0x0068E280) until that is written; the parent replaces this
// file's WinMain with the reconstruction. It exercises the platform layer
// the way the game will: a window of its own class, DirectDraw created
// with DirectDrawCreate, 800x600 at 16 bits, a primary surface drawn
// through Lock/Unlock and a surface DC (GDI text), presented by the
// message pump, then the message loop until a few seconds have passed or,
// with an autotest script, until the script ends (the shell then sends
// WM_CLOSE).
//
// The test frame: eight colour bars (white, yellow, cyan, green, magenta,
// red, blue, black) over the top half, red/green/blue/grey ramps (left
// dark to right bright) below, a white frame around the picture and the
// line "RA2 PPC Phase 1 stub" in GDI text. Colours are built from the
// surface's pixel format masks (GetPixelFormat), as Westwood's code does:
// RGB565 on the host and on 565 screens, RGB555 on the Mac's thousands.

#include <windows.h>
#include <ddraw.h>

#include <string.h>

#include "ra2_autotest.h"
#include "ra2_platform.h"

namespace {

const int kWidth = 800;
const int kHeight = 600;
const DWORD kShowMilliseconds = 5000;

bool g_bQuit;

LRESULT CALLBACK StubWindowProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam)
{
    switch (message) {
    case WM_CLOSE:
        RA2Log("stub: WM_CLOSE");
        DestroyWindow(window);
        return 0;
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    default:
        return DefWindowProcA(window, message, wParam, lParam);
    }
}

// Position of the lowest set bit and the width of a colour mask.
void MaskShape(DWORD mask, int *shift, int *bits)
{
    *shift = 0;
    *bits = 0;
    if (mask == 0)
        return;
    while ((mask & 1) == 0) {
        mask >>= 1;
        ++*shift;
    }
    while (mask & 1) {
        mask >>= 1;
        ++*bits;
    }
}

struct PixelFormat {
    int redShift, redBits, greenShift, greenBits, blueShift, blueBits;

    unsigned short Make(int red, int green, int blue) const
    {
        return (unsigned short)(((red >> (8 - redBits)) << redShift) |
                                ((green >> (8 - greenBits)) << greenShift) |
                                ((blue >> (8 - blueBits)) << blueShift));
    }
};

void DrawTestFrame(unsigned char *pixels, LONG pitch, const PixelFormat &format)
{
    static const unsigned char bars[8][3] = {
        {255, 255, 255}, {255, 255, 0}, {0, 255, 255}, {0, 255, 0},
        {255, 0, 255},   {255, 0, 0},   {0, 0, 255},   {0, 0, 0},
    };
    const int barBottom = kHeight / 2;
    const int rampHeight = (kHeight - barBottom) / 4;

    for (int y = 0; y < kHeight; ++y) {
        unsigned short *row = (unsigned short *)(pixels + y * pitch);
        for (int x = 0; x < kWidth; ++x) {
            unsigned short pixel;
            if (y < barBottom) {
                const unsigned char *bar = bars[x * 8 / kWidth];
                pixel = format.Make(bar[0], bar[1], bar[2]);
            } else {
                int ramp = (y - barBottom) / rampHeight;
                int level = x * 255 / (kWidth - 1);
                pixel = ramp == 0   ? format.Make(level, 0, 0)
                        : ramp == 1 ? format.Make(0, level, 0)
                        : ramp == 2 ? format.Make(0, 0, level)
                                    : format.Make(level, level, level);
            }
            if (x < 2 || y < 2 || x >= kWidth - 2 || y >= kHeight - 2)
                pixel = format.Make(255, 255, 255);
            row[x] = pixel;
        }
    }
}

void DrawCaption(IDirectDrawSurface *surface)
{
    static const char text[] = "RA2 PPC Phase 1 stub";
    HDC dc = NULL;

    if (FAILED(surface->GetDC(&dc)) || dc == NULL) {
        RA2Log("stub: no surface DC");
        return;
    }
    HFONT font = CreateFontA(29, 0, 0, 0, 700, 0, 0, 0, 0, 0, 0, ANTIALIASED_QUALITY, 0, "Arial");
    if (font == NULL) {
        RA2LogAlways("stub: no font (RA2Fonts.dat missing?)");
    } else {
        HGDIOBJ previous = SelectObject(dc, font);
        SIZE extent;

        SetBkMode(dc, OPAQUE);
        SetBkColor(dc, RGB(0, 0, 0));
        SetTextColor(dc, RGB(255, 255, 255));
        GetTextExtentPoint32A(dc, text, (int)strlen(text), &extent);
        TextOutA(dc, (kWidth - extent.cx) / 2, kHeight / 2 - extent.cy - 8, text, (int)strlen(text));
        if (previous)
            SelectObject(dc, previous);
        DeleteObject(font);
    }
    surface->ReleaseDC(dc);
}

} // namespace

// PLACEHOLDER for game.exe 0x0068E280 (see the top of the file).
int WINAPI WinMain(HINSTANCE instance, HINSTANCE previous, LPSTR commandLine, int show)
{
    (void)previous;
    RA2LogAlways("RA2 PPC Phase 1 stub (command line \"%s\")", commandLine ? commandLine : "");

    WNDCLASSA windowClass;
    memset(&windowClass, 0, sizeof(windowClass));
    windowClass.lpfnWndProc = StubWindowProc;
    windowClass.hInstance = instance;
    windowClass.lpszClassName = "RA2PPCStub";
    if (!RegisterClassA(&windowClass))
        return 1;
    HWND window = CreateWindowExA(WS_EX_TOPMOST, "RA2PPCStub", "Red Alert 2", WS_POPUP | WS_VISIBLE, 0, 0,
                                  kWidth, kHeight, NULL, NULL, instance, NULL);
    if (window == NULL)
        return 1;
    ShowWindow(window, show);
    ShowCursor(FALSE);

    IDirectDraw *directDraw = NULL;
    if (FAILED(DirectDrawCreate(NULL, &directDraw, NULL)) || directDraw == NULL) {
        RA2LogAlways("stub: DirectDrawCreate failed");
        return 1;
    }
    directDraw->SetCooperativeLevel(window, DDSCL_EXCLUSIVE | DDSCL_FULLSCREEN);
    if (FAILED(directDraw->SetDisplayMode(kWidth, kHeight, 16, 0, 0))) {
        RA2LogAlways("stub: SetDisplayMode 800x600x16 failed");
        directDraw->Release();
        return 1;
    }

    DDSURFACEDESC desc;
    memset(&desc, 0, sizeof(desc));
    desc.dwSize = sizeof(desc);
    desc.dwFlags = DDSD_CAPS;
    desc.ddsCaps.dwCaps = DDSCAPS_PRIMARYSURFACE;
    IDirectDrawSurface *primary = NULL;
    if (FAILED(directDraw->CreateSurface(&desc, &primary, NULL)) || primary == NULL) {
        RA2LogAlways("stub: no primary surface");
        directDraw->Release();
        return 1;
    }

    DDPIXELFORMAT pixelFormat;
    memset(&pixelFormat, 0, sizeof(pixelFormat));
    pixelFormat.dwSize = sizeof(pixelFormat);
    primary->GetPixelFormat(&pixelFormat);
    PixelFormat format;
    MaskShape(pixelFormat.dwRBitMask, &format.redShift, &format.redBits);
    MaskShape(pixelFormat.dwGBitMask, &format.greenShift, &format.greenBits);
    MaskShape(pixelFormat.dwBBitMask, &format.blueShift, &format.blueBits);
    RA2Log("stub: primary %dx%d, masks R %04lx G %04lx B %04lx", kWidth, kHeight,
           (unsigned long)pixelFormat.dwRBitMask, (unsigned long)pixelFormat.dwGBitMask,
           (unsigned long)pixelFormat.dwBBitMask);

    memset(&desc, 0, sizeof(desc));
    desc.dwSize = sizeof(desc);
    if (SUCCEEDED(primary->Lock(NULL, &desc, DDLOCK_WAIT, NULL))) {
        DrawTestFrame((unsigned char *)desc.lpSurface, desc.lPitch, format);
        primary->Unlock(desc.lpSurface);
    }
    DrawCaption(primary);
    RA2Log("stub: test frame drawn");

    // The message loop; PeekMessageA pumps the shell, which presents the
    // primary surface's changes.
    DWORD start = GetTickCount();
    MSG message;
    while (!g_bQuit) {
        while (PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) {
            if (message.message == WM_QUIT) {
                g_bQuit = true;
                break;
            }
            TranslateMessage(&message);
            DispatchMessageA(&message);
        }
        if (!RA2AutotestActive() && GetTickCount() - start >= kShowMilliseconds && window != NULL) {
            RA2Log("stub: %lu ms shown, closing", (unsigned long)kShowMilliseconds);
            PostMessageA(window, WM_CLOSE, 0, 0);
            window = NULL;
        }
        Sleep(10);
    }

    primary->Release();
    directDraw->Release();
    RA2Log("stub: done");
    return 0;
}
