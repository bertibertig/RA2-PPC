// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// RadioClass of game.exe 1.006 (Radio.cpp; between MissionClass and
// TechnoClass): the radio contacts of an object (a helipad and its
// aircraft, a refinery and its harvester). Nothing at rest uses them yet;
// the contacts follow with the game loop.

#ifndef RA2_RADIO_H
#define RA2_RADIO_H

#include "Mission.h"

class RadioClass : public MissionClass
{
public:
    RadioClass(void) {}
};

#endif
