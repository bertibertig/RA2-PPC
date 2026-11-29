// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// OptionsClass of game.exe 1.006 (Options.CPP; the one object
// 0x00A40B18, 0xAC bytes): the player's settings, kept in RA2.INI
// ([Options], [Video], [Audio], [Network]). Offsets in the comments are
// the exe's; names follow Red Alert's OptionsClass where it has the
// field, else they are the INI keys (or inferred, marked so).

#ifndef RA2_OPTIONS_H
#define RA2_OPTIONS_H

#include <windows.h>

// One entry of the movie list (12 bytes in the exe, tables 0x007E8248,
// 0x007E8258, 0x007E82F8): the item data of its list box line.
struct MovieListEntry {
    char const *Name;   // the movie (Play_Movie)
    char const *Label;  // its CSF label
    int CD;             // the CD it is on: -1 any, 0 Allied, 1 Soviet
};

class OptionsClass
{
public:
    OptionsClass(void);                          // game.exe 0x005D8840
    void Load_Settings(void);                    // game.exe 0x005D8B00
    void Save_Settings(void);                    // game.exe 0x005D91B0
    void Set(void);                              // game.exe 0x005D95E0 (inferred name)
    void Set_Network(void);                      // game.exe 0x005D94D0 (inferred name)
    void Set_Score_Volume(float volume, bool feedback);  // game.exe 0x005D8980
    void Set_Sound_Volume(float volume, bool feedback);  // game.exe 0x005D89F0
    void Set_Voice_Volume(float volume, bool feedback);  // game.exe 0x005D8A70
    void Set_Score_Repeat(bool on);              // game.exe 0x005D8950
    void Set_Score_Shuffle(bool on);             // game.exe 0x005D8920
    void Fill_Movie_List(HWND listbox) const;    // game.exe 0x005DA470 (inferred name)

    int GameSpeed;                // +0x00 default 3
    int Difficulty;               // +0x04 default 1 (0..2 in the dialog; Load clamps to 0..4)
    int ScrollMethod;             // +0x08
    int ScrollRate;               // +0x0C default 3 (0 fastest .. 6)
    bool AutoScroll;              // +0x10 default on
    int DetailLevel;              // +0x14 default 2 (0..2)
    bool SidebarOnRight;          // +0x18 always on (inferred name; "SideBar on RIGHT")
    bool SidebarCameoText;        // +0x19 default on
    bool UnitActionLines;         // +0x1A default on
    bool ShowHidden;              // +0x1B
    bool ToolTips;                // +0x1C default on
    int ScreenWidth;              // +0x20 default -1 (WinMain: 640)
    int ScreenHeight;             // +0x24 default -1 (WinMain: 480 or 400)
    bool StretchMovies;           // +0x28
    bool AllowHiResModes;         // +0x29
    bool AllowVRAMSidebar;        // +0x2A
    float SoundVolume;            // +0x2C default 0.7
    float VoiceVolume;            // +0x30 default 1.0
    float ScoreVolume;            // +0x34 default 0.5
    bool IsScoreRepeat;           // +0x38
    bool InGameMusic;             // +0x39 default on
    bool IsScoreShuffle;          // +0x3A
    unsigned short SoundLatency;  // +0x3C default 9
    unsigned short Socket;        // +0x3E default 0xFFFF (none)
    // [Network] NetID: really the campaign progress, the last Soviet
    // (+0x40) and Allied (+0x44) mission whose movie the movie list
    // (0x005DA470) offers, -1 none.
    int NetIDLow;                 // +0x40 NetID's first number - 1 (inferred name; -1..11)
    int NetIDHigh;                // +0x44 NetID's second number - 1 (inferred name)
    int NetCard;                  // +0x48
    char DestNet[0x40];           // +0x4C "a.b.c.d" or empty
    int KeyForceMove1;            // +0x8C VK_MENU (names after Red Alert)
    int KeyForceMove2;            // +0x90
    int KeyForceAttack1;          // +0x94 VK_CONTROL
    int KeyForceAttack2;          // +0x98
    int KeySelect1;               // +0x9C VK_SHIFT
    int KeySelect2;               // +0xA0
    int KeyQueueMove1;            // +0xA4 'Q'
    int KeyQueueMove2;            // +0xA8
};

extern OptionsClass Options;  // 0x00A40B18

#endif
