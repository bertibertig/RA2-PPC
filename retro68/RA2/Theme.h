// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// ThemeClass of game.exe 1.006 (Theme.CPP in the Westwood code base; the
// one object 0x00A35D78): the music. THEME.INI lists the themes, each a
// WAV in THEME.MIX played through the "Music Stream".

#ifndef RA2_THEME_H
#define RA2_THEME_H

class CCINIClass;
class AudioStreamClass;

// One THEME.INI section (0x290 bytes).
struct ThemeControl {
    char Name[256];      // +0x000 the section
    char Sound[256];     // +0x100 the WAV's name without ".WAV"
    char UIName[64];     // +0x200 the CSF label of Name= (only when Normal)
    int Scenario;        // +0x280 from this scenario on
    float Length;        // +0x284 seconds
    bool Normal;         // +0x288 in the normal play list
    bool Repeat;         // +0x289
    bool Available;      // +0x28A its WAV exists
    int Side;            // +0x28C -1 any
};

class ThemeClass
{
public:
    ThemeClass(void);
    void Clear(void);                           // game.exe 0x006E7A70
    void Init(CCINIClass &ini);                 // game.exe 0x006E7890
    void Scan(void);                            // game.exe 0x006E7AF0
    void AI(void);                              // game.exe 0x006E7CD0
    int Play(int index);                        // game.exe 0x006E7EB0 (PlaySong)
    void Queue(int index);                      // game.exe 0x006E7E20 (QueueSong)
    void Stop(bool fade);                       // game.exe 0x006E81A0
    bool Still_Playing(void);                   // game.exe 0x006E82D0
    int Find_Index(char const *name) const;     // game.exe 0x006E8510
    char const *Get_Name(int index) const;      // game.exe 0x006E7C40
    int Get_Random_Index(int last);             // game.exe 0x006E7D80
    bool Is_Available(int index) const;         // game.exe 0x006E8440
    void Set_Volume(int volume);                // game.exe 0x006E8590 (0..255)
    int Get_Length(int index) const;            // game.exe 0x006E8150 (seconds)
    char const *Get_UI_Name(int index) const;   // game.exe 0x006E7CB0

    int Current;                // +0x00 the theme playing (-1 none)
    int Score;                  // +0x04 0x00A35D7C the theme asked for
    int Pending;                // +0x08 0x00A35D80 next (-1 none, -2 random, -3 off)
    int Volume;                 // +0x0C 0..255
    bool IsRepeat;              // +0x10 0x00A35D88 Options' IsScoreRepeat
    bool Fading;                // +0x11
    bool IsShuffle;             // +0x12 0x00A35D8A Options' IsScoreShuffle
    ThemeControl *Themes[64];   // +0x18 a DynamicVectorClass in the exe
    int Count;                  // +0x24
    AudioStreamClass *Stream;   // +0x2C 0x00A35DA4 "Music Stream"

private:
    bool Fill(ThemeControl &theme, CCINIClass &ini);  // game.exe 0x006E7780
};

extern ThemeClass Theme;           // 0x00A35D78
extern bool MusicAllowed;          // 0x00A40C18 (inferred name; set once THEME.MIX is looked for)

#endif
