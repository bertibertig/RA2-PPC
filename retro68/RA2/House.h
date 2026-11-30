// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// HouseClass of game.exe 1.006 (House.CPP; 90000 bytes in the exe): one
// player of the scenario (a human, a computer or one of the map's own
// houses Neutral and Special), the house vector and the player's house.
// The port keeps what the start of a game needs: the type, the colour,
// money, the start position, human/player flags, the alliances and the
// tech level. The AI, factories, power and the rest follow with the game
// loop.

#ifndef RA2_HOUSE_H
#define RA2_HOUSE_H

#include "Coord.h"
#include "Typelist.h"

class HouseTypeClass;
class CCINIClass;
class TechnoClass;

class HouseClass
{
public:
    // game.exe 0x004E18C0: a house of `type`, appended to Houses (its
    // ArrayIndex), allied with itself; the side from the type; the first
    // AI timer from Random_Ranged(450, 1800) * Rules AttackDelay.
    explicit HouseClass(HouseTypeClass *type);
    ~HouseClass(void);

    // game.exe 0x004F52F0 (IsControlledByHuman, YRpp name).
    bool Is_Human(void) const { return IsHuman; }
    // game.exe 0x004F5400 / 0x004F5570 (inferred): the colour scheme's
    // RGB and its normalised colour (Fast_Sqrt) for the radar and the
    // laser fences; the port keeps the scheme index until the colour
    // schemes are ported.
    // game.exe 0x004E8300 (inferred name Assign_Color_And_Money): the
    // [Colors] entry of the player colour (also written into the type,
    // HouseType +0xC0), the money (StartCredits and Balance).
    void Assign_Color_And_Money(int color, int country, int credits);
    // game.exe 0x004E2E40 (inferred name Set_IQ): the AI's skill (0 easy
    // .. 2 hard for a computer house, 1 for a human); the Rules [Easy]/
    // [Normal]/[Difficult] multipliers that go with it are not ported.
    void Set_IQ(int iq) { IQ = iq; }
    // Alliances: +0x5674 (AllyMask) a bit per allied house ArrayIndex
    // (not the house itself); Is_Ally also counts the house itself.
    bool Is_Ally(HouseClass const *house) const;
    // game.exe 0x004EC4E0 (inferred name Can_Ally): no Civilian-side
    // house in a multiplayer game; while a scenario is read always;
    // otherwise not when the alliance would leave no enemy.
    bool Can_Ally(HouseClass const *house) const;
    // game.exe 0x004E5660 (Make_Ally, inferred name; the mask parts): the
    // bit into AllyMask, and into Allies while a scenario is read. The
    // messages, the AI's target updates and the sidebar redraw are not
    // ported.
    void Make_Ally(HouseClass *house);
    // game.exe 0x004E5440 (GiveMoney): money onto the balance.
    void Give_Money(int amount) { Balance += amount; }

    // game.exe 0x004F5B40 (FindIndexByName): the house whose IniName is
    // `name` (case-sensitive), -1 without one.
    static int Find_Index_By_Name(char const *name);

    int ArrayIndex;             // +0x30 the house vector index
    HouseTypeClass *Type;       // +0x34
    int IQ;                     // +0xC8
    int TechLevel;              // +0x11C
    unsigned Allies;            // +0x120 1 << ArrayIndex: itself and the allies made while a scenario is read
    bool IsDefeated;            // +0x13D
    int StartCredits;           // +0x124
    int Side;                   // +0x130 SideClass index (0 Allies, 1 Soviets; -1 for Neutral/Special)
    bool IsHuman;               // +0x134
    bool IsPlayerControl;       // +0x135 the local player
    int Balance;                // +0x24C the money
    CoordStruct StartCoord;     // +0x53BC the start position's centre (cell * 256 + 128); 0 for none
    int AITimerStart;           // +0x54E0 (the frame)
    int AITimerLength;          // +0x54E8
    unsigned AllyMask;          // +0x5674 1 << ArrayIndex of each ally
    char IniName[0x15];         // +0x15EE0 "<human player>", "Computer" or the type's ID
    wchar_t UIName[0x15];       // +0x15F16 the player's handle or "Computer"
    int ColorSchemeIndex;       // +0x15F40 the house colour (a ColorScheme index; Color_Scheme_Of)
    int Color;                  // the session colour (0..7) it came from (-1 for the map houses)
    bool IsObserver;            // port: the observer's house (0x00A72D28 in the exe)

    // ---- m5.6: the campaign houses and what the triggers read and change ----
    // game.exe 0x004EBBB0 (inferred name Read_INI, partial): the house's
    // section of the map ([<IniName>]: TechLevel, Credits, PlayerControl,
    // UIName, the AI ratios, IQ, Edge, Color, Allies); not ported: the
    // colour's light tint, the AI timer and the base nodes (0x0042C460).
    void Read_INI(CCINIClass &ini);
    // game.exe 0x004EBA20: the campaign's houses from [Houses] (a house per
    // value, the country from its section's Country=), each read, with
    // the campaign IQ.
    static void Read_Scenario_Houses(CCINIClass &ini);
    // game.exe 0x004EA970 (AddTracking) / 0x004EAA90 (RemoveTracking,
    // inferred address): the house's counts of its units (+0x228, naval
    // +0x22C), buildings (+0x230), infantry (+0x234) and aircraft
    // (+0x238); insignificant types do not count.
    void Add_Tracking(TechnoClass const *techno);
    void Remove_Tracking(TechnoClass const *techno);
    void Init_Trigger_Fields(void);

    bool ProductionStarted;     // +0x136 (action 3)
    bool AutocreateAllowed;     // +0x137 (action 13)
    bool AITriggersActive;      // +0x13A (action 0x4A)
    bool IsDiscovered;          // +0x13C (event 5)
    bool CiviliansEvacuated;    // +0x141 (event 0x12)
    bool IsMapRevealed;         // +0x188 the player's whole map is revealed (action 0x10)
    bool IsThieved;             // +0x18B (event 3)
    int IQLevel;                // +0x118 IQ= (at most [IQ] MaxIQLevels, else 1)
    int IQLevel2;               // +0x194 (IQ= again)
    int LastBuiltBuilding;      // +0x1B4 the type's index (-1; events 0x13..0x16)
    int LastBuiltInfantry;      // +0x1B8
    int LastBuiltUnit;          // +0x1BC
    int LastBuiltAircraft;      // +0x1C0
    int AllowWinBlockers;       // +0x1C4 tags with an allow-win action
    int Edge;                   // +0x128 Edge= (North 0 .. West 3; -1)
    int CurrentUnitCount;       // +0x228
    int CurrentNavalCount;      // +0x22C
    int CurrentBuildingCount;   // +0x230
    int CurrentInfantryCount;   // +0x234
    int CurrentAircraftCount;   // +0x238
    int DestroyedUnits;         // +0x5360 (event 0x10; the combat counts, m5.3)
    int DestroyedBuildings;     // +0x53B4 (event 0xF)
    int RatioAITriggerTeam;     // +0x554C
    int RatioTeamAircraft;      // +0x5550 (75)
    int RatioTeamInfantry;      // +0x5554 (75)
    int RatioTeamUnits;         // +0x5558 (75)
    int BaseDefenseTeams;       // +0x555C the base defense teams (TeamClass)
};

// 0x00A3229C (count 0x00A322A8): every house, in creation order.
extern TypeList<HouseClass *> Houses;
// 0x00A35DB4: the local player's house.
extern HouseClass *PlayerPtr;
// 0x00A72D28: the observer's house (0 in a skirmish).
extern HouseClass *ObserverPtr;

// game.exe 0x006715D0 (inferred name): the colour scheme of a session
// colour 0..8 (0x007F3224: 3, 11, 21, 29, 13, 25, 17, 15, 5; -2 gives
// the observer's 5).
int Color_Scheme_Of(int color);
// game.exe 0x00663D90 (inferred name): the colour scheme with a [Colors]
// name and number of shades (53 for the house colours). The scheme
// list (0x00AB6EFC, two schemes per [Colors] entry) is not ported: the
// port takes 2 * entry + 1 (the 53-shade scheme, inferred from the
// session table's odd indices).
int Color_Scheme_Index(char const *name, int shades);

// Every house deleted (Clear_Scenario).
void Free_Houses(void);

#endif
