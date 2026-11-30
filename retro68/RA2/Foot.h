// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// FootClass of game.exe 1.006 (Foot.cpp; the moving technos: units,
// infantry, aircraft). The locomotors (Drive, Walk, Fly, ... COM objects
// chosen by the type's Locomotor= CLSID) follow with the movement; at rest
// a foot object is a techno with a coordinate.

#ifndef RA2_FOOT_H
#define RA2_FOOT_H

#include "Techno.h"

class FootClass : public TechnoClass
{
public:
    // game.exe 0x004C2930 (the foot part of the constructors).
    explicit FootClass(HouseClass *house);
    // m5.6: out of its team (the exe's AnnounceExpiredPointer). The
    // derived destructors call Leave_Teams while their vtable still
    // answers Techno_Type_Class.
    virtual ~FootClass(void);
    void Leave_Teams(void);

    // vtable +0xD4 (game.exe 0x004C5E40): TechnoClass::Unlimbo; the
    // locomotor link and the neighbour cells' counters (+0x122) are not
    // ported.
    virtual bool Unlimbo(CoordStruct const &coord, int dir);
    // vtable +0x74 (FootClass asks its locomotor; at rest: ground).
    virtual LayerType In_Which_Layer(void) const;

    bool AutocreateNo;          // +0x379 [Units]/[Infantry]/[Aircraft] AutocreateNo
    bool AutocreateYes;         // +0x37A
};

#endif
