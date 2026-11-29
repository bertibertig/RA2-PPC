// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// DisplayClass of game.exe 1.006 (Display.cpp): so far the map part of its
// Read_INI. The port has no display layers yet; the function is a
// MapClass member (Map.h) until DisplayClass exists.

#include "Map.h"
#include "Mouse.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "Ccini.h"
#include "Externs.h"
#include "House.h"
#include "Layer.h"
#include "Techno.h"
#include "IsometricTileType.h"
#include "Scenario.h"
#include "Session.h"
#include "Tactical.h"
#include "Theater.h"
#include "Type.h"
#include "Wwmous.h"
#include "Xstraw.h"
#include "Zbuffer.h"
#include "Options.h"
#include "ra2_platform.h"

namespace {

// The exe unpacks into a 640 x 400 16-bit buffer surface (0x7D000 bytes).
enum { PACK_BUFFER = 0x7D000 };

} // namespace

// game.exe 0x0049CFD0 (DisplayClass vf20, Read_INI; partial)
void MapClass::Read_INI(CCINIClass &ini)
{
    Rect size;
    size.X = 1;
    size.Y = 1;
    size.Width = 0x32;
    size.Height = 0x32;
    size = ini.Get_Rect("Map", "Size", size);
    Init_Cells();
    Set_Map_Dimensions(size, true, 0);

    // [Map] Level and Fill: every cell gets the fill tile (ClearTile of the
    // theater read before, WaterSet for "Water") and the level added.
    int level = ini.Get_Int("Map", "Level", 0);
    int fill = TheaterTileSets[TS_CLEAR_TILE];
    char text[0x20];
    ini.Get_String("Map", "Fill", "Clear", text, sizeof(text));
    if (_stricmp(text, "Water") == 0)
        fill = TheaterTileSets[TS_WATER_SET];
    Iterator_Reset();
    for (CellClass *cell = Iterator_Next(); cell != 0; cell = Iterator_Next()) {
        cell->IsoTileTypeIndex = fill;
        cell->SubTile = 0;
        cell->Level = (signed char)(cell->Level + level);
    }

    // 0x0046ACB0: [Map] Theater by name (default TEMPERATE).
    ini.Get_String("Map", "Theater", "", text, sizeof(text));
    TheaterType theater = Theater_From_Name(text);
    if (theater == THEATER_NONE)
        theater = THEATER_TEMPERATE;
    Scen.Theater = theater;
    RA2Log("unported: GScreenClass::vf6 (0x004E0960, the display's theater init)");
    Session_Loading_Progress(0x3F);
    Call_Back();
    int uniqueid = Scen.UniqueID;
    TerrainTypeClass::Init(theater);
    if (Scen.Theater == LastTheater)
        IsometricTileType_Reset_Usage();
    else
        IsometricTileType_Init(theater, true);
    Scen.UniqueID = uniqueid + 10000;
    OverlayTypeClass::Init(theater);
    BuildingTypeClass::Init(theater);
    AnimTypeClass::Init(theater);
    SmudgeTypeClass::Init(theater);
    RA2Log("unported: 0x00710840 (a further type theater init)");
    Session_Loading_Progress(0x41);
    Call_Back();

    Scen.Read_Waypoints(ini);
    if (!Scen.Is_Waypoint_Valid(Scen.HomeCell)) {
        CellStruct home;
        home.X = home.Y = (short)((MapSize.Height + MapSize.Width) / 2);
        Scen.Set_Waypoint(Scen.HomeCell, home);
    }
    Scen.ViewCell = Scen.Get_Waypoint(Scen.Variables[0].Value ? Scen.AltHomeCell : Scen.HomeCell);
    if (TacticalMap != 0) {
        CoordStruct view = {Scen.ViewCell.X * 256 + 128, Scen.ViewCell.Y * 256 + 128, 0};
        TacticalMap->Set_Tactical_Position(view);
    }
    if (ini.Entry_Count("CellTags") > 0)
        RA2Log("unported: [CellTags] (%d, TagClass)", ini.Entry_Count("CellTags"));
    Session_Loading_Progress(0x43);
    Call_Back();

    unsigned char *packed = new unsigned char[PACK_BUFFER];
    static char const *const oldpacks[4] = {"IsoMapPack", "IsoMapPack2", "IsoMapPack3", "IsoMapPack4"};
    for (int i = 0; i < 4; i++)
        if (ini.Find_Section(oldpacks[i]) != 0)
            RA2Log("unported: [%s] (0x0054DCC0 family)", oldpacks[i]);
    int cells = 0;
    int length = ini.Get_UUBlock("IsoMapPack5", packed, PACK_BUFFER);
    if (length > 0) {
        BufferStraw straw(packed, length);
        cells = Read_IsoMapPack5(straw);
    }
    delete[] packed;
    RA2Log("IsoMapPack5: %d cells set", cells);
    IsoMapPackCells = cells;
    Session_Loading_Progress(0x44);
    Call_Back();
    // 0x00A40D05 (keep all tiles: the map editor) is false in the game.
    IsometricTileType_Load_Used_Tiles(false, Scen.IsRandom);
    Session_Loading_Progress(0x45);
    Call_Back();
    LocalSize = ini.Get_Rect("Map", "LocalSize", MapSize);
    RA2Log("unported: RadarClass::SetVisibleRect, 0x0056A8A0");
    LastTheater = Scen.Theater;
}

// game.exe 0x006F1F30
Rect Tactical_Rect_For_Screen(void)
{
    int x = (!Options.SidebarOnRight && !ScenarioInit) ? 0xA8 : 0;
    return Make_Rect(x, 0, ScreenRect.Width - 0xA8, ScreenRect.Height - 0x20);
}

// game.exe 0x00498B70. MapClass::One_Time (0x005480D0) and the two
// shapes it loads (0x005956C0: 0x00852614, 0x00852934) are not ported.
void DisplayClass::One_Time(void)
{
    MapClass::One_Time();
    RA2Log("unported: MapClass::One_Time (0x005480D0) and DisplayClass's shapes (0x00852614, "
           "0x00852934)");
    Set_View_Dimensions(Tactical_Rect_For_Screen());
}

// game.exe 0x00499B60
bool DisplayClass::Scroll_Map(int dir, int &distance, bool really)
{
    if (TacticalMap == 0)
        return false;
    if (distance == 0) {
        if (!really)
            return false;
    } else if (!really) {
        return TacticalMap->Can_Scroll(dir) != -1;
    }
    TacticalMap->Scroll(dir, distance);
    return true;
}

// game.exe 0x00498C80. Not ported: SidebarClass's part (0x006A0C50
// family), the tool tip (0x008399B0) and MessageListClass::Init/SetWidth.
void DisplayClass::Set_View_Dimensions(Rect const &rect)
{
    RA2Log("Set_View_Dimensions(%d,%d,%d,%d)", rect.X, rect.Y, rect.Width, rect.Height);
    TacticalRect = rect;
    if (TacticalMap != 0) {
        TacticalMap->Set_View(TacticalRect);
        if (WWMouse != 0)
            WWMouse->Hide_Mouse();
        delete ZBuffer;
        ZBuffer = new ZBufferClass(TacticalRect, 0xFFFF);
        RA2Log("Allocating ZBuffer (%dx%d)", TacticalRect.Width, TacticalRect.Height);
        delete ABuffer;
        ABuffer = new ZBufferClass(TacticalRect, 0x7F);
        RA2Log("Allocating ABuffer (%dx%d)", TacticalRect.Width, TacticalRect.Height);
        if (WWMouse != 0)
            WWMouse->Show_Mouse();
    }
    static bool logged = false;
    if (!logged) {
        logged = true;
        RA2Log("unported: Set_View_Dimensions' sidebar part (0x006A0C50), tool tip and message list");
    }
}

// game.exe 0x0049C670. The exe walks its techno vector (0x00A40C24, the
// constructor order) and takes those out of limbo (+0x76) that belong to
// the player (+0x372, set by TechnoClass vf9 for Owner == PlayerPtr); the
// port walks the logic list, which holds every object out of limbo (the
// sum is the same in any order). C division, Z 0.
void DisplayClass::Center_Map(void)
{
    int count = 0;
    int x = 0;
    int y = 0;
    for (int i = 0; i < Logic.Count(); i++) {
        ObjectClass *object = Logic[i];
        if (!object->Is_Techno() || object->IsInLimbo || PlayerPtr == 0
            || static_cast<TechnoClass *>(object)->House != PlayerPtr) {
            continue;
        }
        x += object->Coord.X;
        y += object->Coord.Y;
        count++;
    }
    if (count == 0) {
        x = PlayerPtr != 0 ? PlayerPtr->StartCoord.X : 0;
        y = PlayerPtr != 0 ? PlayerPtr->StartCoord.Y : 0;
    } else {
        x /= count;
        y /= count;
    }
    CoordStruct center = {x, y, 0};
    Scen.ViewCell.X = (short)(x / 256);
    Scen.ViewCell.Y = (short)(y / 256);
    Scen.AltHomeCell = Scen.HomeCell;
    RA2Log("Center_Map: %d technos, view on %d,%d (cell %d,%d)", count, x, y, Scen.ViewCell.X,
           Scen.ViewCell.Y);
    if (TacticalMap != 0)
        TacticalMap->Set_Tactical_Position(center);
    // Port (check mode): RA2_VIEW_CENTER=<x>,<y> puts the view's centre on
    // that screen point instead (to compare a part of the map with a
    // reference whose view was moved there).
    char const *view = RA2GetEnv("RA2_VIEW_CENTER");
    if (view != 0 && TacticalMap != 0) {
        Point2D at;
        if (sscanf(view, "%d,%d", &at.X, &at.Y) == 2) {
            TacticalMap->Set_View_Center(at);
            RA2Log("RA2_VIEW_CENTER: view centre on %d,%d", at.X, at.Y);
        }
    }
}
