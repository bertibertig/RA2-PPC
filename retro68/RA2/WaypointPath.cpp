// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// Phase 7 m7.2: WaypointPathClass (WaypointPath.h).

#include "WaypointPath.h"

TypeList<WaypointPathClass *> WaypointPaths;

// game.exe 0x00724BF0
WaypointPathClass::WaypointPathClass(void) :
    AbstractClass(NoInitClass()),
    Unknown24(-1)
{
    UniqueID = -1;  // 0x0040FF10 takes no unique ID
    WaypointPaths.Add(this);
}

// game.exe 0x00725200
WaypointPathClass::~WaypointPathClass(void)
{
    WaypointPaths.Remove(this);
}

WaypointPathClass::WaypointPathClass(NoInitClass const &x) :
    AbstractClass(x),
    Unknown24(-1)
{
}

// game.exe 0x00725050 / 0x00725170 (the image): +0x24. The vector header
// (+0x28..+0x3F) is rebuilt by Load.
void WaypointPathClass::Persist(PersistImage &image)
{
    AbstractClass::Persist(image);
    image.I32(0x24, Unknown24);
}

bool WaypointPathClass::Persist_Extra(PersistStream &stream)
{
    int count = Points.Count();
    if (!stream.I32(count))
        return false;
    if (stream.Loading) {
        Points.Clear();
        if (count < 0 || count > 0x100000) {
            stream.Failed = true;
            return false;
        }
    }
    for (int i = 0; i < count; i++) {
        PointStruct point = {{0, 0, 0}};
        if (!stream.Loading)
            point = Points[i];
        for (int w = 0; w < 3; w++)
            if (!stream.I32(point.Word[w]))
                return false;
        if (stream.Loading)
            Points.Add(point);
    }
    return true;
}

void WaypointPathClass::Persist_Loaded(void)
{
    if (WaypointPaths.Index_Of(this) < 0)
        WaypointPaths.Add(this);
}

PERSIST_FACTORY(WaypointPathClass, RTTI_WAYPOINT);
