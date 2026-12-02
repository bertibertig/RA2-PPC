// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// Phase 7 m7.2: WaypointPathClass of game.exe 1.006 (0x40 bytes, vtable
// 0x007AEF28, RTTI_WAYPOINT). The planning paths of a house (HouseClass
// +0x158, 12 slots, made on demand by 0x004EE8A0 for the waypoint mode,
// 0x006AB44B); every path is in the vector 0x00B25590 (data 0x00B25594,
// count 0x00B255A0), which Put_All saves (0x0065651A). The port has no
// waypoint mode yet: the class only carries the saved paths through a
// load and a save. docs/findings.md "Save games: houses and scenario
// logic".

#ifndef RA2_WAYPOINTPATH_H
#define RA2_WAYPOINTPATH_H

#include "Abstract.h"
#include "Persist.h"
#include "Typelist.h"

class WaypointPathClass : public AbstractClass
{
public:
    // One point of a path (12 bytes, kept as the exe's three words; the
    // waypoint mode is not reconstructed yet).
    struct PointStruct {
        int Word[3];
    };

    // game.exe 0x00724BF0 / 0x00724B10: AbstractClass 0x0040FF10 (no
    // unique ID: -1), +0x24 = -1, the point vector empty; into
    // WaypointPaths.
    WaypointPathClass(void);
    // game.exe 0x00725200: out of WaypointPaths.
    virtual ~WaypointPathClass(void);

    virtual RTTIType What_Am_I(void) const { return RTTI_WAYPOINT; }  // 0x007251F0
    virtual int Size_Of(void) const { return 0x40; }                   // 0x007251E0

    // ---- Phase 7: save games (Load 0x00725050, Save 0x00725170).
    explicit WaypointPathClass(NoInitClass const &x);
    virtual void Persist(PersistImage &image);
    // The points (+0x28 vector: data +0x2C, count +0x38): count + 12-byte
    // points.
    virtual bool Persist_Extra(PersistStream &stream);
    virtual void Persist_Loaded(void);  // into WaypointPaths
    // ---- end Phase 7 ----

    int Unknown24;  // +0x24 (-1 from the constructors; meaning unknown)
    TypeList<PointStruct> Points;  // +0x28 DynamicVectorClass
};

// 0x00B25590: every path, in creation order.
extern TypeList<WaypointPathClass *> WaypointPaths;

#endif
