// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// DisplayClass of game.exe 1.006 (Display.cpp): so far the map part of its
// Read_INI. The port has no display layers yet; the function is a
// MapClass member (Map.h) until DisplayClass exists.

#include "Map.h"
#include "Mouse.h"

#include <string.h>

#include "Ccini.h"
#include "Externs.h"
#include "IsometricTileType.h"
#include "Scenario.h"
#include "Session.h"
#include "Theater.h"
#include "Type.h"
#include "Xstraw.h"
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
    Init_Clear();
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
    RA2Log("unported: TacticalClass::SetTacticalPosition (%d, %d)", Scen.ViewCell.X, Scen.ViewCell.Y);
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
