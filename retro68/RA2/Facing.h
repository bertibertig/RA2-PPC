// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// FacingClass of game.exe 1.006 (0x18 bytes: +0x00 the desired facing,
// +0x04 the start facing of the turn (both DirStructs, a 16-bit value in
// a dword), +0x08 the turn's frame timer, +0x14 the rate of turn).
// Facings are 16-bit (0x0000 north-east along the map's Y axis, the exe's
// DirType 0..255 shifted left by 8). The turning itself (Set_Desired
// 0x004B8B10 with the timer) follows with the movement (m5.2); Current
// (0x004B8BE0) is the exe's (m5.1: the frame CRC reads it).

#ifndef RA2_FACING_H
#define RA2_FACING_H

#include "Ftimer.h"

class FacingClass
{
public:
    FacingClass(void) : Desired(0), Start(0), ROT(0) { Timer.TimeLeft = 0; }

    // The exe's Set (both the desired and the start facing, no turn).
    void Set(short facing)
    {
        Desired = facing;
        Start = facing;
        Timer.Set(0);
    }
    void Set_Desired(short facing) { Desired = facing; }
    // The ROT of a type (its ROT= in degrees per frame): (rot & 0xFF) << 8.
    void Set_ROT(int rot) { ROT = (short)((rot & 0xFF) << 8); }
    // game.exe 0x004B8BE0: the desired facing once the turn is over (or
    // without a rate of turn); during the turn the desired facing minus
    // the step per frame times the frames left (short arithmetic, C
    // division).
    short Current(void) const
    {
        if (ROT < 1)
            return Desired;
        int left = Timer.Remaining();
        if (left == 0)
            return Desired;
        short diff = (short)(Desired - Start);
        int magnitude = diff < 0 ? -(int)diff : (int)diff;
        short steps = (short)(magnitude / (int)ROT);
        if (steps < 1)
            return Desired;
        return (short)(Desired - (short)(diff / steps) * (short)left);
    }
    // The exe's DirType (0..255).
    int Dir(void) const { return (unsigned short)Desired >> 8; }

    short Desired;      // +0x00
    short Start;        // +0x04
    CDTimerClass Timer; // +0x08 (start frame, unused, frames left)
    short ROT;          // +0x14
};

#endif
