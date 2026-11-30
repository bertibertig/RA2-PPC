// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// Phase 5 m5.8: the economy's shared parts (UnitHarvest.cpp,
// BuildingDock.cpp): the harvest rules, the dock search flag, the radio
// helpers and the free-cell search the harvester and the factories use.
// docs/findings.md "Economy: harvesting, factories, placement (m5.8)".

#ifndef RA2_ECONOMY_H
#define RA2_ECONOMY_H

#include "Cell.h"

class RadioClass;
class BuildingClass;
class FootClass;
class TechnoClass;

// The Rules values (RulesClass::General 0x00647F40 and the [AI] part).
struct EconomyRulesStruct {
    int TiberiumNearScan;           // +0x13E0 [AI] TiberiumNearScan (leptons: cells x 256)
    int TiberiumFarScan;            // +0x13E4 [AI] TiberiumFarScan (leptons)
    int HarvesterTooFarDistance;    // +0xB88 [General] (cells)
    int ChronoHarvTooFarDistance;   // +0xB8C [General] (cells)
    int HarvesterLoadRate;          // +0x1180 (frames per stage; 2, not in rules.ini)
    double HarvesterDumpRate;       // +0x1188 (minutes per bale; .016, not in rules.ini)
    float PurifierBonus;            // +0xC40 [General] PurifierBonus
    int AlliedSurvivorDivisor;      // +0x1160 [General]
    int SovietSurvivorDivisor;      // +0x1164 [General]
    double SpeakDelay;              // +0x1310 [General] (minutes)
};
extern EconomyRulesStruct EconomyRules;
// Once per rules file.
void Read_Economy_Rules(void);

// 0x00A40774 is the port's ScenarioLoading (Scenario.h): besides the
// scenario load, Mission_Harvest's queueing-cell search raises it (a
// busy refinery answers CAN_LOAD) and the factories' exits and the sale's
// survivors raise it around Unlimbo (no Can_Enter_Cell test there).

// game.exe 0x00636ED0 (RadioClass, inferred name Has_Free_Slot): `who` is
// in contact already or a slot is free.
bool Radio_Has_Free_Slot(RadioClass const *radio, RadioClass const *who);
// game.exe 0x00636E30 (ContainsLink): `who` is one of the contacts.
bool Radio_Contains(RadioClass const *radio, RadioClass const *who);

// The centre of a building's foundation (the exe's BuildingClass
// Center_Coord; the port's Coord is the top left cell's centre).
CoordStruct Building_Center(BuildingClass const *building);

// game.exe 0x005502E0 (MapClass::NearByLocation; port: simplified): the
// nearest cell to `cell` (rings up to 32 cells) that `object` can enter,
// in its movement zone and not occupied by a building; No_Cell() for
// none. The exe's spread, size and threat options are not ported.
CellStruct Near_By_Location(CellStruct const &cell, FootClass *object);

// The building's anim slots the dock uses (0x0044C920 start /
// 0x0044CFD0 stop; the building anims are not drawn by the port yet):
// logged only.
void Building_Dock_Anim(BuildingClass *building, int anim, bool start);

// game.exe 0x00715B40 (VoxClass::Speak): the EVA voice `name` (an
// [EVA] key of eva.ini). The speech itself is Phase 6: logged only.
void EVA_Speak(char const *name);

#endif
