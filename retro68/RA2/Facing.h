// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// FacingClass of game.exe 1.006 (0x18 bytes): the desired facing, the
// start facing of the turn and its timer, the rate of turn. Facings are
// 16-bit DirStructs (0x0000 north = -Y, clockwise; the exe's DirType
// 0..255 shifted left by 8; FacingType 0..7 shifted left by 13).
//
// The current facing is not stored: while the turn's timer runs it is
// the desired facing minus (difference / steps) * remaining frames, so a
// turn takes |difference| / ROT frames (m5.2; ra2ref: MTNK ROT=5 turns
// 0 -> 0x4000 in 12 frames).

#ifndef RA2_FACING_H
#define RA2_FACING_H

#include "Timer.h"

class FacingClass
{
public:
    FacingClass(void) : Desired(0), Start(0), ROT(0)
    {
        Timer.Start_At(0);
    }

    // game.exe 0x004B8B10 (Set): both the desired and the start facing,
    // the timer restarted at length 0; false when the current facing was
    // already `facing`.
    bool Set(short facing)
    {
        bool changed = Current() != facing;
        if (changed) {
            Desired = facing;
            Start = facing;
        }
        Timer.Start_At(0);
        return changed;
    }
    // game.exe 0x004B8A30 (Set_Desired): a turn from the current facing;
    // false when `facing` is already the desired one.
    bool Set_Desired(short facing)
    {
        if (Desired == facing)
            return false;
        Start = Current();
        Desired = facing;
        if (ROT > 0) {
            int diff = (short)(Desired - Start);
            Timer.Start_At((diff < 0 ? -diff : diff) / ROT);
        }
        return true;
    }
    // game.exe 0x004B8E90 (Set_ROT): ROT= degrees per frame, at most 0x7F,
    // as (rot & 0xFF) << 8.
    void Set_ROT(int rot)
    {
        if (rot > 0x7E)
            rot = 0x7F;
        ROT = (short)((rot & 0xFF) << 8);
    }
    // game.exe 0x004B8BE0 (Current).
    short Current(void) const
    {
        if (ROT < 1)
            return Desired;
        int remaining = Timer.Remaining();
        if (remaining == 0)
            return Desired;
        short diff = (short)(Desired - Start);
        short steps = (short)((diff < 0 ? -diff : diff) / ROT);
        if (steps < 1)
            return Desired;
        return (short)(Desired - (short)(diff / steps) * (short)remaining);
    }
    // game.exe 0x004B8C90 (Is_Rotating).
    bool Is_Rotating(void) const
    {
        return ROT > 0 && Timer.Remaining() != 0;
    }
    // game.exe 0x004B8D40 (Difference, inferred name): desired minus
    // current.
    short Difference(void) const { return (short)(Desired - Current()); }
    // The exe's DirType (0..255) of the current facing.
    int Dir(void) const { return (unsigned short)Current() >> 8; }

    short Desired;      // +0x00 (a DirStruct: the high word is padding)
    short Start;        // +0x04
    CDTimerClass Timer; // +0x08 start frame, +0x10 length
    short ROT;          // +0x14
};

#endif
