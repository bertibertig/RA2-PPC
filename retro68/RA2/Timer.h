// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// The game frame counter and the frame-based countdown timer of game.exe
// 1.006 (CDTimerClass<FrameTimerClass> in the Westwood code base; 0xC
// bytes: the start frame, an unused dword, the length in frames).
// Remaining (game.exe 0x00453EB0): the length while the start is -1 (a
// stopped timer), else length - (Frame - start), at least 0.
//
// m5.2: until the logic loop (m5.1) counts Frame, the movement test
// harness does (Conquer.cpp, RA2_MOVE_TEST). Frame is defined in
// Locomotion.cpp; keep one definition when m5.1 brings its own.

#ifndef RA2_TIMER_H
#define RA2_TIMER_H

extern int Frame;   // 0x00A40D2C the game frame

struct CDTimerClass
{
    int StartFrame;     // +0x0 (-1 stopped)
    int Unused;         // +0x4
    int Duration;       // +0x8

    CDTimerClass(void) : StartFrame(-1), Unused(0), Duration(0) {}

    // {Frame, -, duration}
    void Start_At(int duration)
    {
        StartFrame = Frame;
        Duration = duration;
    }
    int Remaining(void) const
    {
        if (StartFrame == -1)
            return Duration;
        int elapsed = Frame - StartFrame;
        return elapsed < Duration ? Duration - elapsed : 0;
    }
    bool Expired(void) const { return Remaining() == 0; }
};

#endif
