// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// PORT ONLY (no counterpart in game.exe): the Phase 1 screen Main_Game
// shows instead of the menu. It exercises the platform layer the way the
// game will: a window of its own class, DirectDraw created with
// DirectDrawCreate, 800x600 at 16 bits, a primary surface drawn through
// Lock/Unlock and a surface DC (GDI text), presented by the message pump,
// then the message loop until a few seconds have passed or, with an
// autotest script, until the script ends (the shell then sends WM_CLOSE).
//
// The test frame: eight colour bars (white, yellow, cyan, green, magenta,
// red, blue, black) over the top half, red/green/blue/grey ramps (left
// dark to right bright) below, a white frame around the picture and, in
// GDI text, what Init_Game loaded: the mounted archives and the section
// counts of RULES.INI, ART.INI and AI.INI. Colours are built from the
// surface's pixel format masks (GetPixelFormat), as Westwood's code does:
// RGB565 on the host and on 565 screens, RGB555 on the Mac's thousands.

#include <windows.h>
#include <ddraw.h>

#include <stdio.h>
#include <string.h>

#include "Ccini.h"
#include "Externs.h"
#include "Mixfile.h"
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
        RA2Log("phase1: WM_CLOSE");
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

// The lines the frame shows: a title, the archives in mount order (several
// per line) and the INI section counts.
int BuildLines(char lines[][128], int capacity)
{
    int count = 0;
    strcpy(lines[count++], "RA2 PPC Phase 1");

    int archives = 0;
    lines[count][0] = '\0';
    List<MixFileClass> &list = MixFileClass::Mix_List();
    for (MixFileClass *mix = list.First(); GenericNode::Valid(mix); mix = mix->Next()) {
        char const *name = mix->Filename ? mix->Filename : "?";
        if (strlen(lines[count]) + strlen(name) + 2 > 60 && count + 1 < capacity - 1)
            ++count, lines[count][0] = '\0';
        if (lines[count][0] != '\0')
            strcat(lines[count], "  ");
        strcat(lines[count], name);
        ++archives;
    }
    ++count;
    sprintf(lines[count++], "%d archives", archives);
    sprintf(lines[count++], "RULES.INI %d  ART.INI %d  AI.INI %d sections",
            RuleINI ? RuleINI->Section_Count() : 0, ArtINI ? ArtINI->Section_Count() : 0,
            AIINI ? AIINI->Section_Count() : 0);
    return count;
}

void DrawCaption(IDirectDrawSurface *surface)
{
    char lines[16][128];
    int count = BuildLines(lines, 12);
    for (int index = 0; index < count; ++index)
        RA2LogAlways("frame: %s", lines[index]);

    HDC dc = NULL;
    if (FAILED(surface->GetDC(&dc)) || dc == NULL) {
        RA2Log("phase1: no surface DC");
        return;
    }
    HFONT font = CreateFontA(22, 0, 0, 0, 700, 0, 0, 0, 0, 0, 0, ANTIALIASED_QUALITY, 0, "Arial");
    if (font == NULL) {
        RA2LogAlways("phase1: no font (RA2Fonts.dat missing?)");
    } else {
        HGDIOBJ previous = SelectObject(dc, font);
        SetBkMode(dc, OPAQUE);
        SetBkColor(dc, RGB(0, 0, 0));
        SetTextColor(dc, RGB(255, 255, 255));
        int y = 24;
        for (int index = 0; index < count; ++index) {
            SIZE extent;
            int length = (int)strlen(lines[index]);
            GetTextExtentPoint32A(dc, lines[index], length, &extent);
            TextOutA(dc, (kWidth - extent.cx) / 2, y, lines[index], length);
            y += extent.cy + 4;
        }
        if (previous)
            SelectObject(dc, previous);
        DeleteObject(font);
    }
    surface->ReleaseDC(dc);
}

} // namespace

extern HINSTANCE ProgramInstance;

void Phase1_Show_Test_Frame(void)
{
    HINSTANCE instance = ProgramInstance;

    WNDCLASSA windowClass;
    memset(&windowClass, 0, sizeof(windowClass));
    windowClass.lpfnWndProc = StubWindowProc;
    windowClass.hInstance = instance;
    windowClass.lpszClassName = "RA2PPCPhase1";
    if (!RegisterClassA(&windowClass))
        return;
    HWND window = CreateWindowExA(WS_EX_TOPMOST, "RA2PPCPhase1", "Red Alert 2", WS_POPUP | WS_VISIBLE, 0, 0,
                                  kWidth, kHeight, NULL, NULL, instance, NULL);
    if (window == NULL)
        return;
    ShowWindow(window, SW_SHOWNORMAL);
    ShowCursor(FALSE);

    IDirectDraw *directDraw = NULL;
    if (FAILED(DirectDrawCreate(NULL, &directDraw, NULL)) || directDraw == NULL) {
        RA2LogAlways("phase1: DirectDrawCreate failed");
        return;
    }
    directDraw->SetCooperativeLevel(window, DDSCL_EXCLUSIVE | DDSCL_FULLSCREEN);
    if (FAILED(directDraw->SetDisplayMode(kWidth, kHeight, 16, 0, 0))) {
        RA2LogAlways("phase1: SetDisplayMode 800x600x16 failed");
        directDraw->Release();
        return;
    }

    DDSURFACEDESC desc;
    memset(&desc, 0, sizeof(desc));
    desc.dwSize = sizeof(desc);
    desc.dwFlags = DDSD_CAPS;
    desc.ddsCaps.dwCaps = DDSCAPS_PRIMARYSURFACE;
    IDirectDrawSurface *primary = NULL;
    if (FAILED(directDraw->CreateSurface(&desc, &primary, NULL)) || primary == NULL) {
        RA2LogAlways("phase1: no primary surface");
        directDraw->Release();
        return;
    }

    DDPIXELFORMAT pixelFormat;
    memset(&pixelFormat, 0, sizeof(pixelFormat));
    pixelFormat.dwSize = sizeof(pixelFormat);
    primary->GetPixelFormat(&pixelFormat);
    PixelFormat format;
    MaskShape(pixelFormat.dwRBitMask, &format.redShift, &format.redBits);
    MaskShape(pixelFormat.dwGBitMask, &format.greenShift, &format.greenBits);
    MaskShape(pixelFormat.dwBBitMask, &format.blueShift, &format.blueBits);
    RA2Log("phase1: primary %dx%d, masks R %04lx G %04lx B %04lx", kWidth, kHeight,
           (unsigned long)pixelFormat.dwRBitMask, (unsigned long)pixelFormat.dwGBitMask,
           (unsigned long)pixelFormat.dwBBitMask);

    memset(&desc, 0, sizeof(desc));
    desc.dwSize = sizeof(desc);
    if (SUCCEEDED(primary->Lock(NULL, &desc, DDLOCK_WAIT, NULL))) {
        DrawTestFrame((unsigned char *)desc.lpSurface, desc.lPitch, format);
        primary->Unlock(desc.lpSurface);
    }
    DrawCaption(primary);
    RA2Log("phase1: test frame drawn");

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
            RA2Log("phase1: %lu ms shown, closing", (unsigned long)kShowMilliseconds);
            PostMessageA(window, WM_CLOSE, 0, 0);
            window = NULL;
        }
        Sleep(10);
    }

    primary->Release();
    directDraw->Release();
    RA2Log("phase1: done");
}
