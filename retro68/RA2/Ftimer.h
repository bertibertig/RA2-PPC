// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// The frame timer of game.exe 1.006 (CDTimerClass<FrameTimerClass> in the
// Westwood code base, 12 bytes: the start frame, an unused dword the
// compiler leaves uninitialized, the frames left). Inlined everywhere in
// the exe; the remaining-time computation is 0x00453EB0 (Techno.CPP's
// copy). Hand-written for the port (m5.1).

#ifndef RA2_FTIMER_H
#define RA2_FTIMER_H

// 0x00A40D2C: the game's frame counter (Conquer.cpp; MainLoop adds one
// per logic frame).
extern int Frame;

class CDTimerClass
{
public:
    CDTimerClass(void) : StartFrame(-1), Unused(0), TimeLeft(0) {}

    // The exe's Start/assignment: running from now with `left` frames.
    void Set(int left)
    {
        StartFrame = Frame;
        TimeLeft = left;
    }
    // game.exe 0x00453EB0: the frames left; a stopped timer (start -1)
    // keeps its value.
    int Remaining(void) const
    {
        if (StartFrame == -1)
            return TimeLeft;
        int passed = Frame - StartFrame;
        if (passed < TimeLeft)
            return TimeLeft - passed;
        return 0;
    }
    bool Expired(void) const { return Remaining() == 0; }
    // The exe's Stop: the remaining time kept, the timer stopped.
    void Stop(void)
    {
        TimeLeft = Remaining();
        StartFrame = -1;
    }

    int StartFrame;  // +0 (-1: stopped)
    int Unused;      // +4
    int TimeLeft;    // +8
};

#endif
