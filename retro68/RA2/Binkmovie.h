// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// The Bink movie player of game.exe 1.006 (0x0042FE50..0x00430D1F, 0x30
// bytes, no RTTI; class and file names inferred, the code sits after
// Bfiofile.cpp). It plays a .BIK through BINKW32.DLL (Platform/binkw32.h)
// onto a DirectDraw surface: blocking (Play, the start-up and briefing
// movies) or a frame at a time (Advance, the main menu's TV screen).
// docs/findings.md "Movies in the front end".

#ifndef RA2_BINKMOVIE_H
#define RA2_BINKMOVIE_H

#include <windows.h>

#include "Surface.h"
#include "binkw32.h"

class DSurface;

class BinkMovie
{
public:
    BinkMovie(char const *name);                    // 0x0042FE70
    BinkMovie(char const *name, DSurface *surface);  // 0x0042FEA0
    ~BinkMovie(void) { Close(); }                    // 0x0042FEE0

    bool Open(char const *name);                  // 0x0042FF30
    void Close(void);                             // 0x00430230
    void Set_Position(int x, int y);              // 0x00430280
    void Goto(unsigned frame);                    // 0x004303A0
    int Ms_Per_Frame(void) const;                 // 0x004303C0
    void Pause(bool pause);                       // 0x00430400
    bool Is_Finished(void) const;                 // 0x00430420
    void Play(void);                              // 0x00430430
    bool Draw_Frame(DSurface *surface, int x, int y);  // 0x00430600
    void Pre_Wait(void);                          // 0x004307E0
    bool Advance(void);                           // 0x00430800
    void Redraw(void);                            // 0x00430820
    void Copy_Frame(DSurface *surface, int x, int y, bool all);  // 0x004309B0

    HBINK Get_Bink(void) const { return Bink; }

    bool NoEscape;        // +0x00
    HBINK Bink;           // +0x04
    unsigned SurfaceType; // +0x08 BinkDDSurfaceType of the primary
    DSurface *Target;     // +0x0C
    Rect Area;            // +0x10 clipped position on Target
    void *Subtitles;      // +0x20 (0x0069B190; not ported, always NULL)
    int SubtitleTicks;    // +0x24 1/60 s per frame
    HANDLE Handle;        // +0x28 the MIX file opened for BinkOpen
    bool Playing;         // +0x2C not paused
    bool FrameDue;        // +0x2D

private:
    void Clip_Area(int x, int y);
    void Draw_Subtitle(DSurface *surface);    // 0x00430A30
    void Clear_Subtitle(DSurface *surface);   // 0x00430AF0

    BinkMovie(BinkMovie const &);
    BinkMovie &operator=(BinkMovie const &);
};

extern float MovieVolume;  // 0x0084E9A8, the volume last sent to Bink

#endif
