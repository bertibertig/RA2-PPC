// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// ShipLocomotionClass of game.exe 1.006 (see ShipLocomotion.h: the
// exe's second copy of DriveLocomotionClass; only Process differs).
//
// Not ported (as in DriveLocomotion.cpp): unit +0x5B9 (held by a
// transport; the m5.7 owner's cargo), the piggyback interface and the
// save stream.

#include "ShipLocomotion.h"

#include "Anim.h"
#include "Cell.h"
#include "Combat.h"
#include "Foot.h"
#include "Ftimer.h"
#include "Map.h"
#include "Mouse.h"
#include "Type.h"
#include "MapZones.h"
#include "ra2_platform.h"

#include <stdio.h>
#include <string.h>

namespace {

bool Ship_Is_Empty(CoordStruct const &c)
{
    return c.X == 0 && c.Y == 0 && c.Z == 0;
}

// Port only (a test, not in the exe): RA2_SHIP_ORDER="F:x,y:dx,dy[;...]"
// gives the ship standing on cell (x,y) at frame F the player's move
// order to cell (dx,dy) (Player_Assign_Mission, a MEGAMISSION event
// through the event queue as a mouse order would make it). ALL01T's
// dreadnoughts never move by themselves in the opening (ra2ref: mission
// Attack from frame 3, no motion in 700 frames), so phase5-ship uses it
// to drive them. Without the variable nothing happens.
void Ship_Test_Order(FootClass *foot)
{
    static int enabled = -1;
    static char spec[256];
    if (enabled < 0) {
        char const *v = RA2GetEnv("RA2_SHIP_ORDER");
        enabled = v != 0 && v[0] != 0;
        if (enabled) {
            strncpy(spec, v, sizeof(spec) - 1);
            spec[sizeof(spec) - 1] = 0;
        }
    }
    if (!enabled)
        return;
    CellStruct here = foot->Get_Cell();
    char const *p = spec;
    while (*p != 0) {
        int f = 0, x = 0, y = 0, dx = 0, dy = 0;
        if (sscanf(p, "%d:%d,%d:%d,%d", &f, &x, &y, &dx, &dy) == 5 && f == Frame && here.X == x &&
            here.Y == y) {
            CellStruct dest = Make_Cell(dx, dy);
            CellClass *cell = Map[dest];
            TechnoTypeClass const *type = foot->Techno_Type_Class();
            RA2Log("Ship test: frame %d %s %ld (%d,%d) -> (%d,%d) land %d zone %u/%u", Frame,
                   foot->Name(), foot->UniqueID, x, y, dx, dy, cell->LandType,
                   Map_Movement_Zone_Type(here, type->MovementZone, false),
                   Map_Movement_Zone_Type(dest, type->MovementZone, false));
            foot->Player_Assign_Mission(MISSION_MOVE, 0, cell, 0);
        }
        char const *next = strchr(p, ';');
        if (next == 0)
            break;
        p = next + 1;
    }
}

} // namespace

// game.exe 0x006765B0. Drive's Process (0x004A05F0) without the chase
// of an infantry NavCom between two tracks; the wake every 8th frame
// and only for a type that is not Underwater.
bool ShipLocomotionClass::Process(void)
{
    Combat_Chop chop;
    FootClass *foot = Owner;
    Ship_Test_Order(foot);  // port only (RA2_SHIP_ORDER)

    int slope = Map[foot->Get_Cell()]->SlopeIndex;
    if (slope != CurrentRamp) {
        PreviousRamp = CurrentRamp;
        CurrentRamp = slope;
        SlopeTimerStart = Frame;
        SlopeTimerLeft = 3;
        SlopeRate = 3;
    }

    if (TrackNumber != -1 && IsDriving) {
        if (While_Moving(false) || !foot->IsActive)
            return false;
        // Unit +0x5B9 (inferred: held by a transport) is not ported.
        if (TrackNumber == -1 && (Is_Moving() || foot->PathDirections[0] != PATH_END)) {
            bool out = false;
            Start_Of_Move(out, true, false);
            if (out || !foot->IsActive)
                return false;
            While_Moving(true);
            if (!foot->IsActive)
                return false;
        }
    } else {
        if (foot->NavCom != 0 && foot->NavCom->What_Am_I() == RTTI_CELL) {
            CellStruct here = foot->Get_Cell();
            CellStruct nav = static_cast<CellClass *>(foot->NavCom)->MapCoords;
            if (here.X == nav.X && here.Y == nav.Y) {
                Arrived();
                return false;
            }
        }
        if (foot->Mission == MISSION_GUARD && !IsDriving && !Ship_Is_Empty(DestinationCoord) &&
            foot->Coord == DestinationCoord) {
            Arrived();
            return false;
        }
        if (foot->PrimaryFacing.Is_Rotating()) {
            IsRotating = true;
        } else {
            bool run = true;
            if (IsRotating) {
                IsRotating = false;
                foot->Per_Cell_Process(PCP_ROTATION);
                if (!foot->IsActive || foot->IsInLimbo || foot->IsFallingDown)
                    return false;
            }
            if (foot->Mission == MISSION_GUARD && !Is_Moving())
                run = false;
            else if (foot->Mission == (MissionType)0x10)   // Unload
                run = false;
            else if (!Is_Moving() && foot->PathDirections[0] == PATH_END) {
                if (foot->IsSinking) {
                    Stop_Driver();
                    TargetSpeed = 0.0;
                } else if (foot->NavCom != 0) {
                    Move_To(foot->NavCom->Destination_Coord(foot));
                }
                run = false;
            } else if (foot->IsWithinUsableArea && foot->Mission != MISSION_ENTER && Is_Moving() &&
                       !foot->Is_Destination_Reachable(DestinationCoord)) {
                Stop_Driver();
                Arrived();
                run = false;
            }
            if (run) {
                bool out = false;
                Start_Of_Move(out, true, false);
                if (out || !foot->IsActive)
                    return false;
                While_Moving(false);
                if (!foot->IsActive)
                    return false;
            }
        }
    }

    // The wake on water (Frame % 8; Drive: % 10), not under water.
    if (Is_Moving_Now() && Frame % 8 == 0) {
        TechnoTypeClass const *type = foot->Techno_Type_Class();
        if (!type->Underwater && !foot->OnBridge && Map[foot->Get_Cell()]->LandType == LAND_WATER &&
            CombatRules.Wake != 0)
            new AnimClass(CombatRules.Wake, foot->Coord, 0, 1, 0x600, 0);
    }
    if (Ship_Is_Empty(DestinationCoord) && Ship_Is_Empty(HeadToCoord) &&
        foot->PathDirections[0] == PATH_END && foot->SpeedPercentage > 0.0)
        foot->Set_Speed(0.0);
    return Is_Moving();
}
