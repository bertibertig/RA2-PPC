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
#include "Team.h"  // m5.5
#include "HouseAI.h"  // skirmish-ai gather pass (AI_Verbose)

extern int Frame;  // 0x00A40D2C (Conquer.cpp)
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
        if (AI_Verbose())  // skirmish-ai gather pass: RA2_AI_LOG
            RA2Log("PATHFAIL frame %d %s %ld %d,%d -> %d,%d unreachable", Frame,
                   Techno_Type_Class() != 0 ? Techno_Type_Class()->ID : "?", (long)UniqueID, Get_Cell().X,
                   Get_Cell().Y, dest.X, dest.Y);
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
    PathDelayTimer.Set(0);
    // A train's followers re-plan behind it (UnitClass +0x5B0): not
    // ported (no trains).
    if (path != 0) {
        CurrentMapCoords = Get_Cell();
        return true;
    }
    PathDelayTimer.Set(Ftol_Int(Rule.PathDelay * PathDelayFrames));
    if (AI_Verbose())  // skirmish-ai gather pass: RA2_AI_LOG
        RA2Log("PATHFAIL frame %d %s %ld %d,%d -> %d,%d no path", Frame,
               Techno_Type_Class() != 0 ? Techno_Type_Class()->ID : "?", (long)UniqueID, Get_Cell().X, Get_Cell().Y,
               dest.X, dest.Y);
    Stop_Driver();
    CellStruct loc = Coord_Cell(Coord);
    int cx = Abs_Int(loc.X - dest.X);
    int cy = Abs_Int(loc.Y - dest.Y);
    int cheb = cx > cy ? cx : cy;
    if (cheb > 1 || (!OnBridge && (Map[dest]->Flags & 0x100))) {
        // With a team: TeamClass::LiberateMember 0x006B8FB0.
        // m5.5: the AI's teams (a member that cannot get there leaves).
        TeamClass *team = Team_Of(this);
        if (team != 0)
            team->Liberate_Member(this);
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
