// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// CaptureManagerClass of game.exe 1.006 (see CaptureManager.h). Phase 7:
// Yuri's mind control. Reconstructed from the exe (CaptureManager.cpp,
// 0x00467DB0..0x00468380, and its callers in Techno.cpp, Foot.cpp and
// Bullet.cpp).

#include "CaptureManager.h"

#include "Foot.h"
#include "Hdata.h"
#include "House.h"
#include "Persist.h"
#include "Super.h"
#include "Team.h"
#include "Target.h"
#include "Techno.h"
#include "Type.h"
#include "ra2_platform.h"

extern int Frame;

TypeList<CaptureManagerClass *> CaptureManagerClass::Array;

#if !RA2_YURI

// game.exe 0x00467DB0
CaptureManagerClass::CaptureManagerClass(TechnoClass *owner) :
    AbstractClass(NoInitClass()),  // 0x0040FF10: no unique ID
    Controlled(0),
    OriginalOwner(0),
    Owner(owner)
{
    Array.Add(this);
}

// ---- Phase 7: save games (Persist.h) ----

CaptureManagerClass::CaptureManagerClass(NoInitClass const &x) :
    AbstractClass(x),
    Controlled(0),
    OriginalOwner(0),
    Owner(0)
{
}

PERSIST_FACTORY(CaptureManagerClass, RTTI_CAPTUREMANAGER);

// Load 0x00468280 / Save 0x00468300 (AbstractClass::Save 0x004100C0
// only): the three pointers.
void CaptureManagerClass::Persist(PersistImage &image)
{
    AbstractClass::Persist(image);
    image.Ptr(0x24, Controlled);
    image.Ptr(0x28, OriginalOwner);
    image.Ptr(0x2C, Owner);
}

void CaptureManagerClass::Persist_Loaded(void)
{
    if (Controlled != 0 && Owner == 0) {
        Controlled = 0;
        OriginalOwner = 0;
    }
    Persist_Log("CaptureManager: owner %s %ld, victim %s %ld (controlled by %s), original house %s",
                Owner != 0 ? Owner->Name() : "-", Owner != 0 ? Owner->UniqueID : 0L,
                Controlled != 0 ? Controlled->Name() : "-", Controlled != 0 ? Controlled->UniqueID : 0L,
                Controlled == 0 ? "-" : Controlled->MindControlledBy == Owner ? "it" : "another",
                OriginalOwner != 0 && OriginalOwner->Type != 0 ? OriginalOwner->Type->ID : "-");
}

// ---- end Phase 7 ----

// game.exe 0x00468380 (DynamicVectorClass::Delete of the vector
// 0x008505A0, then AbstractClass's destructor 0x0040FF90).
CaptureManagerClass::~CaptureManagerClass(void)
{
    Array.Remove(this);
}

// game.exe 0x00467F80
bool CaptureManagerClass::Can_Capture(TechnoClass const *target) const
{
    if (target == 0 || Owner == 0)
        return false;
    if (target->House == Owner->House)  // vtable +0x3C (Owner) of both
        return false;
    TechnoTypeClass const *type = target->Techno_Type_Class();  // vtable +0x80
    if (type != 0 && type->ImmuneToPsionics)                     // +0xAFD
        return false;
    if (target->MindControlledBy != 0)                           // +0x234
        return false;
    return !Techno_Is_Iron_Curtained(target);                    // vtable +0x32C
}

// game.exe 0x00467FF0
bool CaptureManagerClass::Capture(AbstractClass *target)
{
    // The victim held so far goes back first (the inline Free_All).
    Free_All();
    if (target == 0 || !Is_Techno_RTTI(target->What_Am_I()))  // +0x14 bit 0
        return false;
    TechnoClass *techno = static_cast<TechnoClass *>(target);
    if (!Can_Capture(techno))
        return false;
    OriginalOwner = techno->House;
    if (!techno->Set_Owner(Owner->House, true)) {  // vtable +0x378
        OriginalOwner = 0;
        return false;
    }
    Controlled = techno;
    techno->MindControlledBy = Owner;
    // A foot leaves its team (+0x14 bit 2, +0x4C4; 0x006B8FB0 with -1, 0).
    RTTIType rtti = techno->What_Am_I();
    if (rtti == RTTI_UNIT || rtti == RTTI_INFANTRY || rtti == RTTI_AIRCRAFT) {
        FootClass *foot = static_cast<FootClass *>(techno);
        TeamClass *team = Team_Of(foot);
        if (team != 0)
            team->Liberate_Member(foot, false);
    }
    techno->Assign_Destination(0, true);  // vtable +0x410
    techno->Assign_Target(0);             // vtable +0x370
    techno->ArchiveTarget = 0;            // 0x006D6E50
    techno->Queue_Mission(MISSION_GUARD, true);  // vtable +0x1D0 (5, 1)
    // +0x208 (a chrono weapon's TemporalClass holding a target, 0x006E2500
    // lets go): the chrono weapons are not ported.
    RA2Log("Mind control: %s %ld takes %s %ld from %s frame %d", Owner->Name(), Owner->UniqueID,
           techno->Name(), techno->UniqueID,
           OriginalOwner != 0 && OriginalOwner->Type != 0 ? OriginalOwner->Type->ID : "-", Frame);
    return true;
}

// game.exe 0x004681E0
void CaptureManagerClass::Free_All(void)
{
    if (Controlled == 0)
        return;
    TechnoClass *techno = Controlled;
    HouseClass *house = OriginalOwner;
    techno->MindControlledBy = 0;
    techno->Set_Owner(house, true);  // vtable +0x378 (original house, 1)
    Controlled = 0;
    OriginalOwner = 0;
    RA2Log("Mind control: %s %ld released to %s frame %d", techno->Name(), techno->UniqueID,
           house != 0 && house->Type != 0 ? house->Type->ID : "-", Frame);
}

// game.exe 0x00468120
bool CaptureManagerClass::Detach_Unit(AbstractClass const *object)
{
    if (Controlled == object) {
        Controlled = 0;
        OriginalOwner = 0;
    }
    return true;
}

#endif  // !RA2_YURI

#if RA2_YURI
/*
 * Phase 9 m9.3: gamemd.exe's capture manager (CaptureManager.h). Every
 * function carries its gamemd.exe address; docs/findings.md "Phase 9
 * m9.3: YR combat".
 */

#include "Anim.h"
#include "Ccini.h"
#include "Externs.h"
#include "Particle.h"
#include "Rules.h"
#include "Scenario.h"
#include "Vocclass.h"

#include <stdlib.h>
#include <string.h>

CaptureRulesStruct CaptureRules;

namespace {

void Read_List(CCINIClass &ini, char const *section, char const *entry, TypeList<int> &list,
               int const *defaults, int count)
{
    list.Clear();
    char buffer[256];
    // No strtok: the manager's constructor reads these lazily, perhaps
    // inside a caller's strtok loop (Combat.cpp's RA2_COMBAT_PLACE).
    if (ini.Get_String(section, entry, "", buffer, sizeof(buffer)) != 0) {
        for (char *s = buffer; *s != 0;) {
            list.Add(atoi(s));
            char *comma = strchr(s, ',');
            if (comma == 0)
                break;
            s = comma + 1;
        }
    }
    if (list.Count() == 0)
        for (int i = 0; i < count; i++)
            list.Add(defaults[i]);
}

int Read_Sound(CCINIClass &ini, char const *section, char const *entry)
{
    char buffer[0x40];
    if (ini.Get_String(section, entry, "", buffer, sizeof(buffer)) == 0)
        return -1;
    char *s = buffer;
    while (*s == ' ' || *s == '\t')
        s++;
    return *s != 0 ? VocClass::Find_Index(s) : -1;
}

AnimTypeClass *Read_Anim(CCINIClass &ini, char const *section, char const *entry)
{
    char buffer[0x20];
    if (ini.Get_String(section, entry, "", buffer, sizeof(buffer)) == 0)
        return 0;
    return AnimTypeClass::Find(buffer);
}

CoordStruct const NoCoord = {0, 0, 0};

int CaptureRulesIniGen = -1;
CCINIClass *CaptureRulesIni = 0;

}  // namespace

// gamemd.exe RulesClass::General / AudioVisual / CombatDamage, the mind
// control keys (lazy, as Read_Combat_Rules): [General] AICapture*=
// (+0xE4C..+0xEC0), [AudioVisual] MasterMindOverloadDeathSound= (+0x258),
// MindClearedSound= (+0x264) and EnterGrinderSound= (+0x268),
// [CombatDamage] OverloadCount= / OverloadDamage= / OverloadFrames=
// (+0xEEC/+0xF08/+0xF24), ControlledAnimationType= (+0x320),
// PermaControlledAnimationType= (+0x324), MindControlAttackLineFrames=
// (+0x310).
void Read_Capture_Rules(void)
{
    if (RuleINI == 0 || (CaptureRulesIni == RuleINI && CaptureRulesIniGen == RulesGeneration))
        return;
    CaptureRulesIni = RuleINI;
    CaptureRulesIniGen = RulesGeneration;
    CCINIClass &ini = *RuleINI;
    CaptureRulesStruct &r = CaptureRules;
    static int const count[4] = {3, 6, 10, 50};
    static int const damage[4] = {0, 50, 100, 500};
    static int const frames[4] = {30, 60, 60, 60};
    static int const normal[4] = {75, 5, 5, 15};
    static int const wounded[4] = {15, 40, 40, 5};
    static int const power[4] = {15, 5, 75, 5};
    static int const money[4] = {15, 75, 5, 5};
    Read_List(ini, "CombatDamage", "OverloadCount", r.OverloadCount, count, 4);
    Read_List(ini, "CombatDamage", "OverloadDamage", r.OverloadDamage, damage, 4);
    Read_List(ini, "CombatDamage", "OverloadFrames", r.OverloadFrames, frames, 4);
    Read_List(ini, "General", "AICaptureNormal", r.AICaptureNormal, normal, 4);
    Read_List(ini, "General", "AICaptureWounded", r.AICaptureWounded, wounded, 4);
    Read_List(ini, "General", "AICaptureLowPower", r.AICaptureLowPower, power, 4);
    Read_List(ini, "General", "AICaptureLowMoney", r.AICaptureLowMoney, money, 4);
    r.AICaptureLowMoneyMark = ini.Get_Int("General", "AICaptureLowMoneyMark", 2000);
    r.AICaptureWoundedMark = ini.Get_Double("General", "AICaptureWoundedMark", 0.25);
    r.MindControlAttackLineFrames = ini.Get_Int("CombatDamage", "MindControlAttackLineFrames", 20);
    r.ControlledAnimationType = Read_Anim(ini, "CombatDamage", "ControlledAnimationType");
    r.PermaControlledAnimationType = Read_Anim(ini, "CombatDamage", "PermaControlledAnimationType");
    r.MasterMindOverloadDeathSound = Read_Sound(ini, "AudioVisual", "MasterMindOverloadDeathSound");
    r.MindClearedSound = Read_Sound(ini, "AudioVisual", "MindClearedSound");
    r.EnterGrinderSound = Read_Sound(ini, "AudioVisual", "EnterGrinderSound");
    r.DefaultSparkSystem = Rule.DefaultSystems[3];  // DefaultSparkSystem= (Rules.cpp)
    RA2Log("Capture rules: overload %d buckets (count %d.., damage %d.., frames %d..), ring %s, "
           "AICaptureNormal %d,%d,%d,%d", r.OverloadCount.Count(), r.OverloadCount[0],
           r.OverloadDamage[0], r.OverloadFrames[0],
           r.ControlledAnimationType != 0 ? r.ControlledAnimationType->ID : "-",
           r.AICaptureNormal[0], r.AICaptureNormal.Count() > 1 ? r.AICaptureNormal[1] : 0,
           r.AICaptureNormal.Count() > 2 ? r.AICaptureNormal[2] : 0,
           r.AICaptureNormal.Count() > 3 ? r.AICaptureNormal[3] : 0);
}

// gamemd.exe 0x004717D0 (owner, max nodes, infinite): AbstractClass
// without an ID, the node vector empty, +0x4C 30, into the vector
// 0x0089E0F0.
CaptureManagerClass::CaptureManagerClass(TechnoClass *owner, int max_nodes, bool infinite) :
    AbstractClass(NoInitClass()),
    MaxControlNodes(max_nodes),
    InfiniteMindControl(infinite),
    OverloadDeathSoundPlayed(false),
    OverloadPipState(0),
    Owner(owner),
    OverloadDamageDelay(30)
{
    Read_Capture_Rules();
    Array.Add(this);
}

CaptureManagerClass::CaptureManagerClass(NoInitClass const &x) :
    AbstractClass(x),
    MaxControlNodes(1),
    InfiniteMindControl(false),
    OverloadDeathSoundPlayed(false),
    OverloadPipState(0),
    Owner(0),
    OverloadDamageDelay(30)
{
}

PERSIST_FACTORY(CaptureManagerClass, RTTI_CAPTUREMANAGER);

// The fields of the 0x50 bytes (gamemd.exe Load 0x00472720 / Save
// 0x004728E0); the nodes follow in Persist_Extra.
void CaptureManagerClass::Persist(PersistImage &image)
{
    AbstractClass::Persist(image);
    image.I32(0x3C, MaxControlNodes);
    image.Bool(0x40, InfiniteMindControl);
    image.Bool(0x41, OverloadDeathSoundPlayed);
    image.I32(0x44, OverloadPipState);
    image.Ptr(0x48, Owner);
    image.I32(0x4C, OverloadDamageDelay);
}

bool CaptureManagerClass::Persist_Extra(PersistStream &stream)
{
    int count = ControlNodes.Count();
    if (!stream.I32(count))
        return false;
    if (stream.Loading && (count < 0 || count > 0x400)) {
        stream.Failed = true;
        return false;
    }
    // gamemd.exe 0x004728E0: per node its +0x04 (the victim's original
    // house) and +0x00 (the victim); the load (0x00472720) makes each node
    // anew with the link timer started at the current frame, nothing
    // left (m9.4).
    for (int i = 0; i < count; i++) {
        ControlNode *node = stream.Loading ? new ControlNode() : ControlNodes[i];
        stream.Ptr(node->OriginalOwner);
        stream.Ptr(node->Unit);
        if (stream.Loading) {
            node->LinkDrawStart = Frame;
            node->LinkDrawTimer = 0;
            node->LinkDrawLength = 0;
            ControlNodes.Add(node);
        }
    }
    return !stream.Failed;
}

void CaptureManagerClass::Persist_Loaded(void)
{
    Persist_Log("CaptureManager: owner %s %ld, %d victims", Owner != 0 ? Owner->Name() : "-",
                Owner != 0 ? Owner->UniqueID : 0L, ControlNodes.Count());
}

// gamemd.exe 0x00471A10 (the destructor): the nodes go (their victims
// stay where they are: the owner's death freed them first), out of the
// vector.
CaptureManagerClass::~CaptureManagerClass(void)
{
    for (int i = 0; i < ControlNodes.Count(); i++)
        delete ControlNodes[i];
    ControlNodes.Clear();
    Array.Remove(this);
}

// gamemd.exe 0x00471C90: `target` is another house's, not
// ImmuneToPsionics= (TechnoType +0xD35), not mind controlled already
// (0x007105E0: +0x2C0 or +0x2C4; nor by a house, +0x2CC: the Psychic
// Dominator, not ported), not iron-curtained (vtable +0x160), not being
// built or sold (missions 0x12/0x13); and the manager has room: infinite
// (+0x40), fewer nodes than MaxControlNodes, or one node (Yuri lets his
// thrall go for the next one). A unit in a tank bunker (+0x2E4) is not
// ported.
bool CaptureManagerClass::Can_Capture(TechnoClass const *target) const
{
    if (target == 0 || Owner == 0 || target->House == Owner->House)
        return false;
    TechnoTypeClass const *type = target->Techno_Type_Class();
    if (type != 0 && type->ImmuneToPsionics)
        return false;
    if (target->MindControlledBy != 0)
        return false;
    if (Techno_Is_Iron_Curtained(target))
        return false;
    if (!InfiniteMindControl && ControlNodes.Count() >= MaxControlNodes && MaxControlNodes != 1)
        return false;
    MissionType m = target->Get_Mission();
    return m != MISSION_CONSTRUCTION && m != MISSION_SELLING;
}

// gamemd.exe vtable +0x3D0 of the victim after a capture: a foot leaves
// its team, the techno drops its orders and guards (as game.exe's inline
// code in Capture 0x00467FF0).
static void Drop_Orders(TechnoClass *techno)
{
    RTTIType rtti = techno->What_Am_I();
    if (rtti == RTTI_UNIT || rtti == RTTI_INFANTRY || rtti == RTTI_AIRCRAFT) {
        FootClass *foot = static_cast<FootClass *>(techno);
        TeamClass *team = Team_Of(foot);
        if (team != 0)
            team->Liberate_Member(foot, false);
    }
    techno->Assign_Destination(0, true);
    techno->Assign_Target(0);
    techno->ArchiveTarget = 0;
    techno->Queue_Mission(MISSION_GUARD, true);
}

// gamemd.exe 0x00471D40
bool CaptureManagerClass::Capture(AbstractClass *target)
{
    if (target == 0 || !Is_Techno_RTTI(target->What_Am_I()))
        return false;
    TechnoClass *techno = static_cast<TechnoClass *>(target);
    if (!Can_Capture(techno))
        return false;
    // One node only: the old victims go first (last first).
    if (MaxControlNodes == 1)
        for (int i = ControlNodes.Count() - 1; i >= 0; i--)
            Free_Unit(ControlNodes[i]->Unit);
    HouseClass *original = techno->House;
    if (!techno->Set_Owner(Owner->House, true))  // vtable +0x3D4
        return false;
    ControlNode *node = new ControlNode();
    node->Unit = techno;
    node->OriginalOwner = original;
    ControlNodes.Add(node);
    techno->MindControlledBy = Owner;  // +0x2C0
    // The link's timer (MindControlAttackLineFrames=, Rules +0x310).
    node->LinkDrawStart = Frame;
    node->LinkDrawTimer = CaptureRules.MindControlAttackLineFrames;
    node->LinkDrawLength = CaptureRules.MindControlAttackLineFrames;
    // A deploying unit with a deploy-to-fire type (+0xE13) in Unload, or
    // a techno being built or sold, keeps its mission.
    MissionType m = techno->Get_Mission();
    if (m != MISSION_CONSTRUCTION && m != MISSION_SELLING && m != MISSION_UNLOAD)
        Drop_Orders(techno);
    Decide_Unit_Fate(techno);
    // The ring over the victim (ControlledAnimationType=, Rules +0x320):
    // at the centre raised by the building's Height= levels (ZAdjust
    // -0x400) or the type's MindControlRingOffset= (+0x60C, 0x8C).
    if (CaptureRules.ControlledAnimationType != 0) {
        CoordStruct c = techno->Center_Coord();
        bool building = techno->What_Am_I() == RTTI_BUILDING;
        TechnoTypeClass const *type = techno->Techno_Type_Class();
        if (building)
            c.Z += static_cast<BuildingTypeClass const *>(type)->Height * CELL_HEIGHT;
        else if (type != 0)
            c.Z += type->MindControlRingOffset;
        AnimClass *anim = new AnimClass(CaptureRules.ControlledAnimationType, c, 0, 1, 0x600, 0);
        techno->MindControlRingAnim = anim;
        anim->Set_Owner_Object(techno);
        if (building)
            anim->ZAdjust = -0x400;
    }
    RA2Log("Mind control: %s %ld takes %s %ld from %s (%d of %d%s) frame %d", Owner->Name(),
           Owner->UniqueID, techno->Name(), techno->UniqueID,
           original != 0 && original->Type != 0 ? original->Type->ID : "-", ControlNodes.Count(),
           MaxControlNodes, InfiniteMindControl ? ", infinite" : "", Frame);
    return true;
}

// gamemd.exe 0x00471FF0: `unit`'s node goes; its ring ends, it plays its
// type's MindClearedSound= (+0x5B0) or the rules' (+0x264), goes back to
// its original house (vtable +0x3D4 with announce), its fate is decided
// again (an AI house's unit hunts) and +0x2C0 clears.
bool CaptureManagerClass::Free_Unit(TechnoClass *unit)
{
    if (unit == 0)
        return false;
    for (int i = ControlNodes.Count() - 1; i >= 0; i--) {
        if (i >= ControlNodes.Count())
            continue;
        ControlNode *node = ControlNodes[i];
        if (node->Unit != unit)
            continue;
        if (unit->MindControlRingAnim != 0) {
            AnimClass *anim = unit->MindControlRingAnim;
            unit->MindControlRingAnim = 0;
            anim->UnInit();
        }
        TechnoTypeClass const *type = unit->Techno_Type_Class();
        int sound = type != 0 && type->MindClearedSound != -1 ? type->MindClearedSound
                                                              : CaptureRules.MindClearedSound;
        if (sound != -1)
            VocClass::Play_At(sound, unit->Coord);
        HouseClass *house = node->OriginalOwner;
        unit->Set_Owner(house, true);
        Decide_Unit_Fate(unit);
        unit->MindControlledBy = 0;
        ControlNodes.Delete(i);
        delete node;
        RA2Log("Mind control: %s %ld released to %s frame %d", unit->Name(), unit->UniqueID,
               house != 0 && house->Type != 0 ? house->Type->ID : "-", Frame);
    }
    return true;
}

// gamemd.exe 0x00472140: every victim, last first.
void CaptureManagerClass::Free_All(void)
{
    for (int i = ControlNodes.Count() - 1; i >= 0; i--)
        if (i < ControlNodes.Count())
            Free_Unit(ControlNodes[i]->Unit);
}

// gamemd.exe 0x00471F90 (TechnoClass::Detach 0x007077C0): a victim that
// is gone is forgotten (no change of owner).
bool CaptureManagerClass::Detach_Unit(AbstractClass const *object)
{
    for (int i = ControlNodes.Count() - 1; i >= 0; i--) {
        if (ControlNodes[i]->Unit == object) {
            delete ControlNodes[i];
            ControlNodes.Delete(i);
        }
    }
    return true;
}

// gamemd.exe 0x004722F0
HouseClass *CaptureManagerClass::Original_Owner(TechnoClass const *unit) const
{
    for (int i = 0; i < ControlNodes.Count(); i++)
        if (ControlNodes[i]->Unit == unit)
            return ControlNodes[i]->OriginalOwner;
    return 0;
}

// gamemd.exe 0x00471A50 (TechnoClass::AI 0x006FA2C8, each frame): an
// infinite controller (the Mastermind) counts down its pip blink (+0x44)
// and its delay (+0x4C); when the delay ran out, the bucket of its node
// count (the first OverloadCount= it does not exceed, the last one past
// them) sets the next delay (OverloadFrames=) and the damage
// (OverloadDamage=). Damage below 1 re-arms the overload sound; else the
// pips blink for 10 frames, the controller takes the damage from
// C4Warhead= (no attacker), plays MasterMindOverloadDeathSound= once and
// throws five DefaultSparkSystem= systems around itself (sync random
// -200..200 in x and y, 100 up). The screen shake of a hit on a visible
// controller (+0x330, 0.015/0.03) is not ported.
void CaptureManagerClass::Handle_Overload(void)
{
    if (!InfiniteMindControl || Owner == 0)
        return;
    if (OverloadPipState > 0)
        OverloadPipState--;
    if (OverloadDamageDelay > 0) {
        OverloadDamageDelay--;
        return;
    }
    CaptureRulesStruct const &r = CaptureRules;
    int count = ControlNodes.Count();
    int bucket = 0;
    int buckets = r.OverloadCount.Count();
    while (bucket < buckets - 1 && r.OverloadCount[bucket] < count)
        bucket++;
    OverloadDamageDelay = bucket < r.OverloadFrames.Count() ? r.OverloadFrames[bucket] : 60;
    int damage = bucket < r.OverloadDamage.Count() ? r.OverloadDamage[bucket] : 0;
    if (damage < 1) {
        OverloadDeathSoundPlayed = false;
        return;
    }
    OverloadPipState = 10;
    TechnoClass *owner = Owner;
    CoordStruct at = owner->Coord;
    RA2Log("Mind control: %s %ld overloaded (%d victims): %d damage frame %d", owner->Name(),
           owner->UniqueID, count, damage, Frame);
    owner->Take_Damage(damage, 0, Rule.C4Warhead, 0, false, false);
    if (!OverloadDeathSoundPlayed) {
        if (r.MasterMindOverloadDeathSound != -1)
            VocClass::Play_At(r.MasterMindOverloadDeathSound, at);
        OverloadDeathSoundPlayed = true;
    }
    for (int i = 0; i < 5; i++) {
        CoordStruct c = at;
        c.X += Scen.Random.Random_Ranged(-200, 200);
        c.Y += Scen.Random.Random_Ranged(-200, 200);
        c.Z += 100;
        if (r.DefaultSparkSystem != 0)
            new ParticleSystemClass(r.DefaultSparkSystem, c, 0, 0, NoCoord);
    }
}

// gamemd.exe 0x004723B0 (after Capture and Free_Unit): the unit leaves
// its team; for a computer house (not IsHuman, +0x1EC) its fate is
// rolled (Scen.Random 1..100) on the list of the capturer's house's
// state: AICaptureLowMoney= below AICaptureLowMoneyMark= money,
// AICaptureLowPower= below full power, AICaptureWounded= below
// AICaptureWoundedMark= health, else AICaptureNormal=. The entries are
// the odds of "add to team" (1), "put in grinder" (2), "put in bio
// reactor" (3), "go to hunt" (4). The capturer's team type's
// MindControlDecision= (+0xC0) overrides the roll (not read by the port).
// Add to team joins the capturer's team when the unit's house is the
// capturer's; the grinder sends it to the house's nearest grinder
// (FootClass vtable +0x33C, 0x004DFA70); the bio reactor (vtable +0x340)
// is not ported; what fails, "don't care" and 4 hunt (Queue_Mission
// 0xF); 5 does nothing.
void CaptureManagerClass::Decide_Unit_Fate(TechnoClass *unit)
{
    if (unit == 0 || Owner == 0)
        return;
    RTTIType rtti = unit->What_Am_I();
    bool foot = rtti == RTTI_UNIT || rtti == RTTI_INFANTRY || rtti == RTTI_AIRCRAFT;
    if (foot) {
        TeamClass *team = Team_Of(static_cast<FootClass *>(unit));
        if (team != 0)
            team->Liberate_Member(static_cast<FootClass *>(unit), false);
    }
    bool different = unit->House != Owner->House;
    if (unit->House == 0 || unit->House->IsHuman)
        return;
    HouseClass *house = Owner->House;
    CaptureRulesStruct const &r = CaptureRules;
    TypeList<int> const *list;
    static char const *const states[4] = {"Low on Money", "Low on Power", "Wounded", "Normal"};
    static char const *const fates[7] = {"<Don't care>", "Add To Team", "Put in Grinder",
                                         "Put in Bio Reactor", "Go to Hunt", "Do Nothing", "?"};
    int state;
    if (house == 0 || house->Available_Money() < r.AICaptureLowMoneyMark) {
        state = 0;
        list = &r.AICaptureLowMoney;
    } else if (house->Power_Fraction() < 1.0) {
        state = 1;
        list = &r.AICaptureLowPower;
    } else if ((float)unit->Health_Ratio() < (float)r.AICaptureWoundedMark) {
        state = 2;
        list = &r.AICaptureWounded;
    } else {
        state = 3;
        list = &r.AICaptureNormal;
    }
    int roll = Scen.Random.Random_Ranged(1, 100);
    int fate = 0;
    int sum = 0;
    for (int i = 0; sum < roll; i++) {
        if (fate == 6 || i == list->Count())
            return;
        fate++;
        sum += (*list)[i];
    }
    RA2Log("AICapture: I think %s, so I rolled a %d which gives %s for %s %ld", states[state], roll,
           fates[fate], unit->Name(), unit->UniqueID);
    // Port only (tests): RA2_AICAPTURE_FATE=n replaces the rolled fate
    // (after the draw, so the random stream stays the same).
    char const *forced = RA2GetEnv("RA2_AICAPTURE_FATE");
    if (forced != 0 && *forced != 0) {
        fate = atoi(forced);
        if (fate < 0 || fate > 5)
            fate = 4;
        RA2Log("AICapture: test fate %s", fates[fate]);
    }
    bool done = false;
    if (fate == 1) {
        RTTIType o = Owner->What_Am_I();
        if (!different && foot && (o == RTTI_UNIT || o == RTTI_INFANTRY || o == RTTI_AIRCRAFT)) {
            TeamClass *team = Team_Of(static_cast<FootClass *>(Owner));
            if (team != 0)
                done = team->Add_Member(static_cast<FootClass *>(unit));
        }
    } else if (fate == 2) {
        done = unit->Go_To_Grinder();
    } else if (fate == 3) {
        done = false;  // the bio reactor (vtable +0x340) is not ported
    } else if (fate == 5) {
        return;
    }
    if (done)
        return;
    RA2Log("AICapture: Naw, let's put him in Hunt mode");
    unit->Queue_Mission(MISSION_HUNT, false);
}

#endif  // RA2_YURI
