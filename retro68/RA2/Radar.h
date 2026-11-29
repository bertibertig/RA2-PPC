// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// RadarClass of game.exe 1.006 (vtable 0x007A871C), Radar.CPP: the radar
// (mini map) at the top of the sidebar. Reconstructed so far: the frame
// (TOP.SHP), the diplomacy/briefing and options buttons and the radar
// shape RADAR.SHP, whose frame 0 is the side's logo shown while the
// player has no radar (the state at game start) and whose frames 1..31
// are the radar's switch-on animation. The mini map itself
// (0x0063B910, 0x00633210, 0x00630350, 0x00633D30) and the radar's
// input (vfa 0x0062FCC0) are not ported yet. Members keep their exe
// offsets in the comments; the map object is Map (Mouse.h).

#ifndef RA2_RADAR_H
#define RA2_RADAR_H

#include "Display.h"
#include "Shapebtn.h"

class RadarClass : public DisplayClass
{
public:
    // game.exe 0x0062EDE0 (the members the reconstructed part reads)
    RadarClass(void);

    // game.exe 0x0062F170: the radar's fixed geometry inside the sidebar
    // surface (copied to the statics 0x00AB6488.. for other modules).
    virtual void One_Time(void);
    // game.exe 0x0062F260: no radar (state 0, logo frame), redraw.
    virtual void Init_Clear(void);
    // game.exe 0x0062F490: the two buttons' IDs, flags and shapes.
    virtual void Init_IO(void);
    // game.exe 0x0062F580 (partial): frame, buttons, logo or switch
    // animation into SidebarSurface; the mini map is not ported.
    virtual void Draw_It(bool complete);
    // game.exe 0x006306D0: the buttons move with the sidebar.
    virtual void Reposition_Buttons(void);
    // game.exe 0x0062F210 (slot 50, inferred name): the side's radar art
    // freed (DIPLOBTN.SHP, OPTBTN.SHP when the loader allocated them).
    virtual void Free_Side_Art(void);
    // game.exe 0x0062F310 (slot 53, inferred name): the side's art and
    // the positions that depend on the side (after Init_UI_Art).
    virtual void Init_For_House(void);

    // game.exe 0x0062F2D0 (inferred name): the radar's buttons into or
    // out of the button list (SidebarClass::Activate).
    void Activate_Buttons(bool on);

    // Port: the player's side from the scenario (ScenarioClass +0x2239,
    // non-zero for an Allied player; the exe's "== 0" branches are the
    // Soviet layout).
    static bool Is_Allied(void);

    enum RadarStateType {
        RADAR_OFF = 0,          // the logo (frame 0)
        RADAR_ON = 1,           // the mini map
        RADAR_TURNING_OFF = 2,  // the animation backwards
        RADAR_TURNING_ON = 3    // any other value: forwards
    };

    int RadarX;            // +0x11E0 0 (sidebar surface coordinates)
    int TopY;              // +0x11E4 0x10 TOP.SHP
    int RadarY;            // +0x11E8 0x30 RADAR.SHP
    int MapX;              // +0x11EC the mini map inside the radar (side-dependent)
    int MapY;              // +0x11F0 0x31
    int MapWidth;          // +0x11F4 0x8C
    int MapHeight;         // +0x11F8 0x6C
    int MaxWidth;          // +0x11FC 0x8C
    int MaxHeight;         // +0x1200 0x6C
    unsigned TextPixel;    // +0x1204 the side's text colour
    Rect DirtyRect;        // +0x1208 what the draw changed
    int RadarState;        // +0x14A8 RadarStateType
    int RadarMode;         // +0x14AC (the switch of the on state)
    bool IsRadarActivated; // +0x14B8
    bool IsRadarJammed;    // +0x14B9 (inferred)
    bool IsToRadarRedraw;  // +0x14D4
    bool IsToRedraw;       // +0x14D5 frame and radar shape
    bool IsToRedrawButtons; // +0x14D6
    int AnimFrame;         // +0x14F8 RADAR.SHP frame
    int AnimStart;         // +0x14FC system time of the last step (-1: none)
    int AnimRate;          // +0x1500
    int AnimLeft;          // +0x1504
};

// The sidebar's screen globals (defined in Sidebar.cpp; the tactical
// rectangle is set by DisplayClass::Set_View_Dimensions 0x00498C80).
extern Rect TacticalRect;         // 0x00839630 the tactical view on the screen
extern Rect SidebarRect;          // 0x00839620 the sidebar column (strips area: Y 0x9E)
extern ConvertClass *SidebarDrawer;  // 0x008323CC SIDEBAR.PAL on the primary
extern bool SidebarNeedsBlit;     // 0x00ABCD84 the sidebar surface changed
extern int StripHeight;           // 0x00ABCD70 the cameo strip's height (rows * 0x32)

// The radar's buttons and gadget (statics of Radar.CPP).
extern ShapeButtonClass RadarDiplomacyButton;  // 0x00AB63E8 ID 0xF2 DIPLOBTN.SHP
extern ShapeButtonClass RadarOptionsButton;    // 0x00AB6380 ID 0xF3 OPTBTN.SHP
extern GadgetClass RadarGadget;                // 0x00AB6478 (the mini map's input area)
extern SHPStruct *RadarShape;                  // 0x00AB64A0 RADAR.SHP (UIRadar)

#endif
