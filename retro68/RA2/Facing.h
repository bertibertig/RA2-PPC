// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// FacingClass of game.exe 1.006 (0x18 bytes: the desired facing, the
// start facing of the turn and its timer, the rate of turn). Facings are
// 16-bit (0x0000 north-east along the map's Y axis, the exe's DirType
// 0..255 shifted left by 8). The turning itself (0x004B8B10 and friends)
// follows with the movement; at rest the current facing is the desired.

#ifndef RA2_FACING_H
#define RA2_FACING_H

class FacingClass
{
public:
    FacingClass(void) : Desired(0), Start(0), Timer(0), ROT(0) {}

    // The exe's Set (both the desired and the start facing).
    void Set(short facing)
    {
        Desired = facing;
        Start = facing;
        Timer = 0;
    }
    void Set_Desired(short facing) { Desired = facing; }
    // The ROT of a type (its ROT= in degrees per frame): (rot & 0xFF) << 8.
    void Set_ROT(int rot) { ROT = (short)((rot & 0xFF) << 8); }
    short Current(void) const { return Desired; }
    // The exe's DirType (0..255).
    int Dir(void) const { return (unsigned short)Desired >> 8; }

    short Desired;      // +0x00
    short Start;        // +0x02
    int Timer;          // +0x08.. (the turn's start frame and length)
    short ROT;          // +0x14
};

#endif
