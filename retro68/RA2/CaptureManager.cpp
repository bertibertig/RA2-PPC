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
