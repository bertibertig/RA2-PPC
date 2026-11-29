// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// Skirmish.cpp of game.exe 1.006 (Skirmish.h): the skirmish setup, dialog
// 0x102 ("Gefecht"). Names are inferred (re/symbols/functions.csv).
//
// The rows: the player (row 0: name edit 0x6A0) and seven computer
// players, each with an AI combo box (0x50B, 0x50E, 0x516, 0x51A, 0x51B,
// 0x51C, 0x51D), a country combo, a colour combo and a flag picture. The
// country, colour and flag parts (GDlgSupp.cpp, 0x004D....), the map
// (scan, preview, mode and map labels, the rows a map has room for) and
// the map choice 0x6B are not ported yet; see the "unported" logs.

#include "Skirmish.h"

#include <stdio.h>
#include <string.h>

#include "Ccfile.h"
#include "Ccini.h"
#include "Externs.h"
#include "Mschoice.h"
#include "Ownrdraw.h"
#include "Session.h"
#include "Stringtable.h"
#include "ra2_autotest.h"
#include "ra2_platform.h"

namespace {

char const kFile[] = "D:\\Ra2\\Skirmish.cpp";

int const kRows = 7;            // computer players
int const kStart = 0x617;       // "Spiel starten"
int const kBack = 0x5C0;        // "Zurück"
int const kMapChoice = 0x5AA;   // "Karte wählen"
int const kHandle = 0x6A0;

// The AI combo of computer slot `slot` (0..6; inlined everywhere).
int AI_Combo(int slot)
{
    static int const ids[kRows] = {0x50B, 0x50E, 0x516, 0x51A, 0x51B, 0x51C, 0x51D};
    return slot >= 0 && slot < kRows ? ids[slot] : -1;
}

// game.exe 0x004D1350 (inferred name, __fastcall player): the country
// combo of player `player` (0 the human, 1..7 the computer slots).
int Country_Combo(int player)
{
    static int const ids[8] = {0x6A1, 0x510, 0x513, 0x51E, 0x514, 0x51F, 0x520, 0x521};
    return player >= 0 && player < 8 ? ids[player] : -1;
}

// game.exe 0x004D1CB0 (inferred name): the colour combo of a player.
int Color_Combo(int player)
{
    static int const ids[8] = {0x6A2, 0x522, 0x523, 0x524, 0x525, 0x526, 0x527, 0x528};
    return player >= 0 && player < 8 ? ids[player] : -1;
}

// The item data of the AI combos: -1 none, 0 hard, 1 normal, 2 easy;
// RA2.INI keeps the slot types 1 (none), 4, 5, 6.
int Type_To_AI(int type)
{
    switch (type) {
    case 4:
        return 0;
    case 5:
        return 1;
    case 6:
        return 2;
    default:
        return -1;
    }
}

int AI_To_Type(int ai)
{
    switch (ai) {
    case 0:
        return 4;
    case 1:
        return 5;
    case 2:
        return 6;
    default:
        return 1;
    }
}

int Selected_Data(HWND dialog, int id)
{
    LRESULT sel = SendDlgItemMessageA(dialog, id, CB_GETCURSEL, 0, 0);
    return (int)SendDlgItemMessageA(dialog, id, CB_GETITEMDATA, (WPARAM)sel, 0);
}

// game.exe 0x006836B0 (inferred name, __fastcall dialog, id): the AI
// combo holds a computer player.
bool Is_AI_Player(HWND dialog, int id)
{
    int ai = Selected_Data(dialog, id);
    return ai == 0 || ai == 1 || ai == 2;
}

// Selects the item whose data is `value` (the loop of 0x00683FC0 and
// 0x004D1A90).
void Select_Data(HWND dialog, int id, int value)
{
    LRESULT count = SendDlgItemMessageA(dialog, id, CB_GETCOUNT, 0, 0);
    for (int i = 0; i < count; i++)
        if (SendDlgItemMessageA(dialog, id, CB_GETITEMDATA, (WPARAM)i, 0) == value) {
            SendDlgItemMessageA(dialog, id, CB_SETCURSEL, (WPARAM)i, 0);
            break;
        }
}

void Enable_Row(HWND dialog, int player, bool enable)
{
    static bool logged = false;
    if (!enable && !logged) {
        // 0x004D2480 / 0x004D1A90 with -2 (random colour and country).
        RA2Log("unported: reset a row's country and colour to random (0x004D2480, 0x004D1A90)");
        logged = true;
    }
    EnableWindow(GetDlgItem(dialog, Color_Combo(player)), enable);
    EnableWindow(GetDlgItem(dialog, Country_Combo(player)), enable);
}

// The working copy of the settings (Session +0x24..: 0x00A3D2BC credits,
// 0x00A3D2C8 speed, 0x00A3D2D0 units, the flags 0x00A3D2C1..).
struct Working
{
    int GameSpeed;
    int Credits;
    int UnitCount;
    bool ShortGame;
    bool SuperWeapons;
    bool BuildOffAlly;
    bool MCVRepacks;
    bool Crates;
};
Working Current;

struct Check
{
    int Id;
    bool Working::*Flag;
};
Check const Checks[] = {
    {0x54E, &Working::ShortGame},  {0x69A, &Working::SuperWeapons}, {0x69D, &Working::BuildOffAlly},
    {0x693, &Working::MCVRepacks}, {0x696, &Working::Crates},
};

// game.exe 0x00683FC0 (inferred name Skirmish_Init, __fastcall dialog):
// 0x497 of the dialog. Partial: the session's player list reset
// (0x00672810 on 0x00A3D2B0), the country/colour lists (0x004D16D0,
// 0x004D1EA0, 0x004D2300, 0x004D1820, 0x004D23C0) and the rows'
// countries and colours, the game mode and map (0x005B6EC0, 0x005C34D0,
// 0x005C7C30, ...), the rows the map has room for (0x00683920,
// 0x006836F0), the mode setup (vtable +0x20, 0x005C3450, 0x005C34B0,
// 0x005A7480) and the preview (PreviewClass, RandMap.img, 0x005C7570).
void Skirmish_Init(HWND dialog)
{
    HWND handle = GetDlgItem(dialog, kHandle);
    if (handle != NULL) {
        SendMessageA(handle, EM_LIMITTEXT, 0x13, 0);
        wchar_t wide[0x14];
        int i = 0;
        for (; PlayerHandle[i] != 0 && i < 0x13; i++)
            wide[i] = (unsigned char)PlayerHandle[i];
        wide[i] = 0;
        SendMessageA(handle, 0x4B2, 0, (LPARAM)wide);
        SendMessageA(handle, 0x4D1, 1, 0);
    }
    for (int slot = 0; slot < kRows; slot++) {
        HWND combo = GetDlgItem(dialog, AI_Combo(slot));
        SendMessageA(combo, CB_RESETCONTENT, 0, 0);
        static struct
        {
            char const *Label;
            int Line;
            int Data;
        } const items[] = {
            {"GUI:None", 0x9C, -1}, {"GUI:AIEasy", 0x9F, 2}, {"GUI:AINormal", 0xA2, 1}, {"GUI:AIHard", 0xA5, 0}};
        for (int i = 0; i < 4; i++) {
            wchar_t const *text = StringTable::LoadString(items[i].Label, 0, kFile, items[i].Line);
            LRESULT index = SendMessageA(combo, 0x4C2, 0, (LPARAM)text);
            SendMessageA(combo, CB_SETITEMDATA, (WPARAM)index, items[i].Data);
        }
        SendMessageA(combo, CB_SETCURSEL, 0, 0);
    }
    RA2Log("unported: the skirmish country and colour lists and the player's row (0x004D16D0, 0x004D1EA0, "
           "0x004D2300, 0x004D1820, 0x004D23C0)");
    for (int slot = 0; slot < kRows; slot++) {
        int ai = Type_To_AI(SkirmishPrefs.SlotType[slot]);
        Select_Data(dialog, AI_Combo(slot), ai);
        if (ai == -1)
            Enable_Row(dialog, slot + 1, false);
        else
            RA2Log("unported: country %d and colour %d of player %d (0x004D1A90, 0x004D2480)",
                   SkirmishPrefs.SlotCountry[slot], SkirmishPrefs.SlotColor[slot], slot + 1);
    }
    RA2Log("unported: skirmish game mode %d and map %d (0x005B6EC0, 0x005C34D0, 0x005C7C30), the rows the map "
           "has room for (0x00683920, 0x006836F0), the mode setup and the preview (0x005C7570)",
           SkirmishPrefs.GameMode, SkirmishPrefs.ScenIndex);

    Current.GameSpeed = SkirmishPrefs.GameSpeed;
    Current.Credits = SkirmishPrefs.Credits;
    Current.UnitCount = SkirmishPrefs.UnitCount;
    HWND speed = GetDlgItem(dialog, 0x529);
    if (speed != NULL) {
        SendMessageA(speed, TBM_SETRANGE, 1, MAKELONG(0, 6));
        SendMessageA(speed, TBM_SETPOS, 1, 6 - Current.GameSpeed);
    }
    HWND credits = GetDlgItem(dialog, 0x511);
    if (credits != NULL) {
        SendMessageA(credits, TBM_SETRANGE, 1, MAKELONG(MPDialogSettings.MinMoney, MPDialogSettings.MaxMoney));
        SendMessageA(credits, TBM_SETPOS, 1, Current.Credits);
        SendMessageA(credits, 0x4AB, 0, MPDialogSettings.MoneyIncrement);
    }
    HWND units = GetDlgItem(dialog, 0x50C);
    if (units != NULL) {
        SendMessageA(units, TBM_SETRANGE, 1, MAKELONG(MPDialogSettings.MinUnitCount, MPDialogSettings.MaxUnitCount));
        SendMessageA(units, TBM_SETPOS, 1, Current.UnitCount);
    }
    Current.ShortGame = SkirmishPrefs.ShortGame;
    Current.SuperWeapons = SkirmishPrefs.SuperWeaponsAllowed;
    Current.BuildOffAlly = SkirmishPrefs.BuildOffAlly;
    Current.MCVRepacks = SkirmishPrefs.MCVRepacks;
    Current.Crates = SkirmishPrefs.CratesAppear;
    for (unsigned i = 0; i < sizeof(Checks) / sizeof(Checks[0]); i++) {
        HWND box = GetDlgItem(dialog, Checks[i].Id);
        if (box != NULL)
            SendMessageA(box, BM_SETCHECK, Current.*Checks[i].Flag ? 1 : 0, 0);
    }
}

// The part of 0x006829F0 for "Spiel starten" and "Zurück": counts the
// computer players, checks them against the map, takes the settings into
// the session and the [Skirmish] preferences and ends the dialog.
void Skirmish_Leave(HWND dialog, int id, int *result)
{
    if (id == kStart)
        EnableWindow(GetDlgItem(dialog, kStart), FALSE);
    int computers = 0;
    for (int slot = 0; slot < kRows; slot++)
        if (Is_AI_Player(dialog, AI_Combo(slot)))
            computers++;
    if (id == kStart) {
        // The map's player count (0x005C6600) is not known yet, so
        // TXT_SCENARIO_TOO_SMALL (line 0x334) cannot come up.
        RA2Log("unported: the map's player count against %d players (0x005C6600, TXT_SCENARIO_TOO_SMALL)",
               computers + 1);
        if (computers + 1 < 2) {
            // 0x00682F6D: the format takes the map's player count.
            wchar_t const *text = StringTable::LoadString("TXT_NEED_AT_LEAST_TWO_PLAYERS", 0, kFile, 0x33C);
            wchar_t const *ok = StringTable::LoadString("TXT_OK", 0, kFile, 0x33D);
            WWMessageBox box(" ");
            box.Process(text, ok, 0, 0, 0);
            EnableWindow(GetDlgItem(dialog, kStart), TRUE);
            return;
        }
    }
    RA2Log("unported: the game mode's check of the setup (vtable +0x14, 0x0076F9B0) and the map index");
    wchar_t wide[0x14];
    wide[0] = 0;
    SendMessageA(GetDlgItem(dialog, kHandle), 0x4B3, 0x14, (LPARAM)wide);
    int i = 0;
    for (; i < 0x13 && wide[i] != 0; i++)
        PlayerHandle[i] = (char)wide[i];
    PlayerHandle[i] = 0;
    RA2Log("unported: the player's and the computer players' countries and colours into the session "
           "(0x00672A30, 0x00672AE0, 0x00A3D2DC.., the IPX address entry 0x00A3FA80)");
    for (int slot = 0; slot < kRows; slot++)
        SkirmishPrefs.SlotType[slot] = AI_To_Type(Selected_Data(dialog, AI_Combo(slot)));
    HWND speed = GetDlgItem(dialog, 0x529);
    if (speed != NULL)
        Current.GameSpeed = 6 - (int)SendMessageA(speed, TBM_GETPOS, 0, 0);
    HWND credits = GetDlgItem(dialog, 0x511);
    if (credits != NULL)
        Current.Credits = (int)SendMessageA(credits, TBM_GETPOS, 0, 0);
    HWND units = GetDlgItem(dialog, 0x50C);
    if (units != NULL)
        Current.UnitCount = (int)SendMessageA(units, TBM_GETPOS, 0, 0);
    SkirmishPrefs.GameSpeed = Current.GameSpeed;
    SkirmishPrefs.Credits = Current.Credits;
    SkirmishPrefs.UnitCount = Current.UnitCount;
    for (unsigned c = 0; c < sizeof(Checks) / sizeof(Checks[0]); c++) {
        HWND box = GetDlgItem(dialog, Checks[c].Id);
        if (box != NULL)
            Current.*Checks[c].Flag = SendMessageA(box, BM_GETCHECK, 0, 0) == 1;
    }
    SkirmishPrefs.ShortGame = Current.ShortGame;
    SkirmishPrefs.SuperWeaponsAllowed = Current.SuperWeapons;
    SkirmishPrefs.BuildOffAlly = Current.BuildOffAlly;
    SkirmishPrefs.MCVRepacks = Current.MCVRepacks;
    SkirmishPrefs.CratesAppear = Current.Crates;
    *result = id;
}

// game.exe 0x006829F0 (inferred name Skirmish_Command, __fastcall
// dialog, id, lparam, code): WM_COMMAND. An AI combo enables its row's
// country and colour; "Spiel starten" and "Zurück" leave. Partial: the
// map choice 0x5AA (dialog 0x6B, 0x005C6960), the country combos
// (0x004D13B0, 0x004D1230: flag pictures) and the colour combos
// (0x004D2700: one colour per player).
void Skirmish_Command(HWND dialog, int id, int code)
{
    int *result = (int *)GetWindowLongA(dialog, DWL_USER);
    for (int slot = 0; slot < kRows; slot++)
        if (id == AI_Combo(slot)) {
            Enable_Row(dialog, slot + 1, Is_AI_Player(dialog, id));
            return;
        }
    if (id == kStart || id == kBack) {
        if (code == BN_CLICKED && result != 0)
            Skirmish_Leave(dialog, id, result);
        return;
    }
    if (id == kMapChoice) {
        RA2Log("unported: the skirmish map choice (dialog 0x6B, 0x005C6960)");
        return;
    }
    if ((id >= 0x522 && id <= 0x528) || id == 0x6A2) {
        if (code == CBN_SELCHANGE)
            RA2Log("unported: skirmish colour choice (0x004D2700)");
        return;
    }
    for (int player = 0; player < 8; player++)
        if (id == Country_Combo(player)) {
            RA2Log("unported: skirmish country choice (0x004D13B0, 0x004D1230)");
            return;
        }
}

// game.exe 0x00683D10 (inferred name Skirmish_Procedure). 0x4E9 names
// an AI combo's choice in the status line (STT:PlayerNone/DumbAI/
// SmartAI/GeniusAI); the countries' and colours' texts (0x004D13B0,
// 0x004D1C70, 0x004D1420, 0x004D1D10, 0x004D2900, 0x004D1D80) and the
// preview's paint (0x005E4720, 0x0061D460) are not ported.
INT_PTR CALLBACK Skirmish_Procedure(HWND dialog, UINT message, WPARAM wparam, LPARAM lparam)
{
    LRESULT handled = UI::StandardWndProc(dialog, message, wparam, lparam);
    if (handled != 0)
        return (INT_PTR)handled;
    switch (message) {
    case 0x497:
        Skirmish_Init(dialog);
        return 0;
    case WM_PAINT:
        ValidateRect(dialog, NULL);
        return 0;
    case WM_COMMAND:
        Skirmish_Command(dialog, LOWORD(wparam), HIWORD(wparam));
        return 1;
    case 0x4E9: {
        ToolTipQuery *query = (ToolTipQuery *)lparam;
        query->Text[0] = 0;
        if (query->Window == NULL || query->Value == -1)
            return 1;
        int id = GetDlgCtrlID(query->Window);
        for (int slot = 0; slot < kRows; slot++)
            if (id == AI_Combo(slot)) {
                LRESULT item = query->Value;
                if (item == -1)
                    item = SendDlgItemMessageA(dialog, id, CB_GETCURSEL, 0, 0);
                LRESULT ai = SendDlgItemMessageA(dialog, id, CB_GETITEMDATA, (WPARAM)item, 0);
                char const *label = 0;
                int line = 0;
                switch (ai) {
                case -1:
                    label = "STT:PlayerNone";
                    line = 0x85;
                    break;
                case 2:
                    label = "STT:PlayerDumbAI";
                    line = 0x87;
                    break;
                case 1:
                    label = "STT:PlayerSmartAI";
                    line = 0x89;
                    break;
                case 0:
                    label = "STT:PlayerGeniusAI";
                    line = 0x8B;
                    break;
                default:
                    break;
                }
                if (label != 0) {
                    wchar_t const *text = StringTable::LoadString(label, 0, kFile, line);
                    int i = 0;
                    for (; text != 0 && text[i] != 0 && i < kToolTipLength - 1; i++)
                        query->Text[i] = text[i];
                    query->Text[i] = 0;
                }
                return 1;
            }
        return 1;
    }
    default:
        break;
    }
    return 0;
}

// game.exe 0x00670270 (inferred name Write_Game_Prefs, __thiscall prefs).
void Write_Game_Prefs(GamePrefsStruct const &prefs, CCINIClass &ini, char const *section)
{
    ini.Put_Int(section, "GameMode", prefs.GameMode);
    ini.Put_Int(section, "ScenIndex", prefs.ScenIndex);
    ini.Put_Int(section, "GameSpeed", prefs.GameSpeed);
    ini.Put_Int(section, "Credits", prefs.Credits);
    ini.Put_Int(section, "UnitCount", prefs.UnitCount);
    ini.Put_Bool(section, "ShortGame", prefs.ShortGame);
    ini.Put_Bool(section, "SuperWeaponsAllowed", prefs.SuperWeaponsAllowed);
    ini.Put_Bool(section, "BuildOffAlly", prefs.BuildOffAlly);
    ini.Put_Bool(section, "MCVRepacks", prefs.MCVRepacks);
    ini.Put_Bool(section, "CratesAppear", prefs.CratesAppear);
    for (int slot = 0; slot < kRows; slot++) {
        // game.exe 0x0046C950: "%d,%d,%d".
        char entry[16];
        char value[48];
        sprintf(entry, "Slot%02d", slot + 1);
        sprintf(value, "%d,%d,%d", prefs.SlotType[slot], prefs.SlotCountry[slot], prefs.SlotColor[slot]);
        ini.Put_String(section, entry, value);
    }
}

// game.exe 0x00670380 (inferred name Session_Write_MultiPlayer_Settings,
// __thiscall Session). Partial: Handle and [Skirmish]; PhoneIndex,
// WOLLimitResolution, LastNickSlot, Color(Ex), Side(Ex), GameMode, [LAN],
// [WonlinePref], [SerialDefaults], [InitStrings] and [PhoneBook] are
// left as they are in RA2.INI (the port does not hold them yet).
void Session_Write_MultiPlayer_Settings(void)
{
    RA2Log("unported: Session settings written to RA2.INI (0x00670380) except Handle and [Skirmish]");
    wchar_t wide[0x14];
    int i = 0;
    for (; PlayerHandle[i] != 0 && i < 0x13; i++)
        wide[i] = (unsigned char)PlayerHandle[i];
    wide[i] = 0;
    RA2INI.Put_UnicodeString("MultiPlayer", "Handle", wide);
    Write_Game_Prefs(SkirmishPrefs, RA2INI, "Skirmish");
    CCFileClass file("RA2.INI");
    RA2INI.Save(file, false);
}

} // namespace

bool Skirmish_Dialog(void)
{
    int result = -1;
    RA2Log("unported: the rules' type lists and sides before the skirmish (0x0064BAC0, 0x0064BC10, the "
           "houses' vtable +0x64)");
    HWND dialog = UI::BeginDialog(0x102, Skirmish_Procedure, 0);
    if (dialog != NULL) {
        SetWindowLongA(dialog, DWL_USER, (LONG)&result);
        UI::FocusOnWindow(dialog);
        while (result != kStart && result != kBack) {
            if (UI::Updated() == 1)
                break;
            Shell_Focus_Redraw(false);
            // Port only: the window is gone or the autotest ends.
            if (MainWindow == NULL || RA2AutotestShouldQuit()) {
                result = kBack;
                break;
            }
            Sleep(1);
        }
        if (MainWindow != NULL)
            UI::EndDialog(dialog);
    }
    Session_Write_MultiPlayer_Settings();
    if (result == kBack && MainWindow != NULL)
        Draw_Shell_Background(0, true);
    return result == kStart;
}
