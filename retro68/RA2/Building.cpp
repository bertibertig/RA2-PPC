// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// BuildingClass of game.exe 1.006 (Building.cpp; see Building.h).

#include "Building.h"
#include "HouseAI.h"  // m5.5

#include <string.h>  // m5.6

#include <windows.h>

#include "Ccini.h"
#include "House.h"
#include "Map.h"
#include "Mouse.h"
#include "Objectini.h"
#include "Rules.h"
#include "Scenario.h"
#include "Session.h"
#include "Vox.h"  // m6.2
#include "Type.h"
#include "ra2_platform.h"
#include "Tag.h"  // m5.6
#include "Vocclass.h"  // m6.3

TypeList<BuildingClass *> Buildings;

namespace {

// The BSizeType sizes (0x007D19B8 names "1x1" .. "0x0"; "3x3Refinery" is
// 3x3 here: its missing corner is not ported).
signed char const FoundationSizes[][2] = {
    {1, 1}, {2, 1}, {1, 2}, {2, 2}, {2, 3}, {3, 2}, {3, 3}, {3, 5}, {4, 2}, {3, 3}, {1, 3},
    {3, 1}, {4, 3}, {1, 4}, {1, 5}, {2, 6}, {2, 5}, {5, 3}, {4, 4}, {3, 4}, {6, 4}, {0, 0}};

}  // namespace

void Foundation_Size(int foundation, int &width, int &height)
{
    int count = (int)(sizeof(FoundationSizes) / sizeof(FoundationSizes[0]));
    if (foundation < 0 || foundation >= count)
        foundation = 0;
    width = FoundationSizes[foundation][0];
    height = FoundationSizes[foundation][1];
}

// game.exe 0x00438CE0
BuildingClass::BuildingClass(BuildingTypeClass *type, HouseClass *house) :
    TechnoClass(house),
    IsReadyToCommence(false),
    Type(type),
    IsAllowedToSell(false),
    IsToRebuild(false),
    IsPowered(true),
    Spotlight(0),
    AIRepairable(false),
    Nominal(false),
    IsBaseMarked(false),
    IsGoingToBlow(false),
    C4TimerStart(-1),
    C4TimerLeft(0),
    C4AppliedBy(0)
{
    if (type != 0)
        Strength = type->Strength;
    int width;
    int height;
    Foundation_Size(type != 0 ? type->Foundation : 0, width, height);
    int n = 0;
    for (int y = 0; y < height; y++)
        for (int x = 0; x < width && n < 63; x++)
            OccupyCells[n++] = Make_Cell(x, y);
    OccupyCells[n] = Make_Cell(0x7FFF, 0x7FFF);
    Buildings.Add(this);
    if (house != 0)
        house->Add_Tracking(this);  // m5.6 (0x004EA970)
    Init_Capture_Manager();  // Phase 7: TechnoClass::Init 0x006C1C50's capture part
#if RA2_YURI
    Init_Slave_Manager();  // Phase 9 m9.3: gamemd.exe 0x006F3F40's slave part (SlaveManager.cpp)
#endif
}

BuildingClass::~BuildingClass(void)
{
    // AI base pass: the port deletes buildings without Limbo.
    if (IsBaseMarked && ScenarioLoading == 0)
        Base_Area_Unmark(this);
    IsBaseMarked = false;
    if (IsDown)
        Mark(MARK_UP);
    Buildings.Remove(this);
    if (House != 0)
        House->Remove_Tracking(this);  // m5.6 (0x004EA800)
    AI_Building_Factory_Removed(this);  // m5.5
}

TechnoTypeClass const *BuildingClass::Techno_Type_Class(void) const
{
    return Type;
}

// BuildingTypeClass vtable +0x6C (game.exe 0x0045D830): on the floor.
CoordStruct BuildingClass::Fixup_Coord(CoordStruct const &coord) const
{
    CoordStruct c = coord;
    c.Z = Map.Get_Cell_Floor_Height(c);
    return c;
}

// game.exe 0x00445380: ObjectClass::Sort_Y over Render_Coord (the top left
// corner, 0x100 below Coord.X + Coord.Y), +0x20 for a type with +0x135F
// set (not read by the port's type yet), -0x10 for a gate. The corner puts
// a building ahead of terrain with the same X + Y in the ground layer, as
// the reference's sync hash shows (m5.1, docs/findings.md).
int BuildingClass::Sort_Y(void) const
{
    int sort = ObjectClass::Sort_Y();
    if (Type != 0 && Type->Gate)
        sort -= 0x10;
    return sort;
}

// game.exe 0x00453C70
CoordStruct BuildingClass::Render_Coord(void) const
{
    CoordStruct coord = Coord;
    coord.X -= 0x80;
    coord.Y -= 0x80;
    return coord;
}

CellStruct const *BuildingClass::Occupy_List(void) const
{
    return OccupyCells;
}

MoveType BuildingClass::Can_Enter_Cell(CellClass *target, int facing, int level, CellClass *from, bool flag)
{
    CellStruct cell = target->MapCoords;
    for (CellStruct const *offset = OccupyCells; offset->X != 0x7FFF; offset++) {
        CellClass *ptr = Map[Make_Cell(cell.X + offset->X, cell.Y + offset->Y)];
        if (ptr == 0 || ptr->OccupierPtr != 0)
            return MOVE_NO;
    }
    return MOVE_OK;
}

bool BuildingClass::Mark(MarkType mark)
{
    return ObjectClass::Mark(mark);
}

void BuildingClass::Mark_Occupation_Bits(CoordStruct const &coord)
{
    CellStruct base = Coord_Cell(coord);
    for (CellStruct const *offset = OccupyCells; offset->X != 0x7FFF; offset++) {
        CellClass *cell = Map[Make_Cell(base.X + offset->X, base.Y + offset->Y)];
        if (cell != 0)
            cell->OccupationFlags |= OCCUPY_BUILDING;
    }
}

void BuildingClass::Clear_Occupation_Bits(CoordStruct const &coord)
{
    CellStruct base = Coord_Cell(coord);
    for (CellStruct const *offset = OccupyCells; offset->X != 0x7FFF; offset++) {
        CellClass *cell = Map[Make_Cell(base.X + offset->X, base.Y + offset->Y)];
        if (cell != 0)
            cell->OccupationFlags &= ~(unsigned)OCCUPY_BUILDING;
    }
}

// game.exe 0x0044AB80
void BuildingClass::Read_INI(CCINIClass &ini)
{
    static char const section[] = "Structures";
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
        HouseClass *owner = Houses[house];
        if (SessionType != 0 && owner == PlayerPtr)
            continue;
        int type = BuildingTypeClass::Find_Index(tokens.Next());
        if (type == -1)
            continue;
        int health = tokens.Next_Int();
        CellStruct cell = tokens.Next_Cell();
        int dir = tokens.Next_Int();
        // m5.6: the tag (attached after the building is made).
        char tag[0x20];
        char const *tag_token = tokens.Next();
        strncpy(tag, tag_token != 0 ? tag_token : "", sizeof(tag) - 1);
        tag[sizeof(tag) - 1] = 0;
        char const *token = tokens.Next();
        bool sellable = token != 0 && atoi(token) != 0;
        token = tokens.Next();
        bool rebuild = token != 0 && atoi(token) != 0;
        token = tokens.Next();
        bool powered = token == 0 || atoi(token) != 0;
        tokens.Next();  // upgrades (the count; the names follow)
        token = tokens.Next();
        int spotlight = token != 0 ? atoi(token) : 0;
        for (int i = 0; i < 3; i++)
            tokens.Next();  // the upgrades' types (not ported)
        token = tokens.Next();
        bool repairable = token != 0 && atoi(token) != 0;
        token = tokens.Next();
        bool nominal = token != 0 && atoi(token) != 0;
        BuildingClass *building = new BuildingClass(BuildingTypeClass::Array[type], owner);
        building->IsAllowedToSell = sellable;
        building->IsToRebuild = rebuild;
        building->IsPowered = powered;
        building->Spotlight = spotlight;
        building->AIRepairable = repairable;
        building->Nominal = nominal;
        Attach_Tag_Token(building, tag);  // m5.6
        building->Strength = Scaled_Strength(health, building->Type->Strength);
        if (!building->Unlimbo(Cell_Coord(cell, 0), dir)) {
            delete building;
            continue;
        }
        made++;
    }
    RA2Log("[Structures]: %d of %d entries placed", made, count);
}

// ---------------------------------------------------------------------
// Phase 5 m5.1: the building's logic.

// game.exe 0x0043C930 (partial, see Building.h)
void BuildingClass::AI(void)
{
    Animation_AI();  // m5.4: UpdateAnimations (0x0044BD40)
    // m5.4: not during the buildup (BState 0).
    if (Ready_To_Commence() && Build.BState != 0 && Commence())
        IsReadyToCommence = false;
    TechnoClass::AI();
    if (!IsActive)
        return;
#if RA2_YURI
    Gattling_Building_Decay();  // m9.3: gamemd.exe 0x0043FEE3
#endif
    if (Ready_To_Commence() && Commence())
        IsReadyToCommence = false;
    Production_AI();  // m5.4: the queued anim control, power, repair
    AI_Building_Factory_AI(this);  // m5.5: an AI house's factory (0x0044B480)
    C4_AI();  // Phase 7 m7.4 (0x0043CF20); may destroy the building
}

// game.exe 0x00445620 (partial, see Building.h). Armed: vtable +0x28C
// (the type has a weapon; m5.3 reads them: here the primary weapon).
int BuildingClass::Mission_Guard(void)
{
    TechnoTypeClass const *type = Techno_Type_Class();
#if RA2_YURI
    // m9.3: gamemd.exe 0x004496C7, a gattling spins down in Guard.
    if (type != 0 && type->IsGattling)
        Gattling_Rate_Down(Gattling_Mission_Count());
#endif
    bool armed = type != 0 && type->Weapons[0].WeaponType != 0;
    int delay = Control().Normal_Delay();
    if (!armed) {
        // +0x134F: 100 frames; Status 0 -> 1 (0x00443D60, the idle
        // animation), the refinery/helipad radio cases: not ported.
        return Scen.Random.Random_Ranged(0, 2) + delay * 3;
    }
    IsReadyToCommence = true;
    if (TarCom != 0) {
        Queue_Mission(MISSION_ATTACK, false);
        Commence();
        return 1;
    }
    return Scen.Random.Random_Ranged(0, 2) + delay;
}

#include "Combat.h"

// game.exe 0x00446920 (vtable +0x1F8), the mission part. The SAM= case
// (type +0x1352, no 1.006 building has it) is not ported. Without a
// target, or when Can_Fire says FIRE_AMMO, FIRE_ILLEGAL, FIRE_CANT or
// FIRE_RANGE, the target is dropped and the building goes back to Guard
// (not while the mission is Wait), where the targeting timer picks the
// next one (TechnoClass::AI_Targeting). Not kept: +0x534 (cleared with
// the target), the vtable +0x3C8 / 0x006D1470 call and +0x5AD (set
// before Can_Fire). FIRE_OK fires (the upgrades' two weapons, the prism
// support and the charge anims of 0x00446DE3..0x004471F3); the port
// fires in Firing_AI every frame, so it only returns 1 here. The turret
// turns to the target in every other case (Firing_AI does that too).
int BuildingClass::Mission_Attack(void)
{
    if (TarCom == 0) {
        Assign_Target(0);
        if (Get_Mission() != MISSION_WAIT) {
            Queue_Mission(MISSION_GUARD, false);
            Commence();
        }
        return 1;
    }
    int which = Select_Weapon(TarCom);
    int e = Can_Fire(TarCom, which, true);
    // FIRE_FACING with TurretAnimIsVoxel= (+0x135F) and a turret within
    // the type's +0x638 facing range asks Can_Fire again: not ported.
#if RA2_YURI
    // m9.3: gamemd.exe's jump table 0x0044B728: a gattling spins up on
    // OK (0x0044B6E6), FACING and REARM and down on AMMO, ILLEGAL, CANT,
    // RANGE, CLOAKED and BUSY; ROTATING and MOVING leave it.
    if (Type != 0 && Type->IsGattling) {
        if (e == FIRE_OK || e == FIRE_FACING || e == FIRE_REARM)
            Gattling_Rate_Up(Gattling_Mission_Count());
        else if (e != FIRE_ROTATING && e != FIRE_MOVING)
            Gattling_Rate_Down(Gattling_Mission_Count());
    }
#endif
    switch (e) {
    case FIRE_AMMO:
    case FIRE_ILLEGAL:
    case FIRE_CANT:
    case FIRE_RANGE:
        Assign_Target(0);
        if (Get_Mission() != MISSION_WAIT) {
            Queue_Mission(MISSION_GUARD, false);
            Commence();
        }
        return 1;
    case FIRE_REARM:
    case FIRE_ROTATING:
        // Jump table 0x00447214 cases 3 and 4 (0x00446D8D, 0x00446DA0).
        return 2;
    default:
        // FIRE_OK, FIRE_FACING, FIRE_MOVING, FIRE_BUSY (0x00446D5A,
        // 0x00446D80); FIRE_CLOAKED first calls vtable +0x3F0 (not
        // ported).
        return 1;
    }
}

// m5.3 combat (Building.h "m5.3 combat"; docs/findings.md "Combat ...
// (m5.3)").

#include "Anim.h"
#include "Combat.h"
#include "Particle.h"  // m5.3 finishing

// game.exe 0x00446920 (the firing part)
void BuildingClass::Firing_AI(void)
{
    if (TarCom == 0 || Type == 0)
        return;
    int which = Select_Weapon(TarCom);
    WeaponStruct const *w = Get_Weapon(which);
    if (w == 0 || w->WeaponType == 0)
        return;
    if (Type->Turret) {
        short want = Direction_To(TarCom);
        TurretFacing.Set_Desired(want);
        int diff = (short)(TurretFacing.Current() - want);
        if (diff < 0)
            diff = -diff;
        if (diff > (8 << 8) && !w->WeaponType->OmniFire)
            return;
    }
    if (Can_Fire(TarCom, which, true) == FIRE_OK)
        Fire_At(TarCom, which);
}

// game.exe 0x0043E270 (partial): the explosion anims over the
// foundation, the DestroyParticleSystems= system (0x0043EB1A, m5.3
// finishing), the survivors (0x0043F8E0 through Spawn_Survivors, m5.3
// finishing) and the removal. The rubble (dead building types), the
// smudges and the exe's per-cell anims and their Scen draws are not
// ported.
void BuildingClass::Destroyed(TechnoClass *killer)
{
    (void)killer;
    // m6.3: 0x0043E390, Rules BuildingDieSound= as a kept sound when the
    // type has no DieSound= (TechnoClass plays that one).
    if (Type != 0 && Type->DieSound.Count() == 0)
        VocClass::Play_At_Pos(Rules_Sound(0x608), Coord, 0);
    Techno_Death_Anims(this);
    Particle_Destroy_System(this);  // m5.3 finishing
    Spawn_Survivors();              // m5.3 finishing
    if (House != 0)
        House->Production.IsRecalcNeeded = true;  // m5.4: the power and tech tree
    if (House != 0)
        House->Production.IsRecheckTechTree = true;  // m5.4
    Combat_Remove(this);
}
// --- end m5.3 ---

// ---------------------------------------------------------------------
// m5.4 production and economy (Building.h "m5.4"; docs/findings.md
// "Production, buildings and economy (m5.4)").

#include "Factory.h"
#include "Production.h"
#include "Theater.h"
#include "Unit.h"

BuildingClass::BuildStateStruct::BuildStateStruct(void)
    : BState(-1), QueueBState(-1), Stage(0), TimerStart(-1), TimerLength(0), Rate(0), Step(1),
      IsReversed(false), LastStrength(0),
      IsPrimaryFactory(false), IsRepairing(false), RepairTimerStart(0)
{
}

namespace {

// The anim control of `bstate` (type +0xC8C + 12 * bstate: start,
// frames, rate).
void Anim_Control(BuildingTypeClass const *type, int bstate, int &start, int &frames, int &rate)
{
    start = 0;
    frames = 0;
    rate = 0;
    if (type == 0)
        return;
    switch (bstate) {
    case 0:
        start = type->BuildupStart;
        frames = type->BuildupFrames;
        rate = type->BuildupRate;
        break;
    case 1:
        start = type->AnimIdle[0];
        frames = type->AnimIdle[1];
        rate = type->AnimIdle[2];
        break;
    case 2:
        start = type->AnimActive[0];
        frames = type->AnimActive[1];
        rate = type->AnimActive[2];
        break;
    default:
        break;
    }
}

}  // namespace

// game.exe 0x004490B0
void BuildingClass::Enter_Idle_Mode(bool initial)
{
    if (!initial || ScenarioLoading != 0 || ScenarioInit) {
        Begin_Mode(1);
        Assign_Mission(MISSION_GUARD);
        return;
    }
    Begin_Mode(0);
    Assign_Mission(MISSION_CONSTRUCTION);
}

// game.exe 0x0043D3A0 (the production part)
bool BuildingClass::Unlimbo(CoordStruct const &coord, int dir)
{
    Build.LastStrength = Strength;
    if (!TechnoClass::Unlimbo(coord, dir))
        return false;
    // AI base pass: 0x004510D0 unless vtable +0x7C (0x004527E0).
    if (!Base_Area_Excluded(this)) {
        Base_Area_Mark(this, false);
        IsBaseMarked = true;
    }
    if (House != 0) {
        House->Production.IsRecalcNeeded = true;
        House->Production.IsRecheckTechTree = true;
        House->Update_Factories_Queues();
    }
    return true;
}

// game.exe 0x00442060 (the base area part)
bool BuildingClass::Limbo(void)
{
    if (!TechnoClass::Limbo())
        return false;
    if (IsBaseMarked && ScenarioLoading == 0)
        Base_Area_Unmark(this);
    IsBaseMarked = false;
    return true;
}

// game.exe 0x00443D60
void BuildingClass::Begin_Mode(int bstate)
{
    Build.QueueBState = bstate;
    if (Build.BState != -1 && bstate != 0 && ScenarioLoading == 0)
        return;
    Build.QueueBState = -1;
    Build.BState = bstate;
    int start;
    int frames;
    int rate;
    if (bstate == 0)
        Building_Type_Buildup(Type);  // DemandLoadBuildup
    Anim_Control(Type, bstate, start, frames, rate);
    // Normalized= (type +0xAEE) applies to the controls after the buildup
    // (not read by the port's type yet).
    Build.TimerStart = Production_Frame();
    Build.TimerLength = rate;
    Build.Rate = rate;
    Build.Stage = start;
    Build.Step = 1;
    Build.IsReversed = false;
}

// game.exe 0x0044BD40 (the stage part)
void BuildingClass::Animation_AI(void)
{
    bool changed = false;
    if (Timer_Time_Left(Build.TimerStart, Build.TimerLength) == 0 && Build.Rate != 0) {
        changed = true;
        Build.Stage += Build.Step;
        Build.TimerStart = Production_Frame();
        Build.TimerLength = Build.Rate;
    }
    int start;
    int frames;
    int rate;
    Anim_Control(Type, Build.BState, start, frames, rate);
    bool wrap = false;
    if (changed) {
        if (Build.Stage == start + frames - 1 || (Build.IsReversed && Build.Stage <= start))
            IsReadyToCommence = true;
        if (!Build.IsReversed && Build.Stage >= start + frames)
            wrap = true;
        Mark(MARK_CHANGE);
    } else if (Build.BState == -1 || Build.Rate == 0) {
        IsReadyToCommence = true;
    }
    if (wrap) {
        if (Build.BState == 0 || Build.BState == 1)
            rate = Anim_Normalize_Rate(rate);
        Build.TimerStart = Production_Frame();
        Build.TimerLength = rate;
        Build.Rate = rate;
        Build.Stage = start;
    }
}

// game.exe 0x0043C930 (the non-combat part)
void BuildingClass::Production_AI(void)
{
    if (IsInLimbo || !IsActive)
        return;
    if (Build.QueueBState != -1) {
        int bstate = Build.QueueBState;
        if (Build.BState != bstate) {
            Build.BState = bstate;
            int start;
            int frames;
            int rate;
            Anim_Control(Type, bstate, start, frames, rate);
            if (bstate == 0 || bstate == 1)
                rate = Anim_Normalize_Rate(rate);
            Build.TimerStart = Production_Frame();
            Build.TimerLength = rate;
            Build.Rate = rate;
            Build.Stage = start;
            Build.Step = 1;
        }
        Build.QueueBState = -1;
    }
    if (Strength != Build.LastStrength) {
        Build.LastStrength = Strength;
        if (House != 0) {
            House->Production.IsRecalcNeeded = true;
            House->Production.IsPowerChanged = true;
        }
    }
    // m5.8: the repair as traced (0x0044BB93): on frames that are a
    // multiple of ftol(RepairRate * 900) (the global frame, not a timer
    // per building), RepairStep strength (0x006DAF10) for the step cost
    // of 0x006DAEC0: max(1, ftol((raw cost / (Strength / RepairStep)) *
    // RepairPercent)) in integer divisions; without the money the repair
    // stops. The damage anims and the blink (+0x5AE) are not ported.
    if (Build.IsRepairing && Type != 0 && House != 0) {
        int delay = Ftol_Int(ProductionRules.RepairRate * 900.0);
        if (delay < 1)
            delay = 1;
        if (Production_Frame() % delay == 0) {
            int step = ProductionRules.RepairStep > 0 ? ProductionRules.RepairStep : 1;
            int steps = Type->Strength / step;
            int per = steps > 0 ? Type_Raw_Cost(Type) / steps : 0;
            int cost = Ftol_Int((double)per * ProductionRules.RepairPercent);
            if (cost < 1)
                cost = 1;
            if (House->Available_Money() >= cost) {
                House->Spend_Money(cost);
                Strength += step;
                if (Strength >= Type->Strength) {
                    Strength = Type->Strength;
                    Build.IsRepairing = false;
                }
                Mark(MARK_CHANGE);
            } else {
                Build.IsRepairing = false;
            }
        }
    }
}

// game.exe 0x00445950
int BuildingClass::Mission_Construction(void)
{
    if (Status == 0) {
        Begin_Mode(0);
        // Port (inferred): the deployed MCV's building comes with +0x5AD
        // set (0x006FDFC0); the buildup must run first.
        IsReadyToCommence = false;
        // m6.3: 0x00445A44, BuildupSound= else Rules Construction= at the
        // building, kept in +0x570.
        int sound = Type != 0 && Type->BuildupSound != -1 ? Type->BuildupSound : Rules_Sound(0x5E8);
        if (sound != -1)
            VocClass::Play_At(sound, Coord, &BuildSound);
        Mark(MARK_CHANGE);
        Status = 1;
        RA2Log("m5.4: %s %ld buildup starts at frame %d (%d frames, rate %d)", Name(), UniqueID,
               Production_Frame(), Type != 0 ? Type->BuildupFrames : 0, Build.Rate);
        return 1;
    }
    if (Status == 1) {
        VocClass::Update_At(Coord, &BuildSound);  // m6.3: 0x00445997
        Mark(MARK_CHANGE);
        if (IsReadyToCommence) {
            // The radio messages (vtable +0x254 0xC, 3) are not ported.
            Begin_Mode(1);
            Grand_Opening();
            Queue_Mission(MISSION_GUARD, false);
            BuildSound.End_Looping();  // m6.3: 0x00445A1F
            RA2Log("m5.4: %s %ld built at frame %d", Name(), UniqueID, Production_Frame());
        }
    }
    return 1;
}

// game.exe 0x00445B30 (partial)
int BuildingClass::Mission_Selling(void)
{
    if (Status == 0) {
        // The buildup backwards (0x0043BE20 reverses the stage).
        Build.QueueBState = -1;
        Build.BState = 0;
        int start;
        int frames;
        int rate;
        Anim_Control(Type, 0, start, frames, rate);
        Build.Stage = frames > 0 ? start + frames - 1 : start;
        Build.Step = -1;
        Build.Rate = rate;
        Build.TimerStart = Production_Frame();
        Build.TimerLength = rate;
        Build.IsReversed = true;
        IsReadyToCommence = frames <= 0;
        // m6.3: 0x00446472, the player's SellSound= and the type's
        // PackupSound= (kept in +0x570) at the building. The exe plays
        // them when its undeploy anim starts (after the refund); the
        // port's order runs the anim first, so they come here. The exe's
        // second test (vtable +0x7C) is not ported.
        if (Techno_Is_Players(House)) {
            VocClass::Play_At(Rules_Sound(0x5C4), Coord);
            if (Type != 0 && Type->PackupSound != -1)
                VocClass::Play_At(Type->PackupSound, Coord, &BuildSound);
        }
        Status = 1;
        Mark(MARK_CHANGE);
        return 1;
    }
    if (Status == 1)
        VocClass::Update_At(Coord, &BuildSound);  // m6.3: 0x00445B90
    if (Status == 1 && IsReadyToCommence) {
        // m5.8: the contacts released, the survivors (0x0044622F).
        Transmit_To_All(RADIO_OVER_OUT);
        Spawn_Survivors();
        int refund = Refund_Amount();
        if (House != 0) {
            House->Refund_Money(refund);
            House->Production.IsRecalcNeeded = true;
            House->Production.IsRecheckTechTree = true;
        }
        RA2Log("m5.4: %s %ld sold for %d at frame %d", Name(), UniqueID,
               refund, Production_Frame());
        // m6.2: 0x00445BBC..0x00445BE0 (the exe's next state, 2): "structure
        // sold" for the player's building (+0x372) unless it undeploys
        // into a unit (type +0x3CC).
        if (House != 0 && House == PlayerPtr && Type != 0 && Type->UndeploysInto == 0)
            EVA_Speak("EVA_StructureSold");
        Status = 2;
        BuildSound.End_Looping();  // m6.3: 0x00446076
        Combat_Remove(this);
    }
    return 1;
}

// vtable +0x468: Grand_Opening is m5.8's (BuildingDock.cpp).

// game.exe 0x00449D40
int BuildingClass::Power_Output(void) const
{
    if (Type == 0)
        return 0;
    int power = Type->Power;
    // +0x538 (the extra power on) and the upgrades (+0x4C0) are not kept.
    if (power <= 0 || !IsPowered)
        return 0;
    return Ftol_Int(Health_Ratio() * (double)power);
}

// game.exe 0x00449DD0
int BuildingClass::Power_Drain(void) const
{
    if (Type == 0 || !IsPowered)
        return 0;
    return Type->Drain;
}

// game.exe 0x00450360 (vtable +0x30C). Not kept by the port: the
// overpowering Tesla troopers (the vector at +0x53C, count +0x54C; two or
// more keep a switched-off or unpowered building working) and the
// TechnoClass timer at +0x3FC (positive: off); NeedsEngineer= (+0x1206)
// with the building's engineer flag (+0x59C) is not read either.
bool BuildingClass::Is_Powered_On(void) const
{
    if (!IsPowered)
        return false;
    if (Strength == 0 || Type == 0)
        return false;
    if (Type->Powered && Type->Drain > 0 && Type->TogglePower && House != 0 &&
        House->Power_Fraction() < 1.0)
        return false;
    return true;
}

// game.exe 0x004443B0 (vtable +0x368). Before TechnoClass's test: an
// occupiable building without occupants (+0x121E, count +0x564) is
// FIRE_ILLEGAL and type +0x135D is FIRE_CANT (neither kept by the port),
// an unpowered one FIRE_CANT, +0x5D8 set FIRE_REARM (not kept). After it
// the exe answers FIRE_FACING for a turret off by more than 8 (or 0 with
// +0x135F) facing units; the port's Firing_AI tests the turret itself.
int BuildingClass::Can_Fire(AbstractClass *target, int which, bool check_range) const
{
    if (!Is_Powered_On())
        return FIRE_CANT;
    return TechnoClass::Can_Fire(target, which, check_range);
}

// m5.4's exit (port): the nearest free cell around the foundation. m5.8's
// Exit_Object (BuildingDock.cpp) uses it for the kinds it does not port.
int BuildingClass::Exit_Object_Ring(TechnoClass *object)
{
    if (object == 0)
        return 0;
    int width;
    int height;
    Foundation_Size(Type != 0 ? Type->Foundation : 0, width, height);
    CellStruct base = Get_Cell();
    // Rings around the foundation, starting below it (the side the
    // factories' doors face).
    for (int ring = 1; ring <= 4; ring++) {
        int w = width + 2 * ring;
        int h = height + 2 * ring;
        for (int i = 0; i < (w + h) * 2 - 4; i++) {
            int x;
            int y;
            int k = i;
            if (k < w) {
                x = base.X - ring + (w - 1 - k);
                y = base.Y + height - 1 + ring;
            } else if ((k -= w) < h - 1) {
                x = base.X - ring;
                y = base.Y + height - 2 + ring - k;
            } else if ((k -= h - 1) < w - 1) {
                x = base.X - ring + 1 + k;
                y = base.Y - ring;
            } else {
                k -= w - 1;
                x = base.X + width - 1 + ring;
                y = base.Y - ring + 1 + k;
            }
            CellStruct c = Make_Cell(x, y);
            CellClass *cell = Map[c];
            if (cell == 0 || cell->OccupierPtr != 0 || object->Can_Enter_Cell(cell) != MOVE_OK)
                continue;
            if (object->Unlimbo(Cell_Coord(c), 0x40)) {
                RA2Log("m5.4: %s %ld leaves %s at %d,%d (put on the exit cell; m5.2 drives it "
                       "out)", object->Name(), object->UniqueID, Name(), x, y);
                return 1;
            }
        }
    }
    return 0;
}

// game.exe 0x006D5850 -> TechnoTypeClass vtable +0xB8 (0x006DAD80)
int BuildingClass::Refund_Amount(void) const
{
    if (Type == 0)
        return 0;
    float percent = (float)ProductionRules.RefundPercent;
    int raw = Type_Raw_Cost(Type);
    if (House == 0)
        return Ftol_Int((double)raw * percent);
    // Soylent= (type +0x554) is not read: 0.
    int cost = Ftol_Int((double)raw * House->Cost_Multiplier(Type));
    if (House->Is_Human())
        cost = Ftol_Int((double)cost * percent);
    return cost;
}

void BuildingClass::Sell_Back(int control)
{
    (void)control;  // -1 (the SELL event): sell
    if (IsInLimbo || Mission == MISSION_SELLING || Mission == MISSION_CONSTRUCTION)
        return;
    Assign_Mission(MISSION_SELLING);
    RA2Log("m5.4: selling %s %ld", Name(), UniqueID);
}

void BuildingClass::Toggle_Repair(void)
{
    Build.IsRepairing = !Build.IsRepairing;
    Build.RepairTimerStart = Production_Frame();
}
// --- end m5.4 ---

// ---- campaign pass 2: the change of owner ----
// game.exe 0x00444660 (BuildingClass vtable +0x378), partial: the
// primary factory flag off, both houses' power and tech tree recounted
// (the exe adjusts the old house's +0x5414 radar/power bits, the
// sidebar and the base nodes), then TechnoClass's part. Not ported: the
// factory's production abandoned (+0x41C), the bomb (+0x38), the money of a captured building
// (+0x1208), the EVA/radar announcement, the light source, the
// occupants and docked units changing with it (0x00468A10, the radio
// contacts' +0x378), the unit tracker, the base list (+0x50 / +0x80 /
// +0x98 vectors) and the capture events of the AI.
bool BuildingClass::Set_Owner(HouseClass *house, bool announce)
{
    if (house == House)
        return false;
    Build.IsPrimaryFactory = false;
    if (House != 0)
        House->Production.IsRecalcNeeded = true;
    if (house != 0)
        house->Production.IsRecalcNeeded = true;
    return TechnoClass::Set_Owner(house, announce);
}
// ---- end ----

// ---------------------------------------------------------------------
// Phase 7 (m7.2): save games. BuildingClass::Load (game.exe 0x0044EF90)
// / Save (0x0044F2F0): after TechnoClass's part two pointer vectors
// (+0x53C: data +0x540, count +0x54C; +0x554: data +0x558, count
// +0x564; u32 count + items each). Load: unique ID table, fix-ups for
// +0x418 (Type), +0x41C, +0x438, +0x440, +0x444, +0x4D4, the 18 anims
// +0x454.., +0x4C0 (3), +0x49C (8), +0x4E8 (the light) cleared. The port
// keeps neither vector nor those pointers: the vectors are read and
// dropped (logged when not empty) and saved empty.

#include "TechnoPersist.h"

BuildingClass::BuildingClass(NoInitClass const &x) :
    TechnoClass(x)
{
    IsReadyToCommence = false;
    Type = 0;
    IsAllowedToSell = false;
    IsToRebuild = false;
    IsPowered = true;
    Spotlight = 0;
    AIRepairable = false;
    Nominal = false;
    IsBaseMarked = false;
    OccupyCells[0] = Make_Cell(0x7FFF, 0x7FFF);
    IsGoingToBlow = false;
    C4TimerStart = -1;
    C4TimerLeft = 0;
    C4AppliedBy = 0;
}

void BuildingClass::Persist(PersistImage &image)
{
    TechnoClass::Persist(image);
    // ObjectClass's StageClass: the building's animation frame.
    image.I32(0xE0, Build.Stage);
    image.I32(0xE4, Build.TimerStart);
    image.I32(0xEC, Build.TimerLength);
    image.I32(0xF0, Build.Rate);
    image.I32(0xF4, Build.Step);
    image.Bool(0x32B, Build.IsPrimaryFactory);
    image.Ptr(0x418, Type);
    image.I32(0x42C, Build.BState);
    image.I32(0x430, Build.QueueBState);
    image.I32(0x43C, Build.LastStrength);
    // The [Structures] flags (0x0044AB80 stores them there): +0x530 the
    // power (GoOnline/GoOffline 0x0044D530), +0x599 Nominal, +0x59A
    // rebuild, +0x59B AIRepairable, +0x5AC sellable.
    image.Bool(0x530, IsPowered);
    image.Bool(0x599, Nominal);
    image.Bool(0x59A, IsToRebuild);
    image.Bool(0x59B, AIRepairable);
    image.Bool(0x5AC, IsAllowedToSell);
    image.Bool(0x5AD, IsReadyToCommence);
    image.Bool(0x5C8, Build.IsRepairing);
    // m7.4 C4: the flag +0x5AF, the timer (CDTimerClass at +0x420:
    // start, unused, left) and the planter +0x438.
    image.Bool(0x5AF, IsGoingToBlow);
    image.I32(0x420, C4TimerStart);
    image.I32(0x428, C4TimerLeft);
    image.Ptr(0x438, C4AppliedBy);
    // Not in the image (port-only): Spotlight (the exe makes a
    // BuildingLightClass at +0x478 instead), Build.IsReversed and
    // Build.RepairTimerStart (Persist_Loaded), IsBaseMarked, BuildSound.
}

bool BuildingClass::Persist_Extra(PersistStream &stream)
{
    if (!TechnoClass::Persist_Extra(stream))
        return false;
    for (int v = 0; v < 2; v++) {
        int count = 0;
        if (!stream.I32(count))
            return false;
        if (!stream.Loading)
            continue;
        if (count < 0 || count > 0x10000) {
            stream.Failed = true;
            return false;
        }
        if (count > 0)
            Persist_Log("BuildingClass: vector %d with %d entries dropped", v, count);
        if (!stream.Skip((unsigned)count * 4))
            return false;
    }
    return true;
}

void BuildingClass::Persist_Loaded(void)
{
    TechnoClass::Persist_Loaded();
    // The foundation cells (the normal constructor's).
    int width;
    int height;
    Foundation_Size(Type != 0 ? Type->Foundation : 0, width, height);
    int n = 0;
    for (int y = 0; y < height; y++)
        for (int x = 0; x < width && n < 63; x++)
            OccupyCells[n++] = Make_Cell(x, y);
    OccupyCells[n] = Make_Cell(0x7FFF, 0x7FFF);
    // A selling building runs its buildup backwards.
    Build.IsReversed = Mission == MISSION_SELLING;
    Build.RepairTimerStart = 0;
    // The base area bits are in the cells' images (+0xDC); the flag
    // follows Unlimbo's rule.
    IsBaseMarked = !IsInLimbo && IsDown && !Base_Area_Excluded(this);
}

PERSIST_FACTORY(BuildingClass, RTTI_BUILDING);

// Phase 7 m7.4: C4 (Building.h "C4").

// game.exe 0x0043C930, the C4 part (0x0043CF20..0x0043D0C2)
void BuildingClass::C4_AI(void)
{
    if (!IsGoingToBlow)
        return;
    int left = C4TimerLeft;
    if (C4TimerStart != -1) {
        int gone = Frame - C4TimerStart;
        left = gone < left ? left - gone : 0;
    }
    if (left != 0)
        return;
    if (Type != 0 && Type->BridgeRepairHut) {
        // 0x0043CF8C..0x0043D0B6: the bridge around the hut goes down
        // (0x00556520 / 0x00557090), not ported.
        RA2Log("unported: C4 on a bridge repair hut (0x00556520, 0x00557090)");
        IsGoingToBlow = false;
        C4AppliedBy = 0;
        return;
    }
    RA2Log("C4: %s %ld blows up at frame %d", Name(), UniqueID, Frame);
    int damage = Strength;
    Take_Damage(damage, 0, Rule.C4Warhead, C4AppliedBy, true, false);
}

// game.exe 0x00449E40 (the C4 part; the rest is TechnoClass's)
void BuildingClass::Detach(AbstractClass *target, bool all)
{
    TechnoClass::Detach(target, all);
    if (C4AppliedBy == target)
        C4AppliedBy = 0;
}

// ---------------------------------------------------------------------
// Phase 7 m7.4 (ALL05): the spy.

// game.exe 0x00452390 (partial). By the building's type, first match:
//   Radar= (+0x1344): the owner's radar is reset (HouseClass 0x004F5880;
//     not ported);
//   Power= > 0 (+0xC68): the owner's power goes out for Rules
//     SpyPowerBlackout (+0xB74; HouseClass 0x004F5800, not ported);
//   SuperWeapon= (+0x1374): its charge restarts (0x0069EBB0, not ported);
//   one of [AI] BuildTech= (Rules +0x83C): the spy's house has stolen the
//     tech of the owner's side (side 0: +0x205, else +0x204) and its tech
//     tree is checked again (+0x144);
//   Storage= > 0 (+0x6FC): money moves from the owner to the spy's house
//     (the amount from the owner's storage object at +0x24, vtable +0x18;
//     not ported);
//   Factory=UnitType (0x28): +0x207 (veteran vehicles), +0x144; for the
//     player 0x008373C2 = 1 (the sidebar, not ported);
//   Factory=InfantryType (0x10): +0x206 (veteran infantry), the same.
// The player hears an EVA line when the building's cell is visible
// (0x0063B5B0; the voices are not ported), then vtable +0x11C(2) (the
// building's redraw; the port redraws every frame).
void Building_Infiltrate(BuildingClass *building, HouseClass *house)
{
    if (building == 0 || building->Type == 0 || house == 0)
        return;
    BuildingTypeClass const *type = building->Type;
    HouseClass *owner = building->House;
    if (type->Radar) {
        RA2Log("unported: the spy's radar reset of %s (0x004F5880)", owner != 0 ? owner->IniName : "-");
        return;
    }
    // 0x00452396: the EVA lines need the owner or the spy's house to be
    // the player's and the radar event (0x0063B5B0 type 9, not ported;
    // taken as added) at the building.
    bool speak = Techno_Is_Players(owner) || Techno_Is_Players(house);
    if (type->Power > 0) {
        // 0x0045245F: the blackout (0x004F5800), then EVA_PowerSabotaged
        // for the owner or EVA_BuildingInfiltrated and
        // EVA_EnemyBasePoweredDown for the spy's player.
        if (owner != 0)
            owner->Power_Blackout(Rule.SpyPowerBlackout);
        RA2Log("spy: power blackout of %s for %d frames", owner != 0 ? owner->IniName : "-",
               Rule.SpyPowerBlackout);
        if (speak && Techno_Is_Players(owner)) {
            EVA_Speak("EVA_PowerSabotaged");
        } else if (speak && Techno_Is_Players(house)) {
            EVA_Speak("EVA_BuildingInfiltrated");
            EVA_Speak("EVA_EnemyBasePoweredDown");
        }
        return;
    }
    if (type->SuperWeapon != -1) {
        RA2Log("unported: the spy's superweapon reset (0x0069EBB0)");
        return;
    }
    TypeList<BuildingTypeClass *> const &tech = Rule.AIBuildings[RulesClass::AI_BUILD_TECH];
    for (int i = 0; i < tech.Count(); i++) {
        if (tech[i] == type) {
            if (owner != 0 && owner->Side == 0)
                house->Side0TechInfiltrated = true;
            else
                house->Side1TechInfiltrated = true;
            house->Production.IsRecheckTechTree = true;
            return;
        }
    }
    if (type->Storage > 0) {
        RA2Log("unported: the spy's money theft from %s", owner != 0 ? owner->IniName : "-");
        return;
    }
    if (type->FactoryType == RTTI_UNITTYPE) {
        house->WarFactoryInfiltrated = true;
        house->Production.IsRecheckTechTree = true;
    } else if (type->FactoryType == RTTI_INFANTRYTYPE) {
        house->BarracksInfiltrated = true;
        house->Production.IsRecheckTechTree = true;
    }
}
