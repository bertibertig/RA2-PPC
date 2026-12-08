// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// Phase 9 m9.3: what Yuri's Revenge (gamemd.exe 1.001) adds to the
// techno classes of Red Alert 2 (the RA2_YURI build only). Techno.cpp's
// and the type readers' YR part, kept apart so the shared files change
// little: the gattling weapons, the YR keys of the techno, weapon and
// warhead types, the grinder (mind control: CaptureManager.cpp).
// Reconstructed from gamemd.exe (TechnoClass
// 0x006F3330..0x00710560, TechnoTypeClass::Read_INI 0x00712170,
// WeaponTypeClass::Read_INI 0x00772080, WarheadTypeClass::Read_INI
// 0x0075D3A0); docs/findings.md "Phase 9 m9.3: YR combat".

#if RA2_YURI

#include "Techno.h"

#include "Anim.h"
#include "Audio.h"
#include "Building.h"
#include "CaptureManager.h"
#include "Ccini.h"
#include "Combat.h"
#include "Foot.h"
#include "Hdata.h"
#include "House.h"
#include "Locomotion.h"
#include "Production.h"
#include "Rules.h"
#include "Type.h"
#include "Vocclass.h"
#include "ra2_platform.h"

#include <math.h>
#include <string.h>

extern int Frame;

/*
 * The type keys.
 */

// gamemd.exe 0x00712170 (TechnoTypeClass::Read_INI), the YR keys in the
// exe's order: MindClearedSound= (0x00713949), Drainable= (0x00714EA2),
// IsGattling=, WeaponStages=, RateUp=, RateDown= (0x0071401A..0x00714078),
// then, for a gattling with more than one stage, Stage%d= and
// EliteStage%d= for 1..WeaponStages (0x007140A9; the exe has room for
// six, the port stops there).
void TechnoTypeClass::Read_YR_INI(CCINIClass &ini)
{
    char buffer[0x40];
    if (ini.Get_String(ID, "MindClearedSound", "", buffer, sizeof(buffer)) != 0) {
        int index = VocClass::Find_Index(buffer);
        if (index != -1)
            MindClearedSound = index;
    }
    Drainable = ini.Get_Bool(ID, "Drainable", Drainable);
    MindControlRingOffset = ini.Get_Int(ID, "MindControlRingOffset", MindControlRingOffset);
    IsGattling = ini.Get_Bool(ID, "IsGattling", IsGattling);
    WeaponStages = ini.Get_Int(ID, "WeaponStages", WeaponStages);
    RateUp = ini.Get_Int(ID, "RateUp", RateUp);
    RateDown = ini.Get_Int(ID, "RateDown", RateDown);
    if (IsGattling && WeaponStages > 1) {
        for (int i = 1; i <= WeaponStages && i <= MAX_GATTLING_STAGES; i++) {
            char key[0x20];
            sprintf(key, "Stage%d", i);
            WeaponStage[i - 1] = ini.Get_Int(ID, key, WeaponStage[i - 1]);
            sprintf(key, "EliteStage%d", i);
            EliteStage[i - 1] = ini.Get_Int(ID, key, EliteStage[i - 1]);
        }
    }
}

// gamemd.exe 0x00772080 (WeaponTypeClass::Read_INI), the YR keys.
void WeaponTypeClass::Read_YR_INI(CCINIClass &ini)
{
    InfiniteMindControl = ini.Get_Bool(ID, "InfiniteMindControl", InfiniteMindControl);
    DrainWeapon = ini.Get_Bool(ID, "DrainWeapon", DrainWeapon);
    DiskLaser = ini.Get_Bool(ID, "DiskLaser", DiskLaser);
    IsMagBeam = ini.Get_Bool(ID, "IsMagBeam", IsMagBeam);
}

// gamemd.exe 0x0075D3A0 (WarheadTypeClass::Read_INI): IsLocomotor= and
// Locomotor= (a CLSID; the port keeps the text, as TechnoTypeClass does).
void WarheadTypeClass::Read_YR_INI(CCINIClass &ini)
{
    IsLocomotor = ini.Get_Bool(ID, "IsLocomotor", IsLocomotor);
    char buffer[sizeof(Locomotor)];
    if (ini.Get_String(ID, "Locomotor", "", buffer, sizeof(buffer)) != 0)
        strcpy(Locomotor, buffer);
}

/*
 * The techno.
 */

// The YR fields of both constructors (gamemd.exe TechnoClass 0x006F2B40:
// +0x140/+0x144 0, the controller at +0x4A4 empty, +0x4B8 0).
void TechnoClass::Init_YR(void)
{
    LastFireFrame = 0;
    CurrentGattlingStage = 0;
    GattlingValue = 0;
    GattlingAudioPlayed = false;
    GattlingFrame = Frame;
    MindControlRingAnim = 0;
}

// The type's spin value at which stage `stage` ends (the elite table for
// an elite techno; gamemd.exe reads +0xCDC / +0xCF4 inline,
// VeterancyStruct::IsElite 0x00750010).
static int Gattling_Stage_Limit(TechnoTypeClass const *type, bool elite, int stage)
{
    if (stage < 0 || stage >= TechnoTypeClass::MAX_GATTLING_STAGES)
        return 0;
    return elite ? type->EliteStage[stage] : type->WeaponStage[stage];
}

// gamemd.exe 0x0070DE70 (inferred name Gattling_Rate_Up). `count` frames
// of firing: the value grows by RateUp= x count while it is below the
// last stage's limit; the stage moves up once when the value (before the
// growth) reached the current stage's limit. The stage's looping sound
// (the stage's ground weapon's Report=, audio random) starts when none
// plays.
void TechnoClass::Gattling_Rate_Up(int count)
{
    TechnoTypeClass const *type = Techno_Type_Class();
    if (type == 0)
        return;
    int stages = type->WeaponStages;
    bool elite = Is_Elite();
    int value = GattlingValue;
    if (value < Gattling_Stage_Limit(type, elite, stages - 1))
        GattlingValue += type->RateUp * count;
    int stage = CurrentGattlingStage;
    WeaponStruct const *w = Get_Weapon(stage * 2);
    WeaponTypeClass const *weapon = w != 0 ? w->WeaponType : 0;
    // 0x0070DF07: the second controller (+0x4C0, the spin-down sound) is
    // stopped; the port has no such sound.
    if (stage >= 0 && stage < stages - 1 && value >= Gattling_Stage_Limit(type, elite, stage)) {
        stage++;
        CurrentGattlingStage = stage;
        w = Get_Weapon(stage * 2);
        weapon = w != 0 ? w->WeaponType : 0;
        GattlingAudio.Stop();
        GattlingAudioPlayed = false;
        RA2Log("Gattling: %s %ld stage %d (value %d) frame %d", Name(), UniqueID, stage, GattlingValue,
               Frame);
    }
    if (!GattlingAudioPlayed && weapon != 0 && weapon->Report.Count() > 0) {
        GattlingAudio.Stop();
        int index = weapon->Report[Audio_Random() % (unsigned)weapon->Report.Count()];
        VocClass::Play_At(index, Coord, &GattlingAudio);
        GattlingAudioPlayed = true;
    }
}

// gamemd.exe 0x0070E000 (inferred name Gattling_Rate_Down). `count`
// frames of rest: the looping sound ends, the value falls by RateDown= x
// count (to 0; a RateDown of 0 empties it at once), the stage moves down
// once when the value fell below the previous stage's limit.
void TechnoClass::Gattling_Rate_Down(int count)
{
    TechnoTypeClass const *type = Techno_Type_Class();
    if (type == 0)
        return;
    GattlingAudio.End_Looping();
    GattlingAudioPlayed = false;
    int down = type->RateDown * count;
    GattlingValue -= down;
    if (GattlingValue < 0 || down == 0)
        GattlingValue = 0;
    int value = GattlingValue;
    int stage = CurrentGattlingStage;
    if (value == 0 && stage == 0)
        return;
    if (stage > 0 && value < Gattling_Stage_Limit(type, Is_Elite(), stage - 1)) {
        stage--;
        CurrentGattlingStage = stage;
        RA2Log("Gattling: %s %ld back to stage %d (value %d) frame %d", Name(), UniqueID, stage, value,
               Frame);
    }
}

// gamemd.exe 0x0043FEE3 (BuildingClass::AI): out of Attack, a gattling
// building that has not fired for GuardAreaTargetingDelay= + 5 frames
// loses RateDown= of its value each frame (0x0070DE40) and a stage when
// the value fell below the previous stage's limit (no sound change).
void TechnoClass::Gattling_Building_Decay(void)
{
    TechnoTypeClass const *type = Techno_Type_Class();
    if (type == 0 || !type->IsGattling || Get_Mission() == MISSION_ATTACK)
        return;
    if (Frame - LastFireFrame <= Rule.GuardAreaTargetingDelay + 5)
        return;
    GattlingValue -= type->RateDown;
    if (GattlingValue < 0 || type->RateDown == 0)
        GattlingValue = 0;
    int stage = CurrentGattlingStage;
    if (stage > 0 && GattlingValue < Gattling_Stage_Limit(type, Is_Elite(), stage - 1)) {
        CurrentGattlingStage = stage - 1;
        RA2Log("Gattling: %s %ld rests, stage %d frame %d", Name(), UniqueID, stage - 1, Frame);
    }
}

// The building missions pass +0xC4 (the frames since the mission last
// ran, reset after each change); the port counts from the last change.
int TechnoClass::Gattling_Mission_Count(void)
{
    int count = Frame - GattlingFrame;
    GattlingFrame = Frame;
    return count < 1 ? 1 : count;
}

/*
 * The grinder (BuildingType Grinding=, Yuri's YAGRND): a computer
 * house's mind-controlled victim may be sent there (CaptureManagerClass::
 * Decide_Unit_Fate, "Put in Grinder"); it walks in and the grinder's
 * house gets its refund.
 */

// gamemd.exe 0x004DFA70 (FootClass vtable +0x33C): the house's grinders
// (HouseClass +0x9C, filled by the grinders' Unlimbo 0x00440580; the
// port walks the buildings, last first, as the exe walks its list), the
// nearest by the 3D distance of the centres (ftol, strictly nearer
// wins); destination it (vtable +0x480 with 1) and mission Eaten (9).
static BuildingClass *Nearest_Grinder(TechnoClass const *techno, int &best_distance)
{
    BuildingClass *best = 0;
    best_distance = 0x7FFFFFFF;
    CoordStruct me = techno->Center_Coord();
    for (int i = Buildings.Count() - 1; i >= 0; i--) {
        BuildingClass *b = Buildings[i];
        if (b == 0 || b->House != techno->House || b->Type == 0 || !b->Type->Grinding || b->IsInLimbo
            || !b->IsActive)
            continue;
        CoordStruct to = b->Center_Coord();
        double dx = (double)(me.X - to.X), dy = (double)(me.Y - to.Y), dz = (double)(me.Z - to.Z);
        int d = Ftol_Int(sqrt(dy * dy + dz * dz + dx * dx));
        if (d < best_distance) {
            best_distance = d;
            best = b;
        }
    }
    return best;
}

bool TechnoClass::Go_To_Grinder(void)
{
    RTTIType rtti = What_Am_I();
    if ((rtti != RTTI_UNIT && rtti != RTTI_INFANTRY) || House == 0)
        return false;
    int distance = 0;
    BuildingClass *best = Nearest_Grinder(this, distance);
    if (best == 0)
        return false;
    Assign_Destination(best, true);
    Queue_Mission(MISSION_EATEN, false);
    RA2Log("Grinder: %s %ld goes to %s %ld (distance %d) frame %d", Name(), UniqueID, best->Name(),
           best->UniqueID, distance, Frame);
    return true;
}

// gamemd.exe 0x0070ADA0 -> TechnoTypeClass 0x00711F60 (house, 0): the
// refund: Soylent= x the house's cost factor when set, else the cost x
// the factor, x RefundPercent= for a human house (as the port's
// BuildingClass::Refund_Amount, one cost factor).
int TechnoClass::Grinder_Refund(void) const
{
    TechnoTypeClass const *type = Techno_Type_Class();
    if (type == 0)
        return 0;
    Read_Production_Rules();
    float percent = (float)ProductionRules.RefundPercent;
    if (House == 0)
        return Ftol_Int((double)Type_Raw_Cost(type) * percent);
    float factor = House->Cost_Multiplier(type);
    if (type->Soylent != 0)
        return Ftol_Int((double)type->Soylent * factor);
    int cost = Ftol_Int((double)Type_Raw_Cost(type) * factor);
    if (House->Is_Human())
        cost = Ftol_Int((double)cost * percent);
    return cost;
}

// The grinding: gamemd.exe UnitClass 0x00739EC0 / InfantryClass
// 0x00519630 (the cell arrival of a mission Eaten (9) foot whose cell's
// building is its destination): the grinder's house gets the refund
// (HouseClass +0x30C, 0x004F9950), EnterGrinderSound= (Rules +0x268)
// plays at the victim, and the victim is gone (vtable +0xF8 UnInit).
// Not ported: the tag's "entered by" event, the passengers' refunds, the
// grinder's special anim (0x00451E40 3).
static void Grind(FootClass *foot, BuildingClass *grinder)
{
    int refund = foot->Grinder_Refund();
    if (grinder->House != 0)
        grinder->House->Refund_Money(refund);
    Read_Capture_Rules();
    if (CaptureRules.EnterGrinderSound != -1)
        VocClass::Play_At(CaptureRules.EnterGrinderSound, foot->Center_Coord());
    RA2Log("Grinder: %s %ld ground by %s %ld: %d credits to %s frame %d", foot->Name(),
           foot->UniqueID, grinder->Name(), grinder->UniqueID, refund,
           grinder->House != 0 && grinder->House->Type != 0 ? grinder->House->Type->ID : "-", Frame);
    Combat_Remove(foot);
}

// Mission Eaten (MissionClass::AI's case 9; port: Mission.cpp's
// Mission_Eaten calls it for a foot). The exe lets the foot path into
// the grinder's cell (UnitClass::Can_Enter_Cell 0x0073F0A0 accepts the
// destination grinder's cell in mission Eaten) and grinds it on arrival
// (above). Port: the foot moves to the grinder (its destination) and is
// ground once it stands in or next to the grinder's foundation; without
// a grinder (sold, destroyed, captured) it hunts.
int Mission_Eaten_AI(FootClass *foot)
{
    AbstractClass *dest = foot->NavCom;
    BuildingClass *grinder = 0;
    if (dest != 0 && dest->What_Am_I() == RTTI_BUILDING)
        grinder = static_cast<BuildingClass *>(dest);
    if (grinder == 0 || grinder->Type == 0 || !grinder->Type->Grinding || grinder->IsInLimbo
        || grinder->House != foot->House) {
        // Arrived (the path ends next to the foundation) or the grinder
        // went: the nearest one again.
        int distance = 0;
        grinder = Nearest_Grinder(foot, distance);
    }
    if (grinder == 0) {
        foot->Queue_Mission(MISSION_HUNT, false);
        return 1;
    }
    int width = 1, height = 1;
    Foundation_Size(grinder->Type->Foundation, width, height);
    CellStruct at = foot->Get_Cell();
    CellStruct top = grinder->Get_Cell();
    if (at.X >= top.X - 1 && at.X <= top.X + width && at.Y >= top.Y - 1 && at.Y <= top.Y + height) {
        Grind(foot, grinder);
        return 1;
    }
    if (foot->NavCom == 0 && (foot->Locomotor == 0 || !foot->Locomotor->Is_Moving()))
        foot->Assign_Destination(grinder, true);
    return 15;
}

// TechnoClass::Detach's test of the ring anim (Techno.cpp has no Anim.h
// there).
bool Anim_Is(AnimClass const *anim, AbstractClass const *target)
{
    return anim != 0 && static_cast<AbstractClass const *>(anim) == target;
}

#endif
