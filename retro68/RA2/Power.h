// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// PowerClass of game.exe 1.006 (vtable 0x007A832C), Power.CPP: the power
// bar at the left edge of the cameo strip (POWERP.SHP, one 3-line segment
// per frame: 0 empty, 1..3 the coloured segments, 4 the blink segment).
// The bar's values come from the player's house (vfa 0x0061CC30, not
// ported: houses belong to the house layer); at game start they are 0
// and the bar is empty.

#ifndef RA2_POWER_H
#define RA2_POWER_H

#include "Radar.h"

class PowerClass : public RadarClass
{
public:
    // game.exe 0x0061C450
    PowerClass(void);

    // One_Time: game.exe 0x0061C550 jumps to RadarClass::One_Time.
    // game.exe 0x0061C4D0
    virtual void Init_Clear(void);
    // game.exe 0x0061C8C0: the bar into SidebarSurface, then the radar.
    virtual void Draw_It(bool complete);
    // game.exe 0x0061D130: the tool tip 999 over the bar (not ported).
    virtual void Reposition_Buttons(void);
    // game.exe 0x0061C580
    virtual void Free_Side_Art(void);
    // game.exe 0x0061C560: POWERP.SHP.
    virtual void Init_For_House(void);
    // --- m5.4: game.exe 0x0061CC30 (vfa): the bar follows the player's
    // power (Power.cpp "m5.4"), then RadarClass's AI. ---
    virtual void AI(unsigned &input, Point2D const &mouse);
    // game.exe 0x0061C5F0: the segments the bar shows.
    int Max_Segments(void) const;
    // game.exe 0x0061C700: the target segments (used, spare, over).
    void Power_Targets(int &used, int &spare, int &over) const;
    int BlinkLength;       // +0x1514 the blink timer's length
    int DrainLength;       // +0x1524 the drain timer's length
    // --- end m5.4 ---

    bool IsToRedrawPower;  // +0x1508
    int BlinkStart;        // +0x150C (system time)
    int BlinkRate;         // +0x1510
    int BlinkCount;        // +0x1518 the blink segment is drawn while even and > 0
    int DrainStart;        // +0x151C (system time)
    int DrainRate;         // +0x1520
    int UsedSegments;      // +0x1528 frame 1
    int SpareSegments;     // +0x152C frame 2
    int OverSegments;      // +0x1530 frame 3
    bool IsPowerFlashing;  // +0x1534
    int PowerOutput;       // +0x1538 (-1: not read yet)
    int PowerDrain;        // +0x153C (-1: not read yet)
};

extern SHPStruct *PowerShape;  // 0x00A7691C POWERP.SHP

#endif
