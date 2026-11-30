// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// DriveLocomotionClass of game.exe 1.006 (DriveLocomotion.cpp). m5.2: being
// reconstructed.

#ifndef RA2_DRIVELOCOMOTION_H
#define RA2_DRIVELOCOMOTION_H

#include "Locomotion.h"

class DriveLocomotionClass : public LocomotionClass
{
public:
    DriveLocomotionClass(void);
    virtual ~DriveLocomotionClass(void);
    virtual LocomotorKind Kind(void) const { return LOCO_DRIVE; }
};

#endif
