// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// Phase 7 (m7.2, techno family): the image helpers the techno classes and
// the locomotors share for the exe's small embedded structs (Persist.h
// has the scalars). Port-only file; the layouts are game.exe 1.006's.

#ifndef RA2_TECHNOPERSIST_H
#define RA2_TECHNOPERSIST_H

#include "Facing.h"
#include "Ftimer.h"
#include "Persist.h"

// CDTimerClass (0x0C bytes): +0 the start frame (-1 stopped), +4 unused
// (the exe leaves it uninitialised; the save carries heap garbage
// there), +8 the time left.
inline void Persist_Timer(PersistImage &image, int offset, CDTimerClass &timer)
{
    image.I32(offset, timer.StartFrame);
    image.I32(offset + 8, timer.TimeLeft);
}

// FacingClass (0x18 bytes, game.exe 0x004B8A30.. 0x004B8E90): +0x00 the
// desired DirStruct, +0x04 the start DirStruct (the high words are
// padding), +0x08 the rotation timer, +0x14 ROT.
inline void Persist_Facing(PersistImage &image, int offset, FacingClass &facing)
{
    image.I16(offset, facing.Desired);
    image.I16(offset + 4, facing.Start);
    Persist_Timer(image, offset + 8, facing.Timer);
    image.I16(offset + 0x14, facing.ROT);
}

// The exe's DynamicVectorClass<AbstractClass *> as the foot and building
// Save functions write it after the image: u32 count, then the pointers
// (swizzle IDs). `list` is any TypeList of pointers; on load the slots
// get fix-up requests.
template<class L>
bool Persist_Pointer_Vector(PersistStream &stream, L &list)
{
    int count = list.Count();
    if (!stream.I32(count))
        return false;
    if (stream.Loading) {
        list.Clear();
        if (count < 0 || count > 0x10000) {
            stream.Failed = true;
            return false;
        }
        for (int i = 0; i < count; i++)
            list.Add(0);
        for (int i = 0; i < count; i++)
            if (!stream.Ptr(list[i]))
                return false;
        return true;
    }
    for (int i = 0; i < count; i++)
        if (!stream.Ptr(list[i]))
            return false;
    return true;
}

#endif
