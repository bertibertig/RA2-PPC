// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// AircraftClass of game.exe 1.006 (Aircraft.cpp; see Aircraft.h).

#include "Aircraft.h"

#include <windows.h>

#include "Ccini.h"
#include "House.h"
#include "Map.h"
#include "Mouse.h"
#include "Objectini.h"
#include "Scenario.h"
#include "Session.h"
#include "Type.h"
#include "ra2_platform.h"
#include "Tag.h"  // m5.6
// m5.7
#include "Anim.h"
#include "Cell.h"
#include "Combat.h"
#include "FlyLocomotion.h"
#include "Infantry.h"
#include "Layer.h"
#include "Matrix3d.h"
#include "Random.h"
#include "Rules.h"
#include "Target.h"  // m5.7 (Is_Object_RTTI)
#include "Team.h"
#include "Vocclass.h"
#include "WalkLocomotion.h"
#include "Locomotion.h"  // m5.7-rocket

// m5.7: once-per-kind event lines (Loco_Trace_Once, Locomotion.h).
static bool LocoTraceOnce0 = false;
static bool LocoTraceOnce1 = false;
static bool LocoTraceOnce2 = false;

TypeList<AircraftClass *> Aircraft;

// game.exe 0x00413A40
AircraftClass::AircraftClass(AircraftTypeClass *type, HouseClass *house) :
    FootClass(house),
    Unknown5B0(false),
    HasPassengers(false),
    IsLocked(false),
    PassesLeft(5),
    Type(type),
    IsKamikaze(false)  // m5.7-rocket
{
    if (type != 0) {
        Strength = type->Strength;
        PrimaryFacing.Set_ROT(type->ROT);
        // m5.7: the type's Ammo (TechnoClass's constructor part) and the
        // locomotor (CoCreateInstance of Type +0x31C, Link_To_Object).
        Ammo = type->Ammo;
        Locomotor = Create_Locomotor(Locomotor_Kind(type->Locomotor));
        if (Locomotor != 0)
            Locomotor->Link_To_Object(this);
    }
    Aircraft.Add(this);
    if (house != 0)
        house->Add_Tracking(this);  // m5.6 (0x004EA970)
    Init_Capture_Manager();  // Phase 7: TechnoClass::Init 0x006C1C50's capture part
}

AircraftClass::~AircraftClass(void)
{
    if (IsDown)
        Mark(MARK_UP);
    Aircraft.Remove(this);
    if (House != 0)
        House->Remove_Tracking(this);  // m5.6 (0x004EA800)
    Leave_Teams();  // m5.6
}

TechnoTypeClass const *AircraftClass::Techno_Type_Class(void) const
{
    return Type;
}

// AircraftTypeClass keeps ObjectTypeClass's fix-up (the coordinate as
// given); the port puts a landed aircraft on the floor.
CoordStruct AircraftClass::Fixup_Coord(CoordStruct const &coord) const
{
    CoordStruct c = coord;
    int floor = Map.Get_Cell_Floor_Height(c);
    if (c.Z < floor)
        c.Z = floor;
    return c;
}

void AircraftClass::Mark_Occupation_Bits(CoordStruct const &coord)
{
}

void AircraftClass::Clear_Occupation_Bits(CoordStruct const &coord)
{
}

// game.exe 0x0041A840
void AircraftClass::Read_INI(CCINIClass &ini)
{
    static char const section[] = "Aircraft";
    int count = ini.Entry_Count(section);
    int made = 0;
    for (int index = 0; index < count; index++) {
        char const *entry = ini.Get_Entry(section, index);
        char text[0x80];
        ini.Get_String(section, entry, "", text, sizeof(text));
        ObjectINITokens tokens(text);
        int house = HouseClass::Find_Index_By_Name(tokens.Next());
        if (house == -1)
            continue;
        int type = AircraftTypeClass::Find_Index(tokens.Next());
        if (type == -1)
            continue;
        AircraftClass *aircraft = new AircraftClass(AircraftTypeClass::Array[type], Houses[house]);
        tokens.Next();  // the strength (read and dropped by the exe)
        CellStruct cell = tokens.Next_Cell();
        int dir = tokens.Next_Int();
        MissionType mission = Mission_From_Name(tokens.Next());
        Attach_Tag_Token(aircraft, tokens.Next());  // m5.6: the tag
        char const *token = tokens.Next();
        if (token != 0)
            aircraft->Veterancy = atoi(token) * 0.01;  // 0x00713590
        token = tokens.Next();
        if (token != 0)
            aircraft->Group = atoi(token);
        token = tokens.Next();
        if (token != 0)
            aircraft->AutocreateNo = atoi(token) != 0;
        token = tokens.Next();
        if (token != 0)
            aircraft->AutocreateYes = atoi(token) != 0;
        if (!aircraft->Unlimbo(Cell_Coord(cell, 0), dir)) {
            delete aircraft;
            continue;
        }
        if (SessionType == 0 || aircraft->House->Is_Human()) {
            aircraft->Queue_Mission(mission, false);  // m5.1: and Commence
            if (aircraft->Ready_To_Commence())
                aircraft->Commence();
        } else
            aircraft->Enter_Idle_Mode(false);
        made++;
    }
    RA2Log("[Aircraft]: %d of %d entries placed", made, count);
}

// ---------------------------------------------------------------------
// m5.7: flight, paradrops, IFlyControl.

namespace {

inline int Ftol(double value)
{
    return (int)(long long)value;
}

// The exe's inline direction from `from` to `to` (0x00423EF0 and its
// copies; as FlyLocomotion.cpp's): Fast_ArcTan2(from.Y - to.Y, to.X -
// from.X) as a DirStruct.
short Dir_From(CoordStruct const &from, CoordStruct const &to)
{
    double y = (double)from.Y - (double)to.Y;
    double x = (double)to.X - (double)from.X;
    double r = Fast_ArcTan2(y, x);
    return (short)Ftol((r - 1.5707963267948966) * -10430.060040584269);
}

inline CoordStruct Empty_Coord(void)
{
    return Make_Coord(0, 0, 0);
}

// game.exe 0x005D4CE0 (ObjectClass::Distance_To, inferred name): the 2D
// distance of the centres (ftol(Fast_Sqrt(dy*dy + dx*dx))); a building
// target is nearer by 0x40 per foundation cell (not needed: the paradrop
// targets are cells).
int Distance_To(ObjectClass const *from, AbstractClass const *to)
{
    if (to == 0)
        return 0;
    CoordStruct t = to->Center_Coord();
    CoordStruct f = from->Center_Coord();
    double dy = (double)(f.Y - t.Y);
    double dx = (double)(f.X - t.X);
    return Ftol(Fast_Sqrt(dy * dy + dx * dx));
}

}  // namespace

// game.exe 0x004147F0 (partial: warping and carried objects, the sinking
// branch (aircraft do not sink), the target checks of vtable +0x54 and
// 0x004E55E0 (the port's TechnoClass::AI drops dead targets), the work
// cell guards and the carryall's cargo facing are not ported).
void AircraftClass::AI(void)
{
    if (Mission != MISSION_ATTACK && Mission != MISSION_PARADROP_OVERFLY)
        IsLocked = false;
    FootClass::AI();
    if (!IsActive || IsInLimbo)
        return;
    if (Type->Trailer != 0 && Type->SpawnDelay > 0 && Frame % Type->SpawnDelay == 0)
        new AnimClass(Type->Trailer, Coord, 1, 1, 0x600, 0);
    if (!Map.Is_Within_Usable_Area(Get_Cell(), true) && Is_Leaving_Map()) {
        if (Loco_Trace_Once(LocoTraceOnce0)) RA2Log("Aircraft: %s left the map f=%d", Type->ID, Frame);
        Combat_Remove(this);
        return;
    }
    if (Ready_To_Commence())
        Commence();
    if (Unknown5B0 && Mission != MISSION_ATTACK) {
        Unknown5B0 = false;
        Ammo--;
    }
    // The damage smoke: below ConditionRed in the air, 10% a frame (80%
    // when dead); one Scen.Random draw only then.
    if (Type->Strength > 0 && (double)Strength / (double)Type->Strength < Rule.ConditionRed &&
        Height() > 0) {
        int chance = Strength != 0 ? 10 : 80;
        if (Scen.Random.Random_Ranged(0, 99) < chance) {
            // The anim of 0x00425640's name (a smoke): drawing, not ported.
        }
    }
}

// game.exe 0x00414020
bool AircraftClass::Unlimbo(CoordStruct const &coord, int dir)
{
    CoordStruct c = coord;
    if (!Type->MissileSpawn) {
        if (!SpawnedInAir && Map.Is_Within_Usable_Area(Coord_Cell(coord), false))
            c.Z = Map.Get_Cell_Floor_Height(coord);
        else
            c.Z = Map.Get_Cell_Floor_Height(coord) + Type->Flight_Level();
    }
    if (!FootClass::Unlimbo(c, dir))
        return false;
    // Type +0x200 with Landable= and a weapon whose +0x11F is clear keep
    // SpawnedInAir as it was; every other aircraft gets it set (the +0x200
    // and +0x11F tests are approximated by "Landable with no weapon").
    WeaponStruct const *w = Get_Weapon(0);
    bool keep = Type->Landable && (w == 0 || w->WeaponType == 0);
    if (!keep)
        SpawnedInAir = true;
    if (Passengers.First != 0)
        HasPassengers = true;
    PrimaryFacing.Set((short)((dir & 0xFF) << 8));
    Set_Speed(Height() == Type->Flight_Level() ? 1.0 : 0.0);
    return true;
}

// game.exe 0x00417010 (partial: rearming at a dock (vtable +0x4AC, the
// radio HELLO) and the team's waypoints are not ported; an aircraft
// without a dock retreats when it came from the edge, else guards).
void AircraftClass::Enter_Idle_Mode(bool initial)
{
    if (Has_Suspended_Mission()) {
        Restore_Mission();
        if (Mission == MISSION_PATROL) {
            Status = 0;
            IsLocked = false;
        }
        return;
    }
    if (Mission == MISSION_RETREAT ||
        (Mission > MISSION_PATROL && Mission < MISSION_WAIT))
        return;
    if (MissionQueue == MISSION_PARADROP_APPROACH) {
        Commence();
        return;
    }
    TeamClass *team = Team_Of(this);
    MissionType mission = MISSION_GUARD;
    if (In_Which_Layer() == LAYER_GROUND || Height() <= Fly_Landing_Altitude() ||
        Type->MissileSpawn) {
        if (SpawnedInAir) {
            if (Passengers.First == 0) {
                if (team == 0) {
                    Assign_Target(0);
                    Assign_Destination(0, true);
                    mission = MISSION_RETREAT;
                }
            } else {
                mission = team != 0 ? MISSION_AREA_GUARD : MISSION_UNLOAD;
            }
        } else {
            Assign_Destination(0, true);
            Assign_Target(0);
        }
    } else if (SpawnedInAir && (Passengers.First == 0 || Ammo == 0)) {
        Assign_Target(0);
        Assign_Destination(0, true);
        mission = MISSION_RETREAT;
    }
    (void)initial;
    Queue_Mission(mission, false);
}

// game.exe 0x0041A1C0 (partial: the dock conversations with an
// airfield or helipad target follow with the docking).
void AircraftClass::Assign_Destination(AbstractClass *target, bool flag)
{
    FootClass::Assign_Destination(target, flag);
}

// game.exe 0x00415FF0 / 0x00416010 (Mission_Move of a non-carryall; the
// team's waypoint path step of state 2, the airfield pick 0x004185B0 and
// 0x00419250's landing check are not ported).
int AircraftClass::Mission_Move(void)
{
    switch (Status) {
    case 0:
        if (NavCom == 0) {
            Enter_Idle_Mode(false);
        } else {
            Assign_Destination(NavCom, true);
            Status = 1;
        }
        return Control().Normal_Delay() + Scen.Random.Random_Ranged(0, 2);
    case 1:
        if (NavCom != 0 && Locomotor != 0) {
            Locomotor->Move_To(NavCom->Center_Coord());
            Status = 2;
            return 1;
        }
        break;
    case 2:
    case 4:
        if (Locomotor == 0 || !Locomotor->Is_Moving())
            Status = 3;
        return 1;
    case 3:
        if (Locomotor != 0 && Locomotor->Is_Moving())
            return 1;
        break;
    default:
        return Control().Normal_Delay() + Scen.Random.Random_Ranged(0, 2);
    }
    Enter_Idle_Mode(false);
    return 1;
}

// game.exe 0x00419D00 (partial: the rearm trips of the flags
// 0x0083C4D4/5 and the computer's target pick 0x004EB360).
int AircraftClass::Mission_Guard(void)
{
    if (Height() == Type->Flight_Level()) {
        if (Team_Of(this) != 0) {
            if (NavCom != 0)
                Queue_Mission(MISSION_MOVE, false);
            return Control().Normal_Delay();
        }
        WeaponStruct const *w = Get_Weapon(0);
        if (w == 0 || w->WeaponType == 0) {
            Assign_Destination(Map[Get_Cell()], true);
            Queue_Mission(MISSION_MOVE, false);
            return 1;
        }
        Enter_Idle_Mode(false);
        return 1;
    }
    if (TarCom != 0) {
        Queue_Mission(MISSION_ATTACK, false);
        return 1;
    }
    WeaponStruct const *w = Get_Weapon(0);
    if (w == 0 || w->WeaponType == 0)
        return 0x2D;
    if (Height() == 0 && !Has_Any_Link())
        return 0x2D;
    if (House == 0 || !House->Is_Human())
        return FootClass::Mission_Guard();
    return Control().Normal_Delay() + Scen.Random.Random_Ranged(0, 2);
}

// game.exe 0x0041A080
int AircraftClass::Mission_Area_Guard(void)
{
    if (Height() == Type->Flight_Level()) {
        if (Team_Of(this) == 0)
            Enter_Idle_Mode(false);
        return 1;
    }
    if (Ammo == 0) {
        WeaponStruct const *w = Get_Weapon(0);
        if (w != 0 && w->WeaponType != 0 && !Has_Any_Link())
            Enter_Idle_Mode(false);
    }
    if (TarCom == 0)
        return FootClass::Mission_Area_Guard();
    Queue_Mission(MISSION_ATTACK, false);
    return 1;
}

// game.exe 0x00415300
int AircraftClass::Mission_Retreat(void)
{
    if (NavCom == 0) {
        int edge = House != 0 ? House->Edge : 0;
        if (edge < 0 || edge > 3)
            edge = 0;
        CellStruct cell = Map_Pick_Cell_On_Edge(edge);
        if (cell.X != 0 || cell.Y != 0)
            Assign_Destination(Map[cell], true);
    } else if (NavCom == Map[Get_Cell()]) {
        Assign_Destination(0, true);
    }
    return 3;
}

// game.exe 0x00415190
int AircraftClass::Mission_Paradrop_Approach(void)
{
    if (TarCom == 0) {
        Assign_Destination(0, true);
        Queue_Mission(MISSION_RETREAT, false);
        return 3;
    }
    if (NavCom == 0) {
        Assign_Destination(TarCom, true);
        return 3;
    }
    if (Distance_To(this, TarCom) <= Rule.ParadropRadius) {
        Queue_Mission(MISSION_PARADROP_OVERFLY, false);
        PassesLeft--;
    }
    return 3;
}

// game.exe 0x00415210
int AircraftClass::Mission_Paradrop_Overfly(void)
{
    IsLocked = true;
    if (TarCom == 0 || Passengers.First == 0) {
        IsLocked = false;
    } else if (Distance_To(this, TarCom) <= Rule.ParadropRadius) {
        if (Map.Is_Within_Usable_Area(Get_Cell(), false))
            Drop_Passenger();
        return 5;
    } else {
        IsLocked = false;
        if (PassesLeft > 0) {
            Queue_Mission(MISSION_PARADROP_APPROACH, false);
            return 5;
        }
    }
    Assign_Target(0);
    Assign_Destination(0, true);
    Queue_Mission(MISSION_RETREAT, false);
    return 5;
}

// vtable +0x224 (game.exe 0x00414D90): the carryall/transport unload;
// not ported.
int AircraftClass::Mission_Unload(void)
{
    return 450;
}

// game.exe 0x00415510
void AircraftClass::Drop_Passenger(void)
{
    FootClass *p = Passengers.Remove_First();
    if (p == 0)
        return;
    Ammo--;
    CoordStruct centre = Center_Coord();
    short facing = PrimaryFacing.Current();
    short side = (Ammo & 1) == 0 ? (short)(facing + 0x3FFF) : (short)(facing - 0x3FFF);
    double angle = (double)((int)side - 0x3FFF) * -9.587672516830327e-05;
    CoordStruct at;
    at.Y = Ftol((double)centre.Y - (double)Fast_Sin(angle) * 128.0);
    at.X = Ftol((double)Fast_Cos(angle) * 128.0 + (double)centre.X);
    at.Z = centre.Z;
    CellClass *cell = Map[Coord_Cell(at)];
    if (p->Can_Enter_Cell(cell, -1, 0, 0, true) == MOVE_OK) {
        CoordStruct spot = Find_Infantry_Subposition(cell, at, false, false);
        if (spot.X != 0 || spot.Y != 0 || spot.Z != 0) {
            CoordStruct drop = Make_Coord(spot.X, spot.Y, at.Z);
            if (p->Spawn_Parachuted(drop)) {
                // m6.3: 0x004156A5, ChuteSound at the plane.
                if (Rule.ChuteSound != -1)
                    VocClass::Play_At(Rule.ChuteSound, Coord);
                p->LastMapCoords = Coord_Cell(drop);
                // Campaign pass: 0x00415723 liberates the passenger from
                // the PLANE's team (+0x4C4 of the plane; LiberateMember
                // does nothing for another team's member): a Droppod
                // team's paratroopers stay in their team and run its
                // script after the landing (SOV01's Initial Paratroopers).
                TeamClass *team = Team_Of(this);
                if (team != 0 && team == Team_Of(p))
                    team->Liberate_Member(p);
                PassesLeft = 5;
                ROFTimerStart = Frame;
                ROFTimerLeft = 0;
                if (Loco_Trace_Once(LocoTraceOnce1)) RA2Log("Paradrop: %s drops %s at (%d,%d) f=%d", Type->ID,
                       p->Techno_Type_Class()->ID, Coord_Cell(drop).X, Coord_Cell(drop).Y, Frame);
                return;
            }
        }
    }
    Passengers.Add(p);
    Ammo++;
}

// game.exe 0x0041ADF0: 100 for a carryall with cargo (or docked), else 0.
int AircraftClass::Fly_Landing_Altitude(void)
{
    if (!Type->Carryall)
        return 0;
    if (Passengers.First != 0 || Has_Any_Link())
        return 100;
    return 0;
}

// game.exe 0x0041AEB0: Rules PoseDir without a dock and cargo, else the
// facing's eighth.
int AircraftClass::Fly_Landing_Direction(void)
{
    if (!Has_Any_Link() && Passengers.First == 0)
        return Rule.PoseDir;
    return ((((unsigned short)PrimaryFacing.Current() >> 12) + 1) >> 1) & 7;
}

bool AircraftClass::Fly_Is_Fighter(void) const
{
    return Type->Fighter;
}

// game.exe 0x0041AFD0
bool AircraftClass::Is_Leaving_Map(void)
{
    if (TarCom != 0 || !IsWithinUsableArea)
        return false;
    MissionType m = Get_Mission();
    if (m == MISSION_PARADROP_APPROACH || m == MISSION_PARADROP_OVERFLY)
        return false;
    // With a team the exe asks the team (0x006BA990); the port answers
    // SpawnedInAir for both.
    return SpawnedInAir;
}

bool AircraftClass::Can_Land_In(CellStruct const &cell)
{
    return Can_Enter_Cell(Map[cell], -1, -1, 0, true) == MOVE_OK;
}

bool AircraftClass::Is_In_Contact_With(ObjectClass const *object) const
{
    for (int i = 0; i < ContactCount; i++)
        if (Contacts[i] == object)
            return true;
    return false;
}

// game.exe 0x00639970, the Droppod branch.
bool Paradrop_Reinforcements(FootClass *members, CellStruct const &cell, bool transport_origin,
                             CellStruct const &origin)
{
    if (members == 0)
        return false;
    int index = AircraftTypeClass::Find_Index("PDPLANE");
    if (index == -1)
        return false;
    ScenarioLoading++;
    AircraftClass *plane = new AircraftClass(AircraftTypeClass::Array[index], members->House);
    ScenarioLoading--;
    plane->SpawnedInAir = true;
    CellStruct edge;
    if (!transport_origin) {
        int e = members->House != 0 ? members->House->Edge : 0;
        if (e < 0 || e > 3)
            e = 0;
        edge = Map_Pick_Cell_On_Edge(e);
    } else {
        edge = origin;
    }
    plane->Queue_Mission(MISSION_PARADROP_APPROACH, false);
    plane->Assign_Destination(0, true);
    plane->Assign_Target(Map[cell]);
    ScenarioLoading++;
    bool ok = plane->Unlimbo(Cell_Coord(edge, 0), 0);
    ScenarioLoading--;
    if (!ok) {
        RA2Log("Paradrop: no plane at (%d,%d)", edge.X, edge.Y);
        Combat_Remove(plane);
        return true;
    }
    plane->HasPassengers = true;
    plane->Passengers.Add(members);
    plane->Commence();
    if (Loco_Trace_Once(LocoTraceOnce2)) RA2Log("Paradrop: PDPLANE from (%d,%d) to (%d,%d), %d passengers f=%d", edge.X, edge.Y,
           cell.X, cell.Y, plane->Passengers.NumPassengers, Frame);
    return true;
}

// ---------------------------------------------------------------------
// m5.7: the attack run.

namespace {

bool LoggedScatterContent = false;
bool LoggedAirShot = false;

// Port: one line per shot with RA2_LOCO_TRACE (else the first only).
void Log_Air_Shot(AircraftClass const *air, int state)
{
    if (!Loco_Trace_Once(LoggedAirShot))
        return;
    CellStruct at = air->Get_Cell();
    RA2Log("Air attack: %s %ld fires at %s state %d from (%d,%d) height %d ammo %d frame %d",
           air->Name(), air->UniqueID,
           air->TarCom != 0 && Is_Object_RTTI(air->TarCom->What_Am_I())
               ? static_cast<ObjectClass *>(air->TarCom)->Name()
               : "cell",
           state, at.X, at.Y,
           air->Height(), air->Ammo, Frame);
}

// CellClass::ScatterContent at the target (the units there make way for
// the strike): not ported.
void Scatter_At_Target(void)
{
    if (!LoggedScatterContent) {
        LoggedScatterContent = true;
        RA2Log("unported: CellClass::ScatterContent at an aircraft's target");
    }
}

bool Is_Foot_Object(AbstractClass const *target)
{
    RTTIType r = target->What_Am_I();
    return r == RTTI_UNIT || r == RTTI_INFANTRY || r == RTTI_AIRCRAFT;
}

int Weapon_ROF_0(TechnoClass const *t)
{
    WeaponStruct const *w = t->Get_Weapon(0);
    return w != 0 && w->WeaponType != 0 ? w->WeaponType->ROF : 0;
}

int Weapon_Range_Field_0(TechnoClass const *t)
{
    WeaponStruct const *w = t->Get_Weapon(0);
    return w != 0 && w->WeaponType != 0 ? w->WeaponType->Range : 0;
}

}  // namespace

// game.exe 0x0041AF40: the primary weapon's projectile flies a run: its
// ROT= below 2 (bombs) and not Inviso= (BulletTypeClass +0x2AC, +0x26E).
bool AircraftClass::Fly_Weapon_Run(void) const
{
    WeaponStruct const *w = Get_Weapon(0);
    if (w == 0 || w->WeaponType == 0 || w->WeaponType->Projectile == 0)
        return false;
    BulletTypeClass const *p = w->WeaponType->Projectile;
    return p->ROT < 2 && !p->Inviso;
}

// game.exe 0x00419250 (inferred name Cell_Is_Free_For): no other active
// aircraft is in `cell` or heading for it (`self` counts only with
// `include_self`); outside the usable area always free. The type +0xB04
// (Spawned=) test of a techno in the cell and the type +0xBA3 flag are not
// ported (no RA2 1.006 attack aircraft is spawned).
bool AircraftClass::Cell_Is_Free_For(CellStruct const &cell, bool include_self)
{
    if (!Map.Is_Within_Usable_Area(cell, true))
        return true;
    bool carrying = Type->Carryall && NavCom != 0 && NavCom->What_Am_I() == RTTI_UNIT;
    CellClass *target = Map[cell];
    for (int i = 0; i < ::Aircraft.Count(); i++) {
        AircraftClass *a = ::Aircraft[i];
        if (a == 0 || (carrying && NavCom == a) || (!include_self && a == this))
            continue;
        if (a->IsInLimbo || !a->IsActive)
            continue;
        CellStruct at = a->Get_Cell();
        if ((at.X == cell.X && at.Y == cell.Y) || a->NavCom == target)
            return false;
    }
    return true;
}

// game.exe 0x00418F10 (inferred name Good_Fire_Location): where to fly to
// attack `target`. A weapon run flies at the target itself; else rings of
// radius weapon range - 0x100 (shrinking by 0x100 while none is found),
// 16 directions each, of free cells in the usable area that the aircraft
// may see (SightFlags 0x10 unless SpawnedInAir); the nearest to the
// target's destination (a foot's NavCom) or to the aircraft wins, and one
// Scen.Random draw picks it or the one before it.
AbstractClass *AircraftClass::Good_Fire_Location(AbstractClass *target)
{
    if (target == 0)
        return 0;
    if (Fly_Weapon_Run())
        return target;
    int range = Weapon_Range(0);
    CoordStruct tc = target->Center_Coord();
    CoordStruct aim = Empty_Coord();
    if (Is_Foot_Object(target)) {
        FootClass *foot = static_cast<FootClass *>(target);
        if (foot->NavCom != 0)
            aim = foot->NavCom->Center_Coord();
    }
    bool aimed = !(aim.X == 0 && aim.Y == 0 && aim.Z == 0);
    CellStruct best = Make_Cell(0, 0);
    CellStruct second = Make_Cell(0, 0);
    int bestd = -1;
    int prevd = -1;
    int r = range - 0x100;
    if (r > 0x100) {
        double ty = (double)tc.Y;
        double tx = (double)tc.X;
        do {
            double dr = (double)r;
            for (int d = 0; d < 0xFF; d += 0x10) {
                double angle = (double)((int)(short)(d << 8) - 0x3FFF) * -9.587672516830327e-05;
                int y = Ftol(ty - (double)Fast_Sin(angle) * dr);
                int x = Ftol((double)Fast_Cos(angle) * dr + tx);
                CellStruct cell = Make_Cell(x / 256, y / 256);
                if (!Map.Is_Within_Usable_Area(cell, true))
                    continue;
                if (!SpawnedInAir && (Map[cell]->SightFlags & 0x10) == 0)
                    continue;
                if (!Cell_Is_Free_For(cell, true))
                    continue;
                double dx;
                double dy;
                if (aimed) {
                    dx = (double)(x - aim.X);
                    dy = (double)(y - aim.Y);
                } else {
                    CoordStruct me = Center_Coord();
                    dx = (double)(me.X - x);
                    dy = (double)(me.Y - y);
                }
                int dist = Ftol(Fast_Sqrt(dx * dx + dy * dy));
                if (bestd == -1 || dist < bestd) {
                    prevd = bestd;
                    second = best;
                    bestd = dist;
                    best = cell;
                }
            }
            if (bestd != -1)
                break;
            r -= 0x100;
        } while (r > 0x100);
        if (prevd == -1)
            second = best;
    }
    if (bestd == -1)
        return 0;
    if (Scen.Random.Random_Ranged(0, 99) < 50)
        return Map[best];
    return Map[second];
}

// game.exe 0x004178A0 (Mission_Attack). Status: 0 start, 1 fly to a fire
// location, 3 approach, 4 aim and fire, 5 fire again (the Curley
// shuffle), 6..9 the four shots of a weapon run, 10 done. Not ported:
// CellClass::ScatterContent at the target, vtable +0x3F0 on FIRE_CLOAKED
// and the +0x5BD flag around Enter_Idle_Mode.
int AircraftClass::Mission_Attack(void)
{
    int next = 10;
    switch (Status) {
    case 0:
        IsLocked = false;
        Status = TarCom != 0 ? 1 : 10;
        return 1;
    case 1:
        IsLocked = false;
        if (Unknown5B0) {
            Unknown5B0 = false;
            Ammo--;
        }
        if (TarCom != 0 && Ammo != 0) {
            Assign_Destination(Good_Fire_Location(TarCom), true);
            Status = NavCom != 0 ? 3 : 10;
            break;
        }
        Status = next;
        break;
    case 3:
        if (Unknown5B0) {
            Unknown5B0 = false;
            Ammo--;
        }
        IsLocked = false;
        if (TarCom == 0 || Ammo == 0) {
            Status = 10;
            return 1;
        }
        {
            bool approach = false;
            if (Fly_Weapon_Run()) {
                if (Weapon_Range_Field_0(this) <= Distance_To(this, TarCom)) {
                    Assign_Destination(TarCom, true);
                    approach = true;
                }
            } else if (!Fly_Is_Fighter()) {
                if (Locomotor != 0 && Locomotor->Is_Moving_Now())
                    approach = true;
            }
            if (!approach) {
                Status = 4;
                return 1;
            }
        }
        if (NavCom == 0) {
            Status = 1;
            return 1;
        }
        {
            int d = Distance_To(this, NavCom);
            if (d > 0x1FF) {
                CoordStruct to = NavCom->Center_Coord();
                CoordStruct me = Center_Coord();
                TurretFacing.Set_Desired(Dir_From(me, to));
                return 1;
            }
            TurretFacing.Set_Desired(Direction_To(TarCom));
            if (d < 0x10) {
                Status = 4;
                Assign_Destination(0, true);
            }
        }
        return 1;
    case 4: {
        if (TarCom == 0 || Ammo == 0) {
            Status = 10;
            return 1;
        }
        if (!Fly_Weapon_Run()) {
            PrimaryFacing.Set_Desired(Direction_To(TarCom));
            TurretFacing.Set_Desired(Direction_To(TarCom));
        }
        int err = Can_Fire(TarCom, Select_Weapon(TarCom), true);
        switch (err) {
        case FIRE_OK:
            Unknown5B0 = true;
            Log_Air_Shot(this, Status);
            Fire_At(TarCom, Select_Weapon(TarCom));
            Scatter_At_Target();
            if (Fly_Weapon_Run()) {
                Status = 6;
                IsLocked = true;
                return Weapon_ROF_0(this);
            }
            if (Fly_Is_Fighter()) {
                IsLocked = true;
                Status = Ammo > 0 ? 1 : 10;
                return Weapon_ROF_0(this);
            }
            break;
        case FIRE_FACING:
            if (Ammo == 0) {
                Status = 10;
                return 1;
            }
            if (!In_Range(TarCom, 0) || Fly_Weapon_Run())
                Status = 1;
            else if (!Fly_Is_Fighter())
                Status = Rule.CurleyShuffle ? 1 : 4;
            else
                Status = 4;
            return Fly_Weapon_Run() ? 0x2D : 1;
        case FIRE_REARM:
            return 1;
        case FIRE_CLOAKED:
            return 1;
        default:
            if (Ammo == 0) {
                Status = 10;
                return 1;
            }
            if (Fly_Weapon_Run())
                return 1;
            break;
        }
        Status = 5;
        return 1;
    }
    case 5: {
        if (TarCom == 0) {
            Status = 10;
            return 1;
        }
        PrimaryFacing.Set_Desired(Direction_To(TarCom));
        TurretFacing.Set_Desired(Direction_To(TarCom));
        int err = Can_Fire(TarCom, Select_Weapon(TarCom), true);
        switch (err) {
        case FIRE_OK:
            Log_Air_Shot(this, Status);
            Fire_At(TarCom, Select_Weapon(TarCom));
            Scatter_At_Target();
            if (Ammo != 0)
                Status = Rule.CurleyShuffle ? 1 : 4;
            else
                Status = 10;
            break;
        case FIRE_FACING:
            if (Ammo == 0) {
                Status = 10;
                break;
            }
            if (!In_Range(TarCom, 0) || Fly_Weapon_Run())
                Status = 1;
            else
                Status = Rule.CurleyShuffle ? 1 : 4;
            if (Fly_Weapon_Run())
                return 0x2D;
            break;
        case FIRE_REARM:
        case FIRE_CLOAKED:
            break;
        default:
            if (Ammo == 0)
                Status = 10;
            else if (In_Range(TarCom, 0))
                Status = Rule.CurleyShuffle ? 1 : 4;
            else
                Status = 1;
            break;
        }
        break;
    }
    case 6:
    case 7:
    case 8:
    case 9: {
        if (TarCom == 0) {
            Status = 10;
            return 1;
        }
        int err = Can_Fire(TarCom, Select_Weapon(TarCom), true);
        if (err == FIRE_RANGE && Status != 9)
            Assign_Destination(TarCom, true);
        if (err == FIRE_OK || err == FIRE_FACING || err == FIRE_RANGE || err == FIRE_CLOAKED) {
            Log_Air_Shot(this, Status);
            Fire_At(TarCom, Select_Weapon(TarCom));
            Scatter_At_Target();
            if (Status == 9) {
                Status = 3;
                int speed = Type->Speed;
                return speed != 0 ? (Weapon_Range_Field_0(this) + 0x400) / speed : 1;
            }
            Assign_Destination(TarCom, true);
            Status++;
            return Weapon_ROF_0(this);
        }
        if (Ammo == 0) {
            Status = 10;
            IsLocked = false;
        }
        return 1;
    }
    case 10:
        IsLocked = false;
        if (Unknown5B0) {
            Unknown5B0 = false;
            if (Ammo > 0)
                Ammo--;
        }
        if (Ammo == 0) {
            if (SpawnedInAir || (House != 0 && House->Is_Human()))
                Assign_Target(0);
        } else if (TarCom != 0) {
            Status = 1;
            return 1;
        }
        IsLocked = false;
        Assign_Destination(0, true);
        Enter_Idle_Mode(false);
        return 1;
    default:
        break;
    }
    return Control().Normal_Delay() + Scen.Random.Random_Ranged(0, 2);
}

// ---------------------------------------------------------------------
// Phase 7 (m7.2): save games. AircraftClass::Load (game.exe 0x0041AB80):
// as UnitClass's, fix-ups for +0x5AC (Type) and +0x5B4 (not kept by the
// port). Save (0x0041AD10) is FootClass's.

#include "Persist.h"

AircraftClass::AircraftClass(NoInitClass const &x) :
    FootClass(x)
{
    Unknown5B0 = false;
    HasPassengers = false;
    IsLocked = false;
    PassesLeft = 5;
    Type = 0;
    IsKamikaze = false;
}

void AircraftClass::Persist(PersistImage &image)
{
    FootClass::Persist(image);
    image.Ptr(0x5AC, Type);
    image.Bool(0x5B0, Unknown5B0);
    image.Bool(0x5B1, HasPassengers);
    image.Bool(0x5B2, IsKamikaze);
    image.Bool(0x5BA, IsLocked);
    image.I8(0x5BB, PassesLeft);
}

void AircraftClass::Persist_Loaded(void)
{
    FootClass::Persist_Loaded();
}

PERSIST_FACTORY(AircraftClass, RTTI_AIRCRAFT);
