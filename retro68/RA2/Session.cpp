// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// SessionClass of game.exe 1.006 (see Session.h).

#include "Session.h"

#include "ProgressScreen.h"
#include "Scenario.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <windows.h>

#include "Audio.h"
#include "Ccfile.h"
#include "Ccini.h"
#include "Xstraw.h"
#include "Externs.h"
#include "Hdata.h"
#include "Mixfile.h"
#include "Multiplayer.h"
#include "Stringtable.h"
#include "Widestr.h"
#include "ra2_platform.h"

bool SendDelay = false;          // 0x00A40188
int PortNumberOverride = 0;      // 0x00A4025C
int SessionType = 0;             // 0x00A3D298
char PlayerHandle[0x14];         // 0x00A3D3A0 (Session +0x108)
GamePrefsStruct SkirmishPrefs;   // 0x00A3D3D4 (Session +0x13C)
MPGameModeClass *SessionGameMode = 0;  // 0x00A3D29C
int SessionGameModeID = 0;          // 0x00A3D2B0
int SessionScenarioIndex = 0;       // 0x00A3D2B4
int SessionAICount = 0;             // 0x00A3D2D4
int SessionAIType[8];               // 0x00A3D2DC
int SessionAICountry[8];            // 0x00A3D2FC
int SessionAIColor[8];              // 0x00A3D31C
wchar_t ScenarioDescription[0x2C];  // 0x00A3D342
char ScenarioFile[0x202];           // 0x00A3D8F0
char ScenarioDigest[0x22];          // 0x00A3DAF2
int ScenarioFileSize = 0;           // 0x00A3DB14
bool ScenarioOfficial = false;      // 0x00A3DB18
int ScenarioMaxPlayers = 0;         // 0x00A3DB1C
int SessionColor = 0, SessionColorEx = -1, SessionSide = 0, SessionSideEx = -1;
int SessionColorCopy = 0, SessionColorExCopy = -1, SessionSideCopy = 0, SessionSideExCopy = -1;

namespace {

char const kSessionFile[] = "D:\\Ra2\\Session.CPP";

int const kMaxMaps = 256;
MultiMission *Maps[kMaxMaps];
int MapCount = 0;

void Add_Map(MultiMission *map)
{
    if (MapCount < kMaxMaps)
        Maps[MapCount++] = map;
    else
        delete map;
}

// The [MultiMaps] entries of one loaded .PKT: each value names a section
// of the same INI. `addon`: an add-on map pack's description gets its
// player count (0x00670EDC..).
void Read_Multi_Maps(CCINIClass &ini, bool addon)
{
    int count = ini.Entry_Count("MultiMaps");
    for (int i = 0; i < count; i++) {
        char section[0x40];
        if (ini.Get_String("MultiMaps", ini.Get_Entry("MultiMaps", i), "", section, sizeof(section)) == 0)
            continue;
        MultiMission *map = new MultiMission(ini, section);
        if (addon) {
            // " (2)" or " (2-4)"; a description too long for that is
            // replaced by line 0xB0A's text.
            wchar_t players[0x20];
            if (map->MinPlayers == map->MaxPlayers) {
                int const values[3] = {'(', map->MinPlayers, ')'};
                Wide_Format(players, 0x20, L"%c%d%c", values, 3);
            } else {
                int const values[4] = {'(', map->MinPlayers, map->MaxPlayers, ')'};
                Wide_Format(players, 0x20, L"%c%d-%d%c", values, 4);
            }
            int length = Wide_Len(map->Description);
            wchar_t text[0x60];
            Wide_Cpy(text, map->Description);
            Wide_Ncat(text, L" ", 0x2C - length);
            Wide_Ncat(text, players, 0x2C - (length + 1));
            if (Wide_Len(text) >= 0x2C) {
                wchar_t const *fallback = StringTable::LoadString("TXT_NO_NAME", 0, kSessionFile, 0xB0A);
                Wide_Ncpy(map->Description, fallback, 0x2B);
                map->Description[0x2B] = 0;
            } else {
                Wide_Ncpy(map->Description, text, 0x2C);
                map->Description[0x2B] = 0;
            }
        }
        Add_Map(map);
    }
}

// FindFirstFileA's name of a match (the short name when there is one).
char const *Found_Name(WIN32_FIND_DATAA const &found)
{
    return found.cAlternateFileName[0] != 0 ? found.cAlternateFileName : found.cFileName;
}

} // namespace

// game.exe 0x00671670. Partial: the CD list (CD=) is not kept.
MultiMission::MultiMission(CCINIClass &ini, char const *section) :
    Official(true),
    MinPlayers(2),
    MaxPlayers(4),
    GameModeCount(0)
{
    Description[0] = 0;
    strcpy(Digest, "No Digest");
    ScenarioFile[0] = 0;
    if (section == 0)
        return;
    strncpy(ScenarioFile, section, sizeof(ScenarioFile) - 5);
    ScenarioFile[sizeof(ScenarioFile) - 5] = 0;
    strcat(ScenarioFile, ".MAP");
    if (ini.Is_Present(section, "DescriptionText")) {
        char text[0x2C];
        ini.Get_String(section, "DescriptionText", "", text, sizeof(text));
        // game.exe 0x006FA0C0: the bytes as characters.
        int i = 0;
        for (; text[i] != 0 && i < 0x2B; i++)
            Description[i] = (unsigned char)text[i];
        Description[i] = 0;
    } else {
        // game.exe 0x0050F010 (inferred name INIClass::Get_CSF_String): the
        // value is a CSF label.
        char label[0x400];
        ini.Get_String(section, "Description", "", label, sizeof(label));
        wchar_t const *text = StringTable::LoadString(label, 0, "D:\\Ra2\\Ini.CPP", 0x723);
        int i = 0;
        for (; text != 0 && text[i] != 0 && i < 0x2B; i++)
            Description[i] = text[i];
        Description[i] = 0;
    }
    MinPlayers = ini.Get_Int(section, "MinPlayers", MinPlayers);
    MaxPlayers = ini.Get_Int(section, "MaxPlayers", MaxPlayers);
    char modes[0x200];
    if (ini.Get_String(section, "GameMode", "", modes, sizeof(modes)) > 0) {
        char *token = strtok(modes, ",");
        while (token != 0 && GameModeCount < 8) {
            while (*token == ' ' || *token == '\t')
                token++;
            int length = (int)strlen(token);
            while (length > 0 && (token[length - 1] == ' ' || token[length - 1] == '\t'))
                token[--length] = 0;
            strncpy(GameModes[GameModeCount], token, sizeof(GameModes[0]) - 1);
            GameModes[GameModeCount][sizeof(GameModes[0]) - 1] = 0;
            GameModeCount++;
            token = strtok(0, ",");
        }
    }
    CCFileClass file(ScenarioFile);
    if (!file.Is_Available()) {
        RA2Log("Unable to locate scenario %s - No digest info will be available", ScenarioFile);
        return;
    }
    if (!file.Open())
        return;
    // The map's last 100 bytes hold its [Digest].
    file.Seek(-100, SEEK_END);
    char tail[0x80];
    memset(tail, 0, sizeof(tail));
    file.Read(tail, 100);
    file.Close();
    if (strstr(tail, "[Digest]") == 0)
        return;
    BufferStraw straw(tail, 100);
    CCINIClass digest;
    digest.Load(straw, false);
    char value[0x80];
    if (digest.Get_String("Digest", "1", 0, value, sizeof(value)) == 0)
        strcpy(Digest, "No Digest");
    else {
        strncpy(Digest, value, 0x20);
        Digest[0x1F] = 0;
    }
}

// game.exe 0x006720C0
bool MultiMission::Is_Random_Map(void) const
{
    return _stricmp(ScenarioFile, "RandMap.Sed") == 0;
}

// game.exe 0x006720E0 (the string compare 0x0076DA00 is case-sensitive).
bool MultiMission::Allows_Mode(char const *filter) const
{
    if (GameModeCount == 0)
        return strcmp(filter, "standard") == 0;
    for (int i = 0; i < GameModeCount; i++)
        if (strcmp(GameModes[i], filter) == 0)
            return true;
    return false;
}

int MultiMissionCount(void)
{
    return MapCount;
}

MultiMission *MultiMissionAt(int index)
{
    return index >= 0 && index < MapCount ? Maps[index] : 0;
}

MultiMission *const *MultiMissionList(void)
{
    return Maps;
}

// The scenario lists: game.exe reads MISSIONS.PKT, the other *.PKT and
// the map packs *.MMX; gamemd.exe (0x00699970) MISSIONSMD.PKT, the other
// *.PKT and the packs *.YRO (not *.MMX), then the loose maps *.YRM.
#if RA2_YURI
#define MISSIONS_PKT_NAME "MISSIONSMD.PKT"
#define MAP_PACK_PATTERN  "*.YRO"
#define MAP_PACK_SKIP     "MISSIONS.YRO"
#define MAP_PACK_NO_PKT   "Can't see .pkt inside .yro!"
#else
#define MISSIONS_PKT_NAME "MISSIONS.PKT"
#define MAP_PACK_PATTERN  "*.MMX"
#define MAP_PACK_SKIP     "MISSIONS.MMX"
#define MAP_PACK_NO_PKT   "Can't see .pkt inside .mmx"
#endif

// game.exe 0x00670C50 / gamemd.exe 0x00699970
void Session_Read_Scenario_Descriptions(void)
{
    for (int i = 0; i < MapCount; i++)
        delete Maps[i];
    MapCount = 0;
    {
        CCFileClass file(MISSIONS_PKT_NAME);
        if (file.Is_Available()) {
            CCINIClass ini;
            ini.Load(file, false);
            Read_Multi_Maps(ini, false);
        }
    }
    WIN32_FIND_DATAA found;
    HANDLE handle = FindFirstFileA("*.PKT", &found);
    if (handle != INVALID_HANDLE_VALUE) {
        do {
            if ((found.dwFileAttributes & 0x116) != 0)
                continue;
            char const *name = Found_Name(found);
            if (_stricmp(name, MISSIONS_PKT_NAME) == 0)
                continue;
            CCFileClass file(name);
            CCINIClass ini;
            ini.Load(file, false);
            Read_Multi_Maps(ini, false);
        } while (FindNextFileA(handle, &found));
        FindClose(handle);
    }
    // The map packs: each *.MMX is mounted as a MIX (kept in the list
    // 0x00837480 for the rest of the run) and its <name>.PKT read.
    handle = FindFirstFileA(MAP_PACK_PATTERN, &found);
    if (handle != INVALID_HANDLE_VALUE) {
        do {
            if ((found.dwFileAttributes & 0x116) != 0)
                continue;
            char const *name = Found_Name(found);
            if (_stricmp(name, MAP_PACK_SKIP) == 0)
                continue;
            int length = (int)strlen(name);
            char pkt[MAX_PATH];
            if (length < 4 || length + 1 > (int)sizeof(pkt))
                continue;
            new MixFileClass(name, &FastKey);
            memcpy(pkt, name, (size_t)(length - 3));
            strcpy(pkt + length - 3, "PKT");
            CCFileClass file(pkt);
            if (!file.Is_Available()) {
                RA2Log(MAP_PACK_NO_PKT);
                continue;
            }
            CCINIClass ini;
            ini.Load(file, false);
            Read_Multi_Maps(ini, true);
        } while (FindNextFileA(handle, &found));
        FindClose(handle);
    }
#if RA2_YURI
    RA2Log("unported: the loose maps *.YRM (gamemd.exe 0x0069A002)");
#endif
    RA2Log("Session: %d multiplayer maps", MapCount);
}

// game.exe 0x0066EDB0
void Session_One_Time_Init(void)
{
    Session_Read_Scenario_Descriptions();
    DWORD id = timeGetTime();
    RA2Log("unported: the session's network managers (0x00482C80, 0x0062A340)");
    RA2Log("Session one time init. UniqueID is %08x", (unsigned)id);
}

// game.exe 0x00672810
void Session_Reset_AI_Players(void)
{
    SessionAICount = 0;
    for (int i = 0; i < 8; i++) {
        SessionAICountry[i] = -1;
        SessionAIColor[i] = -1;
    }
}

// game.exe 0x00672A30
void Session_Set_Side(int side, bool pick)
{
    if (side == -2) {
        if (!pick)
            SessionSide = 0;
        else {
            int index;
            HouseTypeClass *house;
            do {
                index = Audio_Random_Ranged(0, HouseTypeClass::Count() - 1);
                house = HouseTypeClass::Get(index);
            } while (!house->Multiplay || house->MultiplayPassive);
            SessionSide = index;
        }
        SessionSideEx = -2;
    } else {
        SessionSide = side;
        SessionSideEx = -1;
    }
    SessionSideCopy = SessionSide;
    SessionSideExCopy = SessionSideEx;
}

// game.exe 0x00672AE0. Partial: the network players' colours (the IPX
// entries 0x00A3FA80, Session +0x27E8) are not ported; a skirmish has
// none.
void Session_Set_Color(int color, bool pick)
{
    if (color == -2) {
        if (!pick)
            SessionColor = 0;
        else {
            int choice;
            bool taken;
            do {
                choice = Audio_Random_Ranged(0, 7);
                taken = false;
                for (int i = 0; i < 8; i++)
                    if (SessionAIColor[i] == choice)
                        taken = true;
            } while (taken);
            SessionColor = choice;
        }
        SessionColorEx = -2;
    } else {
        SessionColor = color;
        SessionColorEx = -1;
    }
    SessionColorCopy = SessionColor;
    SessionColorExCopy = SessionColorEx;
}

MPDialogSettingsStruct MPDialogSettings = {0, 10000, 10000, 100, 1, 10, 10, 3, false, false, false, true, false};

void Rules_Read_Multiplayer_Dialog_Settings(CCINIClass &ini)
{
    // game.exe 0x0064B690: each key keeps the current value when absent.
    char const *section = "MultiplayerDialogSettings";
    MPDialogSettingsStruct &s = MPDialogSettings;
    if (!ini.Is_Present(section))
        return;
    s.MinMoney = ini.Get_Int(section, "MinMoney", s.MinMoney);
    s.Money = ini.Get_Int(section, "Money", s.Money);
    s.MaxMoney = ini.Get_Int(section, "MaxMoney", s.MaxMoney);
    s.MoneyIncrement = ini.Get_Int(section, "MoneyIncrement", s.MoneyIncrement);
    s.MinUnitCount = ini.Get_Int(section, "MinUnitCount", s.MinUnitCount);
    s.UnitCount = ini.Get_Int(section, "UnitCount", s.UnitCount);
    s.MaxUnitCount = ini.Get_Int(section, "MaxUnitCount", s.MaxUnitCount);
    s.GameSpeed = ini.Get_Int(section, "GameSpeed", s.GameSpeed);
    s.Crates = ini.Get_Bool(section, "Crates", s.Crates);
    s.ShortGame = ini.Get_Bool(section, "ShortGame", s.ShortGame);
    s.SuperWeaponsAllowed = ini.Get_Bool(section, "SuperWeaponsAllowed", s.SuperWeaponsAllowed);
    s.BuildOffAlly = ini.Get_Bool(section, "BuildOffAlly", s.BuildOffAlly);
    s.MCVRedeploys = ini.Get_Bool(section, "MCVRedeploys", s.MCVRedeploys);
    RA2Log("unported: the other [MultiplayerDialogSettings] keys (TechLevel, AIDifficulty, AIPlayers, Bases, "
           "FogOfWar, ...; 0x0064B690)");
}

// game.exe 0x0046C880 (inferred name): "a,b,c" into three integers; each
// keeps its value when the entry or its field is missing.
static void Read_Three_Ints(CCINIClass &ini, char const *section, char const *entry, int &a, int &b, int &c)
{
    char buffer[0x200];
    if (ini.Get_String(section, entry, "", buffer, sizeof(buffer)) == 0)
        return;
    char *token = strtok(buffer, ",");
    if (token != 0)
        a = atoi(token);
    token = strtok(0, ",");
    if (token != 0)
        b = atoi(token);
    token = strtok(0, ",");
    if (token != 0)
        c = atoi(token);
}

void Read_Game_Prefs(GamePrefsStruct &prefs, CCINIClass &ini, char const *section, int other, int first)
{
    // The default GameMode is the ID (+0x28) of the default mode
    // 0x005B6EC0; MPGameModeClass is not ported, 1 (Schlacht) stands in.
    prefs.GameMode = ini.Get_Int(section, "GameMode", 1);
    prefs.ScenIndex = ini.Get_Int(section, "ScenIndex", 0);
    prefs.GameSpeed = ini.Get_Int(section, "GameSpeed", MPDialogSettings.GameSpeed);
    prefs.Credits = ini.Get_Int(section, "Credits", MPDialogSettings.Money);
    prefs.UnitCount = ini.Get_Int(section, "UnitCount", MPDialogSettings.UnitCount);
    prefs.ShortGame = ini.Get_Bool(section, "ShortGame", MPDialogSettings.ShortGame);
    prefs.SuperWeaponsAllowed = ini.Get_Bool(section, "SuperWeaponsAllowed", MPDialogSettings.SuperWeaponsAllowed);
    prefs.BuildOffAlly = ini.Get_Bool(section, "BuildOffAlly", MPDialogSettings.BuildOffAlly);
    prefs.MCVRepacks = ini.Get_Bool(section, "MCVRepacks", MPDialogSettings.MCVRedeploys);
    prefs.CratesAppear = ini.Get_Bool(section, "CratesAppear", MPDialogSettings.Crates);
    for (int slot = 0; slot < 7; slot++) {
        char entry[16];
        sprintf(entry, "Slot%02d", slot + 1);
        int type = slot == 0 ? first : other;
        int country = -2;
        int color = -2;
        Read_Three_Ints(ini, section, entry, type, country, color);
        prefs.SlotType[slot] = type;
        prefs.SlotCountry[slot] = country;
        prefs.SlotColor[slot] = color;
    }
}

// game.exe 0x0046AA00 (inferred name, Object.cpp): a house type by name
// (HouseTypeClass::Find_Or_Make), `defvalue` when the entry is empty.
static int Get_House_Type(CCINIClass &ini, char const *section, char const *entry, int defvalue)
{
    char name[0x80];
    if (ini.Get_String(section, entry, "", name, sizeof(name)) == 0)
        return defvalue;
    return HouseTypeClass::Find_Or_Make_Index(name);
}

// game.exe 0x0066F3A0 (inferred name). Partial: of the settings it reads
// from RA2.INI (sides and houses through Rules, PhoneIndex,
// WOLLimitResolution, LastNickSlot, the taunt and scroll flags, the LAN
// and WOL preferences, [SerialDefaults], [InitStrings], [PhoneBook];
// 0x005BA280 on the IPX manager 0x00A71B18) SendDelay,
// PortNumberOverride (0x0066F4C6..0x0066F508), the Handle (0x0066F573),
// Color, ColorEx, Side, SideEx, GameMode and the [Skirmish] preferences
// (0x0066F8xx) are ported.
void Session_Read_MultiPlayer_Settings(void)
{
    RA2Log("unported: Session multiplayer settings (0x0066F3A0) except SendDelay, PortNumberOverride, Handle, "
           "Color, Side, GameMode and [Skirmish]");
    SendDelay = RA2INI.Get_Bool("MultiPlayer", "SendDelay", false);
    PortNumberOverride = RA2INI.Get_Int("MultiPlayer", "PortNumberOverride", 0);

    wchar_t const *noname = StringTable::LoadString("TXT_NONAME", 0, "D:\\Ra2\\Session.CPP", 0x4B2);
    wchar_t handle[0x14];
    RA2INI.Get_UnicodeString("MultiPlayer", "Handle", noname, handle, 0x14);
    // OwnerDraw::WideToCharString: the low bytes.
    int i = 0;
    for (; i < 0x13 && handle[i] != 0; i++)
        PlayerHandle[i] = (char)handle[i];
    PlayerHandle[i] = 0;

    SessionColor = RA2INI.Get_Int("MultiPlayer", "Color", SessionColor);
    SessionColorEx = RA2INI.Get_Int("MultiPlayer", "ColorEx", SessionColorEx);
    SessionSide = Get_House_Type(RA2INI, "MultiPlayer", "Side", SessionSide);
    SessionSideEx = RA2INI.Get_Int("MultiPlayer", "SideEx", SessionSideEx);
    SessionSideCopy = SessionSide == -2 ? 0 : SessionSide;
    SessionSideExCopy = SessionSideEx;
    SessionGameMode = MP_Game_Mode_Or_First(RA2INI.Get_Int("MultiPlayer", "GameMode", 1));

    Read_Game_Prefs(SkirmishPrefs, RA2INI, "Skirmish", 1, 6);
}

// game.exe 0x00672160 (partial)
void Session_Loading_Progress(int percent)
{
    // 0x00A40D13 (no progress screen) is false in the game.
    if (Scen.IsRandom)
        percent /= 2;
    if (ProgressScreen.Get_Percent(0) * 100.0 < (double)percent)
        ProgressScreen.Set_Percent(0, (double)percent);
    Call_Back();
}

// ---------------------------------------------------------------------
// m4.4: the settings and players the scenario start reads.

bool SessionBases = true;
int SessionCredits = 10000;
bool SessionCrates = false;
int SessionUnitCount = 10;
int SessionTechLevel = 10;
bool SessionBuildOffAlly = true;  // 0x00A3D2C4 (Phase 7, m7.4)
bool SessionMCVRepacks = true;    // 0x00A3D340 (Phase 7, m7.4)
PlayerNodeStruct SessionPlayers[MAX_PLAYER_NODES];
int SessionPlayerCount = 0;

// Part of game.exe 0x006829F0
void Session_Make_Skirmish_Player(void)
{
    PlayerNodeStruct &node = SessionPlayers[0];
    memset(&node, 0, sizeof(node));
    for (int i = 0; i < 0x14 && PlayerHandle[i] != 0; i++)
        node.Name[i] = (unsigned char)PlayerHandle[i];
    node.Country = SessionSide;
    node.CountryEx = -1;
    node.Color = SessionColor;
    node.ColorEx = -1;
    node.Team = 0;
    node.House = -1;
    SessionPlayerCount = 1;
}

namespace {

int Random_Country(void)
{
    int index;
    HouseTypeClass *type;
    do {
        do {
            index = Scen.Random.Random_Ranged(0, HouseTypeClass::Count() - 1);
            type = HouseTypeClass::Get(index);
        } while (!type->Multiplay);
    } while (type->MultiplayPassive);
    return index;
}

// A colour 0..7 no player and no computer player has.
int Random_Color(void)
{
    for (;;) {
        int choice = Scen.Random.Random_Ranged(0, 7);
        bool taken = false;
        for (int i = 0; i < SessionPlayerCount; i++) {
            PlayerNodeStruct const &node = SessionPlayers[i];
            int color = node.ColorEx == -2 && node.Color == -1 ? -2 : node.Color;
            if (color == choice)
                taken = true;
        }
        for (int i = 0; i < 8; i++)
            if (SessionAIColor[i] == choice)
                taken = true;
        if (!taken)
            return choice;
    }
}

}  // namespace

// game.exe 0x00672BB0 (the game mode's own country choice, vtable +0x5C/
// +0x60 of MPGameModeClass, is the same random choice for every mode)
void Session_Resolve_Random_Players(void)
{
    for (int i = 0; i < SessionPlayerCount; i++) {
        PlayerNodeStruct &node = SessionPlayers[i];
        if (node.CountryEx == -3 || node.Country == -3) {
            node.Country = -3;
            node.CountryEx = -1;
            node.Color = 8;
            node.ColorEx = -1;
            continue;
        }
        if (node.CountryEx == -2) {
            node.CountryEx = -1;
            node.Country = Random_Country();
        }
        if (node.ColorEx == -2) {
            node.ColorEx = -1;
            node.Color = -1;
            node.Color = Random_Color();
        }
    }
    for (int i = 0; i < 8; i++) {
        if (SessionAICountry[i] == -2)
            SessionAICountry[i] = Random_Country();
        if (SessionAIColor[i] == -2)
            SessionAIColor[i] = Random_Color();
    }
    // Port (check mode): RA2_AI_COUNTRY=<[Countries] name> fixes the first
    // computer player's country, so a start can be compared with a
    // reference run whose random country is known.
    char const *country = RA2GetEnv("RA2_AI_COUNTRY");
    if (country != 0 && *country != 0) {
        int index = HouseTypeClass::Find_Index(country);
        for (int i = 0; i < 8 && index >= 0; i++)
            if (SessionAICountry[i] >= 0) {
                SessionAICountry[i] = index;
                RA2Log("RA2_AI_COUNTRY: computer player %d is %s", i, country);
                break;
            }
    }
    // m5.8 (check mode): RA2_PLAYER_COUNTRY=<[Countries] name> the same
    // for the human player (the economy test's Soviet refinery and its
    // War Miner).
    country = RA2GetEnv("RA2_PLAYER_COUNTRY");
    if (country != 0 && *country != 0) {
        int index = HouseTypeClass::Find_Index(country);
        if (index >= 0 && SessionPlayerCount > 0) {
            SessionPlayers[0].Country = index;
            SessionPlayers[0].CountryEx = -1;
            RA2Log("RA2_PLAYER_COUNTRY: the player is %s", country);
        }
    }
}
