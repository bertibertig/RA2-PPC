// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// The in-game interface art of game.exe 1.006 (0x006F44D0..0x006F5400;
// the assert file is not known, functions.csv files the area under
// UICmnds.cpp by its neighbours, which carry out the command bar's
// buttons): the side's sidebar shapes and palettes from SIDEC%02d.MIX,
// their layout for the screen size, and the side's text colour. The
// globals keep their exe addresses; the names are inferred (from the
// file names they hold). Formats: re/formats/shp.md, pal.md.

#ifndef RA2_UICMNDS_H
#define RA2_UICMNDS_H

#include "Surface.h"

class ConvertClass;
struct SHPStruct;

// The art of the side (0x006F4B00 loads them in this order).
extern SHPStruct *UISideButton;       // 0x00AC0FF8 SIDEBTTN.SHP
extern SHPStruct *UIBackgroundSmall;  // 0x00AC10C4 BKGDSM.SHP (640x480)
extern SHPStruct *UIBackgroundMedium; // 0x00AC10BC BKGDMD.SHP (800x600)
extern SHPStruct *UIBackgroundLarge;  // 0x00AC105C BKGDLG.SHP
extern SHPStruct *UICredits;          // 0x00AC10F8 CREDITS.SHP (the credits tab)
extern SHPStruct *UITop;              // 0x00AC0FF0 TOP.SHP (the frame above the radar)
extern SHPStruct *UIRadar;            // 0x00AC1070 RADAR.SHP (logo, radar on/off frames)
extern SHPStruct *UISide1;            // 0x00AC1078 SIDE1.SHP
extern SHPStruct *UISide2;            // 0x00AC10EC SIDE2.SHP (one row of cameos)
extern SHPStruct *UISide2B;           // 0x00AC100C SIDE2B.SHP
extern SHPStruct *UISide3;            // 0x00AC1094 SIDE3.SHP
extern SHPStruct *UIAddon;            // 0x00AC1058 ADDON.SHP
extern SHPStruct *UILeftSpacer;       // 0x00AC1048 LSPACER.SHP (command bar background)
extern SHPStruct *UILeftEndCap;       // 0x00AC1098 LENDCAP.SHP (command bar left end / thumb)
extern SHPStruct *UIButtonBackground; // 0x00AC10A4 BTTNBKGD.SHP (one command button slot)
extern SHPStruct *UIRightEndCap;      // 0x00AC10B0 RENDCAP.SHP

// SIDEBAR.PAL and UIBKGD.PAL (0x006F1FA0 each: the palette and a convert
// on the alternate surface).
extern unsigned char *SidebarPalette;      // 0x00AC11A0
extern ConvertClass *SidebarPaletteDrawer; // 0x00AC11A4
extern unsigned char *UIBackgroundPalette; // 0x00AC11A8
extern ConvertClass *UIBackgroundDrawer;   // 0x00AC11AC

// The layout for the screen size (0x006F4C90): screen rectangles.
extern Rect *UIBackgroundRect;    // 0x00AC11D4
extern Rect *UICreditsRect;       // 0x00AC11D8 right-aligned at the top
extern Rect *UITopRect;           // 0x00AC11DC
extern Rect *UIRadarRect;         // 0x00AC11E0
extern Rect *UITopRadarRect;      // 0x00AC11E4 top + radar
extern Rect *UISide1Rect;         // 0x00AC11E8
extern Rect *UISide2Rect;         // 0x00AC11EC (one row)
extern Rect *UISide3Rect;         // 0x00AC11F0
extern Rect *UIAddonRect;         // 0x00AC11F4
extern Rect *UISideRect;          // 0x00AC11F8 side1 + rows + side3
extern Rect *UICommandBarRect;    // 0x00AC11FC (0, height - 32, width - 168, 32)
extern Rect *UILeftSpacerRect;    // 0x00AC1200
extern Rect *UILeftEndCapOpenRect;   // 0x00AC1204
extern Rect *UILeftEndCapClosedRect; // 0x00AC1208
extern Rect *UIButtonBackgroundRect; // 0x00AC120C (the first slot)
extern Rect *UIRightEndCapRect;   // 0x00AC1210
extern int UISide2Count;          // 0x00AC10CC rows of SIDE2 that fit
extern int UIButtonSlotCount;     // 0x00AC0FF4 command button slots that fit
extern bool UIArtLoaded;          // 0x00AC11B0

// The side's text colour (credits, cameo texts): 8-bit R, G, B.
struct UIColorStruct
{
    unsigned char Red;
    unsigned char Green;
    unsigned char Blue;
};
extern UIColorStruct UITextColor;       // 0x00AC1028
extern UIColorStruct AlliedTextColor;   // 0x00AC0FE8 (164, 210, 255)
extern UIColorStruct SovietTextColor;   // 0x00AC10F4 (255, 255, 0)
// UITextColor in the surfaces' pixel format (the exe's inline shifts).
unsigned UI_Text_Pixel(void);

void Free_UI_Art(void);                    // game.exe 0x006F5150 (shapes)
void Free_UI_Rects(void);                  // game.exe 0x006F5400
void Load_UI_Shapes(void);                 // game.exe 0x006F4B00
void Layout_UI_Art(int width, int height); // game.exe 0x006F4C90
void Init_UI_Art(void);                    // game.exe 0x006F44D0
void Set_UI_Text_Color(int side);          // game.exe 0x006F45A0
bool UI_Art_Loaded(void);                  // game.exe 0x006F4590
unsigned char const *UI_Sidebar_Palette(void); // game.exe 0x006F45E0
// Phase 5 finishing pass (ui): the in-game menu's frame and buttons.
class Surface;
void Draw_UI_Frame(Surface *surface, Rect const &window, bool open); // game.exe 0x006F4620
ConvertClass *UI_Sidebar_Drawer(void);     // game.exe 0x006F45F0
#if RA2_YURI
ConvertClass *UI_Radar_Drawer(void);       // gamemd.exe 0x0072F510
#endif

#endif
