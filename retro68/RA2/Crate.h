// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// The crates of game.exe 1.006 and the computer houses' start money and
// enemy timer (finishing pass of Phase 5, stream
// "skirmish-start"): the map's crate slots (MapClass +0x154, 256 entries
// of 16 bytes: the regeneration timer and the cell; the exe's code for
// them sits in Map.cpp 0x0054E300..0x0054E6E0 and in a small helper class
// at 0x00493930..0x00493C80, YRpp "CrateClass"), the [Powerups] table
// (RulesClass::Read_Powerups 0x0064D490, the arrays 0x007D38DC weights,
// 0x007D3928 anims, 0x00851118 water flags, 0x00851080 values) and
// CellClass::Collect_Crate 0x00476CC0 (the goodies).
//
// The crate itself is an overlay of the cell (WoodCrateImg on land,
// WaterCrateImg on water; OverlayData 0xFF = a random goodie, 0..18 a
// fixed one) drawn by the tile pass like any overlay.

#ifndef RA2_CRATE_H
#define RA2_CRATE_H

#include "CoordTypes.h"

class CCINIClass;
class CellClass;
class TechnoClass;

// The goodies (the [Powerups] keys, names at 0x0079DE54, in this order).
enum CrateType {
    CRATE_MONEY, CRATE_UNIT, CRATE_HEAL_BASE, CRATE_CLOAK, CRATE_EXPLOSION, CRATE_NAPALM,
    CRATE_SQUAD, CRATE_DARKNESS, CRATE_REVEAL, CRATE_ARMOR, CRATE_SPEED, CRATE_FIREPOWER,
    CRATE_ICBM, CRATE_INVULNERABILITY, CRATE_VETERAN, CRATE_ION_STORM, CRATE_GAS,
    CRATE_TIBERIUM, CRATE_POD, CRATE_COUNT
};

// The [CrateRules] numbers 0x006469B0 reads besides the type references
// (RulesClass +0x10D8.., kept here; defaults from the Rules constructor
// 0x00640B80).
struct CrateRulesStruct
{
    int CrateMinimum;       // +0x10D8 (1)
    int CrateMaximum;       // +0x10DC (255)
    int CrateRadius;        // +0x1394 leptons (0x280)
    double CrateRegen;      // +0x12D8 minutes (10.0)
    int SoloCrateMoney;     // +0xE18 (2000)
    int SilverCrate;        // +0x10CC goodie (HealBase)
    int WoodCrate;          // +0x10D0 goodie (Money)
    int WaterCrate;         // +0x10D4 goodie (Money)
};
extern CrateRulesStruct CrateRules;

// One goodie of [Powerups] ("weight, anim, water, value").
struct PowerupStruct
{
    int Weight;             // 0x007D38DC[i] (compiled defaults)
    int Anim;               // 0x007D3928[i] AnimTypes index (-1 none)
    bool Water;             // 0x00851118[i] may lie on water
    double Value;           // 0x00851080[i] ("%" values * 0.01)
};
extern PowerupStruct Powerups[CRATE_COUNT];

// From RulesClass::Crate_Rules (0x006469B0) and the Process order's
// 0x0064D490 (Read_Powerups).
void Read_Crate_Rules(CCINIClass &ini);
void Read_Powerups(CCINIClass &ini);

// The scenario clear (MapClass's constructor and clear: every slot empty,
// the timers stopped).
void Crates_Clear(void);

// game.exe 0x0054E410 (MapClass, inferred name Place_Random_Crate): a crate
// in the first free slot at a random legal cell (up to 1000 tries, each
// through NearByLocation); false when no slot is free or nothing fits.
bool Map_Place_Random_Crate(void);
// game.exe 0x0054E580 (inferred name Place_Crate): a crate near `cell`
// holding `goodie` (0x14: random).
bool Map_Place_Crate(CellStruct const &cell, int goodie);
// game.exe 0x0054E6E0 (inferred name Remove_Crate): the crate at `cell`
// taken away (its slot freed in multiplayer).
bool Map_Remove_Crate(CellStruct const &cell);
// game.exe 0x0054E300 (MapClass vtable +0x6C, called by LogicClass::AI
// after the objects): in multiplayer with crates on, a crate whose timer
// ran out moves to a new random cell.
void Crates_AI(void);
// The start crates of Multiplayer_Start (0x0065E8C0): max(CrateMinimum,
// human players), at most CrateMaximum.
void Place_Start_Crates(void);

// game.exe 0x00476CC0 (CellClass::Collect_Crate): `techno` enters `cell`;
// with a crate there it is collected and its goodie given. False when the
// collector must not go on into the cell (a unit crate put the new unit
// there, a crate trigger removed it).
bool Cell_Collect_Crate(CellClass *cell, TechnoClass *techno);

// game.exe 0x0055A120 (inferred name Reveal_The_Map): the player's whole
// map revealed (HouseClass +0x188), every cell unshrouded and redrawn.
void Map_Reveal_All(void);

// ---- The computer houses' start (Multiplayer_Start 0x0065E8C0) ----
class HouseClass;
// [General] MultiplayerAICM= (RulesClass +0xFC0, per difficulty: hard,
// normal, easy; percent of the start money a computer house gets on top).
extern int MultiplayerAICM[3];
void Read_Start_Rules(CCINIClass &ini);
// 0x0065EA31: a computer house's enemy timer (+0x5530: now,
// AIHateDelays[difficulty]) and its bonus money (Available_Money *
// MultiplayerAICM[difficulty] / 100, truncated).
void Computer_House_Start(HouseClass *house);

#endif
