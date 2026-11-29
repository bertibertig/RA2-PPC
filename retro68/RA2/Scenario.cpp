// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// Scenario.CPP of game.exe 1.006 (Scenario.h): SavegameInformation. The
// exe reads the summary with OLE (StgOpenStorage, IPropertySetStorage::
// Open of FMTID_SummaryInformation per property, ReadMultiple); the port
// reads the same stream with RA2StgReadStream and decodes the property
// set (MS-OLEPS) field by field.

#include "Scenario.h"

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

#include "Ccfile.h"
#include "Ccini.h"
#include "Externs.h"
#include "IsometricTileType.h"
#include "LdPrgMgr.h"
#include "Map.h"
#include "Mouse.h"
#include "Overlay.h"
#include "ProgressScreen.h"
#include "Session.h"
#include "Theater.h"
#include "Theme.h"
#include "ra2_platform.h"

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
int NewINIFormat;

namespace {

// The x87 ftol of the exe: truncation toward zero.
int Ftol(double value)
{
    return (int)value;
}

// The [Basic] movie keys: the exe looks the name up in the movie list
// (0x00A71054), which is not ported; a named movie is logged and stays -1.
int Get_Movie(CCINIClass &ini, char const *section, char const *entry, int defvalue)
{
    char name[0x40];
    if (ini.Get_String(section, entry, "", name, sizeof(name)) == 0)
        return defvalue;
    RA2Log("unported: [%s] %s=%s (the movie list)", section, entry, name);
    return defvalue;
}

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
    NextScenario[0] = 0;
    AltNextScenario[0] = 0;
    HomeCell = WAYPOINT_HOME;
    AltHomeCell = WAYPOINT_HOME;
    UniqueID = 1000000;
    Difficulty = 1;
    CDifficulty = 1;
    ElapsedTimeStart = -1;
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
    Official = false;
    // Session.Type 5: Scen +0x940 = the CSF label of Scenario.CPP line
    // 0x1E6 (the skirmish's name; not kept).
}

// game.exe 0x00663240
bool ScenarioClass::Is_Waypoint_Valid(int waypoint) const
{
    if (waypoint < 0 || waypoint >= WAYPOINT_COUNT)
        return false;
    return Waypoints[waypoint].X != 0 || Waypoints[waypoint].Y != 0;
}

// game.exe 0x00663400
void ScenarioClass::Set_Waypoint(int waypoint, CellStruct const &cell)
{
    if (waypoint < 0 || waypoint >= WAYPOINT_COUNT)
        return;
    Waypoints[waypoint] = cell;
    Map[cell]->Flags |= 4;
}

// game.exe 0x00663280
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
    RA2Log("unported: ScenarioClass::Read_INI 0x00661770 and [Ranking] (ParTime*, the score texts)");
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
    RA2Log("unported: the player's house set-up after [Lighting] (0x0065FBB0 for the skirmish)");
    // 0x0066258B: the light converts anew for the scenario's lighting.
    if (ScenarioInit)
        Reset_Light_Converts();
}

// game.exe 0x0065EB40 (inferred name Read_Scenario_Data; partial)
static bool Read_Scenario_Data(CCINIClass &ini)
{
    // 0x0065D370 (Clear_Scenario, partial): the map's cells freed; the
    // objects, triggers, tags and the rest of the clear are not ported.
    Map.Free_Cells();
    RA2Log("unported: the rest of the scenario clear (0x0065D370: objects, triggers, tags, logic)");
    // 0x0065D44B: a new tactical view; 0x0065EBDB: its rect.
    delete TacticalMap;
    TacticalMap = new TacticalClass;
    TacticalMap->Set_View(TacticalRect);
    Scen.Init();
    RA2Log("unported: the session's difficulty (0x00A3D2D8); kept at 1/1");
    Scen.InitTime = ini.Get_Int("Basic", "InitTime", 10000);
    Scen.Official = ini.Get_Bool("Basic", "Official", false);
    if (SessionType == 0)
        RA2Log("unported: MISSION.INI (the campaign)");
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
    Session_Loading_Progress(0x1F);
    Session_Loading_Progress(0x23);
    for (int i = 0; i < VARIABLE_COUNT; i++) {
        char key[16];
        wsprintfA(key, "%d", i);
        char value[0x40];
        if (ini.Get_String("VariableNames", key, "", value, sizeof(value)) == 0)
            continue;
        char *comma = strchr(value, ',');
        if (comma != 0) {
            *comma = 0;
            Scen.Variables[i].Value = atoi(comma + 1) != 0;
        }
        strncpy(Scen.Variables[i].Name, value, sizeof(Scen.Variables[i].Name) - 1);
        Scen.Variables[i].Name[sizeof(Scen.Variables[i].Name) - 1] = 0;
    }
    // 0x006437F0: the map's own rules overrides.
    Rule.Process(ini);
    Session_Loading_Progress(0x2D);
    // 0x0051A330: the side's archives, interface art, UI.INI and the
    // sidebar's shapes (0 Allied, 1 Soviet).
    Init_Side_Art(Scen.IsAllied ? 0 : 1);
    Session_Loading_Progress(0x32);
    Scen.Read_INI(ini);
    Session_Loading_Progress(0x3A);
    RA2Log("unported: houses, teams, triggers, tags, AI triggers (0x0068B410 and the rest)");
    Session_Loading_Progress(0x3C);
    Map.Read_INI(ini);
    Session_Loading_Progress(0x46);
    int overlays = OverlayClass::Read_INI(ini);
    Map.Iterator_Reset();
    for (CellClass *cell = Map.Iterator_Next(); cell != 0; cell = Map.Iterator_Next())
        cell->Recalc_Attributes(-1);
    RA2Log("unported: smudges, terrain, units, infantry, structures, aircraft, the houses' start "
           "positions (0x0065E8C0)");
    Session_Loading_Progress(0x60);

    // Port: the load's summary.
    int variants = 0;
    int loaded = 0;
    for (int i = 0; i < IsoTileTypeCount; i++)
        for (IsometricTileTypeClass *tile = IsoTileTypes[i]; tile != 0; tile = tile->NextTile) {
            if (tile != IsoTileTypes[i])
                variants++;
            if (tile->Get_Image() != 0)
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
    CCINIClass ini;
    if (ini.Load(file, true) == 0) {
        RA2Log("Read_Scenario_INI: %s did not load", name);
        return false;
    }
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
    int side = (SessionType != 0 && SessionSide >= 5) ? 1 : 0;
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
    RA2Log("unported: MessageListClass::Init, the scenario fill-in (0x0065CDD0, 0x0065C520)");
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

// game.exe 0x0065BC70 (partial: the CD checks, the briefing movie,
// OptionsClass::Set and the display mode toggle are not ported)
bool Start_Scenario(char const *name, int index)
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
    RA2Log("Reading scenario: %s", name);
    Theme.Play(Theme.Find_Index("LOADING"));
    if (!Read_Scenario(name))
        return false;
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
        Scen.ElapsedTimeStart = (int)GetTickCount();
    if (Scen.Theme == -1)
        Theme.Stop(true);
    else
        Theme.Queue(Scen.Theme);
    return true;
}
