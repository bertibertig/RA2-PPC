// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// UnitClass of game.exe 1.006 (Unit.cpp; see Unit.h).

#include "Unit.h"

#include <windows.h>

#include "Ccini.h"
#include "Locomotion.h"
#include "House.h"
#include "Map.h"
#include "Mouse.h"
#include "Objectini.h"
#include "Rules.h"
#include "HouseAI.h"  // m5.5
#include "Scenario.h"
#include "Session.h"
#include "Type.h"
#include "ra2_platform.h"
#include "Tag.h"  // m5.6
#include "Building.h"  // m5.8
#include "Economy.h"   // m5.8
#include "Vox.h"      // m6.2
#if RA2_YURI
#include "SlaveManager.h"  // Phase 9 m9.3
#endif

TypeList<UnitClass *> Units;

// game.exe 0x006FA400
UnitClass::UnitClass(UnitTypeClass *type, HouseClass *house) :
    FootClass(house),
    Type(type),
    FollowerCar(0),
    Animation(0),
    FlagHouse(-1),
    IsDeploying(false),  // m5.4
    IsHarvesting(false),  // m5.8
    IsUnloading(false),
    NoOreFound(false)
{
    if (type != 0) {
        Strength = type->Strength;
        PrimaryFacing.Set_ROT(type->ROT);
        // m5.2: the locomotor (Create_Locomotor 0x0041B650 of Type +0x31C,
        // then Link_To_Object).
        Locomotor = Create_Locomotor(Locomotor_Kind(type->Locomotor));
        if (Locomotor != 0)
            Locomotor->Link_To_Object(this);
    }
    UnloadKeep = 0;  // m5.7-transport
    Units.Add(this);
    if (house != 0)
        house->Add_Tracking(this);  // m5.6 (0x004EA970)
    // ---- m5.7-rocket ----
    // TechnoClass::Init 0x006C1C50 (after the tracking): the spawn manager.
    Init_Spawn_Manager();
    // ---- end ----
    Init_Capture_Manager();  // Phase 7: 0x006C1C50's capture part (CaptureManager.cpp)
#if RA2_YURI
    Init_Slave_Manager();  // Phase 9 m9.3: gamemd.exe 0x006F3F40's slave part (SlaveManager.cpp)
#endif
}

UnitClass::~UnitClass(void)
{
    if (IsDown)
        Mark(MARK_UP);
    Units.Remove(this);
    if (House != 0)
        House->Remove_Tracking(this);  // m5.6 (0x004EA800)
    Leave_Teams();  // m5.6
}

TechnoTypeClass const *UnitClass::Techno_Type_Class(void) const
{
    return Type;
}

// UnitTypeClass vtable +0x6C (game.exe 0x0070B320): at least the floor.
CoordStruct UnitClass::Fixup_Coord(CoordStruct const &coord) const
{
    CoordStruct c = coord;
    int floor = Map.Get_Cell_Floor_Height(c);
    if (c.Z < floor)
        c.Z = floor;
    return c;
}

// game.exe 0x006FC940
bool UnitClass::Unlimbo(CoordStruct const &coord, int dir)
{
    if (!FootClass::Unlimbo(coord, dir))
        return false;
    if (Type != 0 && (Type->SmallVisceroid || Type->LargeVisceroid))
        Animation = Scen.Random.Random_Ranged(0, 0x1D);
    return true;
}

// m5.2-D: Can_Enter_Cell and the occupation bits are in the m5.2-D block at the end.

// game.exe 0x00706AE0
void UnitClass::Read_INI(CCINIClass &ini)
{
    static char const section[] = "Units";
    int count = ini.Entry_Count(section);
    int made = 0;
    TypeList<int> follows;
    for (int index = 0; index < count; index++) {
        char const *entry = ini.Get_Entry(section, index);
        char text[0x80];
        ini.Get_String(section, entry, "", text, sizeof(text));
        ObjectINITokens tokens(text);
        int house = HouseClass::Find_Index_By_Name(tokens.Next());
        if (house == -1)
            continue;
        int type = UnitTypeClass::Find_Index(tokens.Next());
        if (type == -1)
            continue;
        UnitClass *unit = new UnitClass(UnitTypeClass::Array[type], Houses[house]);
        int health = tokens.Next_Int();
        CellStruct cell = tokens.Next_Cell();
        CoordStruct coord = Cell_Coord(cell, 0);
        int dir = tokens.Next_Int();
        MissionType mission = Mission_From_Name(tokens.Next());
        Attach_Tag_Token(unit, tokens.Next());  // m5.6: the tag
        char const *token = tokens.Next();
        if (token != 0)
            unit->Veterancy = atoi(token) * 0.01;  // 0x00713590
        token = tokens.Next();
        if (token != 0)
            unit->Group = atoi(token);
        token = tokens.Next();
        if (token != 0) {
            unit->OnBridge = atoi(token) != 0;
            // 0x00AD057C: the bridge deck's height above the floor (a
            // Rules value not read yet; 4 levels assumed).
            if (unit->OnBridge)
                coord.Z = Map.Get_Cell_Floor_Height(coord) + 4 * CELL_HEIGHT;
        }
        // The follower index goes into the list whether or not the unit is
        // placed (as in the exe).
        token = tokens.Next();
        if (token != 0)
            follows.Add(atoi(token));
        token = tokens.Next();
        if (token != 0)
            unit->AutocreateNo = atoi(token) != 0;
        token = tokens.Next();
        if (token != 0)
            unit->AutocreateYes = atoi(token) != 0;
        if (!unit->Unlimbo(coord, dir)) {
            delete unit;
            continue;
        }
        int strength = Scaled_Strength(health, unit->Type->Strength);
        unit->Strength = strength == 0 ? 1 : strength;
        if (SessionType == 0 || unit->House->Is_Human()) {
            unit->Queue_Mission(mission, false);  // m5.1: and Commence, as the exe
            if (unit->Ready_To_Commence())
                unit->Commence();
        } else
            unit->Enter_Idle_Mode(false);
        made++;
    }
    // The followers (trains): the [Units] index of the car behind.
    for (int i = 0; i < Units.Count(); i++) {
        int follower = i < follows.Count() ? follows[i] : -1;
        Units[i]->FollowerCar = follower >= 0 && follower < Units.Count() ? Units[follower] : 0;
    }
    RA2Log("[Units]: %d of %d entries placed", made, count);
}

// ---------------------------------------------------------------------
// Phase 5 m5.1: the unit's logic.

namespace {

// The unit's type deploys into a building that is one of the rules'
// BaseUnit= (the MCV; Rules +0x7CC).
bool Is_Base_Unit(UnitTypeClass const *type)
{
    if (type == 0 || type->DeploysInto == 0)
        return false;
    for (int i = 0; i < Rule.BaseUnit.Count(); i++)
        if (Rule.BaseUnit[i] == type)
            return true;
    return false;
}

// AI_House_Deploys_Base: m5.5 (Base.cpp, HouseAI.h).

}  // namespace

// game.exe 0x006FB100 (partial, see Unit.h)
void UnitClass::AI(void)
{
    // ---- m5.7-teleport ----
    if (Chrono_Warp_AI())
        return;
    // ---- end ----
    if (Is_Base_Unit(Type) && House != 0 && !House->Is_Human() && SessionType != 0
        && Mission != MISSION_HUNT && Mission != MISSION_UNLOAD
        && AI_House_Deploys_Base(House, true))
        Queue_Mission(MISSION_HUNT, false);
    if (Ready_To_Commence())
        Commence();
    FootClass::AI();
    if (!IsActive)
        return;
    if (Ready_To_Commence())
        Commence();
}

// game.exe 0x00707A40 (partial, see Unit.h)
bool UnitClass::Ready_To_Commence(void) const
{
    if (Mission == MISSION_STICKY || Mission == MISSION_RESCUE)
        return false;
    if (MissionQueue != MISSION_ENTER) {
        // Phase 7 m7.4: the locomotor's vtable +0x80 (Is_Moving_Now), not
        // +0x10: a balloon (Kirov) hovering at its destination stays
        // "moving" and would never leave a team's Move (SOV11).
        if (Locomotor != 0 && Locomotor->Is_Moving_Now() && Height() >= 0 && Mission != MISSION_GUARD
            && (Mission != MISSION_ATTACK || TarCom != 0) && !IsMissionChanged)
            return false;
    }
    return true;
}

// --- m5.5: the AI MCV's Hunt (Base.cpp AI_MCV_Mission_Hunt) ---
// game.exe 0x00702F60 (vtable +0x210)
int UnitClass::Mission_Hunt(void)
{
    int delay = AI_MCV_Mission_Hunt(this);
    if (delay >= 0)
        return delay;
    return FootClass::Mission_Hunt();
}
// --- end m5.5 ---

#if RA2_YURI
// Phase 9 m9.3: the slave miner's kick of gamemd.exe 0x00740810 /
// 0x00744100 (Mission_Guard / Mission_Area_Guard): in the mission for
// SlaveMinerKickFrameDelay= frames and Should_Wake: look for ore again.
bool UnitClass::Slave_Miner_Kick(void)
{
    if (SlaveManager == 0)
        return false;
    Read_Slave_Rules();
    if (SlaveRules.SlaveMinerKickFrameDelay + MissionStartFrame >= Frame || !SlaveManager->Should_Wake())
        return false;
    SlaveManager->Resume();
    RA2Log("m9.3: %s %ld wakes up to look for ore (frame %d)", Name(), UniqueID, Frame);
    return true;
}

// gamemd.exe 0x00744100 (YR vtable +0x220): the kick, then FootClass's.
int UnitClass::Mission_Area_Guard(void)
{
    if (Slave_Miner_Kick()) {
        int delay = Control().Normal_Delay();
        return Scen.Random.Random_Ranged(0, 2) + delay;
    }
    return FootClass::Mission_Area_Guard();
}
#endif

// game.exe 0x00704440 (partial, see Unit.h)
int UnitClass::Mission_Guard(void)
{
    if (Is_Base_Unit(Type) && House != 0 && !House->Is_Human()
        && AI_House_Deploys_Base(House, false)) {
        Queue_Mission(MISSION_UNLOAD, false);
        int delay = Control().Normal_Delay();
        return Scen.Random.Random_Ranged(0, 2) + delay;
    }
#if RA2_YURI
    // Phase 9 m9.3: gamemd.exe 0x00740810 (UnitClass Mission_Guard, YR
    // vtable +0x21C) starts with the slave miner's kick.
    if (Slave_Miner_Kick()) {
        int delay = Control().Normal_Delay();
        return Scen.Random.Random_Ranged(0, 2) + delay;
    }
#endif
    if (Guard_Harvester())  // m5.8 (0x00704445)
        return 1;
    return FootClass::Mission_Guard();
}
// m5.3 combat (Unit.h "m5.3 combat"; docs/findings.md "Combat ... (m5.3)").

#include "Combat.h"

// game.exe 0x00704C00
int UnitClass::Can_Fire(AbstractClass *target, int which, bool check_range) const
{
    int e = TechnoClass::Can_Fire(target, which, check_range);
    if (e != FIRE_OK)
        return e;
    WeaponStruct const *w = Get_Weapon(which);
    if (w != 0 && w->WeaponType != 0 && w->WeaponType->OmniFire)
        return FIRE_OK;
    int diff = (short)(Weapon_Facing() - Direction_To(target));
    if (diff < 0)
        diff = -diff;
    int limit = (Type != 0 && Type->ROT != 0 ? 16 : 8) << 8;
    if (diff > limit)
        return FIRE_FACING;
    return FIRE_OK;
}

// game.exe 0x006FBC90 (m5.2-D: Rotation_AI 0x006FB890 follows it)
void UnitClass::Firing_AI(void)
{
    if (Type == 0)
        return;
    // m5.2-D: the turret is Rotation_AI's (0x006FB890, after Firing_AI in
    // Unit::AI 0x006FB100; called below until m5.1's Unit::AI does).
    if (TarCom != 0) {
        int which = Select_Weapon(TarCom);
        int e = Can_Fire(TarCom, which, true);
        if (e == FIRE_OK) {
            Fire_At(TarCom, which);
        } else if (e == FIRE_FACING && !Type->Turret) {
            // The body turns to the target (standing units; m5.2's
            // locomotors own the moving case).
            PrimaryFacing.Set_Desired(Direction_To(TarCom));
        }
#if RA2_YURI
        // m9.3: gamemd.exe 0x00736FD9, a gattling spins up while it fires
        // or is about to (OK, REARM, FACING, ROTATING) and down otherwise.
        if (Type->IsGattling) {
            if (e == FIRE_OK || e == FIRE_REARM || e == FIRE_FACING || e == FIRE_ROTATING)
                Gattling_Rate_Up(1);
            else
                Gattling_Rate_Down(1);
        }
    } else if (Type->IsGattling) {
        Gattling_Rate_Down(1);  // 0x00737108: no target
#endif
    }
    Rotation_AI();  // m5.2-D
}

// game.exe 0x006FD3A0. Crew escape: the exe draws
// Scen.Random_Ranged(0, 0x7FFFFFFE) against CrewEscape for crewed types
// and makes the survivor (more draws); the draw is taken, the crew is not
// made (not ported).
void UnitClass::Destroyed(TechnoClass *killer)
{
    (void)killer;
    Techno_Death_Anims(this);
    if (Type != 0 && Type->Crewed)
        (void)Scen.Random.Random_Ranged(0, 0x7FFFFFFE);
    Combat_Remove(this);
}
// --- end m5.3 ---

// m5.4 production (Unit.h "m5.4"; docs/findings.md "Production,
// buildings and economy (m5.4)"): the MCV deploy.

#include "Building.h"
#include "Infantry.h"
#include "Aircraft.h"
#include "Production.h"

namespace {

// 0x0045EC90 (BuildingTypeClass, inferred): the facing a unit deploys
// into the type at: 0x80 (south west) unless one of the type's +0x135E,
// +0x1362..+0x1364 flags is set (not read by the port; none on the
// construction yards).
int Deploy_Dir(BuildingTypeClass const *type)
{
    return 0x80;
}

// Every techno that targets `from` targets `to` (0x006FE2D9's loop over
// the techno vector 0x00A40C24).
template <class T> void Retarget(TypeList<T *> &list, TechnoClass *from, TechnoClass *to)
{
    for (int i = 0; i < list.Count(); i++) {
        T *techno = list[i];
        if (techno->TarCom == from && techno->IsActive && techno != from && techno != to)
            techno->Assign_Target(to);
    }
}

}  // namespace

// game.exe 0x006FDFC0
bool UnitClass::Try_To_Deploy(void)
{
    if (Type == 0 || Type->DeploysInto == 0 || IsInLimbo)
        return false;
    // Not while the locomotor drives (0x006FE004, m5.2).
    if (Is_Locomotor_Moving())
        return false;
    BuildingTypeClass *btype = Type->DeploysInto;
    // The foundation's top left: the unit's cell, or one up and left
    // (0x00851A8C) for the types 0x0045EC50 does not except.
    CellStruct cell = Get_Cell();
    cell.X -= 1;
    cell.Y -= 1;
    // The type's placement check (vtable +0xA8) with the unit lifted.
    Mark(MARK_UP);
    bool fits = Building_Type_Fits(btype, cell);
    Mark(MARK_DOWN);
    if (!fits) {
        IsDeploying = false;
        RA2Log("m5.4: %s cannot deploy at %d,%d", Name(), cell.X, cell.Y);
        if (Vox_Is_Current_Player(House))
            EVA_Speak("EVA_CannotDeployHere");  // m6.2: 0x006FE0E2
        return false;
    }
    // Turn to the deploy facing first (0x006FE17A: the 8-bit facing).
    int dir = Deploy_Dir(btype);
    int now = ((((unsigned short)PrimaryFacing.Current() >> 7) + 1) >> 1) & 0xFF;
    if (now != dir) {
        if (!PrimaryFacing.Is_Rotating())
            PrimaryFacing.Set_Desired((short)(dir << 8));
        IsDeploying = true;
        return true;
    }
    bool selected = IsSelected;
    Mark(MARK_UP);
    BuildingClass *building = new BuildingClass(btype, House);
    building->Queue_Mission(MISSION_CONSTRUCTION, false);
    CoordStruct coord = Cell_Coord(cell);
    if (!building->Unlimbo(coord, 0)) {
        delete building;
        Mark(MARK_DOWN);
        IsDeploying = false;
        return false;
    }
    Retarget(Units, this, building);
    Retarget(Infantry, this, building);
    Retarget(Aircraft, this, building);
    Retarget(Buildings, this, building);
    building->IsReadyToCommence = true;
#if RA2_YURI
    // Phase 9 m9.3: gamemd.exe 0x007393C0 hands the slave manager to the
    // building (0x006B0D10 Deploying, 0x006AF580 Transfer).
    if (SlaveManager != 0) {
        SlaveManager->Deploying();
        SlaveManager->Transfer(building);
    }
#endif
    AI_Base_Deployed(House, building);  // m5.5: the AI's base plan (0x004EF5A0)
    // The strength in proportion (0x006FE52A: ftol(ratio * Strength), >= 1).
    int strength = Ftol_Int(Health_Ratio() * (double)btype->Strength);
    building->Strength = strength > 1 ? strength : 1;
    if (selected)
        building->Select();
    RA2Log("m5.4: %s deploys into %s at %d,%d (frame %d)", Name(), building->Name(), cell.X, cell.Y,
           Frame);
    if (AttachedTag != 0) {
        building->Attach_Tag(AttachedTag);
        AttachedTag = 0;
    }
    Combat_Remove(this);
    return true;
}

// game.exe 0x00703BD0 (see Unit.h). The deployer's check is
// Try_To_Deploy's: the DeploysInto foundation at the cell (-1, -1) with
// the unit lifted (0x00703D9B..0x00703E4B, vtable +0xA8 of the type).
int UnitClass::What_Action(ObjectClass *object)
{
    int action = TechnoClass::What_Action(object);
    if (action != ACTION_SELF)
        return action;
    if (Type != 0 && Type->DeploysInto != 0) {
        CellStruct cell = Get_Cell();
        cell.X -= 1;
        cell.Y -= 1;
        Mark(MARK_UP);
        bool fits = Building_Type_Fits(Type->DeploysInto, cell);
        Mark(MARK_DOWN);
        return fits ? ACTION_SELF : ACTION_NODEPLOY;
    }
    if (Type != 0 && Type->Passengers > 0 && Passengers.NumPassengers > 0)
        return ACTION_SELF;
    return ACTION_NONE;
}

// game.exe 0x006FD5A0 (see Unit.h)
bool UnitClass::Active_Click_With(int action, ObjectClass *object)
{
    if (object == this && (action == ACTION_NOMOVE || action == ACTION_ATTACK))
        return false;
    if (action == ACTION_NODEPLOY)
        return false;
    return TechnoClass::Active_Click_With(action, object);
}

// game.exe 0x00701580
int UnitClass::Mission_Unload(void)
{
    // ---- m5.7-transport ----
    if (Type != 0 && Type->Passengers > 0)
        return Transport_Unload();
    // ---- end ----
    // m5.8: the harvester part (0x00701BB0 on, UnitHarvest.cpp).
    if (Type != 0 && (Type->Harvester || Type->Weeder))
        return Mission_Unload_Harvester();
    if (Type != 0 && Type->DeploysInto != 0) {
        switch (Status) {
        case 0:
            Status = 1;
            // fall through
        case 1:
            Try_To_Deploy();
            if (IsActive && !IsInLimbo) {
                if (IsDeploying)
                    Status = 2;
                else if (House != 0 && !House->Is_Human())
                    Queue_Mission(MISSION_HUNT, false);
                else
                    Queue_Mission(MISSION_GUARD, false);
            }
            break;
        case 2:
            if (!IsDeploying) {
                Enter_Idle_Mode(false);
                Commence();
            } else if (!Try_To_Deploy()) {
                IsDeploying = false;
            }
            break;
        default:
            break;
        }
    }
    int delay = Control().Normal_Delay();
    return Scen.Random.Random_Ranged(0, 2) + delay;
}

#include <stdlib.h>

#include "Matrix3d.h"

// ---------------------------------------------------------------------
// m5.2-D movement (Unit.h "m5.2-D movement"; docs/findings.md "Movement").

namespace {

// The exe's 8-way direction of a 16-bit facing: (((f >> 12) + 1) >> 1) & 7.
int Dir8_Of(short facing)
{
    return ((((unsigned short)facing >> 12) + 1) >> 1) & 7;
}

// game.exe 0x00707980 / 0x007079E0: the bridge deck when the coordinate
// is at least BridgeHeight above the cell's floor.
bool Unit_On_Deck(CellClass const *cell, CoordStruct const &coord)
{
    return (cell->Flags & 0x100) != 0 && Map.Get_Cell_Floor_Height(coord) + 4 * CELL_HEIGHT <= coord.Z;
}

} // namespace

// game.exe 0x00703040. Not ported (no such objects yet): tubes (facing 8
// and the tunnel direction tests; no RA2 map has them), the
// MovementRestrictedTo tunnel/ramp tile tests (only the land test), the
// map edge test of vtable +0x2F4 (false), the parasite victim, radio
// links into buildings, gates, the building kinds (repair bay,
// invisible, laser fence, +0x135A, bib), ArchiveTarget, cloaked enemies,
// HasAbility(CRUSHER), the wall's owner (cell +0x50: taken as an ally)
// and the projectile flag +0x275 of the last test (an armed unit
// attacks).
MoveType UnitClass::Can_Enter_Cell(CellClass *cell, int facing, int level, CellClass *from, bool flag)
{
    if (cell == 0 || Type == 0)
        return MOVE_NO;
    bool bridge = (cell->Flags & 0x100) != 0;
    bool alt = bridge && (level == -1 || abs(level - cell->Level) > 1);
    unsigned occupation = cell->OccupationFlags & 0xFF;
    bool unit_here = ((cell->OccupationFlags >> 5) & 1) != 0;
    int infantry_owner = cell->InfantryOwner;
    int result = MOVE_OK;
    bool crush = false;

    if (Type->MovementRestrictedTo != -1 && cell->LandType != Type->MovementRestrictedTo &&
        cell->LandType != LAND_TUNNEL)
        return MOVE_NO;
    if (facing == 8)
        return MOVE_NO;     // a tube: none
    if (Check_Level(cell, facing, level, alt, from) == MOVE_NO)
        return MOVE_NO;
    if (level == cell->Level + 4 && bridge) {
        occupation = cell->AltOccupationFlags & 0xFF;
        infantry_owner = cell->AltInfantryOwner;
        alt = true;
    }
    if (IsWithinUsableArea && !Map.Is_Within_Usable_Area(cell))  // perf (combat): same test
        return MOVE_NO;

    result = FootClass::Can_Enter_Cell(cell, facing, level, from, flag);
    if (result == MOVE_NO)
        return MOVE_NO;

    WeaponStruct const *primary = Get_Weapon(0);
    bool armed = primary != 0 && primary->WeaponType != 0;
    if (cell->OverlayTypeIndex != -1 && cell->OverlayTypeIndex < OverlayTypeClass::Array.Count()) {
        OverlayTypeClass const *overlay = OverlayTypeClass::Array[cell->OverlayTypeIndex];
        if (overlay->Crate && (House == 0 || !House->Is_Human()) && SessionType == 0)
            return MOVE_NO;
        if (overlay->Wall) {
            if (overlay->Crushable && Type->Crusher) {
                if (result < MOVE_FRIENDLY_DESTROYABLE)
                    result = MOVE_FRIENDLY_DESTROYABLE;
            } else {
                if (!armed)
                    return MOVE_NO;
                WarheadTypeClass const *wh = primary->WeaponType->Warhead;
                if (wh == 0 || !(wh->Wall || (wh->Wood && overlay->Armor == 6)))
                    return MOVE_NO;
                if (result < MOVE_FRIENDLY_DESTROYABLE)
                    result = MOVE_FRIENDLY_DESTROYABLE;
            }
        }
    }

    for (ObjectClass *obj = alt ? cell->AltOccupierPtr : cell->OccupierPtr; obj != 0; obj = obj->Next) {
        if (obj == this) {
            occupation &= ~(unsigned)OCCUPY_UNIT;
            unit_here = false;
            continue;
        }
        RTTIType rtti = obj->What_Am_I();
        // m5.8 (0x007034B8): a building in radio contact (the refinery's
        // dock) does not block outside its NumberImpassableRows columns
        // (0x00453AF0; -1: all of it blocks).
        if (rtti == RTTI_BUILDING && Radio_Contains(this, static_cast<BuildingClass *>(obj))) {
            BuildingClass *b = static_cast<BuildingClass *>(obj);
            int rows = b->Type != 0 ? b->Type->NumberImpassableRows : -1;
            if (rows != -1 && cell->MapCoords.X >= b->Get_Cell().X + rows)
                continue;
            // Port (inferred): the weapons factory lets its new unit
            // drive out (the exe's way through the door is not traced).
            if (b->Type != 0 && b->Type->WeaponsFactory)
                continue;
        }
        if (Type->SmallVisceroid && rtti == RTTI_UNIT && static_cast<UnitClass *>(obj)->Type != 0 &&
            static_cast<UnitClass *>(obj)->Type->SmallVisceroid)
            return MOVE_OK;
        if (Mission == MISSION_ENTER && obj == NavCom && rtti == RTTI_UNIT)
            return MOVE_OK;
        bool is_foot = rtti == RTTI_UNIT || rtti == RTTI_INFANTRY || rtti == RTTI_AIRCRAFT;
        if (House != 0 && House->Is_Ally(obj->Owner())) {
            FootClass *foot = is_foot ? static_cast<FootClass *>(obj) : 0;
            bool moving = foot != 0 && (foot->NavCom != 0 || foot->PrimaryFacing.Is_Rotating() ||
                                        (foot->Locomotor != 0 && foot->Locomotor->Is_Moving()));
            if (moving) {
                int mine = Dir8_Of(PrimaryFacing.Current());
                int his = Dir8_Of((short)(foot->PrimaryFacing.Current() + 0x7FFF));
                if (mine == his) {
                    // Head-on: blocked when it is close and straight ahead.
                    CoordStruct a = Center_Coord();
                    CoordStruct b = obj->Center_Coord();
                    int dx = a.X - b.X;
                    int dy = a.Y - b.Y;
                    int dz = a.Z - b.Z;
                    int dist = Ftol_Int(Fast_Sqrt((double)(dx * dx + dy * dy) + (double)(dz * dz)));
                    if (dist <= 0x1FF && Dir8_Of(Direction_To(obj)) == mine)
                        return MOVE_NO;
                }
                if ((foot->MarksOccupation && rtti != RTTI_INFANTRY) ||
                    (foot->Locomotor != 0 && foot->Locomotor->Will_Jump_Tracks())) {
                    if (result < MOVE_MOVING_BLOCK)
                        result = MOVE_MOVING_BLOCK;
                }
            } else {
                if (rtti == RTTI_BUILDING)
                    return MOVE_NO;
                if (result < MOVE_TEMP)
                    result = MOVE_TEMP;
            }
        } else {
            if (Type->Crusher && obj->Class_Of() != 0 && obj->Class_Of()->Crushable) {
                crush = true;
                continue;
            }
            if (!armed && !Type->IsTrain)
                return MOVE_NO;
            if (rtti == RTTI_TERRAIN) {
                WarheadTypeClass const *wh = armed ? primary->WeaponType->Warhead : 0;
                if (wh == 0 || !wh->Wood)
                    return MOVE_NO;
            }
            if (result < MOVE_DESTROYABLE)
                result = MOVE_DESTROYABLE;
        }
    }
    if (!alt && Rule.Land_Speed(cell->LandType, Type->SpeedType) == 0.0f)
        return MOVE_NO;
    if (result != MOVE_OK)
        return (MoveType)result;
    if (crush) {
        if (!unit_here)
            return MOVE_OK;
        ObjectClass *u = cell->Find_Object(RTTI_UNIT);
        return (u != 0 && u->Class_Of() != 0 && u->Class_Of()->Crushable) ? MOVE_OK : MOVE_MOVING_BLOCK;
    }
    if ((occupation & 0x3F) == 0)
        return MOVE_OK;
    if (unit_here)
        return MOVE_MOVING_BLOCK;
    if (infantry_owner != -1) {
        HouseClass *owner = infantry_owner < Houses.Count() ? Houses[infantry_owner] : 0;
        if (House != 0 && House->Is_Ally(owner))
            return MOVE_MOVING_BLOCK;
    }
    if (Type->Crusher)
        return MOVE_OK;     // the enemy infantry is crushed (Overrun_Square)
    if (Type->IsTrain)
        return MOVE_DESTROYABLE;
    return armed ? MOVE_DESTROYABLE : MOVE_NO;
}

// game.exe 0x00707980
void UnitClass::Mark_Occupation_Bits(CoordStruct const &coord)
{
    CellClass *cell = Map[Coord_Cell(coord)];
    if (cell == 0)
        return;
    if (Unit_On_Deck(cell, coord))
        cell->AltOccupationFlags |= OCCUPY_UNIT;
    else
        cell->OccupationFlags |= OCCUPY_UNIT;
}

// game.exe 0x007079E0
void UnitClass::Clear_Occupation_Bits(CoordStruct const &coord)
{
    CellClass *cell = Map[Coord_Cell(coord)];
    if (cell == 0)
        return;
    if (Unit_On_Deck(cell, coord))
        cell->AltOccupationFlags &= ~(unsigned)OCCUPY_UNIT;
    else
        cell->OccupationFlags &= ~(unsigned)OCCUPY_UNIT;
}

// game.exe 0x007053F0 (the parts a move to a cell or an object needs;
// BalloonHover, the radio and dock links, the harvester and teleport
// piggybacks, trains, tunnels, ion storms and the factory exit are not
// ported).
void UnitClass::Assign_Destination(AbstractClass *target, bool flag)
{
    if (target == 0 && NavCom != 0 && TarCom != 0 && NavCom == TarCom)
        return;
    // The exe's +0x190 (force a new path) is never set in the port.
    if (target == NavCom)
        return;
    if (Mission != MISSION_ENTER && MissionQueue != MISSION_ENTER)
        PathDirections[0] = PATH_END;
    if (Locomotor != 0 && !Locomotor->Is_Powered())
        Locomotor->Power_On();
    FootClass::Assign_Destination(target, flag);
}

// game.exe 0x006FE610. Not ported: Deploy_Check (no DeploysInto unit
// moves yet), the radio, dock and harvester parts, NextMission (m5.1's
// mission loop), the impassable-cell check (C4 / scatter) and the
// crushable wall.
void UnitClass::Per_Cell_Process(PCPType why)
{
    // m5.5: 0x006FE610's start: a deploying unit (turned or at a cell's
    // centre) goes on with Try_To_Deploy (the AI MCV's Hunt waits on it).
    if ((why == PCP_ROTATION || why == PCP_END) && IsDeploying) {
        Try_To_Deploy();
        if (!IsActive)
            return;
    }
    if (why == PCP_END) {
        Look();
        // vtable +0x2EC (Get_ROF(1)) / 4, truncating: the guard re-scan.
        if (NavCom == 0 && PathDirections[0] == PATH_END)
            GuardScanTimer.Set(Get_ROF(1) / 4);
    }
    Overrun_Square(Get_Cell(), false);
    if (IsActive)
        FootClass::Per_Cell_Process(why);
}

// game.exe 0x006FB890 (Unit::AI calls it after Firing_AI). The exe's
// ObjectClass +0x107 gate (inferred) and the +0x3F0 latch are not
// ported.
void UnitClass::Rotation_AI(void)
{
    if (Type == 0)
        return;
    WeaponStruct const *primary = Get_Weapon(0);
    bool valid = primary != 0 && primary->WeaponType != 0;
    if (TarCom != 0 && !TurretRotating) {
        short dir = Direction_To(TarCom);
        if (Type->Turret) {
            if (valid)
                TurretFacing.Set_Desired(primary->TurretLocked ? PrimaryFacing.Current() : dir);
        } else if (Type->SpeedType == 1 && NavCom == 0 && (Locomotor == 0 || !Locomotor->Is_Moving()) &&
                   PrimaryFacing.Current() == dir) {
            PrimaryFacing.Set_Desired(dir);
        }
    }
    if (Type->TurretSpins) {
        int step = ((((unsigned short)TurretFacing.Current() >> 7) + 1) >> 1) & 0xFF;
        TurretFacing.Set((short)((step + 8) << 8));
    } else {
        TurretRotating = false;
        if (Type->Turret) {
            if (TurretFacing.Is_Rotating()) {
                TurretRotating = true;
            } else if (TarCom == 0) {
                if (NavCom != 0 && !(valid && primary->TurretLocked))
                    TurretFacing.Set_Desired(Direction_To(NavCom));
                else
                    TurretFacing.Set_Desired(PrimaryFacing.Current());
            }
        }
    }
}
// --- end m5.2-D ---

// ---------------------------------------------------------------------
// ---- m5.7-transport (Unit.h "m5.7-transport"; FootCargo.cpp) ----

#include "Cell.h"
#include "MapZones.h"
#include "Team.h"
#include "WalkLocomotion.h"

// m5.7: once-per-kind event lines (Loco_Trace_Once, Locomotion.h).
static bool LocoTraceOnce0 = false;

namespace {

// 0x00851A70: the eight neighbour cells, north (-Y) first, clockwise.
short const TransportAdjacentX[8] = {0, 1, 1, 1, 0, -1, -1, -1};
short const TransportAdjacentY[8] = {-1, -1, 0, 1, 1, 1, 0, -1};

// 0x007F8F4C: the body facing that turns the rear to neighbour d.
int const UnloadFacing[8] = {4, 5, 6, 7, 0, 1, 2, 3};

// The exe's empty cell (0x00AD0488 here) is (0,0).
bool Is_Empty_Cell(CellStruct const &c)
{
    return c.X == 0 && c.Y == 0;
}

// The exe's 8-way direction of a 16-bit facing without the final mask
// (0..8): ((f >> 12) + 1) >> 1.
int Dir8_Raw(unsigned short facing)
{
    return ((facing >> 12) + 1) >> 1;
}

// The exe's 256-step direction of a 16-bit facing as a signed char
// (((f >> 7) + 1) >> 1, the low byte).
int Dir256_Signed(unsigned short facing)
{
    return (signed char)(unsigned char)(((facing >> 7) + 1) >> 1);
}

// The exe's AbstractClass flag 4 (a FootClass).
bool Is_Foot_Object(ObjectClass const *object)
{
    RTTIType rtti = object->What_Am_I();
    return rtti == RTTI_UNIT || rtti == RTTI_INFANTRY || rtti == RTTI_AIRCRAFT;
}

// game.exe 0x00468A20 (PassengersClass, inferred name Total_Size): the
// passengers' Size= summed, truncated after each one (ftol).
int Passengers_Size(TechnoClass::PassengersClass const &list)
{
    int sum = 0;
    ObjectClass *o = list.First;
    for (int i = 0; o != 0 && i < list.NumPassengers; i++, o = o->Next) {
        TechnoTypeClass const *type = static_cast<TechnoClass *>(o)->Techno_Type_Class();
        sum = (int)((double)sum + (type != 0 ? type->Size : 1.0));
    }
    return sum;
}

// The capacity test of DOCKING and CAN_LOAD (inline three times in
// 0x006FC1F0): Passengers= must hold the passengers' sizes plus the
// newcomer's (the x87 compare of the int against the double sum), and
// the newcomer's Size= must not be above SizeLimit=.
bool Transport_Has_Room(UnitClass const *unit, TechnoClass const *passenger)
{
    TechnoTypeClass const *ptype = passenger->Techno_Type_Class();
    double size = ptype != 0 ? ptype->Size : 1.0;
    double total = (double)Passengers_Size(unit->Passengers) + size;
    if ((double)unit->Type->Passengers < total)
        return false;
    return !(size > unit->Type->SizeLimit);
}

} // namespace

// game.exe 0x007072D0 (vtable +0x15C)
void UnitClass::Scatter(CoordStruct const &threat, bool forced, bool nokidding)
{
    if (Type == 0 || !Can_Move_On_Mission())
        return;
    // The teleport locomotor (IPersist::GetClassID against 0x007A1FD0)
    // never scatters.
    if (Locomotor != 0 && Locomotor->Kind() == LOCO_TELEPORT)
        return;
    if (!Control().Scatter && !forced)
        return;
    if (PrimaryFacing.Is_Rotating())
        return;
    if (NavCom != 0 && !nokidding)
        return;
    // +0x5C8 (inferred: a unit that must stay) is not kept: false.
    bool empty = threat.X == 0 && threat.Y == 0 && threat.Z == 0;
    if (empty) {
        // Any nearby free cell (MapClass::NearByLocation, no Scen.Random).
        CellStruct own = Coord_Cell(Head_To_Coord());
        CellStruct to = Map_Nearby_Location(own, Type->SpeedType, -1, 0, OnBridge, 1, 1, false, true, false,
                                            true, Make_Cell(0, 0), false);
        if (!Is_Empty_Cell(to)) {
            Assign_Destination(Map[to], true);
            RA2Log("Scatter: %s %ld to (%d,%d) frame %d", Name(), UniqueID, to.X, to.Y, Frame);
        }
        return;
    }
    if (Control().Paralyzed)
        return;
    // +0x5B9 (a harvester at its refinery) is not kept: false.
    if (NavCom != 0 && (!nokidding || TurretRotating))
        return;
    if (TarCom != 0 && !forced && Scen.Random.Random_Ranged(1, 4) != 1)
        return;
    // Away from the threat: the direction from the threat to the unit,
    // then a Scen.Random draw of 0..2 around it (start one step left).
    // The exe also has a facing-based start for an empty threat here;
    // the empty threat returned above, so it is never reached.
    double y = (double)threat.Y - (double)Coord.Y;
    double x = (double)Coord.X - (double)threat.X;
    unsigned short dir = (unsigned short)Dir_From_Rad(Fast_ArcTan2(y, x));
    int r = Scen.Random.Random_Ranged(0, 2);
    Scatter_To_Neighbour((r + Dir8_Raw(dir) - 1) & 7);
}

// game.exe 0x006FC1F0 (vtable +0x17C, partial), the transport cases
// (m5.7-transport; the dock cases and the rest: UnitHarvest.cpp's
// UnitClass::Receive_Message, which calls this first).
RadioMessageType UnitClass::Transport_Receive_Message(RadioClass *from, RadioMessageType message, long &param,
                                                      bool &handled)
{
    handled = true;
    switch ((int)message) {
    case RADIO_DOCKING: {
        // "May I come in?" from a passenger (Mission_Enter repeats it).
        if (Type == 0 || from == 0)
            break;
        TechnoClass *passenger = static_cast<TechnoClass *>(from);
        if (((Locomotor != 0 && Locomotor->Is_Moving()) || NavCom != 0) && Get_Mission() == MISSION_MOVE)
            return RADIO_NEGATIVE;
        if (Contact(0) != from) {
            if (!Transport_Has_Room(this, passenger))
                return RADIO_NEGATIVE;
            if (!Has_Any_Link())
                Transmit_Message(RADIO_HELLO, from);
        }
        if (NavCom == 0) {
            // A passenger that cannot reach the transport (another zone of
            // its MovementZone=), or a transport on water: the transport
            // drives to it.
            TechnoTypeClass const *ptype = passenger->Techno_Type_Class();
            int mzone = ptype != 0 ? ptype->MovementZone : 0;
            unsigned own_zone = Map_Movement_Zone_Type(LastMapCoords, mzone, false);
            unsigned their_zone = (unsigned)-1;
            if (Is_Foot_Object(passenger))
                their_zone = Map_Movement_Zone_Type(static_cast<FootClass *>(passenger)->LastMapCoords, mzone,
                                                    false);
            if (own_zone != their_zone || Map[Get_Cell()]->LandType == LAND_WATER) {
                Assign_Destination(passenger, true);
                return RADIO_DOCKING;
            }
        }
        if (Type->Passengers <= 0 || !Transport_Has_Room(this, passenger))
            break;
        FootClass::Receive_Message(from, message, param);
        if ((Locomotor == 0 || !Locomotor->Is_Moving()) && !TurretRotating && !IsTethered &&
            Transmit_Message(RADIO_ARE_YOU_FREE, from) == RADIO_ROGER) {
            // COME_HERE carries the transport in the param (the exe's
            // pointer in the long).
            param = (long)this;
            if (Transmit_Message(RADIO_COME_HERE, param, from) != RADIO_ROGER)
                Transmit_Message(RADIO_OVER_OUT, from);
        }
        return RADIO_ROGER;
    }
    case RADIO_CAN_LOAD: {
        // "Is there room?" from a passenger standing in the cell.
        if (Type == 0 || Type->Passengers == 0 || from == 0)
            return RADIO_STATIC;
        TechnoClass *passenger = static_cast<TechnoClass *>(from);
        if (House == 0 || !House->Is_Ally(passenger->Owner()))
            return RADIO_STATIC;
        if (BeingWarpedOut)
            return RADIO_STATIC;
        // The passenger's +0x234, its +0x580 (a foot) and its +0x230
        // (with +0x24) refuse too; the port keeps none of them (0).
        if (!Transport_Has_Room(this, passenger))
            return RADIO_NEGATIVE;
        return RADIO_ROGER;
    }
    default:
        break;
    }
    handled = false;
    return RADIO_STATIC;
}

// game.exe 0x00704730 (vtable +0x2D8, without an object)
int UnitClass::Desired_Unload_Facing(CellStruct &cell)
{
    // The rear of the body (the facing turned by half a circle).
    unsigned short rear = (unsigned short)(PrimaryFacing.Current() + 0x7FFF);
    int reference = Dir256_Signed(rear);
    int best = -1;
    int best_dir = 0;
    CellStruct own = Get_Cell();
    for (int d = 0; d < 8; d++) {
        CellStruct c = Make_Cell(own.X + TransportAdjacentX[d], own.Y + TransportAdjacentY[d]);
        CellClass *target = Map[c];
        int score = -128;
        unsigned occupation = target->OccupationFlags & 0xFF;
        if (Rule.Land_Speed(target->LandType, 0) != 0.0f && (occupation & 0xE0) == 0 &&
            (occupation & 0x1F) != 0x1F) {
            // A techno in the cell must be an ally (FindTechnoNearestTo:
            // the port takes the first techno of the cell).
            TechnoClass *techno = target->Techno();
            if (techno == 0 || (House != 0 && House->Is_Ally(techno->Owner())))
                score = 128;
        }
        int diff = Dir256_Signed((unsigned short)(d << 13)) - reference;
        score -= diff < 0 ? -diff : diff;
        if (d == 4)
            score -= 100;
        if (best == -1 || score > best) {
            best = score;
            best_dir = d;
        }
    }
    cell = Make_Cell(0, 0);
    int facing = 4;
    if (best > 0) {
        cell = Make_Cell(own.X + TransportAdjacentX[best_dir], own.Y + TransportAdjacentY[best_dir]);
        facing = UnloadFacing[best_dir];
    }
    if (Type != 0 && Type->IsTrain)
        facing = Dir8_Raw((unsigned short)PrimaryFacing.Current()) & 7;
    return facing;
}

// game.exe 0x00701580, the part of a type with Passengers= > 0
int UnitClass::Transport_Unload(void)
{
    switch (Status) {
    case 0: {
        if (Locomotor != 0 && Locomotor->Is_Moving())
            return 10;
        CellStruct own = Get_Cell();
        if (NavCom == 0 && Map[own]->LandType == LAND_WATER) {
            // An amphibious transport drives to the shore first (speed 2,
            // the exe's constant).
            CellStruct to = Map_Nearby_Location(own, 2, -1, 0, false, 1, 1, false, false, false, true,
                                                Make_Cell(0, 0), false);
            Assign_Destination(Map[to], true);
            return 10;
        }
        int count = Passengers.NumPassengers;
        CellStruct cell;
        int facing = Desired_Unload_Facing(cell);
        if (count == 0 || Is_Empty_Cell(cell)) {
            Queue_Mission(MISSION_GUARD, false);
            break;
        }
        // A type with TurretCount= (the IFV's Gunner) keeps one of
        // several passengers.
        if (Type->TurretCount > 0)
            UnloadKeep = count == 1 ? 0 : 1;
        if (Locomotor != 0)
            Locomotor->Do_Turn((short)(facing << 13));
        Status = 1;
        return 1;
    }
    case 1:
        if (TurretRotating)
            break;
        Status = 3;
        return 1;
    case 3: {
        if (Passengers.NumPassengers <= UnloadKeep) {
            Status = 4;
            break;
        }
        FootClass *p = Remove_First_Passenger();
        if (p == 0)
            break;
        // One passenger a round, from the rear: first a free cell with a
        // free cell behind it (the passenger walks on to the second), then
        // any free neighbour (that pass starts at the second direction).
        int start = Dir8_Raw((unsigned short)(PrimaryFacing.Current() + 0x7FFF));
        bool far = true;
        bool placed = false;
        int i = 0;
        while (i < 8) {
            int d = (start + i) & 7;
            CellStruct own = Get_Cell();
            CellStruct c1 = Make_Cell(own.X + TransportAdjacentX[d], own.Y + TransportAdjacentY[d]);
            CellStruct c2 = Make_Cell(c1.X + TransportAdjacentX[d], c1.Y + TransportAdjacentY[d]);
            bool c2_ok = p->Can_Enter_Cell(Map[c2], d, Cell_Level(), 0, true) == MOVE_OK;
            bool c1_ok = p->Can_Enter_Cell(Map[c1], d, Cell_Level(), 0, true) == MOVE_OK;
            bool take = false;
            if (c1_ok && (c2_ok || !far)) {
                take = (Map[c1]->Flags & 0x100) == 0;  // not onto a bridge
            } else if (far && i + 1 == 8) {
                far = false;
                i = 1;
                continue;
            }
            if (!take) {
                i++;
                continue;
            }
            CellClass *cell = Map[c1];
            CoordStruct centre = Make_Coord(c1.X * 256 + 0x80, c1.Y * 256 + 0x80, 0);
            // 0x0049CB70: the free spot; the bridge deck when the
            // coordinate is at least four levels above the floor.
            bool deck = (cell->Flags & 0x100) != 0 && centre.Z >= (cell->Level + 4) * CELL_HEIGHT;
            ScenarioLoading++;
            CoordStruct at = Find_Infantry_Subposition(cell, centre, false, deck);
            placed = p->Unlimbo(at, d * 32);
            ScenarioLoading--;
            if (placed) {
                CellStruct to = far ? c2 : c1;
                p->Queue_Mission(MISSION_MOVE, false);
                p->Assign_Destination(Map[to], true);
                TeamClass *team = Team_Of(this);
                if (team != 0)
                    team->Add_Member(p);
                if (Loco_Trace_Once(LocoTraceOnce0)) RA2Log("Transport: %s %ld unloaded %s %ld to (%d,%d) frame %d", Name(), UniqueID, p->Name(),
                       p->UniqueID, to.X, to.Y, Frame);
            }
            break;
        }
        if (!placed) {
            Passengers.Add(p);
            p->Clear_Discovered();
        }
        break;
    }
    case 4:
        Queue_Mission(MISSION_GUARD, false);
        IsMissionChanged = true;
        break;
    default:
        break;
    }
    int delay = Control().Normal_Delay();
    return Scen.Random.Random_Ranged(0, 2) + delay;
}
// ---- end ----

// ---------------------------------------------------------------------
// Phase 7 (m7.2): save games. UnitClass::Load (game.exe 0x00707C20):
// out of the unique ID table, FootClass's Load, the NoInit vtables, the
// ID table entry again, fix-ups for +0x5AC (Type) and +0x5B0
// (FollowerCar), +0x5C4 (the EBolt) cleared. Save (0x00707DB0) ends the
// EBolt and is FootClass's.

#include "Persist.h"

UnitClass::UnitClass(NoInitClass const &x) :
    FootClass(x)
{
    Type = 0;
    FollowerCar = 0;
    Animation = 0;
    FlagHouse = -1;
    IsDeploying = false;
    UnloadKeep = 0;
    IsHarvesting = false;
    IsUnloading = false;
    NoOreFound = false;
}

void UnitClass::Persist(PersistImage &image)
{
    FootClass::Persist(image);
    // +0xE0 is ObjectClass's stage: the harvesters' HarvStage (Techno)
    // and the visceroids' Animation share it; only a visceroid writes
    // its Animation.
    if (image.Loading || (Type != 0 && (Type->SmallVisceroid || Type->LargeVisceroid)))
        image.I32(0xE0, Animation);
    image.Bool(0x328, NoOreFound);
    image.Bool(0x57C, IsDeploying);  // FootClass's Unknown57C byte
    image.Ptr(0x5AC, Type);
    image.Ptr(0x5B0, FollowerCar);
    image.I32(0x5B4, FlagHouse);
    image.Bool(0x5B9, IsUnloading);
    image.Bool(0x5BA, IsHarvesting);
    image.I32(0x5CC, UnloadKeep);
}

void UnitClass::Persist_Loaded(void)
{
    FootClass::Persist_Loaded();
}

PERSIST_FACTORY(UnitClass, RTTI_UNIT);
