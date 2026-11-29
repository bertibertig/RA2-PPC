// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// MissionClass of game.exe 1.006 (Mission.cpp; between ObjectClass and
// RadioClass): the object's current and queued mission. The mission state
// machine (Commence, the Mission_* handlers) follows with the game loop.

#ifndef RA2_MISSION_H
#define RA2_MISSION_H

#include "Object.h"

class MissionClass : public ObjectClass
{
public:
    MissionClass(void);

    // vtable +0x1D8 (game.exe 0x00594710, Assign_Mission): the mission
    // queued; the port sets it at once (Commence is not ported).
    virtual void Assign_Mission(MissionType mission);

    MissionType Mission;        // +0x98 the current mission
    MissionType SuspendedMission;  // +0x9C
    MissionType MissionQueue;   // +0xA0
};

#endif
