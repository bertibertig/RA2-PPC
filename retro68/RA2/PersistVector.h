// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// Phase 7 helpers for the extras of the house and scenario-logic classes
// (House.cpp, Factory.cpp, Hdata.cpp, Side.cpp): the exe's
// DynamicVectorClass save loops ("u32 count, then count items") on the
// port's TypeList. Local to these classes (Persist.h stays unchanged).

#ifndef RA2_PERSISTVECTOR_H
#define RA2_PERSISTVECTOR_H

#include "Persist.h"
#include "TechnoPersist.h"
#include "Typelist.h"

// A vector of object pointers (count + count swizzle IDs):
// Persist_Pointer_Vector of TechnoPersist.h (the techno family's).

// A vector of 32-bit integers (or CellStructs as 2 x i16, `cells`).
inline bool Persist_Int_Vector(PersistStream &stream, TypeList<int> &list)
{
    int count = list.Count();
    if (!stream.I32(count))
        return false;
    if (stream.Loading) {
        list.Clear();
        if (count < 0 || count > 0x100000) {
            stream.Failed = true;
            return false;
        }
    }
    for (int i = 0; i < count; i++) {
        int value = stream.Loading ? 0 : list[i];
        if (!stream.I32(value))
            return false;
        if (stream.Loading)
            list.Add(value);
    }
    return true;
}

// A vector the port does not keep: read and dropped on load (`item_size`
// bytes per item), written empty on save. Returns the count read.
inline int Persist_Skip_Vector(PersistStream &stream, int item_size)
{
    int count = 0;
    if (!stream.I32(count))
        return 0;
    if (stream.Loading) {
        if (count < 0 || count > 0x100000) {
            stream.Failed = true;
            return 0;
        }
        stream.Skip((unsigned)(count * item_size));
    }
    return count;
}

// Port only (PersistLogicTest.cpp): RA2_PERSIST_LOGIC=N runs a save/load
// round trip of the houses and the scenario logic at game frame N.
void Persist_Logic_Test(int frame);

#endif
