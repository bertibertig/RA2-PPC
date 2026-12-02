// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// ThemeClass of game.exe 1.006 (see Theme.h).

#include "Theme.h"

#include <stdio.h>
#include <string.h>

#include <windows.h>

#include "Audio.h"
#include "Ccfile.h"
#include "Ccini.h"
#include "Hdata.h"
#include "House.h"
#include "Scenario.h"
#include "Session.h"
#include "Side.h"
#include "ra2_platform.h"

ThemeClass Theme;            // 0x00A35D78
bool MusicAllowed = false;   // 0x00A40C18

namespace {

bool QuietMode = false;      // 0x00A40D0C (inferred: no music at all)
bool ThemeInGameHold = false;  // 0x00A40774 (inferred; the AI waits while set)
bool CDIgnored = false;      // 0x00850828 (inferred: the CD check is off)

// game.exe 0x0046E4C0 (CD.CPP, inferred name Get_CD_Index): the disc in
// the drive. The port's install holds both discs' data, as an installed
// game with its disc in the drive: 0.
int Theme_CD_Index(void)
{
    return 0;
}

bool Music_Ready(void)
{
    return MusicAllowed && Audio_Is_Available() && !QuietMode;
}

// makepath(path, 0, 0, name, ".WAV") (0x007F8338)
void Wav_Path(char *path, char const *name)
{
    sprintf(path, "%s.WAV", name);
}

char ThemePath[260];  // 0x00AC0858

// game.exe 0x0046AB30 (__cdecl ini section, key, default): the index of
// the side named by the key; an unknown name makes a new SideClass, whose
// index is then searched in the side heap (-1 if it is not there).
int Read_Side(CCINIClass &ini, char const *section, char const *key, int defvalue)
{
    char name[0x80];
    if (ini.Get_String(section, key, "", name, sizeof(name)) == 0)
        return defvalue;
    int index = SideClass::Find_Index(name);
    if (index != -1)
        return index;
    SideClass *side = new SideClass(name);
    for (int i = 0; i < SideClass::Array.Count(); i++)
        if (SideClass::Array[i] == side)
            return i;
    return -1;
}

} // namespace

ThemeClass::ThemeClass(void)
    : Current(-1), Score(-1), Pending(-1), Volume(0xFF), IsRepeat(false), Fading(false), IsShuffle(false), Count(0),
      Stream(0)
{
    memset(Themes, 0, sizeof(Themes));
}

// game.exe 0x006E7A70
void ThemeClass::Clear(void)
{
    while (Count > 0) {
        delete Themes[0];
        Count--;
        for (int i = 0; i < Count; i++)
            Themes[i] = Themes[i + 1];
    }
    if (Stream != 0) {
        Audio_Stream_Fade_Out(Stream);
        Audio_Stream_Stop(Stream);
        Audio_Stream_Destroy(Stream);
        Stream = 0;
    }
}

// game.exe 0x006E7780: one section ('$' and '#' before the sound name
// skipped). Side= is a side name (0x0046AB30: SideClass::Find_Index,
// else a new SideClass of that name).
bool ThemeClass::Fill(ThemeControl &theme, CCINIClass &ini)
{
    if (ini.Find_Section(theme.Name) == 0)
        return false;
    char sound[256];
    ini.Get_String(theme.Name, "Sound", "", sound, sizeof(sound));
    char const *start = sound;
    while (*start == '$' || *start == '#')
        start++;
    strcpy(theme.Sound, start);
    theme.Scenario = ini.Get_Int(theme.Name, "Scenario", theme.Scenario);
    theme.Normal = ini.Get_Bool(theme.Name, "Normal", theme.Normal);
    theme.Repeat = ini.Get_Bool(theme.Name, "Repeat", theme.Repeat);
    theme.Side = Read_Side(ini, theme.Name, "Side", theme.Side);
    if (theme.Normal)
        ini.Get_String(theme.Name, "Name", "", theme.UIName, sizeof(theme.UIName));
    return true;
}

// game.exe 0x006E7890: [Themes] in order, each new name a new entry; then
// the "Music Stream" (20000 ms) when audio is on.
void ThemeClass::Init(CCINIClass &ini)
{
    int keys = ini.Entry_Count("Themes");
    for (int k = 0; k < keys; k++) {
        char name[32];
        char const *entry = ini.Get_Entry("Themes", k);
        if (entry == 0 || ini.Get_String("Themes", entry, "", name, sizeof(name)) == 0)
            continue;
        ThemeControl *theme = 0;
        if (name[0] != '\0') {
            int index = Find_Index(name);
            if (index != -1)
                theme = Themes[index];
        }
        if (theme == 0) {
            if (Count >= 64)
                continue;
            theme = new ThemeControl;
            memset(theme, 0, sizeof(*theme));
            theme->Normal = true;
            theme->Side = -1;
            strcpy(theme->Name, name);
            Themes[Count++] = theme;
        }
        Fill(*theme, ini);
    }
    if (Audio_Is_Enabled()) {
        Stream = Audio_Stream_Create(AudioDevice, 20000, ScoreAttribs);
        // 0x00407FA0, 0x00407A70, 0x00407A80: the stream's name ("Music
        // Stream") and settings; not ported.
    }
    RA2Log("Theme: %d themes, music stream %s", Count, Stream != 0 ? "created" : "none");
}

// game.exe 0x006E7AF0: which WAVs exist, and their lengths.
void ThemeClass::Scan(void)
{
    if (!Music_Ready())
        return;
    for (int i = 0; i < Count; i++) {
        char path[260];
        Wav_Path(path, Themes[i]->Sound);
        CCFileClass file(path);
        Themes[i]->Available = file.Is_Available();
        if (Themes[i]->Available) {
            AudioFormat format;
            int bytes = 0;
            Audio_Format_Clear(format);
            file.Open(READ);
            if (Read_WAV_File(file, format, &bytes))
                Themes[i]->Length = (float)(Audio_Format_Bytes_To_Ms(format, bytes) / 1000);
            file.Close();
        }
    }
}

// game.exe 0x006E7C40
char const *ThemeClass::Get_Name(int index) const
{
    if ((unsigned)index < (unsigned)Count)
        return Themes[index]->Name;
    return "No theme";
}

// game.exe 0x006E8510
int ThemeClass::Find_Index(char const *name) const
{
    for (int i = 0; i < Count; i++)
        if (_stricmp(Themes[i]->Name, name) == 0)
            return i;
    return -1;
}

// game.exe 0x006E8590
void ThemeClass::Set_Volume(int volume)
{
    if (volume > 0xFE)
        volume = 0xFF;
    Volume = volume;
}

// game.exe 0x006E82D0
bool ThemeClass::Still_Playing(void)
{
    if (Stream == 0)
        return false;
    if (Fading && !Audio_Stream_Is_Fading(Stream))
        Audio_Stream_Stop(Stream);
    return Audio_Stream_Is_Playing(Stream);
}

// game.exe 0x006E8440: -3 (off) and -2 (random) always; a theme when its
// WAV exists, it is in the normal list, it belongs to the player's side
// (or to any side) and, outside a multiplayer session, the campaign has
// reached its Scenario= mission.
bool ThemeClass::Is_Available(int index) const
{
    if (index == -3 || index == -2)
        return true;
    if ((unsigned)index >= (unsigned)Count)
        return false;
    ThemeControl const *theme = Themes[index];
    if (!theme->Available || !theme->Normal)
        return false;
    if (PlayerPtr != 0 && theme->Side != -1 && PlayerPtr->Type->Side != theme->Side)
        return false;
    if (SessionType == 0 && Scen.MissionNumber < theme->Scenario)
        return false;
    return true;
}

// game.exe 0x006E8150: the length in whole seconds (ftol).
int ThemeClass::Get_Length(int index) const
{
    if ((unsigned)index < (unsigned)Count)
        return (int)Themes[index]->Length;
    return 0;
}

// game.exe 0x006E7CB0: the theme's UI name (the exe keeps the CSF text,
// the port its label; Sounddlg.cpp looks it up).
char const *ThemeClass::Get_UI_Name(int index) const
{
    if ((unsigned)index < (unsigned)Count)
        return Themes[index]->UIName;
    return 0;
}

// game.exe 0x006E7D80: the same theme again when it (or the options)
// repeat, else a random available one (shuffle; Randomizer 0x00839218)
// or the next available one.
int ThemeClass::Get_Random_Index(int last)
{
    if (last >= 0 && (Themes[last]->Repeat || IsRepeat))
        return last;
    if (IsShuffle) {
        int tries = 0, index = 0;
        do {
            index = Audio_Random_Ranged(0, Count - 1);
            if (++tries > 999)
                break;
        } while (index == last || !Is_Available(index));
        return tries == 1000 ? 0 : index;
    }
    for (int left = Count + 1; ; ) {
        last++;
        if (last >= Count)
            last = 0;
        if (--left == 0)
            return 0;
        if (Is_Available(last))
            return last;
    }
}

// game.exe 0x006E7E20
void ThemeClass::Queue(int index)
{
    if (!Music_Ready())
        return;
    Pending = index;
    if (index != -1 && index != -2 && index != Score) {
        RA2Log("Theme::QueueSong(%d)", index);
        if (Stream != 0) {
            if (Fading && !Audio_Stream_Is_Fading(Stream))
                Audio_Stream_Stop(Stream);
            if (Audio_Stream_Is_Playing(Stream)) {
                Audio_Stream_Fade_Out(Stream);
                Fading = true;
            }
        }
    }
}

// game.exe 0x006E81A0
void ThemeClass::Stop(bool fade)
{
    if (!Music_Ready() || Current == -1)
        return;
    if (fade && Stream != 0) {
        if (Fading && !Audio_Stream_Is_Fading(Stream))
            Audio_Stream_Stop(Stream);
        if (Audio_Stream_Is_Playing(Stream)) {
            RA2Log("Theme::Stop(%d) - Fading", Score);
            Audio_Stream_Fade_Out(Stream);
            Fading = true;
            Current = Score = Pending = -1;
            return;
        }
    }
    RA2Log("Theme::Stop(%d)", Score);
    if (Stream != 0)
        Audio_Stream_Stop(Stream);
    Current = Score = Pending = -1;
}

// game.exe 0x006E7EB0 (PlaySong): stops the theme playing (unless it is
// this one), then streams the theme's WAV from the archives when the CD
// is known. A repeating theme stays queued for the AI.
int ThemeClass::Play(int index)
{
    if (!Music_Ready())
        return Current;
    if (Stream != 0) {
        if (Fading && !Audio_Stream_Is_Fading(Stream))
            Audio_Stream_Stop(Stream);
        if (Audio_Stream_Is_Playing(Stream) && Score == index)
            return Current;
    }
    if (Current != -1) {
        RA2Log("Theme::Stop(%d)", Score);
        if (Stream != 0)
            Audio_Stream_Stop(Stream);
        Current = Score = Pending = -1;
    }
    Fading = false;
    if (index == -1 || index == -3)
        return Current;
    if (index >= 0 && Volume > 0) {
        Score = index;
        int cd = CDIgnored ? 0 : Theme_CD_Index();
        if (Stream == 0 || cd < 0) {
            Current = -1;
            if (Stream != 0 && cd < 0 && Pending == -1)
                Queue(index);
        } else {
            if (index < Count)
                Wav_Path(ThemePath, Themes[index]->Sound);
            Audio_Stream_Play_WAV(Stream, ThemePath, true);
            Current = index;
        }
        bool repeat = IsRepeat || (index < Count && Themes[index]->Repeat);
        RA2Log("Theme::PlaySong(%d) - %s", Score, repeat ? "Repeating" : "Playing");
        if (!repeat)
            return Current;
    }
    Pending = index;
    return Current;
}

// game.exe 0x006E7CD0 (from the audio service): when the song has ended,
// the queued one (or a random one, -2) plays.
void ThemeClass::AI(void)
{
    if (!Audio_Is_Available() || QuietMode || !MusicAllowed || Volume <= 0)
        return;
    if (Stream != 0) {
        if (Fading && !Audio_Stream_Is_Fading(Stream))
            Audio_Stream_Stop(Stream);
        if (Audio_Stream_Is_Playing(Stream))
            return;
    }
    if (Pending != -1 && Pending != -3 && !ThemeInGameHold) {
        if (Pending == -2) {
            Pending = Get_Random_Index(Score);
            RA2Log("Theme::AI(Next song = %d)", Pending);
        }
        Play(Pending);
        Pending = -2;
    }
}
