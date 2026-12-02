// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// DisplayClass of game.exe 1.006 (Display.cpp): so far the map part of its
// Read_INI. The port has no display layers yet; the function is a
// MapClass member (Map.h) until DisplayClass exists.

#include "Map.h"
#include "Mouse.h"
#include "Objdraw.h"  // Start_Action_Line_Timer
#include "Tag.h"  // m5.6

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "Ccini.h"
#include "Externs.h"
#include "House.h"
#include "Layer.h"
#include "Logic.h"  // m5.1
#include "Vocclass.h"  // m6.3 (AllowVoice)
#include "Keyboard.h"  // m5.1
#include "Typelist.h"  // m5.1
#include "Production.h"  // m5.4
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
#include "Super.h"  // m5.9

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
    // m5.6: [CellTags] (the tag of each cell).
    Read_Cell_Tags(ini);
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

// ---------------------------------------------------------------------
// Phase 5 m5.1: the player's mouse in the tactical view.

namespace {

// DisplayClass +0x11B4.. (the press point of the band box) and +0x11CB
// (IsRubberBand): the port keeps the press of each button here.
bool LeftPressed = false;
Point2D LeftPress = {0, 0};
bool RightPressed = false;
Point2D RightPress = {0, 0};

// Port: a press and release further apart than this (pixels on either
// axis) is a band box (the exe starts the band in Mouse_Left_Held when
// the pointer moves while held; its threshold is not traced yet).
int const BandThreshold = 4;

bool In_Tactical(Point2D const &client)
{
    return client.X >= 0 && client.Y >= 0 && client.X < TacticalRect.Width
           && client.Y < TacticalRect.Height;
}

// The point AddSelectable (0x006AA510) keeps for an object: its Draw_It
// point (Render_Object's client point of the Render_Coord) plus TacPos.
// The port computes it on demand instead of collecting it per render.
bool Selectable_Point(ObjectClass *object, Point2D &screen)
{
    if (object == 0 || object->IsInLimbo || TacticalMap == 0)
        return false;
    Point2D client;
    if (!TacticalMap->Coords_To_Client(object->Render_Coord(), client))
        return false;
    if (client.X < -0x20 || client.X > TacticalRect.Width + 0x20 || client.Y < -0x20
        || client.Y > TacticalRect.Height + 0x20)
        return false;
    screen.X = client.X + TacticalMap->TacPos.X;
    screen.Y = client.Y + TacticalMap->TacPos.Y;
    return true;
}

bool Is_Players(ObjectClass const *object)
{
    return object != 0 && PlayerPtr != 0 && object->Owner() == PlayerPtr;
}

// game.exe 0x006AA610 with 0x0049C3F0 (inferred names Select_These and
// its filter): the player's selectable objects drawn inside the band.
void Band_Select(Point2D const &a, Point2D const &b, bool shift)
{
    if (!shift)
        Unselect_All();
    int x0 = a.X < b.X ? a.X : b.X;
    int x1 = a.X < b.X ? b.X : a.X;
    int y0 = a.Y < b.Y ? a.Y : b.Y;
    int y1 = a.Y < b.Y ? b.Y : a.Y;
    int count = 0;
    for (int layer = 0; layer < LAYER_COUNT; layer++) {
        for (int i = 0; i < Layers[layer].Count(); i++) {
            ObjectClass *object = Layers[layer][i];
            if (object == 0 || !object->Is_Techno() || !Is_Players(object)
                || object->What_Am_I() == RTTI_BUILDING || !object->Is_Selectable())
                continue;
            Point2D screen;
            if (!Selectable_Point(object, screen))
                continue;
            int cx = screen.X - TacticalMap->TacPos.X;
            int cy = screen.Y - TacticalMap->TacPos.Y;
            if (cx < x0 || cx > x1 || cy < y0 || cy > y1)
                continue;
            // m6.3: 0x0049C47A / 0x006AACF3, only the first object
            // selected answers (AllowVoice off until the band is done).
            if (object->Select()) {
                count++;
                AllowVoice = false;
            }
        }
    }
    AllowVoice = true;  // m6.3: 0x006AAD1B
    RA2Log("Band box %d,%d - %d,%d: %d selected (%d in all)", x0, y0, x1, y1, count,
           CurrentObjects.Count());
}

// game.exe 0x0049E870 (inferred name Click_With): every selected object
// of the player's acts on the click (Active_Click_With on the object, or
// on the cell); only the first one answers with its voice (m6.3:
// AllowVoice 0x007D88D6 off after each object, on again at the end).
int Click_With(ObjectClass *object, CellStruct const &cell, int action)
{
    int acted = 0;
    for (int i = 0; i < CurrentObjects.Count(); i++) {
        ObjectClass *selected = CurrentObjects[i];
        if (!Is_Players(selected))
            continue;
        bool done = object != 0 ? selected->Active_Click_With(action, object)
                                : selected->Active_Click_With(action, cell);
        if (done)
            acted++;
        AllowVoice = false;  // m6.3: 0x0049E972
    }
    AllowVoice = true;  // m6.3: 0x0049E97F
    return acted;
}

// game.exe 0x0049BB20 (DisplayClass vf30, Left_Release; partial): the
// selection actions and the orders. The type selection, the beacons,
// the planning mode and the special actions are not ported.
void Left_Release(CellStruct const &cell, ObjectClass *object, int action)
{
    switch (action) {
    case ACTION_NONE:
        break;
    case ACTION_TOGGLE_SELECT:
        if (object != 0) {
            if (object->IsSelected)
                object->Unselect();
            else
                object->Select();
        }
        break;
    case ACTION_SELECT:
        if (object != 0) {
            Unselect_All();
            object->Select();
        }
        break;
    default: {
        int acted = Click_With(object, cell, action);
        Start_Action_Line_Timer();  // 0x0049BB20 -> 0x006D7990
        RA2Log("Order: action %d at %d,%d to %d of %d selected", action, cell.X, cell.Y, acted,
               CurrentObjects.Count());
        return;
    }
    }
    RA2Log("Select: action %d at %d,%d on %s, %d selected", action, cell.X, cell.Y,
           object != 0 ? object->Name() : "nothing", CurrentObjects.Count());
}

}  // namespace

// game.exe 0x006AA990 (see Display.h). The exe's visibility tests (+0x7D,
// the cloak +0x372 and the shroud 0x0047C2E0) are not ported.
ObjectClass *Object_At(Point2D const &client)
{
    if (TacticalMap == 0)
        return 0;
    int px = TacticalMap->TacPos.X + client.X;
    int py = TacticalMap->TacPos.Y + client.Y;
    ObjectClass *best = 0;
    unsigned nearest = 0xFFFFFFFFu;
    for (int layer = 0; layer < LAYER_COUNT; layer++) {
        for (int i = 0; i < Layers[layer].Count(); i++) {
            ObjectClass *object = Layers[layer][i];
            if (object == 0 || !object->Is_Techno())
                continue;
            Point2D screen;
            if (!Selectable_Point(object, screen))
                continue;
            int dx = screen.X - px;
            int dy = screen.Y - py;
            unsigned distance = (unsigned)(dx * dx + dy * dy);
            if (distance < nearest && distance < 200) {
                nearest = distance;
                best = object;
            }
        }
    }
    if (best != 0)
        return best;
    CellClass *cell = Map[Click_Cell(client)];
    return cell != 0 ? cell->OccupierPtr : 0;
}

// game.exe 0x006A6BD0 (simplified, see Display.h). Screen x = (X - Y) * 30
// / 256, y = (X + Y) * 15 / 256 - level * 15: inverted per level from the
// highest down.
CellStruct Click_Cell(Point2D const &client)
{
    CellStruct result = {0, 0};
    if (TacticalMap == 0)
        return result;
    int sx = TacticalMap->TacPos.X + client.X;
    int sy = TacticalMap->TacPos.Y + client.Y;
    for (int level = 15; level >= 0; level--) {
        int diff = sx * 256 / 30;                   // X - Y
        int sum = (sy + level * 15) * 256 / 15;     // X + Y
        int x = (sum + diff) / 2;
        int y = (sum - diff) / 2;
        if (x < 0 || y < 0)
            continue;
        CellStruct cell = {(short)(x / 256), (short)(y / 256)};
        CellClass *ptr = Map[cell];
        if (level == 0 || (ptr != 0 && ptr->Level == level)) {
            result = cell;
            return result;
        }
    }
    return result;
}

// game.exe 0x00669960 (partial, see Display.h): the selection's first
// object decides; an own selected object or one of another owner than
// the selection's is selected.
int Decide_Action(CellStruct const &cell, ObjectClass *object, bool shift)
{
    if (object != 0 && object->IsInLimbo)
        object = 0;
    if (object != 0 && shift && Is_Players(object) && object->Is_Selectable())
        return ACTION_TOGGLE_SELECT;
    if (CurrentObjects.Count() == 0 || !Is_Players(CurrentObjects[0]))
        return object != 0 && object->Is_Selectable() ? ACTION_SELECT : ACTION_NONE;
    ObjectClass *first = CurrentObjects[0];
    if (object != 0) {
        // The selection's own object asks What_Action (ACTION_SELF: the
        // MCV deploys, a transport unloads).
        if (object->IsSelected && object != first)
            return ACTION_SELECT;
        int action = first->What_Action(object);
        if (action != ACTION_NONE)
            return action;
        if (object->Is_Selectable())
            return ACTION_SELECT;
    }
    return first->What_Action(cell);
}

// game.exe 0x0049B0F0 (see Display.h). The cases of the first switch
// (cell not shrouded); a shrouded cell turns attacks into moves and an
// object nomove into a move when the selection is not an aircraft.
void Mouse_Left_Up(CellStruct const &cell, bool shrouded, ObjectClass *object, int action, bool small)
{
    (void)cell;
    int mouse = MOUSE_NORMAL;
    if (shrouded) {
        switch (action) {
        case ACTION_MOVE:
        case ACTION_ATTACK:
            mouse = MOUSE_CAN_MOVE;
            break;
        case ACTION_NOMOVE:
            mouse = MOUSE_NO_MOVE;
            break;
        case ACTION_SELECT:
        case ACTION_TOGGLE_SELECT:
            mouse = MOUSE_SELECT;
            break;
        default:
            break;
        }
        Map.Set_Default_Mouse(mouse, small);
        return;
    }
    switch (action) {
    case ACTION_MOVE:
        mouse = MOUSE_CAN_MOVE;
        break;
    case ACTION_NOMOVE:
    case 0x36:
        mouse = MOUSE_NO_MOVE;
        break;
    case ACTION_ENTER:
    case ACTION_CAPTURE:
    case 0x0B:
    case 0x23:
        mouse = MOUSE_CAN_ENTER;
        break;
    case ACTION_SELF:
    case 0x34:
        mouse = MOUSE_DEPLOY;
        break;
    case ACTION_ATTACK: {
        // 0x0049B6F5: one techno selected with the target in range.
        ObjectClass *first = CurrentObjects.Count() == 1 ? CurrentObjects[0] : 0;
        if (object != 0 && first != 0 && first->Is_Techno()
            && static_cast<TechnoClass *>(first)->In_Range(object, 0))
            mouse = MOUSE_CAN_ATTACK;
        else
            mouse = MOUSE_FAR_ATTACK;
        break;
    }
    case ACTION_HARVEST:
        mouse = MOUSE_FAR_ATTACK;
        break;
    case ACTION_SELECT:
    case ACTION_TOGGLE_SELECT:
    case 0x3D:
        mouse = MOUSE_SELECT;
        break;
    case 0x0A:
        mouse = 0x22;
        break;
    case ACTION_SELL:
        mouse = MOUSE_SELL;
        break;
    case ACTION_SELL_UNIT:
        mouse = MOUSE_SELL_UNIT;
        break;
    case ACTION_NO_SELL:
        mouse = MOUSE_NO_SELL;
        break;
    case ACTION_NO_REPAIR:
    case 0x20:
        mouse = 0x23;
        break;
    case ACTION_SABOTAGE:
    case 0x37:
    case 0x38:
    case 0x40:
        mouse = 0x34;
        break;
    case 0x11: case 0x1B: case 0x21: case 0x22: case 0x2A: case 0x2B: case 0x2C:
    case 0x2D: case 0x2E: case 0x2F: case 0x31: case 0x32: case 0x33:
        mouse = 0x3C;
        break;
    case 0x14:
        mouse = 0x35;
        break;
    case 0x1C:
        return;  // the shape stays
    case 0x1D:
        mouse = 0x21;
        break;
    case ACTION_NODEPLOY:
        mouse = MOUSE_NO_DEPLOY;
        break;
    case 0x1F:
    case 0x24:
        mouse = MOUSE_NO_ENTER;
        break;
    case 0x25:
        mouse = 0x39;
        break;
    case 0x26:
        mouse = 0x32;
        break;
    case 0x27:
    case 0x28:
        mouse = 0x3A;
        break;
    case 0x29:
    case 0x41:
        mouse = 0x2F;
        break;
    case 0x35:
        mouse = 0x26;
        break;
    case 0x39:
        mouse = 0x3B;
        break;
    case 0x3C:
        mouse = 0x4E;
        break;
    default:
        // 0x1A and 0x3E/0x3F (the superweapons' own pointers,
        // 0x006F6740/0x006F6730) are not ported.
        break;
    }
    Map.Set_Default_Mouse(mouse, small);
}

// game.exe 0x0066A290's pointer part (see Display.h)
void Display_Mouse_Over(Point2D const &mouse)
{
    if (LeftPressed || RightPressed)
        return;
    Point2D client;
    client.X = mouse.X - TacticalRect.X;
    client.Y = mouse.Y - TacticalRect.Y;
    if (!In_Tactical(client) || TacticalMap == 0
        || (PlayerPtr != 0 && PlayerPtr->Production.PendingType != -1)) {
        Map.Set_Default_Mouse(MOUSE_NORMAL, false);
        return;
    }
    ObjectClass *object = Object_At(client);
    CellStruct cell = Click_Cell(client);
    CellClass *ptr = Map[cell];
    bool shrouded = ptr != 0 && (ptr->SightFlags & SIGHT_REVEALED) == 0;
    Mouse_Left_Up(cell, shrouded, object, Decide_Action(cell, object, false), false);
}

void Display_Mouse_Key(unsigned key, int x, int y)
{
    bool release = (key & WWKEY_RLS_BIT) != 0;
    unsigned low = key & 0xFF;
    Point2D client;
    client.X = x - TacticalRect.X;
    client.Y = y - TacticalRect.Y;
    RA2Log("Mouse key %04X at %d,%d (tactical %d,%d) TacPos %d,%d", key, x, y, client.X, client.Y,
           TacticalMap ? TacticalMap->TacPos.X : 0, TacticalMap ? TacticalMap->TacPos.Y : 0);
    // m5.4: the sidebar's cameos and tabs, the placement mode's cancel.
    if (Production_Mouse_Key(key, x, y))
        return;
    if (low == VK_LBUTTON) {
        if (!release) {
            LeftPressed = In_Tactical(client);
            LeftPress = client;
            return;
        }
        if (!LeftPressed)
            return;
        LeftPressed = false;
        bool shift = (GetKeyState(VK_SHIFT) & 0x8000) != 0;
        int dx = client.X - LeftPress.X;
        int dy = client.Y - LeftPress.Y;
        if (dx > BandThreshold || dx < -BandThreshold || dy > BandThreshold || dy < -BandThreshold) {
            Band_Select(LeftPress, client, shift);
            return;
        }
        if (!In_Tactical(client))
            return;
        ObjectClass *object = Object_At(client);
        CellStruct cell = Click_Cell(client);
        if (Production_Place_Click(cell))  // m5.4: placement mode
            return;
        if (Special_Target_Click(cell))  // m5.9: the superweapon's target
            return;
        Left_Release(cell, object, Decide_Action(cell, object, shift));
    } else if (low == VK_RBUTTON) {
        // The right button (Right_Press/Right_Release, the left-click
        // interface of the original): a click without moving unselects.
        if (!release) {
            RightPressed = In_Tactical(client);
            RightPress = client;
            return;
        }
        if (!RightPressed)
            return;
        RightPressed = false;
        if (Special_Target_Cancel())  // m5.9
            return;
        int dx = client.X - RightPress.X;
        int dy = client.Y - RightPress.Y;
        if (dx > BandThreshold || dx < -BandThreshold || dy > BandThreshold || dy < -BandThreshold)
            return;
        if (CurrentObjects.Count() > 0) {
            Unselect_All();
            RA2Log("Right click: selection cleared");
        }
    }
}

// Port test aid: RA2_LIST_SELECTABLE=1 logs the screen points of the
// player's selectable objects once (the autotests click them).
void Log_Selectable_Points(void)
{
    char const *value = RA2GetEnv("RA2_LIST_SELECTABLE");
    if (value == 0 || atoi(value) == 0 || TacticalMap == 0)
        return;
    for (int layer = 0; layer < LAYER_COUNT; layer++) {
        for (int i = 0; i < Layers[layer].Count(); i++) {
            ObjectClass *object = Layers[layer][i];
            Point2D screen;
            if (!Is_Players(object) || !object->Is_Selectable() || !Selectable_Point(object, screen))
                continue;
            RA2Log("Selectable: %s at screen %d,%d", object->Name(),
                   screen.X - TacticalMap->TacPos.X + TacticalRect.X,
                   screen.Y - TacticalMap->TacPos.Y + TacticalRect.Y);
        }
    }
}
