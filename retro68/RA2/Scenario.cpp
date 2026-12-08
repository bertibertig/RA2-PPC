// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// Scenario.CPP of game.exe 1.006 (Scenario.h): SavegameInformation. The
// exe reads the summary with OLE (StgOpenStorage, IPropertySetStorage::
// Open of FMTID_SummaryInformation per property, ReadMultiple); the port
// reads the same stream with RA2StgReadStream and decodes the property
// set (MS-OLEPS) field by field.

#include "FileNames.h"
#include "Scenario.h"
#include "Crate.h"  // Phase 5 finishing (skirmish-start)
#include "MapZones.h"  // m5.2
#include "Smudge.h"
#include "Terrain.h"

#include "LightConvert.h"
#include "Tactical.h"
#include "Options.h"
#include "Gscreen.h"
#include "Dsurface.h"
#include "Rules.h"
#include "Externs.h"

#include <ctype.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>  // campaign pass 3 (sscanf)

#include "Aircraft.h"
#include "Building.h"
#include "Ccfile.h"
#include "Ccini.h"
#include "Externs.h"
#include "Hdata.h"
#include "House.h"
#include "HouseAI.h"  // m5.5
#include "Infantry.h"
#include "IsometricTileType.h"
#include "Layer.h"
#include "LightSource.h"  // Phase 7
#include "Logic.h"  // m5.1
#include "Queue.h"  // m5.1
#include "LdPrgMgr.h"
#include "Map.h"
#include "Mouse.h"
#include "Movie.h"  // m6.1
#include "Multiplayer.h"
#include "Overlay.h"
#include "Parasite.h"  // Phase 7
#include "ProgressScreen.h"
#include "Session.h"
#include "Stringtable.h"
#include "Tag.h"  // m5.6
#include "Techno.h"
#include "Theater.h"
#include "Theme.h"
#include "Tiberium.h"  // m5.4
#include "Trigger.h"  // m5.6
#include "Tactical.h"  // m5.6
#include "Unit.h"
#include "ra2_platform.h"
#include "Super.h"  // m5.9

namespace {

// FMTID_SummaryInformation {F29F85E0-4FF9-1068-AB91-08002B27B3D9} as it
// is stored (0x007AFD60).
unsigned char const SummaryFormat[16] = {0xE0, 0x85, 0x9F, 0xF2, 0xF9, 0x4F, 0x68, 0x10,
                                         0xAB, 0x91, 0x08, 0x00, 0x2B, 0x27, 0xB3, 0xD9};

enum {
    VT_I2_ = 2,
    VT_I4_ = 3,
    VT_LPSTR_ = 0x1E,
    VT_LPWSTR_ = 0x1F,
    VT_FILETIME_ = 0x40
};

unsigned Le32(unsigned char const *p)
{
    return (unsigned)p[0] | ((unsigned)p[1] << 8) | ((unsigned)p[2] << 16) | ((unsigned)p[3] << 24);
}

unsigned Le16(unsigned char const *p)
{
    return (unsigned)p[0] | ((unsigned)p[1] << 8);
}

// The summary section of a property set stream.
struct PropertySet
{
    unsigned char const *Section;
    unsigned Size;
    unsigned Count;

    bool Open(unsigned char const *data, unsigned size)
    {
        Section = 0;
        if (size < 48 || Le16(data) != 0xFFFE)
            return false;
        unsigned sets = Le32(data + 24);
        for (unsigned i = 0; i < sets && 28 + i * 20 + 20 <= size; i++) {
            unsigned char const *entry = data + 28 + i * 20;
            if (memcmp(entry, SummaryFormat, 16) != 0)
                continue;
            unsigned offset = Le32(entry + 16);
            if (offset + 8 > size)
                return false;
            Section = data + offset;
            Size = Le32(Section);
            if (Size > size - offset)
                Size = size - offset;
            Count = Le32(Section + 4);
            if (8 + Count * 8 > Size)
                Count = Size < 8 ? 0 : (Size - 8) / 8;
            return true;
        }
        return false;
    }

    // The value of property `id` (its type word first), 0 when missing.
    unsigned char const *Find(unsigned id, unsigned *room) const
    {
        for (unsigned i = 0; i < Count; i++) {
            if (Le32(Section + 8 + i * 8) != id)
                continue;
            unsigned offset = Le32(Section + 8 + i * 8 + 4);
            if (offset + 4 > Size)
                return 0;
            *room = Size - offset - 4;
            return Section + offset;
        }
        return 0;
    }

    // ReadMultiple of a number (0x0065A7C0).
    void Read_Int(unsigned id, int *value) const
    {
        unsigned room;
        unsigned char const *p = Find(id, &room);
        if (p == 0)
            return;
        unsigned type = Le16(p);
        if (type == VT_I4_ && room >= 4)
            *value = (int)Le32(p + 4);
        else if (type == VT_I2_ && room >= 2)
            *value = (short)Le16(p + 4);
    }

    // ReadMultiple of a FILETIME (0x0065AF80).
    void Read_Time(unsigned id, FILETIME *value) const
    {
        unsigned room;
        unsigned char const *p = Find(id, &room);
        if (p == 0 || Le16(p) != VT_FILETIME_ || room < 8)
            return;
        value->dwLowDateTime = Le32(p + 4);
        value->dwHighDateTime = Le32(p + 8);
    }

    // ReadMultiple of a string, wide (0x0065A620) or narrow (0x0065A540;
    // the exe converts with the ANSI code page, here Latin-1).
    void Read_String(unsigned id, wchar_t *wide, char *narrow, int size) const
    {
        int length = 0;
        unsigned room;
        unsigned char const *p = Find(id, &room);
        if (p != 0 && room >= 4) {
            unsigned type = Le16(p);
            unsigned count = Le32(p + 4);
            unsigned char const *text = p + 8;
            room -= 4;
            if (type == VT_LPWSTR_) {
                for (; (unsigned)length < count && (unsigned)length * 2 + 2 <= room && length < size - 1; length++) {
                    unsigned c = Le16(text + length * 2);
                    if (c == 0)
                        break;
                    if (wide != 0)
                        wide[length] = (wchar_t)c;
                    else
                        narrow[length] = (char)(c < 0x100 ? c : '?');
                }
            } else if (type == VT_LPSTR_) {
                for (; (unsigned)length < count && (unsigned)length < room && length < size - 1; length++) {
                    unsigned c = text[length];
                    if (c == 0)
                        break;
                    if (wide != 0)
                        wide[length] = (wchar_t)c;
                    else
                        narrow[length] = (char)c;
                }
            }
        }
        if (wide != 0)
            wide[length] = 0;
        else
            narrow[length] = 0;
    }
};

} // namespace

// game.exe 0x00659240
SavegameInformation::SavegameInformation(void)
{
    InternalVersion = 0;
    Version = 0;
    Description[0] = 0;
    PlayerHouse[0] = 0;
    CampaignIndex = -1;
    ScenarioNumber = 0;
    PlayerName[0] = 0;
    ExecutableName[0] = 0;
    StartTime.dwLowDateTime = StartTime.dwHighDateTime = 0;
    PlayTime.dwLowDateTime = PlayTime.dwHighDateTime = 0;
    LastSaveTime.dwLowDateTime = LastSaveTime.dwHighDateTime = 0;
    GameType = 0;
}

// game.exe 0x00657FA0 with Read 0x00659A90 (its IPropertySetStorage
// path; the fallback over the plain stream, 0x00659DFC.., reads the
// same properties): title, subject, the versions, the three times, the
// application and author names and the three numbers 0x64..0x66.
bool SavegameInformation::ReadFromFile(char const *name)
{
    unsigned char *data = 0;
    DWORD size = 0;
    if (!RA2StgReadStream(name, "\005SummaryInformation", &data, &size))
        return false;
    PropertySet set;
    bool ok = set.Open(data, size);
    if (ok) {
        set.Read_String(2, Description, 0, 0x80);
        set.Read_String(3, PlayerHouse, 0, 0x40);
        set.Read_Int(9, &Version);
        set.Read_Int(0x10, &InternalVersion);
        set.Read_Time(0xC, &StartTime);
        set.Read_Time(0xD, &LastSaveTime);
        set.Read_Time(0xA, &PlayTime);
        set.Read_String(0x12, 0, ExecutableName, 0x40);
        set.Read_String(4, 0, PlayerName, 0x40);
        set.Read_Int(0x64, &ScenarioNumber);
        set.Read_Int(0x65, &CampaignIndex);
        set.Read_Int(0x66, &GameType);
    }
    free(data);
    return ok;
}

// ---------------------------------------------------------------------------
// ScenarioClass: the scenario start and load (milestone m4.1).

ScenarioClass Scen;

namespace {
// m6.4: the part of the constructor 0x0065B4F0 the port needs before the
// first scenario (Scen is a plain global here).
struct ScenarioConstructor {
    ScenarioConstructor(void) { Scen.MissionNumber = 1; }
} ScenarioConstructorInstance;
}
int NewINIFormat;

namespace {

// The x87 ftol of the exe: truncation toward zero.
int Ftol(double value)
{
    return (int)value;
}

// The [Basic] movie keys: Get_Movie (0x0046AC10, Movie.cpp, m6.1).

// The [Basic] Theme key: THEME.INI's index of the name.
int Get_Theme(CCINIClass &ini, char const *section, char const *entry, int defvalue)
{
    char name[0x40];
    if (ini.Get_String(section, entry, "", name, sizeof(name)) == 0)
        return defvalue;
    return Theme.Find_Index(name);
}

} // namespace

// game.exe 0x0065B830 (partial: the timers, the AllowableUnits vectors and
// the score texts are not ported)
void ScenarioClass::Init(void)
{
    // m5.4: the exe's constructor (0x0065B61E) runs SpecialClass::Init
    // 0x0068B320 once; the port's Scen has no constructor, so every clear
    // does (the readers and the multiplayer copy set it again anyway).
    Special = SPECIAL_INIT;
    NextScenario[0] = 0;
    AltNextScenario[0] = 0;
    HomeCell = WAYPOINT_HOME;
    AltHomeCell = WAYPOINT_HOME;
    UniqueID = 1000000;
    Difficulty = 1;
    CDifficulty = 1;
    ElapsedTimeStart = -1;
    // ---- campaign pass 3: game.exe 0x0065BB47..0x0065BBDA ----
    ParTime[0] = ParTime[1] = ParTime[2] = 0xE10;
    UnderParTitle[0] = 0;
    UnderParMessage[0] = 0;
    OverParTitle[0] = 0;
    OverParMessage[0] = 0;
    // ---- end ----
    // Port: the exe leaves the waypoints and variables to their readers,
    // which write all of them.
    for (int i = 0; i < WAYPOINT_COUNT; i++)
        Waypoints[i].X = Waypoints[i].Y = 0;
    for (int i = 0; i < VARIABLE_COUNT; i++) {
        Variables[i].Name[0] = 0;
        Variables[i].Value = false;
    }
    Theater = -1;
    IntroMovie = BriefMovie = WinMovie = LoseMovie = ActionMovie = PostScoreMovie = PreMapSelectMovie = -1;
    Theme = -1;
    CarryOverMoney = 0.0;
    CarryOverCap = 0;
    Percent = 0;
    ViewCell.X = ViewCell.Y = 0;
    FreeRadar = false;
    TrainCrate = false;
    TiberiumGrowthEnabled = true;
    VeinGrowthEnabled = true;
    IceGrowthEnabled = true;
    EndOfGame = false;
    TimerInherit = false;
    SkipScore = false;
    OneTimeOnly = false;
    SkipMapSelect = false;
    TruckCrate = false;
    FillSilos = false;
    TiberiumDeathToVisceroid = true;
    IgnoreGlobalAITriggers = false;
    IsAllied = true;
#if RA2_YURI
    PlayerSide = 0;  // gamemd.exe 0x00683610
#endif
    MultiplayerOnly = false;
    IsRandom = false;
    StartingDropships = 0;
    AmbientOriginal = AmbientCurrent = AmbientTarget = 100;
    Red = Green = Blue = 100;
    Ground = 100;
    Level = 0x10;
    IonAmbient = 100;
    IonGround = 100;
    IonLevel = 0x10;
    IonRed = IonGreen = IonBlue = 0;
    Unknown22E0[0] = 200;
    Unknown22E0[1] = 0xAF;
    Unknown22E0[2] = 0x96;
    Unknown22E0[3] = 0x7D;
    Unknown22F0[0] = Unknown22F0[1] = 100;
    NukeAmbientChangeRate = 1;
    InitTime = 10000;
    Stage = 0;  // campaign pass 2
    Official = false;
    // m5.6
    memset(UINameText, 0, sizeof(UINameText));
    memset(Briefing, 0, sizeof(Briefing));
    BriefingLabel[0] = 0;
    UIName[0] = 0;
    LoadMessage[0] = 0;
    LoadBriefing[0] = 0;
    BriefLoc640[0] = BriefLoc640[1] = 0;
    BriefLoc800[0] = BriefLoc800[1] = 0;
    LoadScreen640[0] = 0;
    LoadScreen800[0] = 0;
    // 0x0065BC31: a skirmish (Session.Type 5) names itself
    // "GUI:SkirmishGame" (Scen +0x940, the save dialog's default
    // description).
    if (SessionType == 5) {
        wchar_t const *text = StringTable::LoadString("GUI:SkirmishGame", 0, "D:\\Ra2\\Scenario.CPP", 0x1E6);
        int i = 0;
        for (; text != 0 && text[i] != 0 && i < 0x2C; i++)
            UINameText[i] = text[i];
        UINameText[i] = 0;
    }
}

// game.exe 0x00663240 / gamemd.exe 0x0068BD80
bool ScenarioClass::Is_Waypoint_Valid(int waypoint) const
{
    if (waypoint < 0 || waypoint >= WAYPOINT_COUNT)
        return false;
    return Waypoints[waypoint].X != 0 || Waypoints[waypoint].Y != 0;
}

// game.exe 0x00663400 / gamemd.exe 0x0068BF50
void ScenarioClass::Set_Waypoint(int waypoint, CellStruct const &cell)
{
    if (waypoint < 0 || waypoint >= WAYPOINT_COUNT)
        return;
    Waypoints[waypoint] = cell;
    Map[cell]->Flags |= 4;
}

// game.exe 0x00663280 / gamemd.exe 0x0068BDC0 (0x2BE waypoints)
void ScenarioClass::Read_Waypoints(CCINIClass &ini)
{
    for (int i = 0; i < WAYPOINT_COUNT; i++) {
        char key[20];
        wsprintfA(key, "%d", i);
        int value = ini.Get_Int("Waypoints", key, 0);
        if (value == 0) {
            Waypoints[i].X = Waypoints[i].Y = 0;
            continue;
        }
        Waypoints[i].X = (short)(value % 1000);
        Waypoints[i].Y = (short)(value / 1000);
        Map[Waypoints[i]]->Flags |= 4;
    }
}

// game.exe 0x00661980 (partial)
void ScenarioClass::Read_INI(CCINIClass &ini)
{
    static char const basic[] = "Basic";
    // m5.4: SpecialClass::Read_INI (0x0068B5A0, called first), its
    // Tiberium bits; the exe reads them only in the campaign (or with
    // 0x00A40D13 set, not ported). The other [SpecialFlags] are not
    // ported.
    if (SessionType == 0) {
        if (ini.Get_Bool("SpecialFlags", "TiberiumGrows", (Special & SPECIAL_TGROWTH) != 0))
            Special |= SPECIAL_TGROWTH;
        else
            Special &= ~(unsigned)SPECIAL_TGROWTH;
        if (ini.Get_Bool("SpecialFlags", "TiberiumSpreads", (Special & SPECIAL_TSPREAD) != 0))
            Special |= SPECIAL_TSPREAD;
        else
            Special &= ~(unsigned)SPECIAL_TSPREAD;
    }
    ini.Get_String(basic, "NextScenario", "", NextScenario, sizeof(NextScenario));
    ini.Get_String(basic, "AltNextScenario", "", AltNextScenario, sizeof(AltNextScenario));
    IntroMovie = Get_Movie(ini, basic, "Intro", IntroMovie);
    BriefMovie = Get_Movie(ini, basic, "Brief", BriefMovie);
    WinMovie = Get_Movie(ini, basic, "Win", WinMovie);
    LoseMovie = Get_Movie(ini, basic, "Lose", LoseMovie);
    ActionMovie = Get_Movie(ini, basic, "Action", ActionMovie);
    PostScoreMovie = Get_Movie(ini, basic, "PostScore", PostScoreMovie);
    PreMapSelectMovie = Get_Movie(ini, basic, "PreMapSelect", PreMapSelectMovie);
    MultiplayerOnly = ini.Get_Bool(basic, "MultiplayerOnly", MultiplayerOnly);
    TimerInherit = ini.Get_Bool(basic, "TimerInherit", TimerInherit);
    EndOfGame = ini.Get_Bool(basic, "EndOfGame", EndOfGame);
    Theme = Get_Theme(ini, basic, "Theme", Theme);
    NewINIFormat = ini.Get_Int(basic, "NewINIFormat", 0);
    CarryOverMoney = ini.Get_Double(basic, "CarryOverMoney", CarryOverMoney);
    if (CarryOverMoney > 1.0)
        CarryOverMoney = 1.0;
    CarryOverCap = ini.Get_Int(basic, "CarryOverCap", CarryOverCap);
    SkipScore = ini.Get_Bool(basic, "SkipScore", SkipScore);
    OneTimeOnly = ini.Get_Bool(basic, "OneTimeOnly", OneTimeOnly);
    SkipMapSelect = ini.Get_Bool(basic, "SkipMapSelect", SkipMapSelect);
    TruckCrate = ini.Get_Bool(basic, "TruckCrate", TruckCrate);
    TrainCrate = ini.Get_Bool(basic, "TrainCrate", TrainCrate);
    FillSilos = ini.Get_Bool(basic, "FillSilos", FillSilos);
    IgnoreGlobalAITriggers = ini.Get_Bool(basic, "IgnoreGlobalAITriggers", IgnoreGlobalAITriggers);
    Percent = ini.Get_Int(basic, "Percent", Percent);
    StartingDropships = ini.Get_Int(basic, "StartingDropships", StartingDropships);
    if (ini.Find_Entry(basic, "AllowableUnits") != 0 || ini.Find_Entry(basic, "AllowableUnitMaximums") != 0)
        RA2Log("unported: [Basic] AllowableUnits/AllowableUnitMaximums (TechnoTypeClass lists)");
    TiberiumGrowthEnabled = ini.Get_Bool(basic, "TiberiumGrowthEnabled", TiberiumGrowthEnabled);
    VeinGrowthEnabled = ini.Get_Bool(basic, "VeinGrowthEnabled", VeinGrowthEnabled);
    IceGrowthEnabled = ini.Get_Bool(basic, "IceGrowthEnabled", IceGrowthEnabled);
    TiberiumDeathToVisceroid = ini.Get_Bool(basic, "TiberiumDeathToVisceroid", TiberiumDeathToVisceroid);
    FreeRadar = ini.Get_Bool(basic, "FreeRadar", FreeRadar);
    HomeCell = ini.Get_Int(basic, "HomeCell", HomeCell);
    AltHomeCell = ini.Get_Int(basic, "AltHomeCell", AltHomeCell);
    // campaign pass 3: 0x00661770 (the local variables) and [Ranking] are read by Read_Scenario_Data.
    Call_Back();

    // [Lighting]: doubles with the current value as the default (Ground
    // and Level kept times 1000, their default the integer quotient),
    // scaled back with the x87 ftol. The Ion values default to the normal
    // ones just read.
    static char const lighting[] = "Lighting";
    AmbientOriginal = Ftol(ini.Get_Double(lighting, "Ambient", AmbientOriginal * 0.01) * 100.0);
    AmbientCurrent = AmbientOriginal;
    AmbientTarget = AmbientOriginal;
    Red = Ftol(ini.Get_Double(lighting, "Red", Red * 0.01) * 100.0);
    Green = Ftol(ini.Get_Double(lighting, "Green", Green * 0.01) * 100.0);
    Blue = Ftol(ini.Get_Double(lighting, "Blue", Blue * 0.01) * 100.0);
    Ground = Ftol(ini.Get_Double(lighting, "Ground", (double)(Ground / 1000)) * 1000.0);
    Level = Ftol(ini.Get_Double(lighting, "Level", (double)(Level / 1000)) * 1000.0);
    IonAmbient = Ftol(ini.Get_Double(lighting, "IonAmbient", AmbientOriginal * 0.01) * 100.0);
    IonRed = Ftol(ini.Get_Double(lighting, "IonRed", Red * 0.01) * 100.0);
    IonGreen = Ftol(ini.Get_Double(lighting, "IonGreen", Green * 0.01) * 100.0);
    IonBlue = Ftol(ini.Get_Double(lighting, "IonBlue", Blue * 0.01) * 100.0);
    IonGround = Ftol(ini.Get_Double(lighting, "IonGround", (double)(Ground / 1000)) * 1000.0);
    IonLevel = Ftol(ini.Get_Double(lighting, "IonLevel", (double)(Level / 1000)) * 1000.0);
    NukeAmbientChangeRate = Ftol(ini.Get_Double(lighting, "NukeAmbientChangeRate", (double)NukeAmbientChangeRate));
    Session_Loading_Progress(0x37);
    Call_Back();
    // 0x00661980: the houses of a multiplayer game; a campaign's player is
    // the [Basic] Player house (m5.6), human and the local player.
    if (SessionType != 0) {
        Create_Multiplayer_Houses();
    } else {
        char player[0x14];
        ini.Get_String(basic, "Player", "", player, sizeof(player));
        int index = HouseClass::Find_Index_By_Name(player);
        if (index == -1)
            index = 0;
        PlayerPtr = index < Houses.Count() ? Houses[index] : 0;
        if (PlayerPtr != 0) {
            PlayerPtr->IsHuman = true;
            PlayerPtr->IsPlayerControl = true;
            RA2Log("Player house: %s (%s)", PlayerPtr->IniName, PlayerPtr->Type != 0 ? PlayerPtr->Type->ID : "?");
        }
    }
    // 0x0066258B: the light converts anew for the scenario's lighting.
    if (ScenarioInit)
        Reset_Light_Converts();
}

// ---------------------------------------------------------------------------
// m5.6: the campaign start's parts of 0x0065EB40 and the fill-in 0x0065CDD0.

namespace {

// 0x0065EC5B..: MISSION.INI's section of the scenario (Scen.FileName):
// UIName, Briefing (their CSF texts), the loading screen's keys.
void Read_Mission_INI(void)
{
    CCFileClass file(MISSION_INI_NAME);
    if (!file.Is_Available()) {
        RA2Log("Read_Mission_INI: MISSION.INI not found");
        return;
    }
    CCINIClass ini;
    if (ini.Load(file, false) == 0)
        return;
    char const *section = Scen.FileName;
    Scen.UINameText[0] = 0;
    Scen.Briefing[0] = 0;
    if (ini.Find_Entry(section, "Briefing") != 0) {
        ini.Get_String(section, "Briefing", "", Scen.BriefingLabel, sizeof(Scen.BriefingLabel));
        if (Scen.BriefingLabel[0] != 0) {
            wchar_t const *text = StringTable::LoadString(Scen.BriefingLabel, 0, "D:\\Ra2\\Scenario.CPP", 0xC6C);
            int i = 0;
            for (; text != 0 && text[i] != 0 && i < 0x3FF; i++)
                Scen.Briefing[i] = text[i];
            Scen.Briefing[i] = 0;
        }
    }
    Scen.UIName[0] = 0;
    if (ini.Find_Entry(section, "UIName") != 0) {
        ini.Get_String(section, "UIName", "", Scen.UIName, sizeof(Scen.UIName));
        if (Scen.UIName[0] != 0) {
            wchar_t const *text = StringTable::LoadString(Scen.UIName, 0, "D:\\Ra2\\Scenario.CPP", 0xC78);
            int i = 0;
            for (; text != 0 && text[i] != 0 && i < 0x2C; i++)
                Scen.UINameText[i] = text[i];
            Scen.UINameText[i] = 0;
        }
    }
    Scen.LoadMessage[0] = 0;
    if (ini.Find_Entry(section, "LSLoadMessage") != 0)
        ini.Get_String(section, "LSLoadMessage", "", Scen.LoadMessage, 0x1F);
    Scen.LoadBriefing[0] = 0;
    if (ini.Find_Entry(section, "LSLoadBriefing") != 0)
        ini.Get_String(section, "LSLoadBriefing", "", Scen.LoadBriefing, 0x1F);
    Scen.BriefLoc640[0] = ini.Get_Int(section, "LS640BriefLocX", Scen.BriefLoc640[0]);
    Scen.BriefLoc640[1] = ini.Get_Int(section, "LS640BriefLocY", Scen.BriefLoc640[1]);
    Scen.BriefLoc800[0] = ini.Get_Int(section, "LS800BriefLocX", Scen.BriefLoc800[0]);
    Scen.BriefLoc800[1] = ini.Get_Int(section, "LS800BriefLocY", Scen.BriefLoc800[1]);
    Scen.LoadScreen640[0] = 0;
    if (ini.Find_Entry(section, "LS640BkgdName") != 0)
        ini.Get_String(section, "LS640BkgdName", "", Scen.LoadScreen640, sizeof(Scen.LoadScreen640));
    Scen.LoadScreen800[0] = 0;
    if (ini.Find_Entry(section, "LS800BkgdName") != 0)
        ini.Get_String(section, "LS800BkgdName", "", Scen.LoadScreen800, sizeof(Scen.LoadScreen800));
    int length = 0;
    while (Scen.Briefing[length] != 0)
        length++;
    RA2Log("MISSION.INI [%s]: UIName %s, Briefing %s (%d characters), loading %s/%s, %s/%s", section, Scen.UIName,
           Scen.BriefingLabel, length, Scen.LoadMessage, Scen.LoadBriefing, Scen.LoadScreen640, Scen.LoadScreen800);
}

// 0x0065EB40.. / 0x0065C7D0.. (gamemd.exe 0x00684620): a session's side is
// the first player node's country's (the observer -3 counts as country
// 0; without nodes the session's side choice).
int Session_Player_Side(void)
{
    int country = SessionPlayerCount > 0 ? SessionPlayers[0].Country : SessionSide;
    if (country == -3 || country < 0 || country >= HouseTypeClass::Count())
        country = 0;
    HouseTypeClass const *type = HouseTypeClass::Get(country);
    return type != 0 && type->Side > 0 ? type->Side : 0;
}

// 0x0065F3A0..: the [Basic] Player house (Americans by default) is of
// side 0.
bool Player_House_Is_Allied(CCINIClass &ini)
{
    char name[0x20];
    ini.Get_String("Basic", "Player", "Americans", name, sizeof(name));
    int index = HouseClass::Find_Index_By_Name(name);
    if (index == -1 || index >= Houses.Count())
        return false;
    HouseClass const *house = Houses[index];
    return house->Type != 0 && house->Type->Side == 0;
}

#if RA2_YURI
// gamemd.exe 0x00686B20's side: the [Basic] Player house's type's side
// index (0 when the house is unknown).
int Player_House_Side(CCINIClass &ini)
{
    char name[0x20];
    ini.Get_String("Basic", "Player", "Americans", name, sizeof(name));
    int index = HouseClass::Find_Index_By_Name(name);
    if (index == -1 || index >= Houses.Count())
        return 0;
    HouseClass const *house = Houses[index];
    return house->Type != 0 && house->Type->Side > 0 ? house->Type->Side : 0;
}
#endif

// game.exe 0x0065CDD0 (partial: the buildings' vtable +0x46C, the radar,
// the anims): a campaign's view on its home waypoint, the tags on the
// map, logic and house lists, the houses' allow-win blockers, the ore
// twinkles.
void Scenario_Fill_In(void)
{
    if (!ScenarioInit && SessionType == 0) {
        // The byte 0x00855A90 (set by 0x004B5A70 before the faction choice, not
        // ported: 0) would pick AltHomeCell.
        Scen.ViewCell = Scen.Get_Waypoint(Scen.HomeCell);
        CoordStruct view = Make_Coord(Scen.ViewCell.X * 256 + 128, Scen.ViewCell.Y * 256 + 128, 0);
        view.Z = Map.Get_Cell_Floor_Height(view);
        // RadarClass vtable +0x88 (the view centred there).
        if (TacticalMap != 0)
            TacticalMap->Set_Tactical_Position(view);
        RA2Log("Scenario fill-in: view on home waypoint %d (%d,%d), z %d, screen %d,%d -> centre %d,%d", Scen.HomeCell,
               Scen.ViewCell.X, Scen.ViewCell.Y, view.Z, TacticalClass::Coords_To_Screen(view).X,
               TacticalClass::Coords_To_Screen(view).Y, TacticalMap != 0 ? TacticalMap->Center.X : 0,
               TacticalMap != 0 ? TacticalMap->Center.Y : 0);
    }
    Attach_Scenario_Triggers();
    Scenario_Ore_Twinkle();
}

}  // namespace

// game.exe 0x0065EB40 (inferred name Read_Scenario_Data; partial)
// ---- campaign pass 3: the variables ----
// game.exe 0x00661770 (ScenarioClass::Read_Local_Variables, inferred name):
// the map's [VariableNames] entries "index=name,value": the name (first
// comma token, Scen +0x1A12 + index * 0x29, not kept by the port) and,
// when a second token exists, the initial value (atoi != 0, +0x1A3A). The
// values keep what Clear_Scenario_Triggers left (0) otherwise.
static void Read_Local_Variables(CCINIClass &ini)
{
    int count = ini.Entry_Count("VariableNames");
    if (count > VARIABLE_COUNT)
        count = VARIABLE_COUNT;
    for (int n = 0; n < count; n++) {
        char const *key = ini.Get_Entry("VariableNames", n);
        if (key == 0)
            continue;
        int i = atoi(key);
        char buffer[0x80];
        ini.Get_String("VariableNames", key, "", buffer, sizeof(buffer));
        if (i < 0 || i >= VARIABLE_COUNT)
            continue;  // the exe writes out of bounds
        strtok(buffer, ",");
        char *value = strtok(0, ",");
        if (value != 0)
            TriggerScen.LocalValues[i] = atoi(value) != 0;
    }
}

// INIClass::Get_Time (game.exe 0x00510460): "hh:mm:ss" (sscanf
// "%02d:%02d:%02d", missing fields 0) as ((h * 60 + m) * 60 + s) * 60.
static int Get_Time(CCINIClass &ini, char const *section, char const *key, int value)
{
    char buffer[0x40];
    ini.Get_String(section, key, "", buffer, sizeof(buffer));
    if (buffer[0] == 0)
        return value;
    int h = 0;
    int m = 0;
    int sec = 0;
    sscanf(buffer, "%02d:%02d:%02d", &h, &m, &sec);
    return ((h * 60 + m) * 60 + sec) * 60;
}

// game.exe 0x0066210E..0x006621E9 (Read_Scenario_Data after the local
// variables): [Ranking] ParTime* and the four texts (default the
// GUI:No... labels).
static void Read_Ranking(CCINIClass &ini)
{
    Scen.ParTime[0] = Get_Time(ini, "Ranking", "ParTimeEasy", Scen.ParTime[0]);
    Scen.ParTime[1] = Get_Time(ini, "Ranking", "ParTimeMedium", Scen.ParTime[1]);
    Scen.ParTime[2] = Get_Time(ini, "Ranking", "ParTimeHard", Scen.ParTime[2]);
    ini.Get_String("Ranking", "UnderParTitle", "GUI:NoUnderParTitle", Scen.UnderParTitle, 0x1F);
    ini.Get_String("Ranking", "UnderParMessage", "GUI:NoUnderParMessage", Scen.UnderParMessage, 0x1F);
    ini.Get_String("Ranking", "OverParTitle", "GUI:NoOverParTitle", Scen.OverParTitle, 0x1F);
    ini.Get_String("Ranking", "OverParMessage", "GUI:NoOverParMessage", Scen.OverParMessage, 0x1F);
}
// ---- end ----

static bool Read_Scenario_Data(CCINIClass &ini)
{
    // 0x0065D370 (Clear_Scenario, partial): the map's cells freed; the
    // objects, triggers, tags and the rest of the clear are not ported.
    ScenarioLoading++;
    // The objects go before the cells (their Mark up needs the map); the
    // scenario generator is off while they are deleted.
    Scen.Random.Disabled = true;
    AI_Factories_Clear();  // Phase 7 m7.4: before their limbo objects go
    while (Units.Count() > 0)
        delete Units[Units.Count() - 1];
    while (Infantry.Count() > 0)
        delete Infantry[Infantry.Count() - 1];
    while (Buildings.Count() > 0)
        delete Buildings[Buildings.Count() - 1];
    while (Aircraft.Count() > 0)
        delete Aircraft[Aircraft.Count() - 1];
    while (Terrains.Count() > 0)
        delete Terrains[Terrains.Count() - 1];
    // Phase 7: the light sources and parasites a loaded save brought.
    LightSourceClass::Clear_All();
    ParasiteClass::Clear_All();
    for (int i = 0; i < LAYER_COUNT; i++)
        Layers[i].Clear();
    Logic.Clear();
    // m5.1: the event queues, the frame counter and the exit flag start
    // anew (Clear_Scenario 0x0065D370 resets Frame).
    Unselect_All();
    Queue_Clear();
    Frame = 0;
    ExitEventProcessed = false;
    // m5.6: the triggers, tags, teams, scripts and AI triggers (before the
    // houses: the teams count on theirs).
    Clear_Scenario_Triggers();
    // m5.9: the storm, the targeting mode and the end-of-game flags.
    Ion_Storm_Clear();
    SuperTargeting = -1;
    PlayerObserving = 0;
    PlayerWins = false;
    PlayerLoses = false;
    Free_Houses();
    Scen.Random.Disabled = false;
    Map.Free_Cells();
    // ---- Phase 5 finishing (skirmish-start): the map's crate slots (Crate.cpp) ----
    Crates_Clear();
    // ---- end ----
    RA2Log("unported: the rest of the scenario clear (0x0065D370: the base nodes, the radar events, the anims)");
    RA2LogMemory("scenario cleared");  // campaign memory pass
    // 0x0065D44B: a new tactical view; 0x0065EBDB: its rect.
    delete TacticalMap;
    TacticalMap = new TacticalClass;
    TacticalMap->Set_View(TacticalRect);
    Scen.Init();
    // m5.6: 0x0065EB76: the campaign's difficulty is the options' (the
    // computer's the other end); a session's is 0x00A3D2D8 (not ported:
    // kept at 1/1).
    if (SessionType == 0) {
        Scen.Difficulty = Options.Difficulty;
        Scen.CDifficulty = 2 - Options.Difficulty;
    } else {
        RA2Log("unported: the session's difficulty (0x00A3D2D8); kept at 1/1");
    }
    Frame = 0;  // m5.6
    Scen.InitTime = ini.Get_Int("Basic", "InitTime", 10000);
    Scen.Official = ini.Get_Bool("Basic", "Official", false);
    if (SessionType == 0)
        Read_Mission_INI();  // m5.6
    LoadProgress->Draw_Screen();
    Session_Loading_Progress(3);
    RA2Log("unported: the swizzle manager reset and TacticalClass (0x006A24B0, 0x006A65A0)");

    char text[0x20];
    ini.Get_String("Map", "Theater", "", text, sizeof(text));
    TheaterType theater = Theater_From_Name(text);
    if (theater == THEATER_NONE)
        theater = THEATER_TEMPERATE;
    Init_Theater(theater);
    Session_Loading_Progress(0x1E);
    // 0x006433A0: the rules again for this scenario (every type heap
    // emptied and re-read; the images follow in the map reader's
    // Init(theater) calls). The scenario's theater is known from here on
    // (the map reader sets it again).
    Scen.Theater = theater;
    Rule.Initialize(*RuleINI);
    RA2LogMemory("rules read");  // campaign memory pass
    Session_Loading_Progress(0x1F);
    Session_Loading_Progress(0x23);
    // ---- campaign pass 3: the variables ----
    // game.exe 0x0065F385: the global variables' names come from the
    // rules' [VariableNames] (RuleINI, 0x008396D0), the whole entry, no
    // value. The map's [VariableNames] are its local variables, name and
    // initial value (0x00661770, below): ALL01's "Transport 2" starts set,
    // so "Transport Retreat 2" (event 36) fires on the first house AI.
    if (RuleINI != 0) {
        int count = RuleINI->Entry_Count("VariableNames");
        if (count > VARIABLE_COUNT)
            count = VARIABLE_COUNT;
        for (int n = 0; n < count; n++) {
            char const *key = RuleINI->Get_Entry("VariableNames", n);
            if (key == 0)
                continue;
            int i = atoi(key);
            if (i < 0 || i >= VARIABLE_COUNT)
                continue;
            RuleINI->Get_String("VariableNames", key, "", Scen.Variables[i].Name, sizeof(Scen.Variables[i].Name));
        }
    }
    Read_Local_Variables(ini);
    Read_Ranking(ini);
    // ---- end ----
    // 0x006437F0: the map's own rules overrides.
    Rule.Process(ini);
    Session_Loading_Progress(0x2D);
    // m5.6: the campaign's houses from [Houses] (0x004EBA20); the side is
    // the [Basic] Player house's (Americans by default).
    if (SessionType == 0) {
        HouseClass::Read_Scenario_Houses(ini);
        Scen.IsAllied = Player_House_Is_Allied(ini);
#if RA2_YURI
        Scen.PlayerSide = Player_House_Side(ini);  // gamemd.exe 0x00686B20
#endif
    } else {
        // 0x0065EB40 (the clear above reset the side): a session's side
        // again from the first player node before the side's art.
        int side = Session_Player_Side();
        Scen.IsAllied = side == 0;
#if RA2_YURI
        Scen.PlayerSide = side;
#endif
    }
#if RA2_YURI
    // gamemd.exe 0x00534FA0: the side index (Scen +0x34B8; 2 Yuri).
    Init_Side_Art(Scen.PlayerSide);
#else
    // 0x0051A330: the side's archives, interface art, UI.INI and the
    // sidebar's shapes (0 Allied, 1 Soviet).
    Init_Side_Art(Scen.IsAllied ? 0 : 1);
#endif
    Session_Loading_Progress(0x32);
    Scen.Read_INI(ini);
    Session_Loading_Progress(0x3A);
    // m5.6: the side again after Scen.Read_INI (the art when it changed).
    if (SessionType == 0) {
#if RA2_YURI
        int side = Player_House_Side(ini);
        if (side != Scen.PlayerSide) {
            Scen.PlayerSide = side;
            Init_Side_Art(side);
        }
        Scen.IsAllied = side == 0;
#else
        bool allied = Player_House_Is_Allied(ini);
        if (allied != Scen.IsAllied)
            Init_Side_Art(allied ? 0 : 1);
        Scen.IsAllied = allied;
#endif
    }
    RA2Log("unported: 0x0068B410 (before the teams)");
    // m5.6: team types, scripts, task forces, triggers, tags, AI triggers.
    Read_Scenario_Triggers(ini);
    Session_Loading_Progress(0x3C);
    Map.Read_INI(ini);
    Session_Loading_Progress(0x46);
    int overlays = OverlayClass::Read_INI(ini);
    Map.Iterator_Reset();
    for (CellClass *cell = Map.Iterator_Next(); cell != 0; cell = Map.Iterator_Next())
        cell->Recalc_Attributes(-1);
    // 0x0065EB40's object readers, in the exe's order: [Terrain]
    // (0x006E4260) first.
    int terrains = TerrainClass::Read_INI(ini);
    RA2Log("[Terrain]: %d placed", terrains);
    // m5.4: 0x006E9FE0 and 0x006E9520, the Tiberium growth and spread
    // heaps (after the terrain, before the units, as at 0x0065F746).
    TiberiumClass::Init_Growth();
    TiberiumClass::Init_Spread();
    UnitClass::Read_INI(ini);
    AircraftClass::Read_INI(ini);
    InfantryClass::Read_INI(ini);
    BuildingClass::Read_INI(ini);
    RA2Log("unported: the base nodes (0x0065EB40)");
    // 0x006877F0 [Smudge].
    int smudges = SmudgeClass::Read_INI(ini);
    RA2Log("[Smudge]: %d placed", smudges);
    if (SessionType != 0)
        Multiplayer_Start();
    Session_Loading_Progress(0x60);
    // m5.4: 0x0065F8CD, Scen.Special = the global Special in multiplayer.
    // The port keeps no global Special; every multiplayer start ORs 0xC0
    // into it (0x00598980, 0x0059C833, 0x005C755D), the Tiberium bits.
    if (SessionType != 0)
        Scen.Special |= SPECIAL_TGROWTH | SPECIAL_TSPREAD;
    // 0x0065F4F0: 0 around 0x0044DF40, then the count before it less one.
    int init = ScenarioLoading;
    ScenarioLoading = 0;
    RA2Log("unported: 0x0044DF40 (after the start)");
    // m5.4: the port's Multiplayer_Start (above; the exe's comes later)
    // already zeroed the count, which left it at -1 for the whole game
    // (every building placed later skipped its buildup): not below 0.
    ScenarioLoading = init > 0 ? init - 1 : 0;
    Start_Check_Log();
    RA2LogMemory("scenario read");  // campaign memory pass

    // Port: the load's summary.
    int variants = 0;
    int loaded = 0;
    for (int i = 0; i < IsoTileTypeCount; i++)
        for (IsometricTileTypeClass *tile = IsoTileTypes[i]; tile != 0; tile = tile->NextTile) {
            if (tile != IsoTileTypes[i])
                variants++;
            if (tile->Image != 0)  // not Get_Image: it would load the tile
                loaded++;
        }
    int lands[16] = {0};
    int tiled = 0;
    int cells = 0;
    Map.Iterator_Reset();
    for (CellClass *cell = Map.Iterator_Next(); cell != 0; cell = Map.Iterator_Next()) {
        cells++;
        if (cell->LandType >= 0 && cell->LandType < 16)
            lands[cell->LandType]++;
        if (cell->IsoTileTypeIndex != ISOTILE_NONE)
            tiled++;
    }
    RA2Log("Map summary: %s, theater %s, size %d,%d,%d,%d, local %d,%d,%d,%d", Scen.FileName,
           Theaters[Scen.Theater].Name, Map.MapSize.X, Map.MapSize.Y, Map.MapSize.Width,
           Map.MapSize.Height, Map.LocalSize.X, Map.LocalSize.Y, Map.LocalSize.Width,
           Map.LocalSize.Height);
    RA2Log("Map summary: %d cells (iterator), %d set by IsoMapPack5, %d with a tile, %d overlays",
           cells, Map.IsoMapPackCells, tiled, overlays);
    RA2Log("Map summary: %d tile types, %d variants, %d images loaded", IsoTileTypeCount, variants, loaded);
    RA2Log("Map summary: land types 0..11: %d %d %d %d %d %d %d %d %d %d %d %d", lands[0], lands[1],
           lands[2], lands[3], lands[4], lands[5], lands[6], lands[7], lands[8], lands[9], lands[10],
           lands[11]);
    int starts = 0;
    for (int i = 0; i < 8; i++)
        if (Scen.Is_Waypoint_Valid(i)) {
            RA2Log("Map summary: start waypoint %d at %d,%d", i, Scen.Waypoints[i].X, Scen.Waypoints[i].Y);
            starts++;
        }
    RA2Log("Map summary: %d start waypoints, view %d,%d, lighting %d %d/%d/%d ground %d level %d",
           starts, Scen.ViewCell.X, Scen.ViewCell.Y, Scen.AmbientOriginal, Scen.Red, Scen.Green,
           Scen.Blue, Scen.Ground, Scen.Level);
    return true;
}

// game.exe 0x0065E760
bool Read_Scenario_INI(char const *name)
{
    RA2Log("Read_Scenario_INI - Filename is %s", name);
    CCFileClass file(name);
    if (!file.Is_Available()) {
        RA2Log("Read_Scenario_INI: %s not found", name);
        return false;
    }
    RA2LogMemory("before the map INI");  // campaign memory pass
    CCINIClass ini;
    if (ini.Load(file, true) == 0) {
        RA2Log("Read_Scenario_INI: %s did not load", name);
        return false;
    }
    RA2LogMemory("map INI loaded");  // campaign memory pass
    return Read_Scenario_Data(ini);
}

// game.exe 0x0065C7D0 (partial: the random map generator, the message
// list and the fill-in 0x0065CDD0 / 0x0065C520 are not ported)
bool Read_Scenario(char const *name)
{
    Scen.IsLoading = true;
    // The exe takes IsRandom from the random map dialog; the generator is
    // not ported.
    Scen.IsRandom = false;
    ProgressScreen.Init(100.0, (SessionType == 0 || SessionType == 5) ? 1 : 1 + SessionAICount);
    LoadProgressManager::Create();
    ProgressScreen.Manager = LoadProgress;
    // The player's side (HouseType +0xBC; countries 0..4 Allied, 5..8
    // Soviet in RULES.INI [Countries]).
#if RA2_YURI
    // gamemd.exe 0x00684620: the first player node's country (the
    // observer -3 counts as 0) gives the side index (Scen +0x34B8: 0
    // Allied, 1 Soviet, 2 Yuri). The campaign keeps 0 here; its side
    // follows from the scenario's player house (Read_Scenario_Data).
    int side = SessionType != 0 ? Session_Player_Side() : 0;
    Scen.PlayerSide = side;
#else
    int side = (SessionType != 0 && SessionSide >= 5) ? 1 : 0;
#endif
    Scen.IsAllied = side == 0;
    LoadProgress->Side = side;
    LoadProgress->Load_Art();
    if (SessionType == 0)
        ProgressScreen.Set_Bar_Shape("SPLDBR.SHP", 0, 0);
    else
        ProgressScreen.Set_Bar_Shape("PROGBARM.SHP", 0, 0);
    int x = 0;
    int y = 0;
    LoadProgress->Bar_Position(&x, &y);
    ProgressScreen.Set_Position(x, y);
    ProgressScreen.BarFlag = SessionType != 0;
    ProgressScreen.Set_Width(LoadProgress->Bar_Width());
    if (!Read_Scenario_INI(name)) {
        RA2Log("Error - Unable to read scenario %s", name);
        Scen.IsLoading = false;
        ProgressScreen.Done();
        ProgressScreen.Manager = 0;
        LoadProgressManager::Destroy();
        return false;
    }
    RA2Log("unported: MessageListClass::Init, the rest of the scenario fill-in (0x0065CDD0, 0x0065C520)");
    // m5.6: 0x0065CDD0's view, tags and ore twinkle.
    Scenario_Fill_In();
    // m5.2: the movement zones as Start_Scenario_Rest (0x0065CDD0)
    // leaves them once every object, overlay and tree is placed
    // (MapZones.h).
    Map_Init_Zones();
    Session_Loading_Progress(100);
    for (int i = 0; i < ProgressScreen.PlayerCount; i++)
        if (ProgressScreen.Get_Percent(i) < 1.0)
            ProgressScreen.Set_Percent(i, 100.0);
    Scen.IsLoading = false;
    ProgressScreen.Done();
    ProgressScreen.Manager = 0;
    LoadProgressManager::Destroy();
    return true;
}

// game.exe 0x0065BC70 (partial: the CD checks, OptionsClass::Set and the
// display mode toggle are not ported)
bool Start_Scenario(char const *name, bool play_movies, int index)
{
    Scen.ScenarioIndex = index;
    RA2Log("\n----- Starting scnenario: %s -----\n", name);
    RA2Log("Player Count: %d", SessionType == 5 ? 1 + SessionAICount : 1);
    if (name != Scen.FileName) {
        strncpy(Scen.FileName, name, sizeof(Scen.FileName) - 1);
        Scen.FileName[sizeof(Scen.FileName) - 1] = 0;
    }
    for (char *p = Scen.FileName; *p != 0; p++)
        *p = (char)toupper((unsigned char)*p);
    RA2Log("unported: the CD checks of Start_Scenario");
    // m6.1 (0x0065BDDD): the map's [Basic] read once ahead (with its
    // digest) for the movie before the load: Intro=, else Brief=; the
    // music stops and it plays. Every caller, also the replay after a
    // lost mission.
    {
        CCFileClass file(name);
        CCINIClass ini;
        if (ini.Load(file, true) != 0) {
            int movie = Get_Movie(ini, "Basic", "Intro", -1);
            if (movie == -1)
                movie = Get_Movie(ini, "Basic", "Brief", -1);
            if (movie != -1) {
                Theme.Stop(false);
                Play_Movie(movie, true, true, true);
            }
        }
    }
    RA2Log("Reading scenario: %s", name);
    Theme.Play(Theme.Find_Index("LOADING"));
    if (!Read_Scenario(name))
        return false;
    // 0x0065BF05: a "%s.VQA" of the Brief movie's name is formatted into
    // a buffer nobody reads. 0x004A6B90 (the dropship loadout, Scenario
    // +0x2250 > 0) is not ported. With `play_movies` the Action movie
    // plays now (m6.1).
    if (play_movies)
        Play_Movie(Scen.ActionMovie, true, true, true);
    RA2Log("unported: 0x006F30F0, OptionsClass::Set (0x005D95E0)");
    // 0x0065BE1A: the hidden page black and shown; the display mode only
    // changes when the game's resolution differs (not ported: the front
    // end already runs at Options.ScreenWidth x ScreenHeight).
    HiddenSurface->Fill(0);
    GScreenClass::DoBlit(true, HiddenSurface, 0);
    if (ScreenRect.Width != Options.ScreenWidth || ScreenRect.Height != Options.ScreenHeight)
        RA2Log("unported: Set_Display_Mode (0x005434E0) to %dx%d", Options.ScreenWidth,
               Options.ScreenHeight);
    if (Scen.ElapsedTimeStart == -1)
        Scen.ElapsedTimeStart = (int)(GetTickCount() >> 4);  // campaign pass 3: SystemTimer (timeGetTime >> 4)
    if (Scen.Theme == -1)
        Theme.Stop(true);
    else
        Theme.Queue(Scen.Theme);
    // 0x0065BFE0: 0x00A40D04 (the in-game sidebar blit, not ported) and
    // GameActive set.
    GameActive = true;
    return true;
}

// ---------------------------------------------------------------------------
// m4.4: the houses, the start set-up and the check mode.

int ScenarioLoading;

// game.exe 0x0065FBB0
void Create_Multiplayer_Houses(void)
{
    // 0x0066E2D0(0) for an observer node (Country -3): a skirmish has none.
    ObserverPtr = 0;
    bool done[MAX_PLAYER_NODES];
    for (int i = 0; i < MAX_PLAYER_NODES; i++)
        done[i] = false;
    // The players in ascending colour order; the first node is the
    // local player.
    for (int n = 0; n < SessionPlayerCount; n++) {
        int pick = -1;
        int color = -1;
        for (int i = 0; i < SessionPlayerCount; i++)
            if (!done[i] && (color == -1 || SessionPlayers[i].Color < color)) {
                color = SessionPlayers[i].Color;
                pick = i;
            }
        PlayerNodeStruct &node = SessionPlayers[pick];
        done[pick] = true;
        HouseClass *house = new HouseClass(HouseTypeClass::Get(node.Country));
        // Session type 4 (WOL) takes the nick name; else "<human player>".
        memset(house->IniName, 0, sizeof(house->IniName));
        strncpy(house->IniName, "<human player>", 0x14);
        for (int i = 0; i < 0x15; i++)
            house->UIName[i] = node.Name[i];
        house->UIName[0x14] = 0;
        house->IsHuman = true;
        house->Assign_Color_And_Money(node.Color, node.Country, SessionCredits);
        house->ColorSchemeIndex = Color_Scheme_Of(node.Color);
        // 0x004F5400 / 0x004F5570: the radar colours (not ported).
        if (pick == 0) {
            PlayerPtr = house;
            house->IsPlayerControl = true;
        }
        if (node.Team == -1) {
            ObserverPtr = house;
            house->IsObserver = true;
        }
        house->TechLevel = SessionTechLevel;
        house->Set_IQ(1);
        node.House = house->ArrayIndex;
    }
    // The computer players (the slots with a country; -1 none, -3 an
    // observer slot).
    int made = 0;
    for (int slot = 0; slot < 8; slot++) {
        int country = SessionAICountry[slot];
        if (made >= SessionAICount || country == -1 || country == -3)
            continue;
        int color = SessionAIColor[slot];
        made++;
        HouseClass *house = new HouseClass(HouseTypeClass::Get(country));
        house->IsHuman = false;
        house->TechLevel = SessionTechLevel;
        house->Assign_Color_And_Money(color, country, SessionCredits);
        house->ColorSchemeIndex = Color_Scheme_Of(color);
        memset(house->IniName, 0, sizeof(house->IniName));
        strncpy(house->IniName, "Computer", 0x14);
        wchar_t const *name = StringTable::LoadString("TXT_COMPUTER", 0, "D:\\Ra2\\Scenario.CPP", 0xF6B);
        memset(house->UIName, 0, sizeof(house->UIName));
        for (int i = 0; i < 0x14 && name != 0 && name[i] != 0; i++)
            house->UIName[i] = name[i];
        // m5.5: +0x194 = Rules +0x109C (MaxIQLevels) in a multiplayer game.
        if (SessionType != 0)
            house->IQLevel2 = AIRule.MaxIQLevels;
        int iq = SessionAIType[slot];
        // With more than one human and CompEasyBonus one easier (m5.5).
        if (SessionPlayerCount > 1 && AIRule.CompEasyBonus && iq > 0)
            iq--;
        house->Set_IQ(iq);
    }
    // The map's own houses, with the LightGrey scheme.
    static char const *const own[2] = {"Neutral", "Special"};
    for (int i = 0; i < 2; i++) {
        HouseClass *house = new HouseClass(HouseTypeClass::Get(HouseTypeClass::Find_Index(own[i])));
        house->ColorSchemeIndex = Color_Scheme_Index("LightGrey", 53);
    }
    RA2Log("Create_Multiplayer_Houses: %d houses (%d players, %d computers), random draws %u",
           Houses.Count(), SessionPlayerCount, made, Scen.Random.Draws);
}

// game.exe 0x0065FFF0
void Start_Waypoints(TypeList<CellStruct> &cells)
{
    cells.Clear();
    int count = 0;
    for (int i = 0; i < 8; i++) {
        if (!Scen.Is_Waypoint_Valid(i))
            break;
        count++;
    }
    int observers = 0;
    for (int i = 0; i < SessionPlayerCount; i++)
        if (SessionPlayers[i].Team == -1)
            observers++;
    int wanted = SessionPlayerCount + SessionAICount - observers;
    if (wanted < count)
        wanted = count;
    for (int i = 0; i < count; i++) {
        cells.Add(Scen.Waypoints[i]);
        RA2Log("Multiplayer start waypoint found at cell %d,%d", Scen.Waypoints[i].X, Scen.Waypoints[i].Y);
    }
    if (cells.Count() < SessionPlayerCount + SessionAICount - observers)
        RA2Log("unported: Multiplayer start waypoint deficiency (random cells, 0x0065FFF0)");
}

namespace {

// The cell is free for `object` in Scatter_Unlimbo: no techno there, or
// infantry joins infantry.
bool Scatter_Free(TechnoClass *object, CellStruct const &cell)
{
    TechnoClass *techno = Map[cell]->Techno();
    return techno == 0 || (techno->What_Am_I() == RTTI_INFANTRY && object->What_Am_I() == RTTI_INFANTRY);
}

bool Scatter_Put(TechnoClass *object, CellStruct const &cell)
{
    CoordStruct coord = Cell_Coord(cell, 0);
    coord.Z = Map.Get_Cell_Floor_Height(coord);
    return object->Unlimbo(coord, 0);
}

// The direction offsets 0 (north, -Y) clockwise.
signed char const ScatterDX[8] = {0, 1, 1, 1, 0, -1, -1, -1};
signed char const ScatterDY[8] = {-1, -1, 0, 1, 1, 1, 0, -1};

}  // namespace

// game.exe 0x00660B60
bool Scatter_Unlimbo(TechnoClass *object, CellStruct const &cell, int start)
{
    if (Map.Coordinates_Legal(cell) && Scatter_Free(object, cell) && Scatter_Put(object, cell))
        return true;
    int xlo = Map.ArrayX;
    int xhi = Map.ArrayX + Map.ArrayWidth - 1;
    int ylo = Map.ArrayY;
    int yhi = Map.ArrayY + Map.ArrayHeight - 1;
    for (int distance = start; distance < 0x20; distance++) {
        int dir = Scen.Random.Random_Ranged(0, 7);
        for (int pass = 0; pass < 2; pass++) {
            for (int step = 0; step < 8; step++) {
                int x = cell.X + ScatterDX[dir] * distance;
                int y = cell.Y + ScatterDY[dir] * distance;
                if (x > xhi) x = xhi;
                if (x < xlo) x = xlo;
                if (y > yhi) y = yhi;
                if (y < ylo) y = ylo;
                if (pass > 0) {
                    // The second pass moves each cell by one at random.
                    int d = Scen.Random.Random_Ranged(0, 1);
                    if (Scen.Random.Random_Ranged(0, 99) < 50) {
                        x = (short)x + d;
                        if (x > xhi) x = xhi;
                    } else {
                        x = (short)x - d;
                        if (x < xlo) x = xlo;
                    }
                    d = Scen.Random.Random_Ranged(0, 1);
                    if (Scen.Random.Random_Ranged(0, 99) < 50) {
                        y = (short)y + d;
                        if (y > yhi) y = yhi;
                    } else {
                        y = (short)y - d;
                        if (y < ylo) y = ylo;
                    }
                }
                CellStruct to = Make_Cell(x, y);
                if ((to.X != cell.X || to.Y != cell.Y) && Scatter_Free(object, to) && Scatter_Put(object, to))
                    return true;
                dir = (dir + 1) & 7;
            }
        }
    }
    return false;
}

// game.exe 0x0065E8C0
void Multiplayer_Start(void)
{
    // 0x004E7150 for the computer houses when there are fewer players
    // than Rules +0x1138 and no computer player (the spare houses; not
    // ported: a skirmish has a computer player).
    if (SessionAICount < 1)
        RA2Log("unported: the spare computer houses (0x004E7150)");
    Call_Back();
    // Not while 0x00A40D13 (ScenarioInit) is set.
    if (!ScenarioInit) {
        ScenarioLoading = 0;
        MPGameModeClass *mode = SessionGameMode != 0 ? SessionGameMode : MP_Game_Mode_Or_First(SessionGameModeID);
        if (mode != 0) {
            mode->Assign_Start_Positions();
            mode->Create_Start_Units();
        } else {
            RA2Log("unported: the start without a game mode (0x00660320)");
        }
    }
    Session_Loading_Progress(0x5D);
    Call_Back();
    // ---- Phase 5 finishing (skirmish-start): the start crates (Crate.cpp) ----
    Place_Start_Crates();
    // ---- end ----
    Call_Back();
    Map.Center_Map();
    HouseClass *special = 0;
    int index = HouseTypeClass::Find_Index("Special");
    for (int i = 0; i < Houses.Count(); i++)
        if (Houses[i]->Type != 0 && Houses[i]->Type->ArrayIndex == index)
            special = Houses[i];
    for (int i = 0; i < Houses.Count(); i++) {
        HouseClass *house = Houses[i];
        // +0x5664 = the house itself; for the computer houses the AI
        // start timer (+0x5530) and money from Rules +0xE50[IQ] (not
        // ported).
        // ---- Phase 5 finishing (skirmish-start): 0x0065EA31 ----
        if (!house->IsHuman && !house->Type->MultiplayPassive)
            Computer_House_Start(house);
        // ---- end ----
        house->Type->WallOwner = !house->Type->MultiplayPassive;
        if (house != special && special != 0) {
            special->Make_Ally(house);
            house->Make_Ally(special);
        }
    }
    RA2Log("unported: the game mode's vtable +0x70/+0x74 after the start (0x0065EAF0)");
}

namespace {

void Check_Techno(char const *kind, int index, TechnoClass const *techno)
{
    CellStruct cell = techno->Get_Cell();
    RA2Log("Check: %s %d %s house %d cell %d,%d sub %d,%d z %d strength %d mission %s facing %d "
           "random %u draw %d sight %d layer %d", kind, index, techno->Name(),
           techno->House != 0 ? techno->House->ArrayIndex : -1, cell.X, cell.Y, techno->Coord.X & 0xFF,
           techno->Coord.Y & 0xFF, techno->Coord.Z, techno->Strength, Mission_Name(techno->Mission),
           techno->PrimaryFacing.Dir(), (unsigned)techno->RandomValue, techno->RandomDraw,
           techno->LastSightRange, (int)techno->InLayer);
}

}  // namespace

// Port: see Scenario.h.
void Start_Check_Log(void)
{
    char const *env = RA2GetEnv("RA2_START_CHECK");
    if (env == 0 || atoi(env) == 0)
        return;
    RA2Log("Check: seed 0x%08X, %u draws of the scenario generator", GameSeed, Scen.Random.Draws);
    for (int i = 0; i < Houses.Count(); i++) {
        HouseClass const *house = Houses[i];
        CellStruct start = Coord_Cell(house->StartCoord);
        RA2Log("Check: house %d %s ini \"%s\" human %d player %d iq %d tech %d credits %d balance %d "
               "side %d color %d scheme %d start %d,%d allies %X allymask %X timer %d",
               i, house->Type != 0 ? house->Type->ID : "?", house->IniName, house->IsHuman ? 1 : 0,
               house->IsPlayerControl ? 1 : 0, house->IQ, house->TechLevel, house->StartCredits,
               house->Balance, house->Side, house->Color, house->ColorSchemeIndex, start.X, start.Y,
               house->Allies, house->AllyMask, house->AITimerLength);
    }
    for (int i = 0; i < Units.Count(); i++)
        Check_Techno("unit", i, Units[i]);
    for (int i = 0; i < Infantry.Count(); i++)
        Check_Techno("infantry", i, Infantry[i]);
    for (int i = 0; i < Buildings.Count(); i++)
        Check_Techno("building", i, Buildings[i]);
    for (int i = 0; i < Aircraft.Count(); i++)
        Check_Techno("aircraft", i, Aircraft[i]);
    int layers[LAYER_COUNT];
    for (int i = 0; i < LAYER_COUNT; i++)
        layers[i] = Layers[i].Count();
    RA2Log("Check: %d units, %d infantry, %d buildings, %d aircraft; layers %d %d %d %d %d; logic %d",
           Units.Count(), Infantry.Count(), Buildings.Count(), Aircraft.Count(), layers[0], layers[1],
           layers[2], layers[3], layers[4], Logic.Count());
    RA2Log("Check: %d cells revealed", Map.Revealed_Count());
}
