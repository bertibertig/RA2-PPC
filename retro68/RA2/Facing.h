// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// FacingClass of game.exe 1.006 (0x18 bytes: the desired facing, the
// start facing of the turn and its timer, the rate of turn). Facings are
// 16-bit (0x0000 north-east along the map's Y axis, the exe's DirType
// 0..255 shifted left by 8).
//
// m5.3: the turning (Current 0x004B8BE0, Set_Desired 0x004B8A30, Set
// 0x004B8B10, Is_Rotating 0x004B8C90) is frame based: a turn of |diff|
// at ROT per frame takes |diff| / ROT frames from the frame Set_Desired
// ran; nothing ticks per frame. The frame is the game's Frame
// (0x00A40D2C).

#ifndef RA2_FACING_H
#define RA2_FACING_H

// 0x00A40D2C, the game frame (Conquer.cpp; m5.1 replaced m5.3's own counter).
extern int Frame;

class FacingClass
{
public:
    FacingClass(void) : Desired(0), Start(0), TimerStart(0), TimerLeft(0), ROT(0) {}

    // game.exe 0x004B8B10: both facings at once, the timer done.
    void Set(short facing)
    {
        Desired = facing;
        Start = facing;
        TimerStart = Frame;
        TimerLeft = 0;
    }
    // game.exe 0x004B8A30: a new turn from the current facing (nothing
    // when it is the desired one already).
    void Set_Desired(short facing)
    {
        if (facing == Desired)
            return;
        Start = Current();
        Desired = facing;
        if (ROT > 0) {
            int diff = (short)(facing - Start);
            if (diff < 0)
                diff = -diff;
            TimerStart = Frame;
            TimerLeft = diff / ROT;
        }
    }
    // The ROT of a type (its ROT= in degrees per frame): (rot & 0xFF) << 8.
    void Set_ROT(int rot) { ROT = (short)((rot & 0xFF) << 8); }
    // The timer's time left (CDTimerClass: frames since the start against
    // the length).
    int Time_Left(void) const
    {
        int elapsed = Frame - TimerStart;
        return elapsed >= TimerLeft ? 0 : TimerLeft - elapsed;
    }
    // game.exe 0x004B8BE0
    short Current(void) const
    {
        if (ROT <= 0)
            return Desired;
        int left = Time_Left();
        if (left == 0)
            return Desired;
        short diff = (short)(Desired - Start);
        int adiff = diff < 0 ? -diff : diff;
        short steps = (short)(adiff / ROT);
        if (steps < 1)
            return Desired;
        return (short)(Desired - (diff / steps) * left);
    }
    // game.exe 0x004B8C90
    bool Is_Rotating(void) const { return ROT > 0 && Time_Left() != 0; }
    // The exe's DirType (0..255) of the current facing.
    int Dir(void) const { return (unsigned short)Current() >> 8; }

    short Desired;      // +0x00
    short Start;        // +0x04 (DirStruct is 4 bytes)
    int TimerStart;     // +0x08 CDTimerClass start (+0x0C unused)
    int TimerLeft;      // +0x10 its length
    short ROT;          // +0x14
};

#endif
