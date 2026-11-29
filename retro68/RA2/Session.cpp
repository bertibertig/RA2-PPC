// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// SessionClass of game.exe 1.006 (see Session.h).

#include "Session.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "Ccini.h"
#include "Externs.h"
#include "Stringtable.h"
#include "ra2_platform.h"

bool SendDelay = false;          // 0x00A40188
int PortNumberOverride = 0;      // 0x00A4025C
int SessionType = 0;             // 0x00A3D298
char PlayerHandle[0x14];         // 0x00A3D3A0 (Session +0x108)
GamePrefsStruct SkirmishPrefs;   // 0x00A3D3D4 (Session +0x13C)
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

// game.exe 0x0066F3A0 (inferred name). Partial: of the settings it reads
// from RA2.INI (sides and houses through Rules, [MultiPlayer] Color,
// Side, GameMode, PhoneIndex, the LAN/WOL preferences, [SerialDefaults],
// [InitStrings], [PhoneBook]; 0x005BA280 on the IPX manager 0x00A71B18)
// SendDelay, PortNumberOverride (0x0066F4C6..0x0066F508), the Handle
// (0x0066F573) and the [Skirmish] preferences (0x0066F8xx) are ported.
void Session_Read_MultiPlayer_Settings(void)
{
    RA2Log("unported: Session multiplayer settings (0x0066F3A0) except SendDelay, PortNumberOverride, Handle "
           "and [Skirmish]");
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

    Read_Game_Prefs(SkirmishPrefs, RA2INI, "Skirmish", 1, 6);
}
