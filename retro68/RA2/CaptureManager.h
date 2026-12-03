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

#endif
