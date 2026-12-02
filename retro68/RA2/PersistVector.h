// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// Phase 7 helpers for the extras of the house and scenario-logic classes
// (House.cpp, Factory.cpp, Hdata.cpp, Side.cpp): the exe's
// DynamicVectorClass save loops ("u32 count, then count items") on the
// port's TypeList. Local to these classes (Persist.h stays unchanged).

#ifndef RA2_PERSISTVECTOR_H
#define RA2_PERSISTVECTOR_H

#include "Persist.h"
#include "Typelist.h"

// A vector of object pointers (count + count swizzle IDs). Load: the list
// is replaced; the fix-ups are requested only after every item is in the
// list, so the slots do not move before Swizzle_Process.
template<class T>
bool Persist_Pointer_Vector(PersistStream &stream, TypeList<T *> &list)
{
    int count = list.Count();
    if (!stream.I32(count))
        return false;
    if (!stream.Loading) {
        for (int i = 0; i < count; i++) {
            unsigned id = Swizzle_Id(list[i]);
            if (!stream.U32(id))
                return false;
        }
        return true;
    }
    list.Clear();
    if (count < 0 || count > 0x100000) {
        Persist_Log("vector count %d out of range", count);
        stream.Failed = true;
        return false;
    }
    for (int i = 0; i < count; i++) {
        unsigned id = 0;
        if (!stream.U32(id))
            return false;
        list.Add((T *)(size_t)id);
    }
    for (int i = 0; i < count; i++)
        Swizzle_Request((void **)(void *)&list[i]);
    return true;
}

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
