// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// The beam weapons' looks (m5.3 finishing): EBolt (IsElectricBolt=, the
// Tesla coil, trooper and tank) and LaserDrawClass (IsLaser=, the Prism
// tower and tank) of game.exe 1.006. Both are pictures only: the shot's
// damage is its (invisible) projectile's. A port file for the two exe
// classes; the lines are drawn into the tactical view after the object
// layers, a few hundred pixels per beam (cheap on the G3).
//
// Not exact (docs/todo.md, final phase): the exe's bolt jag points and
// colours, the laser's outer spread and fade steps; the sonic Wave
// (IsSonic=, the dolphin) is not ported.

#ifndef RA2_EBOLT_H
#define RA2_EBOLT_H

#include "Coord.h"

class HouseClass;
class TacticalClass;
class WeaponTypeClass;

// TechnoClass::Fire's beam part: an electric bolt or a laser from `from`
// to `to` for `weapon` (the laser in the house colour with IsHouseColor=).
void Beam_Fire(WeaponTypeClass const *weapon, HouseClass const *house, CoordStruct const &from,
               CoordStruct const &to);
// One logic frame: the beams age (EBolt lifetime, LaserDuration=).
void Beam_AI(void);
// The beams into the tactical view (after Draw_Object_Layers).
void Beam_Draw(TacticalClass &tactical);

#endif
