// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// MissionClass of game.exe 1.006 (Mission.cpp; see Mission.h) and the
// mission names.

#include "Mission.h"

#include <string.h>

#include <windows.h>

namespace {

// 0x007CD774
char const *const MissionNames[MISSION_COUNT] = {
    "Sleep", "Attack", "Move", "QMove", "Retreat", "Guard", "Sticky", "Enter", "Capture", "Eaten",
    "Harvest", "Area Guard", "Return", "Stop", "Ambush", "Hunt", "Unload", "Sabotage", "Construction",
    "Selling", "Repair", "Rescue", "Missile", "Harmless", "Open", "Patrol", "Paradrop Approach",
    "Paradrop Overfly", "Wait", "Attack Move"};

}  // namespace

// game.exe 0x00594FE0
MissionType Mission_From_Name(char const *name)
{
    if (name == 0)
        return MISSION_NONE;
    for (int i = 0; i < MISSION_COUNT; i++)
        if (_stricmp(MissionNames[i], name) == 0)
            return (MissionType)i;
    return MISSION_NONE;
}

char const *Mission_Name(int mission)
{
    return mission >= 0 && mission < MISSION_COUNT ? MissionNames[mission] : "<none>";
}

// Part of the exe's MissionClass constructor (inside the techno
// constructors).
MissionClass::MissionClass(void) :
    Mission(MISSION_NONE),
    SuspendedMission(MISSION_NONE),
    MissionQueue(MISSION_NONE)
{
}

// game.exe 0x00594710
void MissionClass::Assign_Mission(MissionType mission)
{
    MissionQueue = mission;
    Mission = mission;
}
