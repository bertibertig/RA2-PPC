// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// The in-game interface art of game.exe 1.006 (UICmnds.h).

#include "UICmnds.h"

#include "Convert.h"
#include "Externs.h"
#if RA2_YURI
#include "Scenario.h"
#endif
#include "Shape.h"
#include "Shell.h"
#include "ra2_platform.h"

SHPStruct *UISideButton = 0;
SHPStruct *UIBackgroundSmall = 0;
SHPStruct *UIBackgroundMedium = 0;
SHPStruct *UIBackgroundLarge = 0;
SHPStruct *UICredits = 0;
SHPStruct *UITop = 0;
SHPStruct *UIRadar = 0;
SHPStruct *UISide1 = 0;
SHPStruct *UISide2 = 0;
SHPStruct *UISide2B = 0;
SHPStruct *UISide3 = 0;
SHPStruct *UIAddon = 0;
SHPStruct *UILeftSpacer = 0;
SHPStruct *UILeftEndCap = 0;
SHPStruct *UIButtonBackground = 0;
SHPStruct *UIRightEndCap = 0;

unsigned char *SidebarPalette = 0;
ConvertClass *SidebarPaletteDrawer = 0;
unsigned char *UIBackgroundPalette = 0;
ConvertClass *UIBackgroundDrawer = 0;
#if RA2_YURI
unsigned char *UIRadarPalette = 0;       // gamemd.exe 0x00B0FBF4
ConvertClass *UIRadarDrawer = 0;         // gamemd.exe 0x00B0FBF8
#endif

Rect *UIBackgroundRect = 0;
Rect *UICreditsRect = 0;
Rect *UITopRect = 0;
Rect *UIRadarRect = 0;
Rect *UITopRadarRect = 0;
Rect *UISide1Rect = 0;
Rect *UISide2Rect = 0;
Rect *UISide3Rect = 0;
Rect *UIAddonRect = 0;
Rect *UISideRect = 0;
Rect *UICommandBarRect = 0;
Rect *UILeftSpacerRect = 0;
Rect *UILeftEndCapOpenRect = 0;
Rect *UILeftEndCapClosedRect = 0;
Rect *UIButtonBackgroundRect = 0;
Rect *UIRightEndCapRect = 0;
int UISide2Count = 0;
int UIButtonSlotCount = 0;
bool UIArtLoaded = false;

// Static initialisers 0x006F1A80 / 0x006F1AA0.
UIColorStruct AlliedTextColor = {0xA4, 0xD2, 0xFF};
UIColorStruct SovietTextColor = {0xFF, 0xFF, 0x00};
UIColorStruct UITextColor = {0, 0, 0};
#if RA2_YURI
UIColorStruct YuriTextColor = {0xFF, 0xFF, 0x00};  // gamemd.exe 0x00B0FAA0 (0x0072A980)
#endif

namespace {

// The shapes in 0x006F4B00's order, their "allocated" flags
// (0x00AC1236..0x00AC1245) and the file names (the table 0x007F87D8).
struct UIShapeEntry
{
    SHPStruct **Shape;
    char const *Name;
};

UIShapeEntry const UIShapes[] = {
    {&UISideButton, "SIDEBTTN.SHP"},
    {&UIBackgroundSmall, "BKGDSM.SHP"},
    {&UIBackgroundMedium, "BKGDMD.SHP"},
    {&UIBackgroundLarge, "BKGDLG.SHP"},
    {&UICredits, "CREDITS.SHP"},
    {&UITop, "TOP.SHP"},
    {&UIRadar, "RADAR.SHP"},
    {&UISide1, "SIDE1.SHP"},
    {&UISide2, "SIDE2.SHP"},
    {&UISide2B, "SIDE2B.SHP"},
    {&UISide3, "SIDE3.SHP"},
    {&UIAddon, "ADDON.SHP"},
    {&UILeftSpacer, "LSPACER.SHP"},
    {&UILeftEndCap, "LENDCAP.SHP"},
    {&UIButtonBackground, "BTTNBKGD.SHP"},
    {&UIRightEndCap, "RENDCAP.SHP"},
};
enum { UI_SHAPE_COUNT = sizeof(UIShapes) / sizeof(UIShapes[0]) };
bool UIShapeAllocated[UI_SHAPE_COUNT];

// The exe reads the sizes from shapes it does not check for NULL; the
// port takes 0 for a missing file (logged by the loader).
int Shape_Width(SHPStruct const *shape) { return shape != 0 ? SHP_Get_Width(shape) : 0; }
int Shape_Height(SHPStruct const *shape) { return shape != 0 ? SHP_Get_Height(shape) : 0; }

Rect *New_Rect(int x, int y, int w, int h)
{
    Rect *rect = new Rect;
    *rect = Make_Rect(x, y, w, h);
    return rect;
}

void Delete_Rect(Rect *&rect)
{
    delete rect;
    rect = 0;
}

} // namespace

unsigned UI_Text_Pixel(void)
{
    return (unsigned)RGB_To_Pixel(UITextColor.Red, UITextColor.Green, UITextColor.Blue);
}

// game.exe 0x006F5150
void Free_UI_Art(void)
{
    for (int i = 0; i < UI_SHAPE_COUNT; i++) {
        if (UIShapeAllocated[i]) {
            operator delete(*UIShapes[i].Shape);
            UIShapeAllocated[i] = false;
        }
        *UIShapes[i].Shape = 0;
    }
}

// game.exe 0x006F5400
void Free_UI_Rects(void)
{
    Delete_Rect(UIBackgroundRect);
    Delete_Rect(UICreditsRect);
    Delete_Rect(UITopRect);
    Delete_Rect(UIRadarRect);
    Delete_Rect(UITopRadarRect);
    Delete_Rect(UISide1Rect);
    Delete_Rect(UISide2Rect);
    Delete_Rect(UISide3Rect);
    Delete_Rect(UIAddonRect);
    Delete_Rect(UISideRect);
    Delete_Rect(UICommandBarRect);
    Delete_Rect(UILeftSpacerRect);
    Delete_Rect(UILeftEndCapOpenRect);
    Delete_Rect(UILeftEndCapClosedRect);
    Delete_Rect(UIButtonBackgroundRect);
    Delete_Rect(UIRightEndCapRect);
}

// game.exe 0x006F4B00; gamemd.exe 0x0072FA10 loads the radar and the
// three backgrounds first and, for the Yuri side (Scen +0x34B8 == 2),
// takes RADARY.SHP, BKGDMDY.SHP, BKGDSMY.SHP and BKGDLGY.SHP for them
// (names 0x00844D3C..0x00844D48); the rest are the same files.
void Load_UI_Shapes(void)
{
    for (int i = 0; i < UI_SHAPE_COUNT; i++) {
#if RA2_YURI
        char const *name = UIShapes[i].Name;
        if (Scen.PlayerSide == 2) {
            if (UIShapes[i].Shape == &UIRadar)
                name = "RADARY.SHP";
            else if (UIShapes[i].Shape == &UIBackgroundSmall)
                name = "BKGDSMY.SHP";
            else if (UIShapes[i].Shape == &UIBackgroundMedium)
                name = "BKGDMDY.SHP";
            else if (UIShapes[i].Shape == &UIBackgroundLarge)
                name = "BKGDLGY.SHP";
        }
        *UIShapes[i].Shape = (SHPStruct *)Load_Whole_File_Ex(name, &UIShapeAllocated[i]);
        if (*UIShapes[i].Shape == 0)
            RA2Log("Load_UI_Shapes: %s not found", name);
        continue;
#endif
        *UIShapes[i].Shape = (SHPStruct *)Load_Whole_File_Ex(UIShapes[i].Name, &UIShapeAllocated[i]);
        if (*UIShapes[i].Shape == 0)
            RA2Log("Load_UI_Shapes: %s not found", UIShapes[i].Name);
    }
}

// game.exe 0x006F4C90 (__fastcall width, height). The sidebar column is
// right-aligned: credits, top, radar, side1, as many side2 rows as fit
// above side3 and the addon; the command bar takes the bottom 32 lines
// left of the sidebar, its button slots right-aligned between the end
// caps.
void Layout_UI_Art(int width, int height)
{
    SHPStruct const *background = UIBackgroundLarge;
    if (ScreenRect.Width == 640)
        background = UIBackgroundSmall;
    else if (ScreenRect.Width == 800)
        background = UIBackgroundMedium;
    UIBackgroundRect = New_Rect(0, 0, Shape_Width(background), Shape_Height(background));

    int columnw = Shape_Width(UICredits);
    int y = Shape_Height(UICredits);
    int x = width - columnw;
    UICreditsRect = New_Rect(x, 0, columnw, y);
    int toph = Shape_Height(UITop);
    UITopRect = New_Rect(x, y, columnw, toph);
    y += toph;
    int radarh = Shape_Height(UIRadar);
    UIRadarRect = New_Rect(x, y, columnw, radarh);
    y += radarh;
    int side1h = Shape_Height(UISide1);
    UISide1Rect = New_Rect(x, y, columnw, side1h);
    y += side1h;
    UISide2Rect = New_Rect(x, y, columnw, Shape_Height(UISide2));
    UISide3Rect = New_Rect(x, y, columnw, Shape_Height(UISide3));
    UIAddonRect = New_Rect(x, y, columnw, Shape_Height(UIAddon));
    UISide2Count = (height - UISide3Rect->Height - UISide1Rect->Height - UIRadarRect->Height
                    - UITopRect->Height - UICreditsRect->Height) / UISide2Rect->Height;
    y += UISide2Count * UISide2Rect->Height;
    UISide3Rect->Y = y;
    UIAddonRect->Y = UISide3Rect->Height + y;

    int bary = height - 32;
    UICommandBarRect = New_Rect(0, bary, ScreenRect.Width - 0xA8, 32);
    UILeftSpacerRect = New_Rect(0, bary, Shape_Width(UILeftSpacer), Shape_Height(UILeftSpacer));
    int capw = Shape_Width(UILeftEndCap);
    int caph = Shape_Height(UILeftEndCap);
    UILeftEndCapOpenRect = New_Rect(0, bary, capw, caph);
    UILeftEndCapClosedRect = New_Rect(0, bary, capw, caph);
    UIButtonBackgroundRect = New_Rect(0, bary, Shape_Width(UIButtonBackground),
                                      Shape_Height(UIButtonBackground));
    UIRightEndCapRect = New_Rect(0, bary, Shape_Width(UIRightEndCap), Shape_Height(UIRightEndCap));
    UIButtonSlotCount = (width - UILeftEndCapOpenRect->Width - UICreditsRect->Width
                         - UIRightEndCapRect->Width) / UIButtonBackgroundRect->Width;
    // From the right: the right end cap against the sidebar, the slots,
    // the open left end cap; the closed one sits against the right cap.
    UIRightEndCapRect->X = UICreditsRect->X - UIRightEndCapRect->Width;
    UIButtonBackgroundRect->X = UIRightEndCapRect->X - UIButtonBackgroundRect->Width * UIButtonSlotCount;
    UILeftEndCapOpenRect->X = UIButtonBackgroundRect->X - UILeftEndCapOpenRect->Width;
    UILeftEndCapClosedRect->X = UIRightEndCapRect->X - UILeftEndCapClosedRect->Width;
    // 0x00AC10C8, 0x00AC10A0 and 0x00AC1080 keep copies of these X values
    // and the gap left of the open end cap; nothing in the port reads them.

    UITopRadarRect = New_Rect(UITopRect->X, UITopRect->Y, UITopRect->Width,
                              UIRadarRect->Height + UITopRect->Height);
    UISideRect = New_Rect(UISide1Rect->X, UISide1Rect->Y, UISide1Rect->Width,
                          UISide2Rect->Height * UISide2Count + UISide3Rect->Height + UISide1Rect->Height);
}

// game.exe 0x006F44D0: the side's interface art (after its archives are
// mounted).
void Init_UI_Art(void)
{
    Free_UI_Art();
    if (SidebarPalette != 0) {
        operator delete(SidebarPalette);
        SidebarPalette = 0;
    }
    delete SidebarPaletteDrawer;
    SidebarPaletteDrawer = 0;
    if (UIBackgroundPalette != 0) {
        operator delete(UIBackgroundPalette);
        UIBackgroundPalette = 0;
    }
    delete UIBackgroundDrawer;
    UIBackgroundDrawer = 0;
#if RA2_YURI
    if (UIRadarPalette != 0) {
        operator delete(UIRadarPalette);
        UIRadarPalette = 0;
    }
    delete UIRadarDrawer;
    UIRadarDrawer = 0;
#endif
    Free_UI_Rects();
    UIArtLoaded = false;
    Load_UI_Shapes();
#if RA2_YURI
    // gamemd.exe 0x0072F350: the radar's own palette (RADARYURI.PAL for
    // the Yuri side, else SIDEBAR.PAL) and the background's (UIBKGDY.PAL /
    // UIBKGD.PAL), then SIDEBAR.PAL. OBSERVER.PAL and YRII.PAL follow in
    // the exe (0x00B0FBFC.., 0x00B0FC04..); nothing the port has reads
    // them yet.
    if (Scen.PlayerSide == 2) {
        Create_Convert_From_File("UIBKGDY.PAL", &UIBackgroundPalette, &UIBackgroundDrawer);
        Create_Convert_From_File("RADARYURI.PAL", &UIRadarPalette, &UIRadarDrawer);
    } else {
        Create_Convert_From_File("SIDEBAR.PAL", &UIRadarPalette, &UIRadarDrawer);
        Create_Convert_From_File("UIBKGD.PAL", &UIBackgroundPalette, &UIBackgroundDrawer);
    }
    Create_Convert_From_File("SIDEBAR.PAL", &SidebarPalette, &SidebarPaletteDrawer);
#else
    Create_Convert_From_File("SIDEBAR.PAL", &SidebarPalette, &SidebarPaletteDrawer);
    Create_Convert_From_File("UIBKGD.PAL", &UIBackgroundPalette, &UIBackgroundDrawer);
#endif
    Layout_UI_Art(ScreenRect.Width, ScreenRect.Height);
    UIArtLoaded = true;
}

// game.exe 0x006F45A0 (__fastcall side): 0 Allied, else Soviet.
void Set_UI_Text_Color(int side)
{
#if RA2_YURI
    // gamemd.exe 0x0072F440: 0, 1, else Yuri's (Init_Side_Art passes the
    // side after mapping Yuri to 1, so Yuri's colour is not reached).
    UITextColor = side == 0 ? AlliedTextColor : side == 1 ? SovietTextColor : YuriTextColor;
#else
    UITextColor = side == 0 ? AlliedTextColor : SovietTextColor;
#endif
}

#if RA2_YURI
// gamemd.exe 0x0072F510: the radar's convert (RADAR.SHP / RADARY.SHP).
ConvertClass *UI_Radar_Drawer(void)
{
    return UIRadarDrawer;
}
#endif

// game.exe 0x006F4590
bool UI_Art_Loaded(void)
{
    return UIArtLoaded;
}

// game.exe 0x006F45E0
unsigned char const *UI_Sidebar_Palette(void)
{
    return SidebarPalette;
}

// --- Phase 5 finishing pass (ui): the in-game dialog frame ---
namespace {

void Draw_UI_Shape(Surface *surface, ConvertClass *convert, SHPStruct const *shape, int frame,
                   int x, int y, Rect const &window)
{
    if (surface == 0 || convert == 0 || shape == 0)
        return;
    Point2D point = {x, y};
    CC_Draw_Shape(surface, convert, shape, frame, point, window, SHAPE_0x400, 0, 0, 0, 1000, 0, 0, 0, 0);
}

} // namespace

// game.exe 0x006F4620 (inferred name Draw_UI_Frame, __fastcall surface,
// window; stack open): the interface without the game under a dialog of
// the in-game menu: cleared, the side's background picture (BKGDSM/MD/LG
// by the screen width, UIBKGD.PAL), the sidebar column (credits, top,
// radar, side1, the SIDE2B rows, side3, addon) and the command bar (the
// spacer clipped left of the sidebar; open: the left end cap's frame 2
// and the button slots, else the end cap at its closed place), all with
// SIDEBAR.PAL. The art is loaded on first use.
void Draw_UI_Frame(Surface *surface, Rect const &window, bool open)
{
    if (!UIArtLoaded)
        Init_UI_Art();
    if (surface == 0 || UIBackgroundRect == 0)
        return;
    surface->Fill(0);
    SHPStruct const *background = UIBackgroundLarge;
    if (ScreenRect.Width == 640)
        background = UIBackgroundSmall;
    else if (ScreenRect.Width == 800)
        background = UIBackgroundMedium;
    ConvertClass *side = SidebarPaletteDrawer;
    Draw_UI_Shape(surface, UIBackgroundDrawer, background, 0, UIBackgroundRect->X, UIBackgroundRect->Y,
                  window);
    Draw_UI_Shape(surface, side, UICredits, 0, UICreditsRect->X, UICreditsRect->Y, window);
    Draw_UI_Shape(surface, side, UITop, 0, UITopRect->X, UITopRect->Y, window);
#if RA2_YURI
    // gamemd.exe 0x0072F6E4: the radar with its own convert.
    Draw_UI_Shape(surface, UIRadarDrawer, UIRadar, 0, UIRadarRect->X, UIRadarRect->Y, window);
#else
    Draw_UI_Shape(surface, side, UIRadar, 0, UIRadarRect->X, UIRadarRect->Y, window);
#endif
    Draw_UI_Shape(surface, side, UISide1, 0, UISide1Rect->X, UISide1Rect->Y, window);
    int y = UISide2Rect->Y;
    for (int i = 0; i < UISide2Count; i++) {
        Draw_UI_Shape(surface, side, UISide2B, 0, UISide2Rect->X, y, window);
        y += UISide2Rect->Height;
    }
    Draw_UI_Shape(surface, side, UISide3, 0, UISide3Rect->X, UISide3Rect->Y, window);
    Draw_UI_Shape(surface, side, UIAddon, 0, UIAddonRect->X, UIAddonRect->Y, window);
    Rect spacer = Make_Rect(window.X, window.Y, ScreenRect.Width - 0xA8, window.Height);
    Draw_UI_Shape(surface, side, UILeftSpacer, 0, UILeftSpacerRect->X, UILeftSpacerRect->Y, spacer);
    if (open) {
        Draw_UI_Shape(surface, side, UILeftEndCap, 2, UILeftEndCapOpenRect->X, UILeftEndCapOpenRect->Y,
                      window);
        int x = UIButtonBackgroundRect->X;
        for (int i = 0; i < UIButtonSlotCount; i++) {
            Draw_UI_Shape(surface, side, UIButtonBackground, 0, x, UIButtonBackgroundRect->Y, window);
            x += UIButtonBackgroundRect->Width;
        }
    } else {
        Draw_UI_Shape(surface, side, UILeftEndCap, 2, UILeftEndCapClosedRect->X,
                      UILeftEndCapClosedRect->Y, window);
    }
    Draw_UI_Shape(surface, side, UIRightEndCap, 0, UIRightEndCapRect->X, UIRightEndCapRect->Y, window);
}

// game.exe 0x006F45F0: the sidebar palette's convert (the in-game
// buttons' art).
ConvertClass *UI_Sidebar_Drawer(void)
{
    return SidebarPaletteDrawer;
}
// --- end Phase 5 finishing pass (ui) ---
