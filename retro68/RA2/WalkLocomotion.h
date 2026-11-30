// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// WalkLocomotionClass of game.exe 1.006 (WalkLocomotion.cpp). m5.2: being
// reconstructed.

#ifndef RA2_WALKLOCOMOTION_H
#define RA2_WALKLOCOMOTION_H

#include "Locomotion.h"

class WalkLocomotionClass : public LocomotionClass
{
public:
    WalkLocomotionClass(void);
    virtual ~WalkLocomotionClass(void);
    virtual LocomotorKind Kind(void) const { return LOCO_WALK; }
};

#endif
