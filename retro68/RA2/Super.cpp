// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// Phase 5 m5.9: SuperClass of game.exe 1.006 (Super.CPP), the house's
// superweapon parts (House.CPP), the player's targeting and the special
// cameos' glue, the iron curtain on technos and the nuke missiles'
// Vertical= flight. See Super.h and docs/findings.md "Superweapons,
// victory and defeat (m5.9)".
//
// Partial (docs/todo.md "m5.9"): the silo's door anim before the launch
// (BuildingClass::Mission_Missile 0x00448400 states 0/1) is not waited
// for; the Chronosphere's warp moves the objects at once (no locomotor
// piggyback, no ChronoDelay); radiation (RadSiteClass) is not ported;
// building upgrades (+0x4C0) do not grant supers; paradrops go to m5.7's
// hook.

#include "Super.h"
#include "Persist.h"  // Phase 7

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "Anim.h"
#include "Building.h"
#include "Bullet.h"
#include "Ccini.h"
#include "Cell.h"
#include "Combat.h"
#include "Economy.h"
#include "Event.h"
#include "Externs.h"
#include "Foot.h"
#include "Hdata.h"
#include "Aircraft.h"
#include "Infantry.h"
#include "House.h"
#include "Logic.h"
#include "Map.h"
#include "Matrix3d.h"  // Fast_Sqrt
#include "Mouse.h"
#include "Queue.h"
#include "Rules.h"
#include "Scenario.h"
#include "Session.h"
#include "Sidebar.h"
#include "Stringtable.h"
#include "Techno.h"
#include "Type.h"
#include "Unit.h"
#include "ra2_platform.h"

TypeList<SuperClass *> Supers;  // 0x00A35D28
TypeList<SuperClass *> ShowTimers;  // 0x00A35DB8
int SuperTargeting = -1;        // 0x00833694
bool SessionShortGame = true;   // 0x00A3D2C2 (rules' ShortGame=yes)
bool SessionSuperWeapons = true;  // 0x00A3D2C3
SuperRulesStruct SuperRules = {250, 250, 180, 10, 5, 10, 3, false, 1, 750, 0.1, {8, 6, 9}};

namespace {

CCINIClass *SuperRulesIni = 0;

// Port: the detailed lines (every strike, every warped object) only with
// RA2_SUPER_LOG=1 or the test harness; Mac OS 9's file writes are slow.
bool Verbose(void)
{
    static int verbose = -1;
    if (verbose < 0) {
        char const *v = RA2GetEnv("RA2_SUPER_LOG");
        char const *t = RA2GetEnv("RA2_SUPER_TEST");
        verbose = (v != 0 && atoi(v) != 0) || (t != 0 && *t != 0) ? 1 : 0;
    }
    return verbose != 0;
}

// The house's index of a super type, -1.
int Super_Index(HouseClass const *house, SuperClass const *super)
{
    return house != 0 ? house->SuperList.Index_Of(const_cast<SuperClass *>(super)) : -1;
}

// game.exe 0x00452800 / 0x00452860 (inferred names): the building's
// SuperWeapon / SuperWeapon2, -1 when the super's AuxBuilding= is not
// owned.
int Building_Super(BuildingClass const *building, bool second)
{
    if (building == 0 || building->Type == 0)
        return -1;
    int index = second ? building->Type->SuperWeapon2 : building->Type->SuperWeapon;
    if (index < 0 || index >= SuperWeaponTypeClass::Array.Count())
        return index;
    BuildingTypeClass *aux = SuperWeaponTypeClass::Array[index]->AuxBuilding;
    if (aux != 0 && building->House != 0 && building->House->Owned_Count(aux) == 0)
        return -1;
    return index;
}

// house->Power_Fraction() < 1.0 as 0x004F4B20 writes it (output < drain,
// drain != 0, and no output or output / drain < 1.0).
bool Low_Power(HouseClass const *house)
{
    int out = house->Production.PowerOutput;
    int drain = house->Production.PowerDrain;
    return out < drain && drain != 0 && (out == 0 || (double)out / (double)drain < 1.0);
}

void Repaint_Specials(void)
{
    // The strip only (SidebarClass::AI raises the sidebar's flag);
    // RedrawSidebar(0) leaves the tactical view alone (perf, Phase 5).
    Map.Column[1].IsToRedraw = true;
    Map.Redraw_Sidebar(0);
}

// The 3x3 block of cells around a cell (0x00ABD7A0..0x00ABD7C4, the
// adjacent offsets; filled at start-up, the order of the port's own).
int const BlockX[9] = {0, 0, 1, 1, 1, 0, -1, -1, -1};
int const BlockY[9] = {0, -1, -1, 0, 1, 1, 1, 0, -1};

// game.exe 0x00733F30 (WeaponTypeClass::Find_Index) by name.
WeaponTypeClass *Weapon_Named(char const *name)
{
    return WeaponTypeClass::Find(name);
}

// The nuke silo's launch (BuildingClass::Mission_Missile 0x00448400,
// state 2): the super's weapon's projectile (NukeCarrier: GiantNukeUp)
// out of the building with velocity (0, 0, 10) (cos/sin of pi/2 times
// 10), the NukeTakeOff anim with ZAdjust -100.
bool Silo_Launch(HouseClass *house, BuildingClass *silo, SuperWeaponTypeClass *type,
                 CellStruct const &cell)
{
    WeaponTypeClass *weapon = type->WeaponType;
    if (weapon == 0 || weapon->Projectile == 0)
        return false;
    BulletClass *bullet = Create_Bullet(weapon->Projectile, Map[cell], silo, weapon->Damage,
                                        weapon->Warhead, weapon->Speed, true);
    if (bullet == 0)
        return false;
    bullet->Weapon = weapon;
    CoordStruct from = silo->Center_Coord();
    double velocity[3] = {0.0, 0.0, 10.0};
    if (!bullet->Move_To(from, velocity)) {
        Combat_Remove(bullet);
        return false;
    }
    if (Rule.Anims[RulesClass::AV_NUKE_TAKE_OFF] != 0) {
        AnimClass *anim = new AnimClass(Rule.Anims[RulesClass::AV_NUKE_TAKE_OFF], from, 0, 1, 0x600, 0);
        anim->ZAdjust = -100;
    }
    RA2LogAlways("m5.9: %s launches the nuke from %s at frame %d (target %d,%d)", house->IniName,
                 silo->Name(), Frame, cell.X, cell.Y);
    return true;
}

}  // namespace

// The rules values (once per rules file).
void Read_Super_Rules(void)
{
    static int SuperRulesIniGen = -1;  // campaign pass 2: the rules caches (Externs.h)
    if (RuleINI == 0 || (SuperRulesIni == RuleINI && SuperRulesIniGen == RulesGeneration))
        return;
    SuperRulesIni = RuleINI;
    SuperRulesIniGen = RulesGeneration;
    CCINIClass &ini = *RuleINI;
    SuperRulesStruct &r = SuperRules;
    r.LightningDeferment = ini.Get_Int("General", "LightningDeferment", r.LightningDeferment);
    r.LightningDamage = ini.Get_Int("General", "LightningDamage", r.LightningDamage);
    r.LightningStormDuration = ini.Get_Int("General", "LightningStormDuration", r.LightningStormDuration);
    r.LightningHitDelay = ini.Get_Int("General", "LightningHitDelay", r.LightningHitDelay);
    r.LightningScatterDelay = ini.Get_Int("General", "LightningScatterDelay", r.LightningScatterDelay);
    r.LightningCellSpread = ini.Get_Int("General", "LightningCellSpread", r.LightningCellSpread);
    r.LightningSeparation = ini.Get_Int("General", "LightningSeparation", r.LightningSeparation);
    r.LightningPrintText = ini.Get_Bool("General", "LightningPrintText", r.LightningPrintText);
    r.IronCurtainDuration = ini.Get_Int("General", "IronCurtainDuration", r.IronCurtainDuration);
    r.SavourDelay = ini.Get_Double("General", "SavourDelay", r.SavourDelay);
    r.ParaDropNum[0] = ini.Get_Int("General", "AmerParaDropNum", r.ParaDropNum[0]);
    r.ParaDropNum[1] = ini.Get_Int("General", "AllyParaDropNum", r.ParaDropNum[1]);
    r.ParaDropNum[2] = ini.Get_Int("General", "SovParaDropNum", r.ParaDropNum[2]);
    // [AudioVisual] LightningSounds= (a sound list; only its count
    // matters here: the strike draws one Random() when it is not empty).
    char buffer[0x100];
    r.LightningSounds = 0;
    if (ini.Get_String("AudioVisual", "LightningSounds", "", buffer, sizeof(buffer)) > 0) {
        for (char *p = strtok(buffer, ","); p != 0; p = strtok(0, ","))
            r.LightningSounds++;
    }
    RA2Log("m5.9: super rules: storm deferment %d damage %d duration %d hit %d scatter %d spread %d "
           "separation %d, iron curtain %d, savour %.2f",
           r.LightningDeferment, r.LightningDamage, r.LightningStormDuration, r.LightningHitDelay,
           r.LightningScatterDelay, r.LightningCellSpread, r.LightningSeparation,
           r.IronCurtainDuration, r.SavourDelay);
}

// ===================================================================
// SuperClass
// ===================================================================

namespace {

// The Chronosphere's placement anim dies on its own (the exe's
// SuperClass::Detach, vtable +0x10). Pointers only: Detach_All runs from
// destructors.
void Super_Detach(AbstractClass *target, bool all)
{
    for (int i = 0; i < Supers.Count(); i++)
        if ((AbstractClass *)Supers[i]->Anim == target)
            Supers[i]->Anim = 0;
}

}  // namespace

// game.exe 0x0069C730
SuperClass::SuperClass(SuperWeaponTypeClass *type, HouseClass *owner) :
    Type(type),
    Owner(owner),
    TimerStart(Frame),
    TimerLeft(0),
    BlinkState(false),
    CanHold(true),
    Anim(0),
    AnimInList(false),
    IsPresent(false),
    IsOneTime(false),
    IsReady(false),
    IsSuspended(false),
    CameoStage(-1),
    ChargeDrainState(-1)
{
    ChargeDrainTimer[0] = ChargeDrainTimer[1] = 0;
    ChronoCell = Make_Cell(0, 0);  // 0x00ABD768: the invalid cell (0, 0)
    Supers.Add(this);
    Register_Detach_Hook(Super_Detach);
}

// game.exe 0x0069C8B0 (the destructor): out of the countdowns
// (0x00A35DB8) and of Supers.
SuperClass::~SuperClass(void)
{
    ShowTimers.Remove(this);
    Supers.Remove(this);
}

int SuperClass::Time_Left(void) const
{
    if (TimerStart == -1)
        return TimerLeft;
    int left = TimerLeft - (Frame - TimerStart);
    return left > 0 ? left : 0;
}

void SuperClass::Timer_Start(int length)
{
    TimerStart = Frame;
    TimerLeft = length;
}

void SuperClass::Timer_Stop(void)
{
    TimerLeft = Time_Left();
    TimerStart = -1;
}

// game.exe 0x0069CCF0
bool SuperClass::Grant(bool one_time, bool announce, bool onhold)
{
    if (IsPresent)
        return false;
    IsPresent = true;
    IsOneTime = one_time;
    BlinkState = false;
    if (!one_time && IsSuspended && CanHold) {
        if (!Type->ManualControl) {
            if (TimerStart == -1)
                TimerStart = Frame;
        } else {
            Timer_Stop();
        }
        IsSuspended = false;
    }
    // The countdown on the tactical view (0x0069CD7C): ShowTimer= types,
    // not for a MultiplayPassive house (DynamicVectorClass::Add).
    if (Type->ShowTimer && !(Owner != 0 && Owner->Type != 0 && Owner->Type->MultiplayPassive))
        ShowTimers.Add(this);
    if (!Type->ManualControl) {
        Anim = 0;
        if (IsPresent && !IsReady && !IsSuspended) {
            CameoStage = -1;
            Timer_Start(Type->RechargeTime);
            if (Type->UseChargeDrain)
                ChargeDrainState = 0;
        }
    } else {
        CameoStage = -1;
        TimerStart = -1;
        TimerLeft = Type->RechargeTime;
    }
    if (onhold && IsPresent && !IsOneTime && !IsSuspended && CanHold) {
        Timer_Stop();
        IsSuspended = true;
    }
    if (one_time)
        Forced_Charge(announce);
    RA2LogAlways("m5.9: %s granted %s at frame %d (charge %d frames%s)", Owner != 0 ? Owner->IniName : "-",
                 Type->ID, Frame, Type->RechargeTime, IsSuspended ? ", on hold" : "");
    return true;
}

// game.exe 0x0069CF40
bool SuperClass::Remove(void)
{
    if (!IsPresent)
        return false;
    IsReady = false;
    IsPresent = false;
    ShowTimers.Remove(this);  // 0x0069CF5A
    if (Verbose())
        RA2Log("m5.9: %s lost %s at frame %d", Owner != 0 ? Owner->IniName : "-", Type->ID, Frame);
    return true;
}

// game.exe 0x0069CC60
bool SuperClass::Set_On_Hold(bool onhold)
{
    if (!IsPresent || IsOneTime || onhold == IsSuspended || !CanHold)
        return false;
    if (!onhold && !Type->ManualControl) {
        if (TimerStart == -1)
            TimerStart = Frame;
    } else {
        Timer_Stop();
    }
    IsSuspended = onhold;
    return true;
}

// game.exe 0x0069CFC0
void SuperClass::Reset(void)
{
    Anim = 0;
    if (IsPresent && !IsReady && !IsSuspended)
        Timer_Start(Type->RechargeTime);
}

// game.exe 0x0069D390
bool SuperClass::AI(bool player)
{
    if (SuperTargeting != 4 && Anim != 0)
        Anim->Invisible = true;
    if (!IsPresent || (IsReady && !Type->UseChargeDrain) || IsSuspended)
        return false;
    if (TimerStart == -1) {
        if (CameoStage == -1)
            return false;
        CameoStage = -1;
        return true;
    }
    if (Time_Left() == 0) {
        if (Type->UseChargeDrain)
            return false;  // Yuri's charge drain: not ported
        IsReady = true;
        if (player) {
            static char const *const names[7] = {
                "EVA_NuclearMissileReady", "EVA_IronCurtainReady", "EVA_LightningStormReady",
                "EVA_ChronosphereReady",   0,                      "EVA_ReinforcementsReady",
                "EVA_ReinforcementsReady"};
            if (Type->Type >= 0 && Type->Type < 7 && names[Type->Type] != 0)
                EVA_Speak(names[Type->Type]);
        }
        RA2LogAlways("m5.9: %s %s ready at frame %d", Owner != 0 ? Owner->IniName : "-", Type->ID, Frame);
        return true;
    }
    int stage = Anim_Stage();
    if (stage != CameoStage) {
        CameoStage = stage;
        return true;
    }
    return false;
}

// game.exe 0x0069D560 (fild, fidiv, fmul 54.0, ftol)
int SuperClass::Anim_Stage(void) const
{
    if (!IsPresent)
        return 0;
    if (IsReady && !Type->UseChargeDrain)
        return 0x36;
    int recharge = Type->RechargeTime;
    if (recharge <= 0)
        return 0x35;
    int stage = Ftol_Int((double)(recharge - Time_Left()) / (double)recharge * 54.0);
    return stage > 0x35 ? 0x35 : stage;
}

// game.exe 0x0069D690
void SuperClass::Forced_Charge(bool announce)
{
    if (!IsPresent)
        return;
    IsReady = true;
    TimerStart = Frame;
    TimerLeft = 0;
    if (announce && Owner == PlayerPtr)
        RA2Log("m5.9: %s forced ready", Type->ID);
    if (Type->UseChargeDrain)
        ChargeDrainState = 1;
}

bool SuperClass::Is_Powered(void) const
{
    return Type->IsPowered;
}

bool SuperClass::Is_Charging(void) const
{
    return !IsReady;
}

// game.exe 0x0069D770
wchar_t const *SuperClass::Cameo_Text(void) const
{
    if (IsSuspended)
        return StringTable::LoadString("TXT_HOLD");
    if (!Type->UseChargeDrain)
        return IsReady ? StringTable::LoadString("TXT_READY") : 0;
    switch (ChargeDrainState) {
    case 0:
        return StringTable::LoadString("TXT_CHARGING");
    case 1:
        return StringTable::LoadString("TXT_READY");
    case 2:
        return StringTable::LoadString("TXT_FIRESTORM_ON");
    default:
        return 0;
    }
}

// game.exe 0x0069D090 (the non-drain branch; Yuri's drain types are not
// in Red Alert 2's rules)
bool SuperClass::Place(CellStruct const &cell, bool player)
{
    if (!((TimerStart != -1 && IsPresent && IsReady) || Type->PostClick))
        return false;
    if (Type->Type == 2 && Ion_Storm_Active()) {
        // 0x00520BF0: "a storm is already active" for the player.
        if (player)
            RA2Log("m5.9: a lightning storm is active already");
        return false;
    }
    Launch(cell, player);
    if (!Type->PostClick)
        IsReady = false;
    if (!IsOneTime) {
        if (!Type->ManualControl) {
            if (!Type->PreClick && !Type->PostClick) {
                Anim = 0;
                if (IsPresent && !IsReady && !IsSuspended)
                    Timer_Start(Type->RechargeTime);
            }
        } else {
            TimerStart = -1;
            TimerLeft = Type->RechargeTime;
        }
        return false;
    }
    IsOneTime = false;
    if (IsPresent) {
        IsReady = false;
        IsPresent = false;
        ShowTimers.Remove(this);  // 0x0069D243
        return true;
    }
    return false;
}

// game.exe 0x0069D850
bool SuperClass::Launch(CellStruct const &cell, bool player)
{
    Read_Super_Rules();
    char const *name = Owner != 0 ? Owner->IniName : "-";
    switch (Type->Type) {
    case 0: {  // MultiMissile
        if (!IsReady)
            return false;
        if (IsOneTime) {
            // A one-time nuke (trigger action 0x21): the payload straight
            // down from 20000 above the target with velocity (0, 0, -100).
            WeaponTypeClass *payload = Weapon_Named("NukePayload");
            if (payload != 0 && payload->Projectile != 0) {
                BulletClass *b = Create_Bullet(payload->Projectile, Map[cell], 0, payload->Damage,
                                               payload->Warhead, payload->Speed, true);
                if (b != 0) {
                    b->Weapon = payload;
                    CoordStruct at = Cell_Coord(cell, Map.Get_Cell_Floor_Height(Cell_Coord(cell)) + 20000);
                    double v[3] = {0.0, 0.0, -100.0};
                    if (!b->Move_To(at, v))
                        Combat_Remove(b);
                }
            }
        } else {
            // The house's silo of this super (the exe: a NukeSilo=
            // building giving it; the port: any building giving it).
            BuildingClass *silo = 0;
            int index = Super_Index(Owner, this);
            for (int i = 0; i < Buildings.Count() && silo == 0; i++) {
                BuildingClass *b = Buildings[i];
                if (b->House == Owner && !b->IsInLimbo && b->IsActive && b->Type != 0 &&
                    (b->Type->SuperWeapon == index || b->Type->SuperWeapon2 == index))
                    silo = b;
            }
            if (silo == 0 || !Silo_Launch(Owner, silo, Type, cell))
                RA2Log("m5.9: %s has no silo to launch %s", name, Type->ID);
        }
        EVA_Speak("EVA_NuclearMissileLaunched");
        if (player)
            SuperTargeting = -1;
        if (Owner != 0)
            Owner->Production.IsRecheckTechTree = true;
        return true;
    }
    case 1: {  // IronCurtain
        if (!IsReady)
            return false;
        CoordStruct at = Cell_Coord(cell, Map.Get_Cell_Floor_Height(Cell_Coord(cell)) + 5);
        if (Rule.Anims[RulesClass::AV_IRON_CURTAIN_INVOKE_ANIM] != 0)
            new AnimClass(Rule.Anims[RulesClass::AV_IRON_CURTAIN_INVOKE_ANIM], at, 0, 1, 0x600, 0);
        EVA_Speak("EVA_IronCurtainActivated");
        int count = 0;
        for (int k = 0; k < 9; k++) {
            CellStruct c = Make_Cell(cell.X + BlockX[k], cell.Y + BlockY[k]);
            if (!Map.Coordinates_Legal(c))
                continue;
            for (ObjectClass *o = Map[c]->OccupierPtr; o != 0; o = o->Next) {
                if (!o->Is_Techno())
                    continue;
                Techno_Set_Iron_Curtain(static_cast<TechnoClass *>(o), SuperRules.IronCurtainDuration);
                count++;
            }
        }
        RA2LogAlways("m5.9: %s iron curtain at %d,%d frame %d: %d objects for %d frames", name, cell.X,
                     cell.Y, Frame, count, SuperRules.IronCurtainDuration);
        if (player)
            SuperTargeting = -1;
        return true;
    }
    case 2:  // LightningStorm
        if (!IsReady)
            return false;
        Ion_Storm_Start(SuperRules.LightningStormDuration, SuperRules.LightningDeferment, cell, Owner);
        EVA_Speak("EVA_LightningStormCreated");
        RA2LogAlways("m5.9: %s lightning storm at %d,%d frame %d (deferment %d, duration %d)", name,
                     cell.X, cell.Y, Frame, SuperRules.LightningDeferment,
                     SuperRules.LightningStormDuration);
        if (player)
            SuperTargeting = -1;
        return true;
    case 3: {  // ChronoSphere: the source cell; the warp is the next click
        if (!IsReady)
            return false;
        ChronoCell = cell;
        AnimTypeClass *place = Rule.Anims[RulesClass::AV_CHRONO_PLACEMENT];
        if (place != 0) {
            Anim = new AnimClass(place, Cell_Coord(cell, Map.Get_Cell_Floor_Height(Cell_Coord(cell))),
                                 0, 0xFF, 0x600, 0);
        }
        RA2LogAlways("m5.9: %s chronosphere source %d,%d at frame %d", name, cell.X, cell.Y, Frame);
        if (player)
            SuperTargeting = 4;  // the ChronoWarp's index
        return true;
    }
    case 4: {  // ChronoWarp (partial: at once)
        CellStruct from = ChronoCell;
        AnimTypeClass *blast = Rule.Anims[RulesClass::AV_CHRONO_BLAST];
        AnimTypeClass *dest = Rule.Anims[RulesClass::AV_CHRONO_BLAST_DEST];
        if (blast != 0)
            new AnimClass(blast, Cell_Coord(from, Map.Get_Cell_Floor_Height(Cell_Coord(from))), 0, 1, 0x600, 0);
        if (dest != 0)
            new AnimClass(dest, Cell_Coord(cell, Map.Get_Cell_Floor_Height(Cell_Coord(cell))), 0, 1, 0x600, 0);
        int moved = 0;
        int killed = 0;
        for (int k = 0; k < 9; k++) {
            CellStruct src = Make_Cell(from.X + BlockX[k], from.Y + BlockY[k]);
            CellStruct to = Make_Cell(cell.X + BlockX[k], cell.Y + BlockY[k]);
            if (!Map.Coordinates_Legal(src))
                continue;
            ObjectClass *o = Map[src]->OccupierPtr;
            while (o != 0) {
                ObjectClass *next = o->Next;
                if (o->Is_Techno() && o->What_Am_I() != RTTI_BUILDING && o->IsActive && !o->IsInLimbo) {
                    CellClass *target = Map.Coordinates_Legal(to) ? Map[to] : 0;
                    if (target != 0 && o->Can_Enter_Cell(target) == MOVE_OK) {
                        CoordStruct c = o->Coord;
                        c.X += (to.X - src.X) * 256;
                        c.Y += (to.Y - src.Y) * 256;
                        c.Z = Map.Get_Cell_Floor_Height(c);
                        o->Mark(MARK_UP);
                        o->Set_Coord(c);
                        o->Mark(MARK_DOWN);
                        moved++;
                    } else {
                        int damage = o->Strength;
                        o->Take_Damage(damage, 0, Rule.C4Warhead, 0, true, true);
                        killed++;
                    }
                }
                o = next;
            }
        }
        EVA_Speak("EVA_ChronosphereActivated");
        RA2LogAlways("m5.9: %s chrono warp %d,%d -> %d,%d at frame %d: %d moved, %d lost", name, from.X,
                     from.Y, cell.X, cell.Y, Frame, moved, killed);
        if (player)
            SuperTargeting = -1;
        return true;
    }
    case 5:
    case 6: {  // ParaDrop, AmerParaDrop: m5.7's plane
        if (!IsReady)
            return false;
        TypeList<InfantryTypeClass *> const *list;
        int num;
        if (Type->Type == 6) {
            list = &Rule.AmerParaDropInf;
            num = SuperRules.ParaDropNum[0];
        } else if (Owner != 0 && Owner->Side == 1) {
            list = &Rule.SovParaDropInf;
            num = SuperRules.ParaDropNum[2];
        } else {
            list = &Rule.AllyParaDropInf;
            num = SuperRules.ParaDropNum[1];
        }
        InfantryTypeClass *types[8];
        int counts[8];
        int kinds = 0;
        for (int i = 0; i < list->Count() && kinds < 8; i++) {
            types[kinds] = (*list)[i];
            counts[kinds] = num;
            kinds++;
        }
        Super_Paradrop_Hook(Owner, cell, types, counts, kinds);
        if (player)
            SuperTargeting = -1;
        return true;
    }
    default:
        return false;
    }
}

// ===================================================================
// The house's supers (House.CPP)
// ===================================================================

void House_Make_Supers(HouseClass *house)
{
    for (int i = 0; i < SuperWeaponTypeClass::Array.Count(); i++)
        house->SuperList.Add(new SuperClass(SuperWeaponTypeClass::Array[i], house));
}

void House_Free_Supers(HouseClass *house)
{
    for (int i = 0; i < house->SuperList.Count(); i++)
        delete house->SuperList[i];
    house->SuperList.Clear();
}

// game.exe 0x004F4B20
void House_Update_Supers_Power(HouseClass *house)
{
    if (house == 0)
        return;
    bool player = house == PlayerPtr;
    for (int index = 0; index < house->SuperList.Count(); index++) {
        SuperClass *super = house->SuperList[index];
        if (!super->IsPresent)
            continue;
        if (!((super->CanHold && !super->IsOneTime) || house->IsDefeated))
            continue;
        bool powered = false;
        bool found = false;
        if (!house->IsDefeated) {
            for (int i = 0; i < Buildings.Count(); i++) {
                BuildingClass *b = Buildings[i];
                if (b->IsInLimbo || !b->IsActive || b->House != house)
                    continue;
                if (Building_Super(b, false) == index || Building_Super(b, true) == index) {
                    found = true;
                    if (powered)
                        break;
                    powered = b->IsPowered;
                }
                if (powered && found)
                    break;
            }
        }
        if (Low_Power(house))
            powered = false;
        bool changed;
        if (!found || house->IsDefeated) {
            changed = super->Remove();
            if (changed && player && SuperTargeting == index)
                SuperTargeting = -1;
        } else if (!powered) {
            changed = super->Is_Powered() && super->Set_On_Hold(true);
        } else {
            changed = super->Set_On_Hold(false);
        }
        if (changed) {
            if (player)
                Repaint_Specials();
            house->Production.IsRecheckTechTree = true;
        }
    }
}

// game.exe 0x004F4DB0
void House_Update_Supers_Grant(HouseClass *house)
{
    if (house == 0 || house->IsDefeated)
        return;
    for (int index = 0; index < house->SuperList.Count(); index++) {
        SuperClass *super = house->SuperList[index];
        if (super->IsPresent && !super->IsOneTime)
            continue;
        bool found = false;
        for (int i = Buildings.Count() - 1; i >= 0 && !found; i--) {
            BuildingClass *b = Buildings[i];
            if (b->House != house || !b->IsActive || b->IsInLimbo)
                continue;
            found = Building_Super(b, false) == index || Building_Super(b, true) == index;
        }
        if (!found)
            continue;
        super->Grant(false, house == PlayerPtr, Low_Power(house));
        if (house == PlayerPtr) {
            Map.Add_Special(index);
            Repaint_Specials();
        }
    }
}

// game.exe 0x004E68D0
void House_Place_Special(HouseClass *house, int index, CellStruct const &cell)
{
    if (house == 0 || index < 0 || index >= house->SuperList.Count())
        return;
    SuperClass *super = house->SuperList[index];
    SuperClass *pre = 0;
    if (super->Type->PostClick && super->Type->PreDependent >= 0) {
        // The PreDependent= type's super of the house.
        for (int i = 0; i < house->SuperList.Count(); i++)
            if (house->SuperList[i]->Type->Type == super->Type->PreDependent)
                pre = house->SuperList[i];
        if (pre != 0)
            super->ChronoCell = pre->ChronoCell;
    }
    super->Place(cell, house == PlayerPtr);
    if (super->Type->PostClick && pre != 0) {
        pre->Set_Ready(false);
        pre->Reset();
    }
    if (house == PlayerPtr)
        Repaint_Specials();
}

// HouseClass::AI 0x004E4110 (the supers loop)
void House_Supers_AI(HouseClass *house)
{
    bool player = house == PlayerPtr;
    for (int i = 0; i < house->SuperList.Count(); i++) {
        SuperClass *super = house->SuperList[i];
        if (super->IsPresent && super->AI(player) && player)
            Repaint_Specials();
    }
}

// ===================================================================
// The player's cameos and targeting
// ===================================================================

// game.exe 0x006809F0 (the special branch)
void Special_Cameo_Click(int index)
{
    if (PlayerPtr == 0 || index < 0 || index >= PlayerPtr->SuperList.Count())
        return;
    SuperClass *super = PlayerPtr->SuperList[index];
    if (super->Is_Ready() && super->Type->Action != 0) {
        // The targeting mode (the placement, sell and repair modes off,
        // the selection cleared).
        SuperTargeting = index;
        PlayerPtr->Production.PendingType = -1;
        Unselect_All();
        EVA_Speak("EVA_SelectTarget");  // m6.2: 0x00680C95
        RA2LogAlways("m5.9: targeting %s", super->Type->ID);
        return;
    }
    if (super->Is_Ready())
        Event_Special_Place(PlayerPtr, index, Make_Cell(0, 0));
}

bool Special_Target_Click(CellStruct const &cell)
{
    if (SuperTargeting < 0 || PlayerPtr == 0)
        return false;
    int index = SuperTargeting;
    // The Chronosphere keeps the mode for its warp (Launch sets 4); the
    // others clear it in Launch.
    Event_Special_Place(PlayerPtr, index, cell);
    RA2LogAlways("m5.9: SPECIAL_PLACE %d at %d,%d", index, cell.X, cell.Y);
    SuperTargeting = -1;
    return true;
}

bool Special_Target_Cancel(void)
{
    if (SuperTargeting < 0)
        return false;
    SuperTargeting = -1;
    RA2Log("m5.9: targeting cancelled");
    return true;
}

// game.exe 0x004B6470 (the SPECIAL_PLACE constructor)
void Event_Special_Place(HouseClass *house, int index, CellStruct const &cell)
{
    if (house == 0)
        return;
    EventClass event(house->ArrayIndex, EVENT_SPECIAL_PLACE);
    event.Put_Long(EventClass::OFS_DATA, index);
    event.Put_Short(0x0B, cell.X);
    event.Put_Short(0x0D, cell.Y);
    if (!Queue_Out_Event(event))
        RA2Log("m5.9: the event list is full");
}

// ===================================================================
// The iron curtain (TechnoClass +0x154 timer)
// ===================================================================

// game.exe 0x006D86B0
void Techno_Set_Iron_Curtain(TechnoClass *techno, int duration)
{
    techno->IronCurtain.State = 0;
    techno->IronCurtain.Start = Frame;
    techno->IronCurtain.Left = duration;
}

// game.exe 0x0041B390
bool Techno_Is_Iron_Curtained(TechnoClass const *techno)
{
    TechnoClass::IronCurtainStruct const &ic = techno->IronCurtain;
    if (ic.Start == -1)
        return ic.Left > 0;
    return ic.Left - (Frame - ic.Start) > 0;
}

// ===================================================================
// Vertical= bullets (the nukes)
// ===================================================================

namespace {

// game.exe 0x00463C50 (the NukeMaker warhead's detonation): the
// NukePayload weapon's bullet over the target's cell, falling.
void Nuke_Maker(BulletClass *up)
{
    WeaponTypeClass *payload = Weapon_Named("NukePayload");
    if (payload == 0 || payload->Projectile == 0 || up->Target == 0)
        return;
    CoordStruct center = up->Target->Center_Coord();
    CellStruct cell = Coord_Cell(center);
    BulletClass *down = Create_Bullet(payload->Projectile, Map[cell], up->Owner, payload->Damage,
                                      payload->Warhead, payload->Speed, true);
    if (down == 0)
        return;
    down->Weapon = payload;
    CoordStruct at = Cell_Coord(cell, Map.Get_Cell_Floor_Height(Cell_Coord(cell)) + up->Type->DetonationAltitude);
    double v[3] = {0.0, 0.0, -1.0};
    if (!down->Move_To(at, v))
        Combat_Remove(down);
    else
        RA2LogAlways("m5.9: the nuke comes down at %d,%d (frame %d)", cell.X, cell.Y, Frame);
}

}  // namespace

// game.exe 0x0045F710 (the Vertical= branch)
bool Bullet_Vertical_AI(BulletClass *b)
{
    if (b->Type == 0 || !b->Type->Vertical)
        return false;
    double *v = b->Velocity;
    int speed = Ftol_Int(Fast_Sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]));
    if (speed < b->Speed) {
        double wanted = (double)(b->Type->Acceleration + speed);
        if (v[0] == 0.0 && v[1] == 0.0 && v[2] == 0.0)
            v[0] = 100.0;  // the exe's +0xD0 (x) = 100.0
        double f = wanted / (double)Fast_Sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
        v[0] = f * v[0];
        v[1] = f * v[1];
        v[2] = f * v[2];
    }
    CoordStruct next = b->Coord;
    next.X += Ftol_Int(v[0]);
    next.Y += Ftol_Int(v[1]);
    next.Z += Ftol_Int(v[2]);
    bool detonate = next.Z > b->Type->DetonationAltitude;
    if (!detonate && next.Z - Map.Get_Cell_Floor_Height(next) < 0) {
        next.Z = Map.Get_Cell_Floor_Height(next);
        detonate = true;
    }
    b->Set_Coord(next);
    if (!detonate)
        return true;
    if (b->Warhead != 0 && b->Warhead->NukeMaker) {
        Nuke_Maker(b);
    } else {
        unsigned long t = RA2Microseconds();
        b->Detonate(next);
        RA2LogAlways("m5.9: the nuke detonates at %d,%d,%d frame %d (damage %d, warhead %s, %lu us)",
                     next.X, next.Y, next.Z, Frame, b->Strength, b->Warhead != 0 ? b->Warhead->ID : "-",
                     RA2Microseconds() - t);
        if (b->Weapon != 0)
            RA2Log("unported: the radiation site (RadLevel) of %s", b->Weapon->ID);
    }
    Combat_Remove(b);
    return true;
}

// ===================================================================
// Paradrops: m5.7's plane
// ===================================================================

// game.exe 0x0063A690 (the paradrop superweapon): the infantry is made in
// limbo, linked through ObjectClass::Next, and flown in by m5.7's PDPLANE
// (Paradrop_Reinforcements, Aircraft.cpp) from the house's edge.
bool Super_Paradrop_Hook(HouseClass *house, CellStruct const &cell,
                         InfantryTypeClass *const *types, int const *counts, int kinds)
{
    if (house == 0)
        return false;
    FootClass *first = 0;
    FootClass *last = 0;
    int made = 0;
    ScenarioLoading++;
    for (int k = 0; k < kinds; k++) {
        for (int n = 0; types[k] != 0 && n < counts[k]; n++) {
            InfantryClass *member = new InfantryClass(types[k], house);
            if (last != 0)
                last->Next = member;
            else
                first = member;
            last = member;
            made++;
        }
    }
    ScenarioLoading--;
    if (first == 0)
        return false;
    CellStruct origin = Make_Cell(0, 0);
    bool ok = Paradrop_Reinforcements(first, cell, false, origin);
    RA2LogAlways("m5.9: paradrop of %d infantry to %d,%d for %s (frame %d)%s", made, cell.X, cell.Y,
                 house->IniName, Frame, ok ? "" : ": no plane");
    return ok;
}

// ===================================================================
// The test harness (port only): RA2_SUPER_TEST, RA2_VICTORY_TEST
// ===================================================================
//
//   RA2_SUPER_TEST=nuke|storm|curtain|chrono|para
//       on the first logic frame the player gets two power plants and the
//       superweapon's building next to its MCV (placed as the map reader
//       places [Structures]); the super is granted through the normal
//       recheck. RA2_SUPER_CHARGE=<frames> shortens the charge (else the
//       rules' RechargeTime). When it is ready the harness fires it
//       through the SPECIAL_PLACE event at the first enemy house's first
//       building (the chronosphere: the enemy's first unit to six cells
//       south of the player's first object). Logs "m5.9 test: ready",
//       "m5.9 test: fired", the effect's lines, the burst's slowest
//       logic frame and "m5.9 test: done" 600 frames after the shot (the
//       nuke: 2600, its payload falls 20000 leptons at Speed 10), or when
//       the game ends.
//   RA2_VICTORY_TEST=win|lose
//       at frame 30 the enemy houses (win) or the player (lose) are blown
//       up (Blowup_All); the defeat check, MPlayer_Defeated, the
//       BorrowedTime and the score screen follow as in a game.

namespace {

int TestMode = -1;    // -1 unread, 0 off, else the super type + 1
int TestVictory = 0;  // 1 win, 2 lose
int TestCharge = -1;
int TestFiredFrame = -1;
bool TestSetUp = false;
bool TestReadyLogged = false;
bool TestDone = false;
int TestStrength = 0;
unsigned long TestBurstMax = 0;
int TestBurstFrame = 0;
unsigned long TestBurstSum = 0;
int TestBurstFrames = 0;

void Test_Read(void)
{
    if (TestMode >= 0)
        return;
    TestMode = 0;
    char const *v = RA2GetEnv("RA2_SUPER_TEST");
    if (v != 0) {
        static char const *const names[7] = {"nuke", "curtain", "storm", "chrono", 0, "para", 0};
        for (int i = 0; i < 7; i++)
            if (names[i] != 0 && _stricmp(v, names[i]) == 0)
                TestMode = i + 1;
    }
    char const *c = RA2GetEnv("RA2_SUPER_CHARGE");
    TestCharge = c != 0 ? atoi(c) : -1;
    char const *w = RA2GetEnv("RA2_VICTORY_TEST");
    if (w != 0)
        TestVictory = _stricmp(w, "win") == 0 ? 1 : _stricmp(w, "lose") == 0 ? 2 : 0;
}

HouseClass *Test_Enemy(void)
{
    for (int i = 0; i < Houses.Count(); i++) {
        HouseClass *h = Houses[i];
        if (h != PlayerPtr && PlayerPtr != 0 && !h->Is_Ally(PlayerPtr) && h->Type != 0 &&
            !h->Type->MultiplayPassive)
            return h;
    }
    return 0;
}

TechnoClass *Test_Anchor(HouseClass *house)
{
    for (int i = 0; i < Buildings.Count(); i++)
        if (Buildings[i]->House == house && Buildings[i]->IsActive)
            return Buildings[i];
    for (int i = 0; i < Units.Count(); i++)
        if (Units[i]->House == house && Units[i]->IsActive)
            return Units[i];
    return 0;
}

bool Test_Place(BuildingTypeClass *type, HouseClass *house, CellStruct const &near)
{
    for (int r = 0; r < 100; r++) {
        CellStruct c = Make_Cell(near.X - 16 + (r % 10) * 4, near.Y - 16 + (r / 10) * 4);
        if (!Map.Coordinates_Legal(c))
            continue;
        BuildingClass *b = new BuildingClass(type, house);
        if (b->Unlimbo(Cell_Coord(c, 0), 0)) {
            RA2LogAlways("m5.9 test: %s placed at %d,%d", type->ID, c.X, c.Y);
            return true;
        }
        delete b;
    }
    return false;
}

BuildingTypeClass *Test_Type_Giving(int index, int side)
{
    BuildingTypeClass *any = 0;
    for (int i = 0; i < BuildingTypeClass::Array.Count(); i++) {
        BuildingTypeClass *t = BuildingTypeClass::Array[i];
        if (t->SuperWeapon != index && t->SuperWeapon2 != index)
            continue;
        if (any == 0)
            any = t;
        if (t->AIBasePlanningSide == side)
            return t;
    }
    return any;
}

BuildingTypeClass *Test_Power_Type(int side)
{
    BuildingTypeClass *best = 0;
    for (int i = 0; i < BuildingTypeClass::Array.Count(); i++) {
        BuildingTypeClass *t = BuildingTypeClass::Array[i];
        if (t->Power > 0 && t->AIBasePlanningSide == side && t->TechLevel >= 0 &&
            (best == 0 || t->Power > best->Power))
            best = t;
    }
    return best;
}

int House_Strength(HouseClass *house)
{
    int sum = 0;
    for (int i = 0; i < Buildings.Count(); i++)
        if (Buildings[i]->House == house && Buildings[i]->IsActive)
            sum += Buildings[i]->Strength;
    for (int i = 0; i < Foots.Count(); i++)
        if (Foots[i]->House == house && Foots[i]->IsActive)
            sum += Foots[i]->Strength;
    return sum;
}

void Victory_Test_AI(void)
{
    if (TestVictory == 0 || Frame != 30 || PlayerPtr == 0)
        return;
    if (TestVictory == 1) {
        for (int i = 0; i < Houses.Count(); i++) {
            HouseClass *h = Houses[i];
            if (h != PlayerPtr && !h->Is_Ally(PlayerPtr) && h->Type != 0 && !h->Type->MultiplayPassive)
                h->Blowup_All();
        }
    } else {
        PlayerPtr->Blowup_All();
    }
    RA2LogAlways("m5.9 test: victory test (%s) blew up at frame %d", TestVictory == 1 ? "win" : "lose",
                 Frame);
}

}  // namespace

// Conquer.cpp's per-frame logic time (the burst's slowest frame).
void Super_Test_Logic_Time(unsigned long us)
{
    if (TestFiredFrame < 0 || TestDone)
        return;
    TestBurstSum += us;
    TestBurstFrames++;
    if (us > TestBurstMax) {
        TestBurstMax = us;
        TestBurstFrame = Frame;
    }
}

void Super_Test_AI(void)
{
    Test_Read();
    Victory_Test_AI();
    if (TestMode <= 0 || TestDone || PlayerPtr == 0)
        return;
    int type = TestMode - 1;
    int index = -1;
    for (int i = 0; i < PlayerPtr->SuperList.Count(); i++)
        if (PlayerPtr->SuperList[i]->Type->Type == type)
            index = i;
    if (index < 0)
        return;
    HouseClass *enemy = Test_Enemy();
    if (!TestSetUp) {
        TestSetUp = true;
        TechnoClass *anchor = Test_Anchor(PlayerPtr);
        int side = PlayerPtr->Side;
        BuildingTypeClass *giver = Test_Type_Giving(index, side);
        BuildingTypeClass *power = Test_Power_Type(side);
        if (anchor == 0 || giver == 0) {
            RA2LogAlways("m5.9 test: no anchor or no building for super %d", index);
            TestDone = true;
            return;
        }
        CellStruct at = anchor->Get_Cell();
        if (power != 0) {
            Test_Place(power, PlayerPtr, at);
            Test_Place(power, PlayerPtr, at);
        }
        Test_Place(giver, PlayerPtr, at);
        PlayerPtr->Production.IsRecalcNeeded = true;
        PlayerPtr->Production.IsRecheckTechTree = true;
        return;
    }
    SuperClass *super = PlayerPtr->SuperList[index];
    if (!super->IsPresent)
        return;
    if (TestCharge >= 0 && TestFiredFrame < 0 && !super->IsReady && super->TimerStart != -1 &&
        super->TimerLeft == super->Type->RechargeTime) {
        super->Timer_Start(TestCharge);
        RA2LogAlways("m5.9 test: %s charge shortened to %d frames", super->Type->ID, TestCharge);
    }
    if (TestFiredFrame >= 0) {
        if (Frame == TestFiredFrame + (type == 0 ? 2600 : 600) || PlayerPtr->Victory.IsToWin || PlayerPtr->Victory.IsToLose) {
            RA2LogAlways("m5.9 test: enemy strength %d -> %d", TestStrength,
                         enemy != 0 ? House_Strength(enemy) : 0);
            RA2LogAlways("m5.9 test: burst %d frames, %lu us per frame, slowest %lu us at frame %d",
                         TestBurstFrames, TestBurstFrames > 0 ? TestBurstSum / TestBurstFrames : 0UL,
                         TestBurstMax, TestBurstFrame);
            RA2LogAlways("m5.9 test: done");
            TestDone = true;
        }
        return;
    }
    if (!super->Is_Ready())
        return;
    if (!TestReadyLogged) {
        TestReadyLogged = true;
        RA2LogAlways("m5.9 test: ready %s at frame %d", super->Type->ID, Frame);
    }
    TechnoClass *target = enemy != 0 ? Test_Anchor(enemy) : 0;
    if (target == 0)
        return;
    TestStrength = House_Strength(enemy);
    CellStruct cell = target->Get_Cell();
    if (type == 3) {
        // The chronosphere: an enemy unit's cell, then the warp (the
        // ChronoWarp's index) to six cells south of the player's anchor.
        TechnoClass *mine = Test_Anchor(PlayerPtr);
        CellStruct to = mine != 0 ? mine->Get_Cell() : cell;
        to.Y += 6;
        for (int i = 0; i < Units.Count(); i++)
            if (Units[i]->House == enemy && Units[i]->IsActive) {
                cell = Units[i]->Get_Cell();
                break;
            }
        Event_Special_Place(PlayerPtr, index, cell);
        int warp = -1;
        for (int i = 0; i < PlayerPtr->SuperList.Count(); i++)
            if (PlayerPtr->SuperList[i]->Type->Type == 4)
                warp = i;
        if (warp >= 0)
            Event_Special_Place(PlayerPtr, warp, to);
    } else {
        Event_Special_Place(PlayerPtr, index, cell);
    }
    TestFiredFrame = Frame;
    RA2LogAlways("m5.9 test: fired %s at %d,%d frame %d (enemy strength %d)", super->Type->ID, cell.X,
                 cell.Y, Frame, TestStrength);
}

// ---------------------------------------------------------------------------
// Phase 7: save games (docs/findings.md "Save games: houses and scenario
// logic").

// game.exe 0x0069E9F0's load constructor (AbstractClass, the vtables).
SuperClass::SuperClass(NoInitClass const &x) :
    AbstractClass(x),
    Type(0),
    Owner(0),
    TimerStart(-1),
    TimerLeft(0),
    BlinkState(false),
    CanHold(true),
    Anim(0),
    AnimInList(false),
    IsPresent(false),
    IsOneTime(false),
    IsReady(false),
    IsSuspended(false),
    CameoStage(-1),
    ChargeDrainState(-1)
{
    ChargeDrainTimer[0] = ChargeDrainTimer[1] = 0;
    ChronoCell = Make_Cell(0, 0);
}

// game.exe 0x0069E9F0 / 0x0069EAD0: the image only. Load swizzles the
// type (+0x24), the owner (+0x28) and the anim (+0x50) and clears the
// charge drain timer (+0x40, +0x44); a super with an anim joins the
// list 0x00AC0BFC (the port finds the anims through Supers).
void SuperClass::Persist(PersistImage &image)
{
    AbstractClass::Persist(image);
    image.Ptr(0x24, Type);
    image.Ptr(0x28, Owner);
    image.I32(0x2C, TimerStart);  // CDTimerClass: start, -, left
    image.I32(0x34, TimerLeft);
    image.Bool(0x3C, BlinkState);
    if (image.Loading) {
        ChargeDrainTimer[0] = 0;
        ChargeDrainTimer[1] = 0;
    } else {
        image.I32(0x40, ChargeDrainTimer[0]);
        image.I32(0x44, ChargeDrainTimer[1]);
    }
    image.Bool(0x48, CanHold);
    image.Cell(0x4A, ChronoCell);
    image.Ptr(0x50, Anim);
    image.Bool(0x54, AnimInList);
    image.Bool(0x55, IsPresent);
    image.Bool(0x56, IsOneTime);
    image.Bool(0x57, IsReady);
    image.Bool(0x58, IsSuspended);
    image.I32(0x5C, CameoStage);
    image.I32(0x60, ChargeDrainState);
}

void SuperClass::Persist_Loaded(void)
{
    if (Supers.Index_Of(this) < 0)
        Supers.Add(this);
    Register_Detach_Hook(Super_Detach);
}

PERSIST_FACTORY(SuperClass, RTTI_SUPER);
