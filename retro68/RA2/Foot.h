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

    // ---- Phase 5 m5.1 (FootMission.cpp; the rest of Foot.cpp is m5.2's) ----
    // vtable +0x204 (game.exe 0x004C4660): Guard. Without a target the
    // look round (Guard_Look; the gate-cell scan for a weapon with a
    // +0x155 projectile is not ported); AI infantry with a sabotage
    // ability next to an enemy building queue Sabotage (not ported: no
    // such type flags yet). The answer: the +0x244 timer's remainder
    // while it runs, else Normal_Delay + Random_Ranged(0, 2) (a
    // Scen.Random draw), 0 for a type with +0x5CF and +0x3B8 > 0.
    virtual int Mission_Guard(void);
    // vtable +0x208 (game.exe 0x004C5900): Area Guard. A harvester goes
    // to Harvest; without an archive target and a queued mission the
    // own cell becomes the archive; a target too far from it is dropped
    // (Area_Guard_Scan, Guard_Look); the answer Normal_Delay (twice for
    // aircraft) + Random_Ranged(1, 5). The team waypoint branch (AI with
    // +0x4AC > 0) and the gate scan are not ported.
    virtual int Mission_Area_Guard(void);
    // ---- end m5.1 ----

    bool AutocreateNo;          // +0x379 [Units]/[Infantry]/[Aircraft] AutocreateNo
    bool AutocreateYes;         // +0x37A
};

#endif
