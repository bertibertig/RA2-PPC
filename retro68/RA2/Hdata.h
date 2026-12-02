// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// HouseTypeClass of game.exe 1.006 (Hdata.cpp; RTTI HouseTypeClass,
// vtable 0x007A3048, 0x1B0 bytes): the countries of RULES.INI
// [Countries]. AbstractTypeClass gives the ID (the section name, +0x24),
// Name and UIName (+0x3D) with its CSF string (+0x60).

#ifndef RA2_HDATA_H
#define RA2_HDATA_H

#include "Abstract.h"
#include "Typelist.h"

class CCINIClass;
class InfantryTypeClass;
class UnitTypeClass;
class AircraftTypeClass;

class HouseTypeClass : public AbstractTypeClass
{
public:
    // game.exe 0x004F90F0
    explicit HouseTypeClass(char const *name);
    virtual ~HouseTypeClass(void);
    virtual RTTIType What_Am_I(void) const { return RTTI_HOUSETYPE; }  // 0x004FA3E0
    virtual int Size_Of(void) const { return 0x1B0; }                  // 0x004FA3F0

    // ---- Phase 7: save games (Hdata.cpp; Load 0x004F9F60, Save 0x004FA150;
    // the extras: the three veteran type vectors, count + pointers each).
    // Re-created from the INI files and matched by ID (+0x24); the load
    // constructor only builds a scratch object for an unmatched record.
    explicit HouseTypeClass(NoInitClass const &x);
    virtual void Persist(PersistImage &image);
    virtual bool Persist_Extra(PersistStream &stream);
    // ---- end Phase 7 ----

    // game.exe 0x004F9550 (vtable +0x64), all of it.
    virtual bool Read_INI(CCINIClass &ini);

    enum { MULT_COUNT = 19 };

    int ArrayIndex;                // +0x94 (the heap index)
    char ParentCountry[0x19];      // +0x98 (default the ID)
    int Side;                      // +0xBC SideClass heap index, -1 (Read_Sides)
    int Color;                     // +0xC0 the [Colors] entry (see Hdata.cpp)
    double Firepower;              // +0xC8
    double Groundspeed;            // +0xD0
    double Airspeed;               // +0xD8
    double ArmorBias;              // +0xE0 Armor=
    double ROF;                    // +0xE8
    double CostBias;               // +0xF0 Cost=
    double BuildTime;              // +0xF8
    float Mult[MULT_COUNT];        // +0x100 ArmorInfantryMult .. IncomeMult
    char Suffix[4];                // +0x1A0
    char Prefix;                   // +0x1A4
    bool Multiplay;                // +0x1A5
    bool MultiplayPassive;         // +0x1A6
    bool WallOwner;                // +0x1A7
    bool SmartAI;                  // +0x1A8
    TypeList<InfantryTypeClass *> VeteranInfantry;  // (Find_Or_Make 0x0050AED0)
    TypeList<UnitTypeClass *> VeteranUnits;         // (0x0070B540)
    TypeList<AircraftTypeClass *> VeteranAircraft;  // (0x0041C250)

    // The heap (0x00A35D0C items, 0x00A35D18 count).
    static TypeList<HouseTypeClass *> Array;
    static int Count(void) { return Array.Count(); }
    static HouseTypeClass *Get(int index) { return index >= 0 && index < Array.Count() ? Array[index] : 0; }
    static HouseTypeClass *Find(char const *name);
    // game.exe 0x004F94D0 (YRpp HouseTypeClass::FindIndexOfName): the
    // index of `name` (case-insensitive), -2 for "<random>", -1 when
    // there is none.
    static int Find_Index(char const *name);
    // game.exe 0x004FA350
    static HouseTypeClass *Find_Or_Make(char const *name);
    // Part of game.exe 0x0046AA00: the index of Find_Or_Make.
    static int Find_Or_Make_Index(char const *name);
};

// Part of game.exe 0x006437F0 (RulesClass::Process): the house types of
// [Countries], each made once (later calls keep the existing ones), in
// the section's order.
void Rules_Read_Countries(CCINIClass &ini);

// Every house type reads its section (the houses' vtable +0x64; RulesClass
// does it in LoadTypesFromINI, 0x00652270).
void Read_House_Types(CCINIClass &ini);

#endif
