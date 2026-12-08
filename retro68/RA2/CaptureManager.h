// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// CaptureManagerClass of game.exe 1.006 (CaptureManager.cpp; 0x30 bytes,
// an AbstractClass, vtable 0x0079D7B8, CLSID index 0x42). Phase 7: Yuri's
// mind control.
//
// A techno whose primary weapon's warhead has MindControl= (Yuri, the
// Psi-Corps trooper: [MindControl] -> [Controller]) owns a capture manager
// (TechnoClass +0x230, made by TechnoClass::Init 0x006C1C50). In Red
// Alert 2 a controller holds one victim at a time (the Yuri's Revenge
// node vector and MindControlNodes= came with the add-on):
//   - a MindControl= bullet does no damage: it springs the victim's tag
//     events "attacked by anybody" (6) and "attacked by house" (0x2C)
//     with the controller as the attacker, then Capture() (BulletClass::
//     Detonate 0x00462110);
//   - Capture() lets the old victim go, then the new one changes hands
//     (vtable +0x378 Set_Owner to the controller's house), leaves its
//     team, drops its orders and guards; its +0x234 names the
//     controller;
//   - the controller's removal (FootClass vtable +0xF0 UnInit 0x004CCE40)
//     and a chrono hit (0x006E27B0) release the victim to its original
//     house (Free_All);
//   - the victim's death clears the link (TechnoClass::Detach 0x006D2D10).
// GetFireError (0x006C9260) asks Can_Capture before a MindControl= weapon
// fires. The selected controller draws a link to its victim (0x00468150,
// from TacticalClass::Render; the port draws a plain line).
//
// The exe keeps every manager in the vector 0x008505A0 (Put_All/Get_All
// write it in the helper block, re/formats/save.md); the port's
// CaptureManagerClass::Array is the same list.

#ifndef RA2_CAPTUREMANAGER_H
#define RA2_CAPTUREMANAGER_H

#include "Abstract.h"
#include "Typelist.h"

class HouseClass;
class TechnoClass;

#if RA2_YURI
/*
 * Phase 9 m9.3: gamemd.exe's CaptureManagerClass (0x50 bytes; functions
 * 0x004717D0..0x004726C0). A controller holds a list of control nodes
 * (victim, its original house, the link's draw timer): MaxControlNodes
 * = the mind control weapon's Damage= (Yuri 1, the Mastermind 3, Yuri
 * Prime 1), InfiniteMindControl= lets it take more and overload
 * (HandleOverload: [CombatDamage] OverloadCount/OverloadDamage/
 * OverloadFrames, C4Warhead damage to the controller).
 * Each victim carries ControlledAnimationType= over it and, for a
 * computer house, its fate is rolled (Decide_Unit_Fate: join the
 * capturer's team, the grinder, the bio reactor or hunt; AICapture*=).
 */
struct ControlNode {
    TechnoClass *Unit;            // +0x00
    HouseClass *OriginalOwner;    // +0x04
    int LinkDrawStart;            // +0x08 CDTimerClass start (Frame)
    int LinkDrawTimer;            // +0x0C
    int LinkDrawLength;           // +0x10 MindControlAttackLineFrames=
};

class CaptureManagerClass : public AbstractClass
{
public:
    // gamemd.exe 0x004717D0 (owner, max nodes, infinite): +0x4C 30.
    CaptureManagerClass(TechnoClass *owner, int max_nodes, bool infinite);
    explicit CaptureManagerClass(NoInitClass const &x);
    virtual RTTIType What_Am_I(void) const { return RTTI_CAPTUREMANAGER; }
    virtual int Size_Of(void) const { return 0x50; }
    virtual void Persist(PersistImage &image);
    virtual bool Persist_Extra(PersistStream &stream);
    virtual void Persist_Loaded(void);
    virtual ~CaptureManagerClass(void);

    // gamemd.exe 0x00471C90 (CanCapture)
    bool Can_Capture(TechnoClass const *target) const;
    // gamemd.exe 0x00471D40 (Capture)
    bool Capture(AbstractClass *target);
    // gamemd.exe 0x00472140 (FreeAll)
    void Free_All(void);
    // gamemd.exe 0x00471FF0 (FreeUnit): `unit` back to its house.
    bool Free_Unit(TechnoClass *unit);
    // gamemd.exe 0x00471F90 (inferred name Detach_Unit): forgotten.
    bool Detach_Unit(AbstractClass const *object);
    // gamemd.exe 0x004722C0 (IsControllingSomething)
    bool Has_Victim(void) const { return ControlNodes.Count() > 0; }
    // gamemd.exe 0x004722A0 (CannotControlAnyMore)
    bool Cannot_Control_Any_More(void) const
    {
        return !InfiniteMindControl && ControlNodes.Count() >= MaxControlNodes;
    }
    // gamemd.exe 0x00471A50 (HandleOverload; TechnoClass::AI 0x006FA2C8)
    void Handle_Overload(void);
    // gamemd.exe 0x004723B0 (DecideUnitFate)
    void Decide_Unit_Fate(TechnoClass *unit);
    // gamemd.exe 0x004722F0: the original house of `unit` (0: none).
    HouseClass *Original_Owner(TechnoClass const *unit) const;

    TypeList<ControlNode *> ControlNodes;  // +0x24
    int MaxControlNodes;          // +0x3C
    bool InfiniteMindControl;     // +0x40
    bool OverloadDeathSoundPlayed;// +0x41
    int OverloadPipState;         // +0x44 (10 after an overload hit, counts down)
    TechnoClass *Owner;           // +0x48 the controller
    int OverloadDamageDelay;      // +0x4C

    static TypeList<CaptureManagerClass *> Array;  // 0x0089E0F0
};

// The YR rules of mind control (Read_Capture_Rules, CaptureManager.cpp).
struct CaptureRulesStruct {
    TypeList<int> OverloadCount;    // Rules +0xEEC
    TypeList<int> OverloadDamage;   // +0xF08
    TypeList<int> OverloadFrames;   // +0xF24
    TypeList<int> AICaptureNormal;  // +0xE4C
    TypeList<int> AICaptureWounded; // +0xE68
    TypeList<int> AICaptureLowPower;// +0xE84
    TypeList<int> AICaptureLowMoney;// +0xEA0
    int AICaptureLowMoneyMark;      // +0xEBC
    double AICaptureWoundedMark;    // +0xEC0 (a float in the exe)
    int MindControlAttackLineFrames;// +0x310
    class AnimTypeClass *ControlledAnimationType;   // +0x320
    class AnimTypeClass *PermaControlledAnimationType; // +0x324
    int MasterMindOverloadDeathSound;  // +0x258
    int MindClearedSound;           // +0x264
    int EnterGrinderSound;          // +0x268
    class ParticleSystemTypeClass *DefaultSparkSystem; // +0x1020
};
extern CaptureRulesStruct CaptureRules;
void Read_Capture_Rules(void);
#else
class CaptureManagerClass : public AbstractClass
{
public:
    // game.exe 0x00467DB0 (owner): AbstractClass 0x0040FF10 (no unique
    // ID), into the vector 0x008505A0.
    explicit CaptureManagerClass(TechnoClass *owner);
    // ---- Phase 7: save games (Persist.h) ----
    // The factory's constructor (0x00467E40 also adds itself to the
    // vector; the port's loader does that, Saveload.cpp).
    explicit CaptureManagerClass(NoInitClass const &x);
    virtual RTTIType What_Am_I(void) const { return RTTI_CAPTUREMANAGER; }  // vtable 0x0079D7B8 vfb: 0x42
    virtual int Size_Of(void) const { return 0x30; }                        // vfc
    // Load 0x00468280 / Save 0x00468300: no extras; Load swizzles +0x24,
    // +0x28 and +0x2C.
    virtual void Persist(PersistImage &image);
    // The exe's Load has no side effects beyond the swizzles; the port
    // logs the restored link (and drops a link whose ends did not load).
    virtual void Persist_Loaded(void);
    // ---- end Phase 7 ----
    // game.exe 0x00468380 (the scalar deleting destructor): out of the
    // vector; the victim stays where it is (the controller's UnInit frees
    // it first).
    virtual ~CaptureManagerClass(void);

    // game.exe 0x00467F80 (inferred name Can_Capture): `target` is not
    // the controller's house's, not ImmuneToPsionics= (TechnoType +0xAFD),
    // not mind controlled already (+0x234) and not iron-curtained (vtable
    // +0x32C).
    bool Can_Capture(TechnoClass const *target) const;
    // game.exe 0x00467FF0 (inferred name Capture): see above. True when
    // `target` changed hands.
    bool Capture(AbstractClass *target);
    // game.exe 0x004681E0 (inferred name Free_All): the victim goes back
    // to its original house (vtable +0x378 with announce).
    void Free_All(void);
    // game.exe 0x00468120 (inferred name Free_Unit; TechnoClass::Detach
    // with `all`): `object` is the victim: forgotten (no change of owner).
    bool Detach_Unit(AbstractClass const *object);
    // game.exe 0x00468150 (inferred name Draw_Links): the link from the
    // controller's fire coordinate to the victim (Objdraw.cpp draws it).
    bool Has_Victim(void) const { return Controlled != 0; }

    TechnoClass *Controlled;    // +0x24 the victim
    HouseClass *OriginalOwner;  // +0x28 the victim's house before the capture
    TechnoClass *Owner;         // +0x2C the controller

    // 0x008505A0: every capture manager.
    static TypeList<CaptureManagerClass *> Array;
};

#endif  // RA2_YURI

#endif
