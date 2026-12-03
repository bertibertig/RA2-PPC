// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// ParasiteClass of game.exe 1.006 (Parasite.cpp, file name inferred;
// vtable 0x007A7C98, 0x58 bytes, vector 0x00A76430): the grip of a
// Parasite= weapon: its owner, the victim, two timers and the grapple
// anim (in ALL01T.sav the four ADOG attack dogs own one each).
//
// Phase 7 (m7.2): parasites are not ported (FootClass +0x580 is not kept,
// TeleportLocomotion.cpp). This class only carries the parasites of a
// Windows save through a load and the next save, with the exe's fields
// (4 in ALL01T.sav). A parasite goes away with its owner (the exe's
// FootClass destructor deletes it); a victim or anim that goes is
// cleared (a Detach_All hook).

#ifndef RA2_PARASITE_H
#define RA2_PARASITE_H

#include "Abstract.h"
#include "Ftimer.h"
#include "Typelist.h"

class ParasiteClass : public AbstractClass
{
public:
    // The load constructor (0x00606540's NoInitClass part: both timers
    // started now): no unique ID, not in the vector.
    explicit ParasiteClass(NoInitClass const &);
    virtual ~ParasiteClass(void);

    virtual RTTIType What_Am_I(void) const { return RTTI_PARASITE; }
    virtual int Size_Of(void) const { return 0x58; }

    // Load 0x00606540 (AbstractClass's; +0x24, +0x28 and +0x44 swizzled,
    // a parasite with a grapple anim back into the waiting list
    // 0x00AC0BF8), Save 0x00606640 (AbstractClass's); no extras.
    virtual void Persist(PersistImage &image);

    // Port: every parasite deleted (the scenario clear and a load).
    static void Clear_All(void);

    AbstractClass *Owner;           // +0x24 the parasite (FootClass)
    AbstractClass *Victim;          // +0x28 the unit it holds (FootClass)
    CDTimerClass SuppressionTimer;  // +0x2C
    CDTimerClass DamageTimer;       // +0x38
    AbstractClass *GrappleAnim;     // +0x44 (AnimClass)
    int GrappleState;               // +0x48
    int GrappleFrame;               // +0x4C
    int GrappleDelay;               // +0x50
    bool GrappleInvalid;            // +0x54

    // 0x00A76430: every parasite.
    static TypeList<ParasiteClass *> Array;
};

#endif
