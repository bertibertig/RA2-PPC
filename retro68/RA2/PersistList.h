// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// Save games (Phase 7): the vectors the type and map classes write after
// their x86 image (the exe's inlined DynamicVectorClass loops: a u32
// count, then each item). Helpers of agent D's area (types, map,
// effects); Persist.h stays the common API.
//
// Types are re-created from the INI files when a save is loaded, so their
// vectors (INI data) are consumed and dropped on load; on save the port's
// list is written (pointer items as swizzle IDs), so a port save keeps the
// exe's layout.

#ifndef RA2_PERSISTLIST_H
#define RA2_PERSISTLIST_H

#include "Ftimer.h"
#include "Persist.h"
#include "Typelist.h"

// A vector of `item_size`-byte items that the port does not keep: skipped
// on load, an empty vector (count 0) on save.
inline bool Persist_Unkept_List(PersistStream &stream, unsigned item_size)
{
    int count = 0;
    if (!stream.I32(count))
        return false;
    if (!stream.Loading)
        return true;
    if (count < 0 || count > 0x100000) {
        Persist_Log("vector count %d out of range at %u", count, stream.Position - 4);
        stream.Failed = true;
        return false;
    }
    return stream.Skip((unsigned)count * item_size);
}

// A vector of ints (sound indices, prerequisites ...) that the port reads
// from the INI files: dropped on load, written on save.
inline bool Persist_Type_Int_List(PersistStream &stream, TypeList<int> &list)
{
    if (stream.Loading)
        return Persist_Unkept_List(stream, 4);
    int count = list.Count();
    if (!stream.I32(count))
        return false;
    for (int i = 0; i < count; i++) {
        int v = list[i];
        if (!stream.I32(v))
            return false;
    }
    return true;
}

// A vector of pointers to types: dropped on load, the swizzle IDs on save.
template<class T>
bool Persist_Type_Ptr_List(PersistStream &stream, TypeList<T *> &list)
{
    if (stream.Loading)
        return Persist_Unkept_List(stream, 4);
    int count = list.Count();
    if (!stream.I32(count))
        return false;
    for (int i = 0; i < count; i++) {
        unsigned id = Swizzle_Id(list[i]);
        if (!stream.U32(id))
            return false;
    }
    return true;
}

// A CDTimerClass in an image (12 bytes: start frame, +4 unused by the
// port, frames left).
inline void Persist_Timer(PersistImage &image, int offset, CDTimerClass &timer)
{
    image.I32(offset, timer.StartFrame);
    image.I32(offset + 4, timer.Unused);
    image.I32(offset + 8, timer.TimeLeft);
}

#endif
