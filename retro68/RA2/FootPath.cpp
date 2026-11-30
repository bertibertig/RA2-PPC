// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// FootClass path glue of game.exe 1.006 (Foot.cpp in the exe:
// UpdatePathfinding 0x004C3000, FindPath 0x004BB350). The path finder
// itself is AStar.cpp, the zone tables MapZones.cpp. m5.2 (movement).

#include "Foot.h"

#include <windows.h>
#include <stdlib.h>
#include <string.h>

#include "AStar.h"
#include "Combat.h"
#include "House.h"
#include "Infantry.h"
#include "Locomotion.h"
#include "Map.h"
#include "MapZones.h"
#include "Matrix3d.h"
#include "Mouse.h"
#include "Rules.h"
#include "Type.h"
#include "Unit.h"
#include "ra2_platform.h"
#include "ra2_prof.h"

namespace {

enum {
    PATH_BUFFER = 2000      // UpdatePathfinding's stack buffer (esp+0x6C)
};

// UpdatePathfinding's direction buffer (int[2000] on the exe's stack;
// static here: the Mac's stack is small).
int PathBuffer[PATH_BUFFER];

double const PathDelayFrames = 900.0;   // 0x0079B608 minutes -> frames

// FootClass vtable +0x4C (game.exe 0x004CA6F0, inferred name
// Head_To_Coord): the tube's exit centre while in a tube (tubes are not
// ported), else the locomotor's Head_To_Coord, else (the empty coord)
// the object's coordinate.
CoordStruct Foot_Head_To_Coord(FootClass *foot)
{
    if (foot->TubeIndex >= 0) {
        static bool logged = false;
        if (!logged) {
            logged = true;
            RA2Log("unported: FootClass 0x004CA6F0 in a tube (TubeIndex %d)", foot->TubeIndex);
        }
    }
    if (foot->Locomotor == 0)
        return foot->Center_Coord();
    CoordStruct c = foot->Locomotor->Head_To_Coord();
    if (c.X == 0 && c.Y == 0 && c.Z == 0)
        return foot->Center_Coord();
    return c;
}

int Abs_Int(int value)
{
    return value < 0 ? -value : value;
}

}  // namespace

// game.exe 0x004C3000. NearByLocation (0x005502E0: a free cell near a
// destination taken by an own standing object or a building) and the
// trains' followers are not ported yet; teams do not exist yet.
bool FootClass::Update_Pathfinding(CellStruct dest, int keep, int mode)
{
    RA2ProfScope prof(RA2_PROF_PATH);
    if (keep == 0)
        PathDirections[0] = PATH_END;
    CoordStruct dc = Make_Coord(dest.X * 256 + 0x80, dest.Y * 256 + 0x80, 0);
    if (!Is_Destination_Reachable(dc)) {
        PathDirections[0] = PATH_END;
        return false;
    }
    CoordStruct here = Center_Coord();
    int dx = here.X - (dest.X * 256 + 0x80);
    int dy = here.Y - (dest.Y * 256 + 0x80);
    int dz = here.Z;
    // fild x3, squared in the x87: (dz^2 + dy^2) + dx^2, exact in double.
    double dd = (double)dz * (double)dz + (double)dy * (double)dy + (double)dx * (double)dx;
    int dist = Ftol_Int((double)Fast_Sqrt(dd));
    int close = Rule.CloseEnough;   // a team's Team_Close_Enough 0x006BE6A0 with teams
    TechnoTypeClass const *type = Techno_Type_Class();
    bool train = type->IsTrain;
    MoveType mc = Can_Enter_Cell(Map[dest], -1, -1, 0, true);
    if (mc == MOVE_TEMP) {
        if (dist > close && !train) {
            static bool logged = false;
            if (!logged) {
                logged = true;
                RA2Log("unported: MapClass::NearByLocation 0x005502E0 (a destination taken by an own object)");
            }
        }
    } else if (mc == MOVE_NO && !train) {
        // A building on the destination: NearByLocation (not ported).
    }
    Mark(MARK_UP);
    if (keep == 0)
        PathDirections[0] = PATH_END;
    PathType *path = Find_Path(dest, PathBuffer, PATH_BUFFER, 0, keep, mode);
    if (path != 0 && path->Cost != 0) {
        // vtable +0x4C4 with a copy of the result (0x0041B540: empty).
        int n = path->Length;
        if (n > PATH_LENGTH - keep)
            n = PATH_LENGTH - keep;
        if (n > 0)
            memcpy(&PathDirections[keep], PathBuffer, sizeof(int) * (size_t)n);
    }
    Mark(MARK_DOWN);
    // {Frame, (stack garbage), 0}
    PathDelayTimer.Start_At(0);
    // A train's followers re-plan behind it (UnitClass +0x5B0): not
    // ported (no trains).
    if (path != 0) {
        CurrentMapCoords = Get_Cell();
        return true;
    }
    PathDelayTimer.Start_At(Ftol_Int(Rule.PathDelay * PathDelayFrames));
    Stop_Driver();
    CellStruct loc = Coord_Cell(Coord);
    int cx = Abs_Int(loc.X - dest.X);
    int cy = Abs_Int(loc.Y - dest.Y);
    int cheb = cx > cy ? cx : cy;
    if (cheb > 1 || (!OnBridge && (Map[dest]->Flags & 0x100))) {
        // With a team: TeamClass::LiberateMember 0x006B8FB0 (no teams).
        Assign_Destination(0, true);
        Assign_Target(0);
        // vtable +0x1D0 (QueueMission 0x00594CB0); the port's
        // Assign_Mission. The AI fallback cell (House 0x004EB270 when
        // 0x00A3D298 is set) is not ported.
        if (House == 0 || !House->Is_Human())
            Assign_Mission(MISSION_AREA_GUARD);
        else
            Assign_Mission(MISSION_GUARD);
    }
    return false;
}

// game.exe 0x004BB350: from the cell the object heads for, advanced by
// the first `keep` directions of the current path.
PathType *FootClass::Find_Path(CellStruct dest, int *buffer, int maxsteps, int unused, int keep, int mode)
{
    CoordStruct c = Foot_Head_To_Coord(this);
    CellStruct start = Coord_Cell(c);
    if (buffer == 0)
        return 0;
    start = Walk_Path(start, keep, PathDirections);
    return AStar.Find_Path(&start, &dest, this, buffer, -1, -1, mode);
}

// ---------------------------------------------------------------------
// m5.2-P: temporary self-test (RA2_PATH_TEST set; removed once the
// owner's RA2_MOVE_TEST harness covers it). After the map is loaded
// (MapZones' build in Read_Scenario) the reference orders of
// m52/ref/README.md (MP06T2, the player's start units) are planned and
// the directions logged next to the expected ones; then the host time per
// FootClass::Find_Path.

namespace {

FootClass *Find_Foot(char const *name, int x, int y, int lx, int ly)
{
    FootClass *any = 0;
    for (int i = 0; i < Foots.Count(); i++) {
        FootClass *foot = Foots[i];
        if (foot == 0 || foot->IsInLimbo || foot->House != PlayerPtr)
            continue;
        if (strcmp(foot->Name(), name) != 0)
            continue;
        CellStruct cell = foot->Get_Cell();
        if (cell.X != x || cell.Y != y)
            continue;
        if (lx >= 0 && (foot->Coord.X & 0xFF) == lx && (foot->Coord.Y & 0xFF) == ly)
            return foot;
        if (any == 0)
            any = foot;
    }
    return any;
}

void Log_Path(char const *what, FootClass *foot, bool ok, char const *expected)
{
    char text[200];
    int pos = 0;
    text[0] = 0;
    for (int i = 0; i < PATH_LENGTH && pos < (int)sizeof(text) - 8; i++) {
        pos += wsprintfA(text + pos, i == 0 ? "%d" : ",%d", foot->PathDirections[i]);
        if (foot->PathDirections[i] == PATH_END)
            break;
    }
    bool match = strcmp(text, expected) == 0;
    RA2LogAlways("PATHTEST %s: %s path=%s expected=%s %s", what, ok ? "found" : "none", text, expected,
                 match ? "MATCH" : "DIFF");
}

// The corridor of the last search and the zone grid around it.
void Log_Corridor(int x0, int y0, int x1, int y1)
{
    for (int l = 2; l >= 0; l--) {
        char text[400];
        int pos = 0;
        text[0] = 0;
        for (int i = 0; i < AStar.PassCount[l] && i < 40 && pos < 380; i++)
            pos += wsprintfA(text + pos, " %d", AStar.Passability[l][i]);
        RA2LogAlways("PATHTEST corridor L%d (%d):%s", l, AStar.PassCount[l], text);
    }
    for (int l = 0; l < 3; l++)
        for (int y = y0; y <= y1; y++) {
            char text[400];
            int pos = wsprintfA(text, "L%d y=%d:", l, y);
            for (int x = x0; x <= x1 && pos < 380; x++) {
                ZoneCellRecord const &r = ZoneCells[Map_Cell_Number(Make_Cell(x, y))];
                CellClass *cell = Map[Make_Cell(x, y)];
                pos += wsprintfA(text + pos, " %4d%c%d", r.Zone[l], "0123456789"[cell->Passability & 7],
                                 cell->TerrainAround);
            }
            RA2LogAlways("PATHTEST grid %s", text);
        }
    for (int y = y0; y <= y1; y++) {
        char text[200];
        int pos = wsprintfA(text, "y=%d:", y);
        for (int x = x0; x <= x1 && pos < 180; x++) {
            char kind = '.';
            for (ObjectClass *o = Map[Make_Cell(x, y)]->OccupierPtr; o != 0; o = o->Next) {
                RTTIType r = o->What_Am_I();
                kind = r == RTTI_TERRAIN ? 'T' : r == RTTI_INFANTRY ? 'I' : r == RTTI_UNIT ? 'U' : 'O';
            }
            pos += wsprintfA(text + pos, " %c", kind);
        }
        RA2LogAlways("PATHTEST objects %s", text);
    }
}

// The neighbour count (+0x122) a foot keeps around its cell (FootClass
// Unlimbo 0x004C5E40, Per_Cell_Process 0x004C7220, Limbo 0x004C9BD0); the
// test moves objects without walking, so it shifts the counts itself.
void Shift_Around(int x, int y, int delta)
{
    static signed char const ax[8] = {0, 1, 1, 1, 0, -1, -1, -1};
    static signed char const ay[8] = {-1, -1, 0, 1, 1, 1, 0, -1};
    for (int i = 0; i < 8; i++) {
        CellClass *n = Map[Make_Cell(x + ax[i], y + ay[i])];
        n->TerrainAround = (unsigned char)(n->TerrainAround + delta);
    }
}

// Moves a foot as a walk would have (occupation and neighbour count), or
// takes it off the map (x < 0) as its death did.
void Relocate(FootClass *foot, int x, int y, int lx, int ly)
{
    foot->Mark(MARK_UP);
    Shift_Around(foot->LastMapCoords.X, foot->LastMapCoords.Y, -1);
    if (x < 0)
        return;
    foot->Set_Coord(Make_Coord(x * 256 + lx, y * 256 + ly, foot->Coord.Z));
    foot->Mark(MARK_DOWN);
    foot->LastMapCoords = Make_Cell(x, y);
    Shift_Around(x, y, 1);
}

void Time_Find_Path(char const *what, FootClass *foot, CellStruct dest)
{
    int const rounds = 2000;
    DWORD start = GetTickCount();
    for (int i = 0; i < rounds; i++)
        foot->Find_Path(dest, PathBuffer, PATH_BUFFER, 0, 0, 0);
    DWORD took = GetTickCount() - start;
    RA2LogAlways("PATHTEST %s: %d x Find_Path in %lu ms = %lu us each", what, rounds, (unsigned long)took,
                 (unsigned long)(took * 1000UL / rounds));
}

}  // namespace

void Path_Self_Test(void)
{
    char const *env = RA2GetEnv("RA2_PATH_TEST");
    if (env == 0 || *env == 0)
        return;
    Combat_Chop chop;
    RA2LogAlways("PATHTEST start (Frame %d)", Frame);
    // Order 1: MTNK (67,37) -> (73,47).
    FootClass *tank = Find_Foot("MTNK", 67, 37, -1, -1);
    if (tank != 0) {
        bool ok = tank->Update_Pathfinding(Make_Cell(73, 47), 0, 0);
        Log_Path("order 1 MTNK (67,37)->(73,47)", tank, ok, "2,3,3,3,3,3,4,4,4,4,4,-1");
        Time_Find_Path("order 1", tank, Make_Cell(73, 47));
        // It left (and was destroyed) before the next orders: off the
        // map for the next searches, its neighbour count gone.
        Relocate(tank, -1, -1, 0, 0);
    } else {
        RA2LogAlways("PATHTEST order 1: no MTNK at (67,37)");
    }
    // Order 2: E1 (71,41) spot (192,64) -> (65,35).
    FootClass *gi = Find_Foot("E1", 71, 41, 192, 64);
    if (gi != 0) {
        bool ok = gi->Update_Pathfinding(Make_Cell(65, 35), 0, 0);
        Log_Path("order 2 E1 (71,41)->(65,35)", gi, ok, "7,7,7,7,7,7,-1");
        Time_Find_Path("order 2", gi, Make_Cell(65, 35));
        // Order 3: the same E1 from (65,35) (spot (192,64)) -> (70,47),
        // around TREE11 on (69,45).
        // The reference's state at the order (trace2.csv frame 19763): it
        // walked there; of the other GIs one went from (71,41) to (71,43)
        // (spot (192,192)), the one on (75,42) died.
        Relocate(gi, 65, 35, 192, 64);
        FootClass *other = Find_Foot("E1", 71, 41, -1, -1);
        if (other != 0 && other != gi)
            Relocate(other, 71, 43, 192, 192);
        FootClass *dead = Find_Foot("E1", 75, 42, -1, -1);
        if (dead != 0)
            Relocate(dead, -1, -1, 0, 0);
        ok = gi->Update_Pathfinding(Make_Cell(70, 47), 0, 0);
        Log_Path("order 3 E1 (65,35)->(70,47)", gi, ok, "4,4,3,3,3,3,3,4,4,4,4,4,-1");
        if (RA2GetEnv("RA2_PATH_DEBUG") != 0)
            Log_Corridor(62, 33, 73, 48);
        Time_Find_Path("order 3", gi, Make_Cell(70, 47));
    } else {
        RA2LogAlways("PATHTEST order 2: no E1 at (71,41)");
    }
    RA2LogAlways("PATHTEST end");
}
