// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// HouseTypeClass of game.exe 1.006 (Hdata.cpp; RTTI HouseTypeClass, 0x1B0
// bytes): the countries of RULES.INI [Countries]. So far only what the
// skirmish setup's country lists need: the name, the UI name (a CSF
// string) and the Multiplay/MultiplayPassive flags. The rest of the
// class (colours, prefixes, suffixes, the side, the bonuses) follows with
// the game logic.

#ifndef RA2_HDATA_H
#define RA2_HDATA_H

class CCINIClass;

class HouseTypeClass
{
public:
    explicit HouseTypeClass(char const *name);

    // Part of game.exe 0x004F9550 (HouseTypeClass::Read_INI, vtable +0x64)
    // and of AbstractTypeClass::Read_INI before it: UIName, Multiplay,
    // MultiplayPassive.
    bool Read_INI(CCINIClass &ini);

    char Name[0x19];             // +0x24 (AbstractTypeClass ID)
    char UIName[0x20];           // +0x40 the CSF label
    wchar_t const *UINameText;   // +0x60 its string
    bool Multiplay;              // +0x1A5
    bool MultiplayPassive;       // +0x1A6

    // The list (0x00A35D0C items, 0x00A35D18 count).
    static int Count(void);
    static HouseTypeClass *Get(int index);
    // game.exe 0x004F94D0 (YRpp HouseTypeClass::FindIndexOfName): the
    // index of `name` (case-insensitive), -2 for "<random>", -1 when
    // there is none.
    static int Find_Index(char const *name);
    // Part of game.exe 0x0046AA00: Find_Index, and a new house type when
    // the name is unknown (HouseTypeClass::Find_Or_Make).
    static int Find_Or_Make_Index(char const *name);
};

// Part of game.exe 0x0064BAC0 (RulesClass type lists): the house types of
// [Countries], each made once (later calls keep the existing ones), in
// the section's order.
void Rules_Read_Countries(CCINIClass &ini);

// Part of game.exe 0x00683BF0's set-up (houses' vtable +0x64 with the
// rules): every house type reads its section.
void Read_House_Types(CCINIClass &ini);

#endif
