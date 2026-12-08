// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// MPGameModeClass of game.exe 1.006 (Multiplayer.cpp, MPCoop.cpp,
// MPLayer.CPP; RTTI MultiplayerGameMode, base vtable 0x007A71B8): the
// multiplayer game modes of MPMODES.INI (Battle, ManBattle, Siege, Unholy,
// FreeForAll, Cooperative). So far what the skirmish setup and the map
// choice need: the names, the map filter, whether a mode allows random
// maps and the skirmish, and the map list. The game rules of the modes
// (the override INI, the start of a game, the victory checks) follow
// with the game.

#ifndef RA2_MULTIPLAYER_H
#define RA2_MULTIPLAYER_H

#include <windows.h>

#include "Cell.h"
#include "Typelist.h"

class CCINIClass;
class HouseClass;

struct MultiMission;

class MPGameModeClass
{
public:
    // game.exe 0x005B6CD0 (base constructor).
    MPGameModeClass(wchar_t const *uiname, wchar_t const *tooltip, char const *rulesfile, char const *filter,
                    bool randommaps, int id);
    virtual ~MPGameModeClass(void);

    // game.exe 0x005B7840 (inferred name): the rules override INI
    // (RulesFile), read on the first call and kept (+0x38); an empty INI
    // when the file is missing.
    CCINIClass *Rules_INI(void);

    // vtable +0x14 (0x005B73A0; FreeForAll 0x005A70C0): the check of the
    // set-up before a game starts. The house numbering of FreeForAll
    // (on the IPX address entries) is not ported.
    virtual bool Check_Setup(void) { return true; }
    // vtable +0x20 (0x005A23B0): mode set-up when chosen; nothing for
    // every mode of 1.006.
    virtual void Setup(void) {}
    // vtable +0x2C (0x005B73E0).
    virtual bool Random_Maps_Allowed(void) const { return RandomMapsAllowed; }
    // vtable +0x30 (0x005B73F0; Battle 0x005A2370 and FreeForAll
    // 0x005A71B0 return true).
    virtual bool Skirmish_Allowed(void) const { return false; }
    // vtable +0x34 (0x005B7400): the first map this mode allows, -1 none.
    virtual int First_Valid_Map(void) const;
    // vtable +0x3C (0x005B7550): the list box `list` with the maps of
    // `maps` (`count` items), `current` selected.
    virtual void Fill_Map_List(HWND list, MultiMission *const *maps, int count, MultiMission const *current) const;
    // vtable +0x80 (0x005A2460): the most players a mode allows, -1 no
    // limit (every mode of 1.006).
    virtual int Max_Players(void) const { return -1; }

    // game.exe 0x005B7470 (inferred name): the map is one this mode
    // offers (the map's GameMode list against the filter; a random map
    // when the mode allows them).
    bool Allows(MultiMission const *map) const;

    // m4.4: the start of a multiplayer game (every mode shares the
    // exe's functions; the port keeps them non-virtual).
    // vtable +0x6C (game.exe 0x005B7C00): every non-passive house gets a
    // start position from the start waypoints (0x0065FFF0) through
    // Pick_Start_Cell.
    void Assign_Start_Positions(void);
    // vtable +0xA8 (game.exe 0x005B7920): the first house takes a random
    // free waypoint, every later one the free waypoint with the greatest
    // sum of distances to the taken ones (the first of equal ones).
    CellStruct Pick_Start_Cell(int house, TypeList<CellStruct> const &cells, bool *taken);
    // game.exe 0x005B7CE0 (inferred name Create_Start_Units): the start
    // units of every non-passive house (the base unit, then UnitCount
    // times the average cost of the start unit types in units and
    // infantry).
    bool Create_Start_Units(void);
    // vtable +0xAC (game.exe 0x005B7F90): the base unit (an MCV) on the
    // start cell when bases are on.
    bool Create_Base_Unit(HouseClass *house);
    // vtable +0xB0 (game.exe 0x005B8060): units while the budget lasts
    // (two thirds vehicles, the rest infantry; 20 failures end it),
    // scattered around the start cell (Scatter_Unlimbo).
    bool Create_Units(HouseClass *house, int &budget);

    wchar_t UIName[0x40];       // +0x20 (the exe keeps a wide string object)
    wchar_t ToolTip[0x80];      // +0x24
    int ID;                     // +0x28
    char RulesFile[0x40];       // +0x2C
    char Filter[0x40];          // +0x30
    bool RandomMapsAllowed;     // +0x34
    CCINIClass *RulesINI;       // +0x38 (Rules_INI)
    bool WOLTournament;         // +0x3C (1)
#if RA2_YURI
    // gamemd.exe 0x005D5B60: the mode's rules INI is read in the
    // constructor; [MultiplayerDialogSettings] AlliesAllowed (+0x3C,
    // default yes) and MustAlly (+0x3F, default no; no when allies are
    // not allowed). The tournament flags move to +0x3D/+0x3E.
    bool AlliesAllowed;
    bool MustAlly;
    // vtable +0x28 (0x005D5DC0): the human's first team, 0 (A) when the
    // mode forces allies, else -2; the team combos offer "---" only when
    // this is negative.
    int Must_Ally_Team(void) const { return MustAlly ? 0 : -2; }
    // vtable +0x2C (0x005D5DD0): a computer player's default team, 3 (D)
    // when allies are allowed, else -2 ("---").
    int AI_Team(void) const { return AlliesAllowed ? 3 : -2; }
#endif

    // The list (0x00A71A10, data 0x00A71A14, count 0x00A71A20), sorted
    // by ID.
    static int Count(void);                    // 0x005B6F80
    static MPGameModeClass *Get_Index(int index);
    static MPGameModeClass *Get(int id);       // 0x005B6FE0
    static MPGameModeClass *First(void);       // 0x005B6EC0
};

// game.exe 0x005B8BD0 (inferred name Init_MP_Game_Modes): frees the
// modes and reads every section of MPMODES.INI (0x005B8490).
void Init_MP_Game_Modes(void);

// game.exe 0x005C34D0 (inferred name): the mode `id`, else the first.
MPGameModeClass *MP_Game_Mode_Or_First(int id);

// game.exe 0x005B71E0 (inferred name): the list box `list` with the
// modes (in a skirmish only those that allow it), `current` (an ID)
// selected; the item data is the mode.
void Fill_Game_Mode_List(HWND list, int current);

#endif
