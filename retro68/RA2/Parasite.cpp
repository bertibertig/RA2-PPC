// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// ParasiteClass of game.exe 1.006 (see Parasite.h): the save-game carrier
// of Phase 7.

#include "Parasite.h"

#include "Logic.h"
#include "Persist.h"
#include "PersistList.h"

TypeList<ParasiteClass *> ParasiteClass::Array;

namespace {

// The pointers of the parasites to an object that goes away: the owner
// takes its parasite with it (only when it leaves the game, `all`).
void Parasite_Detach(AbstractClass *target, bool all)
{
    for (int i = ParasiteClass::Array.Count() - 1; i >= 0; i--) {
        ParasiteClass *parasite = ParasiteClass::Array[i];
        if (parasite->GrappleAnim == target)
            parasite->GrappleAnim = 0;
        if (!all)
            continue;
        if (parasite->Victim == target)
            parasite->Victim = 0;
        if (parasite->Owner == target)
            delete parasite;
    }
}

}  // namespace

ParasiteClass::ParasiteClass(NoInitClass const &x) :
    AbstractClass(x),
    Owner(0),
    Victim(0),
    GrappleAnim(0),
    GrappleState(0),
    GrappleFrame(0),
    GrappleDelay(0),
    GrappleInvalid(false)
{
    SuppressionTimer.Set(0);
    DamageTimer.Set(0);
    Register_Detach_Hook(Parasite_Detach);
}

ParasiteClass::~ParasiteClass(void)
{
    Array.Remove(this);
}

// The image (0x58 bytes) after the AbstractClass part, as YRpp names the
// fields (facts only). Verified on the 4 parasites of ALL01T: owners
// announced InfantryClass objects (the four ADOG attack dogs), no
// victim, both timers at 0 time left, no anim, state 0.
void ParasiteClass::Persist(PersistImage &image)
{
    AbstractClass::Persist(image);
    image.Ptr(0x24, Owner);
    image.Ptr(0x28, Victim);
    Persist_Timer(image, 0x2C, SuppressionTimer);
    Persist_Timer(image, 0x38, DamageTimer);
    image.Ptr(0x44, GrappleAnim);
    image.I32(0x48, GrappleState);
    image.I32(0x4C, GrappleFrame);
    image.I32(0x50, GrappleDelay);
    image.Bool(0x54, GrappleInvalid);
}

void ParasiteClass::Clear_All(void)
{
    while (Array.Count() > 0)
        delete Array[Array.Count() - 1];
}

PERSIST_FACTORY(ParasiteClass, RTTI_PARASITE);
