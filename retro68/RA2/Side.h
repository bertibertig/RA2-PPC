// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// SideClass of game.exe 1.006 (Side.cpp; vtable +0x2C 0x0067B1E0, 0xB4
// bytes): the sides of RULES.INI [Sides] ("GDI=Americans,Alliance,..."),
// each with the house types that belong to it.

#ifndef RA2_SIDE_H
#define RA2_SIDE_H

#include "Abstract.h"
#include "Typelist.h"

class CCINIClass;

class SideClass : public AbstractTypeClass
{
public:
    // game.exe 0x0067AE10
    explicit SideClass(char const *name);
    virtual ~SideClass(void);
    virtual RTTIType What_Am_I(void) const { return RTTI_SIDE; }  // 0x0067B1E0
    virtual int Size_Of(void) const { return 0xB4; }              // 0x0067B1D0

    int ArrayIndex;
    TypeList<int> Houses;   // +0x98 the house type heap indices

    // The heap (0x008661B4, count 0x008661C0).
    static TypeList<SideClass *> Array;
    // game.exe 0x0067AF90: the index of `name`, -1.
    static int Find_Index(char const *name);
};

// game.exe 0x0064BC10 (RulesClass::Read_Sides): [Sides] in order; a side
// is made once, its house list read (HouseTypeClass::Find_Index of each
// name) and each of those house types gets the side's index.
void Rules_Read_Sides(CCINIClass &ini);

#endif
