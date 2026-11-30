// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// m5.7-transport: the FootClass (and two TechnoClass) parts of ground
// transports, passengers and Scatter (game.exe 1.006 Foot.cpp and
// Techno.CPP). The class parts are in the "m5.7-transport" blocks of
// Unit.cpp (UnitClass::Scatter, Receive_Message, the transport's
// Mission_Unload) and Infantry.cpp (InfantryClass::Scatter, the radio part
// of Assign_Destination, the entering part of Per_Cell_Process).
//
// The passenger conversation (all through RadioClass::Transmit_Message,
// docs: findings "Transports and Scatter (m5.7)"):
//   1. the MISSION_ENTER order sets the transport as the destination;
//      InfantryClass::Assign_Destination says HELLO (both take the other
//      into a contact slot) and DOCKING ("may I enter?");
//   2. the transport (UnitClass::Receive_Message DOCKING) checks
//      Passengers=, Size= and SizeLimit=, asks ARE_YOU_FREE and sends
//      COME_HERE with itself as param: the passenger heads for it
//      (a transport in another zone or on water drives to the passenger);
//   3. Mission_Enter repeats DOCKING every Normal_Delay frames;
//   4. in the transport's cell (InfantryClass::Per_Cell_Process) the
//      passenger asks CAN_LOAD, goes into limbo (OVER_OUT to its contacts)
//      and into the transport's PassengersClass;
//   5. a second passenger that finds the transport busy (a contact) keeps
//      it as QueueUpToEnter (+0x3F8), moves near it and says HELLO every
//      frame (Enter_Queue_AI) until the transport is free.
// MISSION_UNLOAD of the transport (Unit.cpp) turns it (the unload facing,
// vtable +0x2D8) and puts one passenger a mission round onto a free
// neighbour cell (two cells away first), each with a move order there.

#include "Foot.h"

#include "Cell.h"
#include "House.h"
#include "Locomotion.h"
#include "Map.h"
#include "MapZones.h"
#include "Mouse.h"
#include "Rules.h"
#include "Scenario.h"
#include "Type.h"
#include "ra2_platform.h"

// m5.7: once-per-kind event lines (Loco_Trace_Once, Locomotion.h).
static bool LocoTraceOnce0 = false;

namespace {

// 0x00851A70: the eight neighbour cells, north (-Y) first, clockwise.
short const AdjacentX[8] = {0, 1, 1, 1, 0, -1, -1, -1};
short const AdjacentY[8] = {-1, -1, 0, 1, 1, 1, 0, -1};

bool Is_None(CellStruct const &c)
{
    return c.X == 0 && c.Y == 0;
}

// 0x0040DC20 (inferred name As_Techno): units, aircraft, buildings and
// infantry.
TechnoClass *As_Techno(AbstractClass *target)
{
    if (target == 0)
        return 0;
    switch (target->What_Am_I()) {
    case RTTI_UNIT:
    case RTTI_AIRCRAFT:
    case RTTI_BUILDING:
    case RTTI_INFANTRY:
        return static_cast<TechnoClass *>(target);
    default:
        return 0;
    }
}

} // namespace

// ---------------------------------------------------------------------
// Helpers

// game.exe 0x004CA6F0 (FootClass vtable +0x4C). Tubes (TubeIndex >= 0:
// the tube's cell centre) do not occur on the RA2 maps.
CoordStruct FootClass::Head_To_Coord(void) const
{
    CoordStruct c = Locomotor != 0 ? Locomotor->Head_To_Coord() : Make_Coord(0, 0, 0);
    if (c.X == 0 && c.Y == 0 && c.Z == 0)
        return Center_Coord();
    return c;
}

// game.exe 0x006C2520
void FootClass::Clear_Discovered(void)
{
    if (IsDiscoveredByPlayer && (House == 0 || !House->Is_Human()))
        IsDiscoveredByPlayer = false;
}

// game.exe 0x005D47D0
int FootClass::Cell_Level(void) const
{
    return (OnBridge ? 4 : 0) + Map[Get_Cell()]->Level;
}

// game.exe 0x004CC4B0 -> 0x005D52F0
bool FootClass::Is_On_Bridge(TechnoClass const *docker) const
{
    (void)docker;  // FootClass's +0x4C ignores it
    if (TubeIndex >= 0)
        return false;
    CoordStruct dest = Head_To_Coord();
    int dest_floor = Map.Get_Cell_Floor_Height(dest);
    int own_floor = Map.Get_Cell_Floor_Height(Coord);
    if (!OnBridge && own_floor - dest_floor > 3 * CELL_HEIGHT
        && (Map[Coord_Cell(dest)]->Flags & 0x100) != 0)
        return true;
    if (!OnBridge || dest_floor - own_floor <= 3 * CELL_HEIGHT)
        return OnBridge;
    return false;
}

// game.exe 0x006C12D0
bool FootClass::Can_Move_On_Mission(void) const
{
    MissionType mission = Get_Mission();
    if (mission == MISSION_SLEEP || mission == MISSION_STICKY || mission == MISSION_UNLOAD)
        return false;
    TechnoTypeClass const *type = Techno_Type_Class();
    return type == 0 || !type->IsTrain;
}

// ---------------------------------------------------------------------
// Scatter

// m5.1's SCATTER event (Event.cpp): vtable +0x15C(0x00855B60, 1, 0).
void FootClass::Scatter(bool forced)
{
    Scatter(Make_Coord(0, 0, 0), forced, false);
}

// The inline neighbour search of UnitClass::Scatter (0x007072D0, from
// 0x00707668) and InfantryClass::Scatter (0x00504120, from 0x005044D2).
bool FootClass::Scatter_To_Neighbour(int start)
{
    CellStruct const none = Make_Cell(0, 0);
    CellStruct fallback = none;
    CellStruct chosen = none;
    CellStruct own = Coord_Cell(Head_To_Coord());
    CellClass *owncell = Map[own];
    // The height of the screen test: the bridge deck when on a bridge or
    // a raised cell (0x00AD0588 / 0x00A41130, the modules' copies of the
    // level height).
    int z = ((Is_On_Bridge(0) ? 1 : 0) + owncell->Level) != 0 ? 4 * CELL_HEIGHT : 0;
    for (int i = 0; i < 8; i++) {
        int d = (i + start) & 7;
        CellStruct c = Make_Cell(own.X + AdjacentX[d], own.Y + AdjacentY[d]);
        CellClass *cell = Map[c];
        if (!Map.Is_Within_Usable_Area(c, true))
            continue;
        if (Can_Enter_Cell(cell, d, Cell_Level()) != MOVE_OK)
            continue;
        if (Is_None(fallback))
            fallback = c;
        CoordStruct centre = Make_Coord(c.X * 256 + 0x80, c.Y * 256 + 0x80, z);
        CellStruct shown = Map_Visible_Cell(centre);
        if (shown.X != c.X || shown.Y != c.Y || (Map[c]->Flags & 0x100) != 0)
            continue;
        chosen = c;
        break;
    }
    CellStruct to = Is_None(chosen) ? fallback : chosen;
    if (Is_None(to))
        return false;
    Queue_Mission(MISSION_MOVE, false);
    Assign_Destination(Map[to], true);
    if (Loco_Trace_Once(LocoTraceOnce0)) RA2Log("Scatter: %s %ld to (%d,%d) frame %d", Name(), UniqueID, to.X, to.Y, Frame);
    return true;
}

// ---------------------------------------------------------------------
// Passengers

// game.exe 0x004CCE80
void FootClass::Add_Passenger(FootClass *foot)
{
    Passengers.Add(foot);
    // not ported: EnterTransportSound (+0x4E8) at the transport; the
    // gunner (Gunner= with one passenger: vtable +0x460, the IFV's weapon).
}

// game.exe 0x004CCFC0
FootClass *FootClass::Remove_First_Passenger(void)
{
    FootClass *foot = Passengers.Remove_First();
    // not ported: the gunner's weapon reset (Gunner= and no passenger
    // left: vtable +0x464); LeaveTransportSound (+0x4EC).
    return foot;
}

// game.exe 0x006D8080 (TechnoClass::NearbyLocation 0x006CF130 inline)
bool FootClass::Queue_Up_To_Enter_AI(void)
{
    TechnoClass *t = QueueUpToEnter;
    if (t == 0)
        return false;
    if (!t->IsActive) {
        QueueUpToEnter = 0;
        return false;
    }
    TechnoTypeClass const *type = Techno_Type_Class();
    int speed = type->SpeedType;
    if (speed == 4)  // Winged
        speed = 1;   // Track
    CellStruct cell = Coord_Cell(t->Center_Coord());
    int mzone = type->MovementZone;
    int zone = mzone == -1 ? -1 : (int)Map_Movement_Zone_Type(cell, mzone, OnBridge);
    CellStruct near = Map_Nearby_Location(cell, speed, zone, mzone, OnBridge, 1, 1, false, false, false,
                                          true, Make_Cell(0, 0), false);
    if (Is_None(near))
        return false;
    Assign_Destination(Map[near], true);
    Queue_Mission(MISSION_MOVE, false);
    return true;
}

// game.exe 0x006D7F70 (TechnoClass; FootClass::AI calls it after the
// movement): the queued enter target is asked again every frame.
bool FootClass::Enter_Queue_AI(void)
{
    TechnoClass *t = QueueUpToEnter;
    if (t == 0)
        return false;
    if (!t->IsActive) {
        QueueUpToEnter = 0;
        return false;
    }
    if (Transmit_Message(RADIO_HELLO, t) == RADIO_ROGER) {
        if (Transmit_Message(RADIO_CAN_LOAD, t) == RADIO_ROGER) {
            Queue_Mission(MISSION_ENTER, false);
            Assign_Destination(t, true);
            QueueUpToEnter = 0;
            return true;
        }
        Queue_Mission(MISSION_NONE, false);
        Assign_Destination(0, true);
        QueueUpToEnter = 0;
        Transmit_Message(RADIO_OVER_OUT, t);
        return true;
    }
    // not ported: an aircraft queued at a building with +0x134A and not
    // +0x1349 (a helipad) sends DOCKING (the aircraft docking is the
    // m5.7 owner's).
    return false;
}

// ---------------------------------------------------------------------
// Missions and messages

// game.exe 0x004C7E10
int FootClass::Mission_Enter(void)
{
    RadioClass *to = Contact(0);
    if (to == 0)
        to = As_Techno(ArchiveTarget);
    if (to == 0) {
        if (!Queue_Up_To_Enter_AI() &&
            (NavCom == 0 || (NavCom->What_Am_I() != RTTI_UNIT && NavCom->What_Am_I() != RTTI_AIRCRAFT)))
            Enter_Idle_Mode(false);
        Commence();
    } else if (Transmit_Message(RADIO_DOCKING, to) == RADIO_ROGER || IsTethered) {
        if (NavCom == 0 && NavQueue.Count() > 0) {
            // not ported: the piggyback locomotor (IPiggyback) ends its
            // ride first; no 1.006 unit has one.
            Assign_Destination(NavQueue[0], false);
            NavQueue.Delete(0);
        } else {
            TechnoTypeClass const *type = Techno_Type_Class();
            if (type != 0 && type->Teleporter) {
                AbstractClass *nav = NavCom;
                Unknown490 = 0;
                NavCom = 0;
                Assign_Destination(nav, true);
            }
        }
    } else {
        Transmit_Message(RADIO_OVER_OUT);
        Enter_Idle_Mode(false);
    }
    int delay = Control().Normal_Delay();
    return Scen.Random.Random_Ranged(0, 2) + delay;
}

// game.exe 0x004C7B30
RadioMessageType FootClass::Receive_Message(RadioClass *from, RadioMessageType message, long &param)
{
    switch ((int)message) {
    case RADIO_ENTERING:
        if (Get_Mission() == MISSION_ENTER || MissionQueue == MISSION_ENTER) {
            RadioClass::Receive_Message(from, message, param);
            return RADIO_ROGER;
        }
        break;
    case RADIO_COME_HERE: {
        // param: the transport (the exe passes the pointer in the long).
        TechnoClass *transport = (TechnoClass *)param;
        if (transport != 0) {
            CellStruct at = Coord_Cell(transport->Center_Coord());
            CellStruct own = Get_Cell();
            if (at.X == own.X && at.Y == own.Y)
                return RADIO_IN_PLACE;
        }
        if (Get_Mission() == MISSION_GUARD && MissionQueue == MISSION_NONE)
            Queue_Mission(MISSION_MOVE, false);
        if (MissionQueue == MISSION_ENTER && Ready_To_Commence())
            Commence();
        Assign_Destination(transport, true);
        Timer.Set(0);
        return RADIO_ROGER;
    }
    case RADIO_ARE_YOU_FREE:
        param = (long)NavCom;
        if (NavCom != 0 && Locomotor != 0 && Locomotor->Is_Moving())
            return RADIO_NEGATIVE;
        return RADIO_ROGER;
    case RADIO_RUN_AWAY:
        if (Has_Any_Link() && NavCom == Contact(0))
            Assign_Destination(0, true);
        if (Get_Mission() == MISSION_SLEEP) {
            Queue_Mission(MISSION_GUARD, false);
            if (Ready_To_Commence())
                Commence();
        }
        if (Get_Mission() == MISSION_ENTER)
            Queue_Mission(MISSION_GUARD, false);
        if (!TurretRotating && NavCom == 0)
            Scatter(Make_Coord(0, 0, 0), true, true);
        break;
    case RADIO_REPAIR:
        if (NavCom != 0)
            return RADIO_NEGATIVE;
        break;
    default:
        // not ported: 0x23 (the building in the own cell is `from`).
        break;
    }
    // not ported: TechnoClass::Receive_Message (0x006C2590: the tether,
    // repair and reload replies); RadioClass's.
    return RadioClass::Receive_Message(from, message, param);
}
