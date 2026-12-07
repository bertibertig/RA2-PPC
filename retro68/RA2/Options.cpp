// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// OptionsClass of game.exe 1.006 (see Options.h). Load and save go
// through the RA2.INI database WinMain loaded (RA2INI, 0x00839740).
//
// The port's wchar_t is 16 bits (-fshort-wchar), so the C library's wide
// functions (wcstok, wcstol, swprintf) are not used: the NetID text is
// read and written by hand.

#include "FileNames.h"
#include "Options.h"

#include "Audio.h"
#include "Ccfile.h"
#include "Ccini.h"
#include "Dsurface.h"
#include "Externs.h"
#include "Stringtable.h"
#include "Theme.h"
#include "Vocclass.h"
#include "Vox.h"
#include "ra2_platform.h"

#include <stdio.h>
#include <string.h>

OptionsClass Options;  // 0x00A40B18

namespace {

char const *On_Off(bool value)
{
    return value ? "ON" : "OFF";
}

// The exe clamps with one compare: 1.0 and above become 1.0.
float At_Most_One(float value)
{
    return value >= 1.0f ? 1.0f : value;
}

// The fader values (0x00407080 with ftol(volume * 16384)).
void Set_Fader(AudioAttribsClass *attribs, float volume)
{
    if (attribs != 0)
        attribs->Volume.Set((int)(volume * 16384.0f));
}

// wcstok(text, L" ") + wcstol(token, NULL, 10) over a 16-bit string:
// the next number at `*cursor` (0 when there is none, as wcstol), and
// whether there was a token.
bool Next_Wide_Number(wchar_t const *&cursor, int &value)
{
    while (*cursor == L' ')
        cursor++;
    if (*cursor == 0)
        return false;
    bool negative = false;
    wchar_t const *digit = cursor;
    if (*digit == L'-' || *digit == L'+') {
        negative = *digit == L'-';
        digit++;
    }
    int number = 0;
    while (*digit >= L'0' && *digit <= L'9') {
        number = number * 10 + (*digit - L'0');
        digit++;
    }
    value = negative ? -number : number;
    while (*cursor != 0 && *cursor != L' ')
        cursor++;
    return true;
}

// Each character of the NetID text is stored inverted (a character that
// becomes 0 is stored as 0xFFFF); Load and Save use the same mapping.
void Invert_Wide(wchar_t *text)
{
    for (; *text != 0; text++) {
        *text = (wchar_t)~*text;
        if (*text == 0)
            *text = (wchar_t)0xFFFF;
    }
}

} // namespace

// game.exe 0x005D8840
OptionsClass::OptionsClass(void)
    : GameSpeed(3), Difficulty(1), ScrollMethod(0), ScrollRate(3), AutoScroll(true), DetailLevel(2),
      SidebarOnRight(true), SidebarCameoText(true), UnitActionLines(true), ShowHidden(false), ToolTips(true),
      ScreenWidth(-1), ScreenHeight(-1), StretchMovies(false), AllowHiResModes(false), AllowVRAMSidebar(false),
      SoundVolume(0.7f), VoiceVolume(1.0f), ScoreVolume(0.5f), IsScoreRepeat(false), InGameMusic(true),
      IsScoreShuffle(false), SoundLatency(9), Socket(0xFFFF), NetIDLow(-1), NetIDHigh(-1), NetCard(0),
      KeyForceMove1(0x12), KeyForceMove2(0x12), KeyForceAttack1(0x11), KeyForceAttack2(0x11), KeySelect1(0x10),
      KeySelect2(0x10), KeyQueueMove1(0x51), KeyQueueMove2(0x51)
{
    DestNet[0] = '\0';
}

// game.exe 0x005D8B00 (__fastcall this): every setting from RA2.INI,
// the current value as the default, each logged. Partial: the two calls
// at the end (0x0067B880, 0x006D79C0) are not ported.
void OptionsClass::Load_Settings(void)
{
    RA2Log("--------- Loading SUN.INI settings ---------------");
    CCINIClass &ini = RA2INI;
    GameSpeed = ini.Get_Int("Options", "GameSpeed", GameSpeed);
    RA2Log("GameSpeed = %d", GameSpeed);
    Difficulty = ini.Get_Int("Options", "Difficulty", Difficulty);
    if (Difficulty > 3)
        Difficulty = 4;
    if (Difficulty < 1)
        Difficulty = 0;
    RA2Log("Difficulty = %d", Difficulty);
    ScrollMethod = ini.Get_Int("Options", "ScrollMethod", ScrollMethod);
    RA2Log("ScrollMethod = %d", ScrollMethod);
    ScrollRate = ini.Get_Int("Options", "ScrollRate", ScrollRate);
    RA2Log("ScrollRate = %d", ScrollRate);
    AutoScroll = ini.Get_Bool("Options", "AutoScroll", AutoScroll);
    RA2Log("AutoScroll is %s", On_Off(AutoScroll));
    DetailLevel = ini.Get_Int("Options", "DetailLevel", DetailLevel);
    if (DetailLevel > 1)
        DetailLevel = 2;
    if (DetailLevel < 1)
        DetailLevel = 0;
    RA2Log("DetailLevel = %d", DetailLevel);
    SidebarOnRight = true;
    RA2Log("SideBar on %s", "RIGHT");
    SidebarCameoText = ini.Get_Bool("Options", "SidebarCameoText", SidebarCameoText);
    RA2Log("Sidebar Text is %s", On_Off(SidebarCameoText));
    UnitActionLines = ini.Get_Bool("Options", "UnitActionLines", UnitActionLines);
    RA2Log("ActionLines are %s", On_Off(UnitActionLines));
    ShowHidden = ini.Get_Bool("Options", "ShowHidden", ShowHidden);
    RA2Log("ShowHidden is %s", On_Off(ShowHidden));
    ToolTips = ini.Get_Bool("Options", "ToolTips", ToolTips);
    RA2Log("ToolTips are %s", On_Off(ToolTips));

    ScreenWidth = ini.Get_Int("Video", "ScreenWidth", ScreenWidth);
    ScreenHeight = ini.Get_Int("Video", "ScreenHeight", ScreenHeight);
    RA2Log("Resolution = %d X %d", ScreenWidth, ScreenHeight);
    StretchMovies = ini.Get_Bool("Video", "StretchMovies", StretchMovies) && AllowStretchBlits;
    RA2Log("StretchMovies is %s", On_Off(StretchMovies));
    AllowHiResModes = ini.Get_Bool("Video", "AllowHiResModes", AllowHiResModes);
    RA2Log("AllowHiRes is %s", On_Off(AllowHiResModes));
    AllowModeToggle = ini.Get_Bool("Video", "AllowModeToggle", AllowModeToggle);
    AllowVRAMSidebar = ini.Get_Bool("Video", "AllowVRAMSidebar", AllowVRAMSidebar);

    SoundVolume = At_Most_One((float)ini.Get_Double("Audio", "SoundVolume", SoundVolume));
    Set_Fader(SoundAttribs, SoundVolume);
    RA2Log("SoundVolume = %f", SoundVolume);
    VoiceVolume = At_Most_One((float)ini.Get_Double("Audio", "VoiceVolume", VoiceVolume));
    VoxClass::Set_Speech_Volume((int)(VoiceVolume * 255.0));  // 0x00715EF0
    Set_Fader(VoiceAttribs, VoiceVolume);
    RA2Log("VoiceVolume = %f", VoiceVolume);
    ScoreVolume = At_Most_One((float)ini.Get_Double("Audio", "ScoreVolume", ScoreVolume));
    Set_Fader(ScoreAttribs, ScoreVolume);
    Theme.Set_Volume((int)(ScoreVolume * 255.0));
    RA2Log("ScoreVolume = %f", ScoreVolume);
    IsScoreRepeat = ini.Get_Bool("Audio", "IsScoreRepeat", IsScoreRepeat);
    Theme.IsRepeat = IsScoreRepeat;
    RA2Log("ScoreRepeat is %s", On_Off(IsScoreRepeat));
    IsScoreShuffle = ini.Get_Bool("Audio", "IsScoreShuffle", IsScoreShuffle);
    Theme.IsShuffle = IsScoreShuffle;
    RA2Log("ScoreShuffle is %s", On_Off(IsScoreShuffle));
    InGameMusic = ini.Get_Bool("Audio", "InGameMusic", InGameMusic);

    // [Network] NetID: two numbers + 1 ("%d %d"), stored inverted.
    NetIDLow = -1;
    NetIDHigh = -1;
    wchar_t netid[200];
    ini.Get_UnicodeString("Network", "NetID", L"", netid, 200);
    if (netid[0] != 0) {
        Invert_Wide(netid);
        wchar_t const *cursor = netid;
        int value = 0;
        if (Next_Wide_Number(cursor, value)) {
            NetIDLow = value - 1;
            if (Next_Wide_Number(cursor, value))
                NetIDHigh = value - 1;
        }
    }
    if (NetIDLow < -1 || NetIDLow > 11)
        NetIDLow = -1;
    if (NetIDHigh < -1 || NetIDHigh > 11)
        NetIDHigh = -1;

    SoundLatency = (unsigned short)ini.Get_Int("Audio", "SoundLatency", SoundLatency);
    RA2Log("Emulated sound card latency default = %d", SoundLatency);
    Socket = (unsigned short)ini.Get_Int("Network", "Socket", Socket);
    NetCard = ini.Get_Int("Network", "NetCard", NetCard);
    ini.Get_String("Network", "DestNet", "", DestNet, sizeof(DestNet));
    RA2Log("--------- Complete -------------------------------");
    RA2Log("unported: 0x0067B880 and 0x006D79C0 at the end of OptionsClass::Load_Settings");
    Set_Network();
}

// game.exe 0x005D91B0 (__fastcall this): every setting into the RA2.INI
// database, which is then written to RA2.INI (CCFileClass, no digest).
void OptionsClass::Save_Settings(void)
{
    CCFileClass file(RA2_INI_NAME);
    RA2Log("Saving game settings");
    CCINIClass &ini = RA2INI;
    ini.Put_Int("Options", "GameSpeed", GameSpeed);
    ini.Put_Int("Options", "Difficulty", Difficulty);
    ini.Put_Int("Options", "ScrollMethod", ScrollMethod);
    ini.Put_Int("Options", "ScrollRate", ScrollRate);
    ini.Put_Bool("Options", "AutoScroll", AutoScroll);
    ini.Put_Int("Options", "DetailLevel", DetailLevel);
    ini.Put_Bool("Options", "SidebarCameoText", SidebarCameoText);
    ini.Put_Bool("Options", "UnitActionLines", UnitActionLines);
    ini.Put_Bool("Options", "ShowHidden", ShowHidden);
    ini.Put_Bool("Options", "ToolTips", ToolTips);
    ini.Put_Int("Video", "ScreenWidth", ScreenWidth);
    ini.Put_Int("Video", "ScreenHeight", ScreenHeight);
    ini.Put_Bool("Video", "StretchMovies", StretchMovies);
    ini.Put_Double("Audio", "SoundVolume", SoundVolume);
    ini.Put_Double("Audio", "VoiceVolume", VoiceVolume);
    ini.Put_Double("Audio", "ScoreVolume", ScoreVolume);
    ini.Put_Bool("Audio", "IsScoreRepeat", IsScoreRepeat);
    ini.Put_Bool("Audio", "IsScoreShuffle", IsScoreShuffle);
    ini.Put_Int("Audio", "SoundLatency", SoundLatency);
    ini.Put_Bool("Audio", "InGameMusic", InGameMusic);
    ini.Put_Int("Network", "Socket", Socket);
    ini.Put_Int("Network", "NetCard", NetCard);
    ini.Put_String("Network", "DestNet", DestNet);

    // swprintf(L"%d %d", NetIDLow + 1, NetIDHigh + 1), inverted.
    char narrow[32];
    sprintf(narrow, "%d %d", NetIDLow + 1, NetIDHigh + 1);
    wchar_t netid[32];
    int i = 0;
    for (; narrow[i] != '\0'; i++)
        netid[i] = (wchar_t)(unsigned char)narrow[i];
    netid[i] = 0;
    Invert_Wide(netid);
    ini.Put_UnicodeString("Network", "NetID", netid);

    ini.Save(file, false);
    Set_Network();
}

// game.exe 0x005D94D0 (inferred name, __fastcall this): hands Socket
// (+0x4000 when below it; 0x8813 for 0xFFFF) and DestNet (four "."
// numbers read with "%x") to the IPX manager 0x00A40978. Stub: the port
// has no IPX.
void OptionsClass::Set_Network(void)
{
    RA2Log("unported: IPX socket %u / destination net \"%s\" (OptionsClass 0x005D94D0, IPXManager 0x00526BA0)",
           (unsigned)Socket, DestNet);
}

// game.exe 0x005D95E0 (inferred name, __fastcall this): the audio
// settings applied again. Partial: 0x0067B880 / 0x006D79C0 at its end
// are not ported.
void OptionsClass::Set(void)
{
    SoundVolume = At_Most_One(SoundVolume);
    Set_Fader(SoundAttribs, SoundVolume);
    RA2Log("SoundVolume = %f", SoundVolume);
    VoiceVolume = At_Most_One(VoiceVolume);
    VoxClass::Set_Speech_Volume((int)(VoiceVolume * 255.0));  // 0x00715EF0
    Set_Fader(VoiceAttribs, VoiceVolume);
    RA2Log("VoiceVolume = %f", VoiceVolume);
    ScoreVolume = At_Most_One(ScoreVolume);
    Set_Fader(ScoreAttribs, ScoreVolume);
    Theme.Set_Volume((int)(ScoreVolume * 255.0));
    RA2Log("ScoreVolume = %f", ScoreVolume);
    Set_Score_Repeat(IsScoreRepeat);
    Set_Score_Shuffle(IsScoreShuffle);
}

// game.exe 0x005D8950
void OptionsClass::Set_Score_Repeat(bool on)
{
    IsScoreRepeat = on;
    Theme.IsRepeat = on;
    RA2Log("ScoreRepeat is %s", On_Off(IsScoreRepeat));
}

// game.exe 0x005D8920
void OptionsClass::Set_Score_Shuffle(bool on)
{
    IsScoreShuffle = on;
    Theme.IsShuffle = on;
    RA2Log("ScoreShuffle is %s", On_Off(IsScoreShuffle));
}

// game.exe 0x005D8980 (`feedback` is not used).
void OptionsClass::Set_Score_Volume(float volume, bool feedback)
{
    (void)feedback;
    ScoreVolume = volume < 1.0f ? volume : 1.0f;
    Set_Fader(ScoreAttribs, ScoreVolume);
    Theme.Set_Volume((int)(ScoreVolume * 255.0));
    RA2Log("ScoreVolume = %f", ScoreVolume);
}

// game.exe 0x005D89F0: with `feedback`, Rules' GenericBeep (+0x630) plays.
void OptionsClass::Set_Sound_Volume(float volume, bool feedback)
{
    SoundVolume = volume < 1.0f ? volume : 1.0f;
    Set_Fader(SoundAttribs, SoundVolume);
    if (feedback)
        Play_Rules_Sound(0x630, 0x2000, 1.0f);
    RA2Log("SoundVolume = %f", SoundVolume);
}

// game.exe 0x005D8A70: with `feedback`, Rules +0x630 plays at the new
// voice volume.
void OptionsClass::Set_Voice_Volume(float volume, bool feedback)
{
    VoiceVolume = volume < 1.0f ? volume : 1.0f;
    VoxClass::Set_Speech_Volume((int)(VoiceVolume * 255.0));  // 0x00715EF0
    Set_Fader(VoiceAttribs, VoiceVolume);
    if (feedback)
        Play_Rules_Sound(0x630, 0x2000, VoiceVolume);
    RA2Log("VoiceVolume = %f", VoiceVolume);
}

// The movies of the "Videos abspielen" list (0x007E8248 intro; Allied
// 0x007E8258, Soviet 0x007E82F8, one per mission, each table ending with
// an empty entry).
static MovieListEntry const IntroMovie = {"A00_F00E", "Name:IntroMovie", -1};
static MovieListEntry const AlliedMovies[] = {
    {"A01_F00e", "Name:All01", 0}, {"A02_F00e", "Name:All02", 0}, {"A03_F00e", "Name:All03", 0},
    {"A04_F00e", "Name:All04", 0}, {"A05_F00e", "Name:All05", 0}, {"A06_F00e", "Name:All06", 0},
    {"A07_F00e", "Name:All07", 0}, {"A08_F00e", "Name:All08", 0}, {"A09_F00e", "Name:All09", 0},
    {"A10_F00e", "Name:All10", 0}, {"A11_F00e", "Name:All11", 0}, {"A12_F00e", "Name:All12", 0},
    {0, 0, 0}};
static MovieListEntry const SovietMovies[] = {
    {"S01_F00e", "Name:Sov01", 1}, {"S02_F00e", "Name:Sov02", 1}, {"S03_F00e", "Name:Sov03", 1},
    {"S04_F00e", "Name:Sov04", 1}, {"S05_F00e", "Name:Sov05", 1}, {"S06_F00e", "Name:Sov06", 1},
    {"S07_F00e", "Name:Sov07", 1}, {"S08_F00e", "Name:Sov08", 1}, {"S09_F00e", "Name:Sov09", 1},
    {"S10_F00e", "Name:Sov10", 1}, {"S11_F00e", "Name:Sov11", 1}, {"S12_F00e", "Name:Sov12", 1},
    {0, 0, 0}};

// One line: the label's text (0x4CD, the wide-text add of the owner-drawn
// list box) with the entry as its item data.
static void Add_Movie_Line(HWND listbox, MovieListEntry const *entry)
{
    wchar_t const *text = StringTable::LoadString(entry->Label, 0, "D:\\Ra2\\Options.CPP", 0x4E0);
    LRESULT index = SendMessageA(listbox, 0x4CD, 0, (LPARAM)text);
    if (index != -1)
        SendMessageA(listbox, LB_SETITEMDATA, (WPARAM)index, (LPARAM)entry);
}

// game.exe 0x005DA470: the intro, then the Soviet movies up to +0x40 and
// the Allied ones up to +0x44.
void OptionsClass::Fill_Movie_List(HWND listbox) const
{
    if (IntroMovie.Name != 0 && IntroMovie.Label != 0)
        Add_Movie_Line(listbox, &IntroMovie);
    MovieListEntry const *tables[2] = {SovietMovies, AlliedMovies};
    int const lasts[2] = {NetIDLow, NetIDHigh};
    for (int t = 0; t < 2; t++) {
        if (lasts[t] < 0)
            continue;
        int count = lasts[t] + 1;
        for (MovieListEntry const *entry = tables[t]; entry->Name != 0 && count > 0; entry++, count--) {
            if (entry->Label != 0)
                Add_Movie_Line(listbox, entry);
        }
    }
}
