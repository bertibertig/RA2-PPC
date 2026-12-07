// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// LoadProgressManager of game.exe 1.006 (LdPrgMgr.cpp; vtable
// LoadProgressMgr, 0x60 bytes, the one object at 0x00A6E7C4): the loading
// screen of a scenario: LOAD.MIX, the country's LS*.SHP picture and its
// texts; the progress bars over it are ProgressScreenClass's.

#ifndef RA2_LDPRGMGR_H
#define RA2_LDPRGMGR_H

#include "Surface.h"

class BSurface;
class ConvertClass;
class MixFileClass;
class ProgressScreenClass;
struct SHPStruct;

class LoadProgressManager
{
public:
    // game.exe 0x00535910 (inferred name Create): makes the one object.
    static void Create(void);
    // game.exe 0x00536E20 (inferred name Destroy): frees it.
    static void Destroy(void);

    LoadProgressManager(void);
    ~LoadProgressManager(void);

    // game.exe 0x00535B90 (inferred name Load_Art): mounts LOAD.MIX and
    // loads the loading screen's palette (MPLS.PAL for the skirmish).
    void Load_Art(void);
    // game.exe 0x00535BF0 (inferred name Draw_Screen): the picture and
    // texts into the manager's surface, then onto the hidden surface.
    void Draw_Screen(void);
    // game.exe 0x0061FC20 / 0x0061F8F0 / 0x0061FB70 (ProgressScreen.cpp,
    // through 0x00620050): the bars, the flag and the player name over the
    // screen, then the screen shown.
    void Draw_Bars(ProgressScreenClass &progress, int x, int y);
    // game.exe 0x00536EA0 (LoadProgressMgr::vf0, message 0x11AE): the
    // screen copied onto the hidden surface.
    void Restore_Hidden(void);

    // game.exe 0x00535AB0 (inferred name): where the bars go.
    void Bar_Position(int *x, int *y) const;
    // game.exe 0x00535B60 (inferred name): the bars' width.
    int Bar_Width(void) const;

    MixFileClass *LoadMix;     // +0x04 LOAD.MIX
#if RA2_YURI
    MixFileClass *LoadMDMix;   // gamemd.exe +0x08 LOADMD.MIX
#endif
    ConvertClass *Convert;     // 0x00AC115C (a global in the exe)
    unsigned char *Palette;    // the palette Create_Convert_From_File keeps
    SHPStruct *Picture;        // the LS*.SHP
    bool PictureAllocated;
    BSurface *Screen;          // +0x5C the screen-sized surface
    int Country;               // the player's country (-2 observer)
    int Side;                  // 0 Allied, 1 Soviet
};

extern LoadProgressManager *LoadProgress;  // 0x00A6E7C4

#endif
