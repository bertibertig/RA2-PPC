// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// Skirmish.cpp of game.exe 1.006 (Skirmish.h): the skirmish setup, dialog
// 0x102 ("Gefecht"). Names are inferred (re/symbols/functions.csv).
//
// The rows: the player (row 0: name edit 0x6A0) and seven computer
// players, each with an AI combo box (0x50B, 0x50E, 0x516, 0x51A, 0x51B,
// 0x51C, 0x51D), a country combo, a colour combo and a flag picture
// (GDlgSupp.cpp). Only the rows the chosen map has room for are shown.
// The game mode, the map (its preview in static 0x468) and the map
// choice (dialog 0x6B, netshare.cpp) come from the session.

#include "Shell.h"
#include "FileNames.h"
#include "Skirmish.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "Ccfile.h"
#include "Ccini.h"
#include "Externs.h"
#include "Gdlgsupp.h"
#include "Hdata.h"
#include "Mschoice.h"
#include "Multiplayer.h"
#include "Netshare.h"
#include "Options.h"  // Phase 7 (m7.4)
#include "Ownrdraw.h"
#include "Preview.h"
#include "Super.h"  // m5.9
#include "Session.h"
#include "Side.h"
#include "Stringtable.h"
#include "Widestr.h"
#include "ra2_autotest.h"
#include "ra2_platform.h"

namespace {

char const kFile[] = "D:\\Ra2\\Skirmish.cpp";

int const kRows = 7;            // computer players
int const kStart = 0x617;       // "Spiel starten"
int const kBack = 0x5C0;        // "Zurück"
int const kMapChoice = 0x5AA;   // "Karte wählen"
int const kHandle = 0x6A0;
int const kPreview = 0x468;

HWND SkirmishDialog = NULL;     // 0x00ABCDFC

// The AI combo of computer slot `slot` (0..6; inlined everywhere).
int AI_Combo(int slot)
{
    static int const ids[kRows] = {0x50B, 0x50E, 0x516, 0x51A, 0x51B, 0x51C, 0x51D};
    return slot >= 0 && slot < kRows ? ids[slot] : -1;
}

// The item data of the AI combos: -1 none, 0 hard, 1 normal, 2 easy;
// RA2.INI keeps the slot types 1 (none), 4, 5, 6.
int Type_To_AI(int type)
{
    switch (type) {
    case 1:
        return -1;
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
    case -1:
        return 1;
    case 0:
        return 4;
    case 1:
        return 5;
    case 2:
        return 6;
    default:
        return 0;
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
// 0x00683920).
void Select_Data(HWND dialog, int id, int value)
{
    LRESULT count = SendDlgItemMessageA(dialog, id, CB_GETCOUNT, 0, 0);
    for (int i = 0; i < count; i++)
        if (SendDlgItemMessageA(dialog, id, CB_GETITEMDATA, (WPARAM)i, 0) == value) {
            SendDlgItemMessageA(dialog, id, CB_SETCURSEL, (WPARAM)i, 0);
            break;
        }
}

// A computer row's country and colour follow its AI combo: enabled for
// a computer player, random and disabled for none (inlined in 0x006829F0,
// 0x00683920, 0x006836F0).
void Update_Row(HWND dialog, int slot)
{
    int player = slot + 1;
#if RA2_YURI
    // gamemd.exe 0x006ADC20: the row's team first (the mode's computer
    // team, D when allies are allowed, else "---"), then a row without a
    // computer player gets "???" as colour, country and start; the four
    // combos follow the AI combo.
    if (dialog != NULL && SessionGameMode != 0)
        Select_Team(dialog, Team_Combo(player), SessionGameMode->AI_Team());
    bool ai = Is_AI_Player(dialog, AI_Combo(slot));
    if (!ai) {
        Select_Color(dialog, Color_Combo(player), -2);
        Select_Country(dialog, Country_Combo(player), -2);
        Select_Start(dialog, Start_Combo(player), -2);
    }
    EnableWindow(GetDlgItem(dialog, Country_Combo(player)), ai);
    EnableWindow(GetDlgItem(dialog, Color_Combo(player)), ai);
    EnableWindow(GetDlgItem(dialog, Start_Combo(player)), ai);
    EnableWindow(GetDlgItem(dialog, Team_Combo(player)), ai);
#else
    bool ai = Is_AI_Player(dialog, AI_Combo(slot));
    if (!ai) {
        Select_Color(dialog, Color_Combo(player), -2);
        Select_Country(dialog, Country_Combo(player), -2);
    }
    EnableWindow(GetDlgItem(dialog, Color_Combo(player)), ai);
    EnableWindow(GetDlgItem(dialog, Country_Combo(player)), ai);
#endif
}

#if RA2_YURI
// gamemd.exe 0x006ACD60 (inferred name, __fastcall dialog): the team
// combos usable only when the mode allows allies; a computer row's only
// with a computer player in it.
void Enable_Teams(HWND dialog)
{
    bool allies = SessionGameMode != 0 && SessionGameMode->AlliesAllowed;
    HWND own = GetDlgItem(dialog, Team_Combo(0));
    if (own == NULL)
        return;
    EnableWindow(own, allies);
    for (int slot = 0; slot < kRows; slot++) {
        HWND team = GetDlgItem(dialog, Team_Combo(slot + 1));
        if (team != NULL)
            EnableWindow(team, allies && Selected_Data(dialog, AI_Combo(slot)) != -1);
    }
}

// The tail of gamemd.exe 0x006ADDF0: every computer row's team set to
// the mode's computer team.
void Select_AI_Teams(HWND dialog)
{
    if (dialog == NULL || SessionGameMode == 0)
        return;
    for (int player = 1; player < 8; player++)
        Select_Team(dialog, Team_Combo(player), SessionGameMode->AI_Team());
}
#endif

// game.exe 0x00683920 (inferred name Hide_Rows, __fastcall dialog,
// first): the computer rows from player `first` on emptied and hidden.
void Hide_Rows(HWND dialog, int first)
{
    if (first > 7)
        return;
    for (int slot = first - 1; slot < kRows; slot++) {
        Select_Data(dialog, AI_Combo(slot), -1);
        Update_Row(dialog, slot);
    }
    for (int slot = first - 1; slot < kRows; slot++) {
        int player = slot + 1;
        ShowWindow(GetDlgItem(dialog, AI_Combo(slot)), SW_HIDE);
        ShowWindow(GetDlgItem(dialog, Flag_Picture(player)), SW_HIDE);
        ShowWindow(GetDlgItem(dialog, Country_Combo(player)), SW_HIDE);
        ShowWindow(GetDlgItem(dialog, Color_Combo(player)), SW_HIDE);
#if RA2_YURI
        // gamemd.exe 0x006AE080: the start and team combos too.
        ShowWindow(GetDlgItem(dialog, Start_Combo(player)), SW_HIDE);
        ShowWindow(GetDlgItem(dialog, Team_Combo(player)), SW_HIDE);
#endif
    }
}

// game.exe 0x006836F0 (inferred name Show_Rows, __fastcall dialog,
// first; stack count): `count` computer rows from player `first` on
// shown.
void Show_Rows(HWND dialog, int first, int count)
{
    for (int slot = first - 1; slot + 1 < first + count; slot++) {
        int player = slot + 1;
        ShowWindow(GetDlgItem(dialog, AI_Combo(slot)), SW_SHOW);
        ShowWindow(GetDlgItem(dialog, Flag_Picture(player)), SW_SHOW);
        ShowWindow(GetDlgItem(dialog, Color_Combo(player)), SW_SHOW);
        ShowWindow(GetDlgItem(dialog, Country_Combo(player)), SW_SHOW);
#if RA2_YURI
        // gamemd.exe 0x006ADF00: the start and team combos too.
        ShowWindow(GetDlgItem(dialog, Start_Combo(player)), SW_SHOW);
        ShowWindow(GetDlgItem(dialog, Team_Combo(player)), SW_SHOW);
#endif
        Update_Row(dialog, slot);
    }
}

// The rows for a change from a map with room for `before` players to
// one with `after` (0x00682CC6.. and 0x00684415..).
void Fit_Rows(HWND dialog, int before, int after)
{
    int extra = after - before;
    if (extra > 0)
        Show_Rows(dialog, before, extra);
    else if (extra < 0)
        Hide_Rows(dialog, after);
#if RA2_YURI
    Select_AI_Teams(dialog);  // gamemd.exe 0x006ADDF0
#endif
}

// The preview of the session's map (a random map's RandMap.img is not
// ported; 1.006 ships no random map templates).
void Show_Preview(HWND dialog)
{
    if (SessionScenarioIndex != -1 && MultiMissionAt(SessionScenarioIndex) != 0 &&
        MultiMissionAt(SessionScenarioIndex)->Is_Random_Map())
        RA2Log("unported: the random map preview (PreviewClass::ReadPCXPreview RandMap.img)");
    Load_Preview(dialog);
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

void Auto_Setup(HWND dialog);  // Phase 7 (m7.4, port only; below)

// game.exe 0x00683FC0 (inferred name Skirmish_Init, __fastcall dialog):
// 0x497 of the dialog.
void Skirmish_Init(HWND dialog)
{
    Session_Reset_AI_Players();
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
    Fill_Country_Combos(dialog);
    Init_Color_Table();
    Fill_Color_Combos(dialog);
#if RA2_YURI
    // gamemd.exe 0x006AE6E0: the start table and the team labels, the
    // combos filled; the player's start "???" (0x004E53D0) and team -1
    // (0x004E5E20: no item, the first stays).
    Init_Start_Table();
    Fill_Start_Combos(dialog);
    Init_Team_Labels();
    Fill_Team_Combos(dialog);
#endif
    Select_Session_Country(dialog, 0);
    Select_Session_Color(dialog, 0);
#if RA2_YURI
    Select_Start(dialog, Start_Combo(0), -2);
    Select_Team(dialog, Team_Combo(0), -1);
#endif
    for (int slot = 0; slot < kRows; slot++) {
        int ai = Type_To_AI(SkirmishPrefs.SlotType[slot]);
        Select_Data(dialog, AI_Combo(slot), ai);
        int player = slot + 1;
        if (ai == -1) {
            Select_Country(dialog, Country_Combo(player), -2);
            Select_Color(dialog, Color_Combo(player), -2);
#if RA2_YURI
            Select_Start(dialog, Start_Combo(player), -2);
            Select_Team(dialog, Team_Combo(player), -2);
            EnableWindow(GetDlgItem(dialog, Start_Combo(player)), FALSE);
            EnableWindow(GetDlgItem(dialog, Team_Combo(player)), FALSE);
#endif
            EnableWindow(GetDlgItem(dialog, Country_Combo(player)), FALSE);
            EnableWindow(GetDlgItem(dialog, Color_Combo(player)), FALSE);
        } else {
            Select_Country(dialog, Country_Combo(player), SkirmishPrefs.SlotCountry[slot]);
            Select_Color(dialog, Color_Combo(player), SkirmishPrefs.SlotColor[slot]);
        }
    }

    // The game mode and the map.
    if (SkirmishPrefs.GameMode < 0 || MPGameModeClass::Count() <= SkirmishPrefs.GameMode)
        SkirmishPrefs.GameMode = MPGameModeClass::First()->ID;
    SessionGameModeID = SkirmishPrefs.GameMode;
    MPGameModeClass *mode = MP_Game_Mode_Or_First(SessionGameModeID);
    SkirmishPrefs.GameMode = mode->ID;
    SessionGameModeID = mode->ID;
    if (SkirmishPrefs.ScenIndex < 0 || MultiMissionCount() <= SkirmishPrefs.ScenIndex)
        SkirmishPrefs.ScenIndex = 0;
    SessionScenarioIndex = Select_Scenario(SkirmishPrefs.ScenIndex) ? SkirmishPrefs.ScenIndex : 0;
    MultiMission *map = MultiMissionAt(SessionScenarioIndex);
    if (map == 0 || !mode->Allows(map)) {
        int index = mode->First_Valid_Map();
        if (index == -1) {
            mode = MPGameModeClass::First();
            SkirmishPrefs.GameMode = mode->ID;
            SessionGameModeID = mode->ID;
            index = mode->First_Valid_Map();
        }
        SessionScenarioIndex = index;
        SkirmishPrefs.ScenIndex = index;
    }
    int players = Scenario_Max_Players(SessionScenarioIndex);
#if RA2_YURI
    // gamemd.exe 0x006AEBDD..: the mode is the session's before the rows
    // are fitted; the start table gets the map's positions, the start and
    // team combos are refilled.
    SessionGameMode = mode;
    Reset_Start_Table(players);
    Fill_Start_Combos(dialog);
    Fill_Team_Combos(dialog);
#endif
    if (SessionScenarioIndex == -1) {
        Hide_Rows(dialog, 1);
        Show_Rows(dialog, 1, players - 1);
    }
    Fit_Rows(dialog, 8, players);
    SessionGameMode = mode;
    mode->Setup();
#if RA2_YURI
    Enable_Teams(dialog);  // gamemd.exe 0x006ACD60
#endif
    Set_Mode_Label(dialog, mode);
    Set_Map_Label(dialog);
    // 0x005A7480: the list of network players (0x00A3FA7C) emptied; the
    // port has none.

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
    Show_Preview(dialog);    Auto_Setup(dialog);  // Phase 7 (m7.4, port only)
}

// The part of 0x006829F0 for "Karte wählen" (0x00682A9B..): the map
// choice over the hidden setup; the rows follow the new map's room.
void Skirmish_Choose_Map(HWND dialog)
{
    int oldmode = SessionGameModeID;
    int oldmap = SessionScenarioIndex;
    OwnerDraw::Close_Transition(dialog);
    ShowWindow(dialog, SW_HIDE);
    int result = Map_Dialog(MainWindow);
    if (result == 2 || MainWindow == NULL) {
        SessionGameModeID = oldmode;
        SessionScenarioIndex = oldmap;
        Select_Scenario(oldmap);
        ShowWindow(dialog, SW_SHOWNORMAL);
        // The exe reads the preview twice here (0x005C7570 before and
        // after showing the dialog); once gives the same picture.
        Show_Preview(dialog);
        InvalidateRect(dialog, NULL, FALSE);
        return;
    }
    int before = oldmap == -1 ? 8 : Scenario_Max_Players(oldmap);
    int after = Scenario_Max_Players(SessionScenarioIndex);
#if RA2_YURI
    // gamemd.exe 0x006AD0..: the new mode, the start table for the new
    // map, the start and team combos refilled before the rows are fitted.
    SessionGameMode = MP_Game_Mode_Or_First(SessionGameModeID);
    Reset_Start_Table(after);
    Fill_Start_Combos(dialog);
    Fill_Team_Combos(dialog);
#endif
    if (oldmap == SessionScenarioIndex) {
        Hide_Rows(dialog, 1);
        Show_Rows(dialog, 1, after - 1);
    }
    Fit_Rows(dialog, before, after);
    ShowWindow(dialog, SW_SHOWNORMAL);
    if (!Select_Scenario(SessionScenarioIndex)) {
        SessionScenarioIndex = oldmap;
        SessionGameModeID = oldmode;
        return;
    }
    Set_Mode_Label(dialog, MPGameModeClass::Get(SessionGameModeID));
    Set_Map_Label(dialog);
#if RA2_YURI
    Enable_Teams(dialog);  // gamemd.exe 0x006ACD60
#endif
    Show_Preview(dialog);
    InvalidateRect(dialog, NULL, FALSE);
}

// game.exe 0x00682930 (inferred name, __fastcall players): a computer
// player sits in a row beyond the first `players`.
bool AI_Beyond(int players)
{
    if (players >= 8)
        return false;
    for (int slot = players - 1; slot < kRows; slot++)
        if (slot >= 0 && Is_AI_Player(SkirmishDialog, AI_Combo(slot)))
            return true;
    return false;
}

// The part of 0x006829F0 for "Spiel starten" and "Zurück": counts the
// computer players, checks them against the map, takes the settings into
// the session and the [Skirmish] preferences and ends the dialog.
void Skirmish_Leave(HWND dialog, int id, int *result)
{
    if (id == kStart)
        EnableWindow(GetDlgItem(dialog, kStart), FALSE);
    int players = Scenario_Max_Players(SessionScenarioIndex);
    int computers = 0;
    for (int slot = 0; slot < kRows; slot++)
        if (Is_AI_Player(dialog, AI_Combo(slot)))
            computers++;
    SessionAICount = computers;
    if (id == kStart) {
        if (players < computers + 1 || computers + 1 < 2) {
            bool small = players < computers + 1;
            wchar_t const *format = small
                                        ? StringTable::LoadString("TXT_SCENARIO_TOO_SMALL", 0, kFile, 0x334)
                                        : StringTable::LoadString("TXT_NEED_AT_LEAST_TWO_PLAYERS", 0, kFile, 0x33C);
            wchar_t text[0x100];
            Wide_Format(text, 0x100, format, &players, 1);
            wchar_t const *ok = StringTable::LoadString("TXT_OK", 0, kFile, small ? 0x335 : 0x33D);
            WWMessageBox box(" ");
            box.Process(text, ok, 0, 0, 0);
            EnableWindow(GetDlgItem(dialog, kStart), TRUE);
            return;
        }
    }
    // vtable +0x14: the mode's check of the set-up (true for every mode
    // of 1.006 in a skirmish; else its text with TXT_OK, line 0x34B).
    if (SessionGameMode != 0 && !SessionGameMode->Check_Setup() && id == kStart) {
        EnableWindow(GetDlgItem(dialog, kStart), TRUE);
        return;
    }
    SkirmishPrefs.GameMode = SessionGameModeID;
    SkirmishPrefs.ScenIndex = SessionScenarioIndex;
    if (MultiMissionCount() <= SessionScenarioIndex)
        SkirmishPrefs.ScenIndex = 0;
    wchar_t wide[0x14];
    wide[0] = 0;
    SendMessageA(GetDlgItem(dialog, kHandle), 0x4B3, 0x14, (LPARAM)wide);
    int i = 0;
    for (; i < 0x13 && wide[i] != 0; i++)
        PlayerHandle[i] = (char)wide[i];
    PlayerHandle[i] = 0;
    Session_Set_Side(Country_Of(dialog, Country_Combo(0)), true);
    for (int slot = 0; slot < kRows; slot++) {
        int player = slot + 1;
        if (Is_AI_Player(dialog, AI_Combo(slot))) {
            SessionAIType[player] = Selected_Data(dialog, AI_Combo(slot));
            SessionAICountry[player] = Country_Of(dialog, Country_Combo(player));
            SessionAIColor[player] = Color_Of(dialog, Color_Combo(player));
        }
    }
    for (int slot = 0; slot < kRows; slot++) {
        int player = slot + 1;
        SkirmishPrefs.SlotType[slot] = AI_To_Type(Selected_Data(dialog, AI_Combo(slot)));
        SkirmishPrefs.SlotCountry[slot] = Country_Of(dialog, Country_Combo(player));
        SkirmishPrefs.SlotColor[slot] = Color_Of(dialog, Color_Combo(player));
    }
    Session_Set_Color(Color_Of(dialog, Color_Combo(0)), true);
    // The player's entry (the exe's NodeNameType with its IPX address) and
    // the random countries and colours (0x00672BB0).
    Session_Make_Skirmish_Player();
    Session_Resolve_Random_Players();
#if RA2_YURI
    // gamemd.exe 0x006AD3..: the start positions and teams go into the
    // session (computer slots 0x00A8B2DC/0x00A8B2FC, the player's node
    // +0x5B/+0x63); the game start does not read them in the port yet.
    if (id == kStart) {
        RA2LogAlways("Skirmish starts/teams: player %d/%d", Start_Of(dialog, Start_Combo(0)),
                     Team_Of(dialog, Team_Combo(0)));
        RA2Log("unported: the YR start positions and teams at the game start (gamemd.exe 0x006AD3..)");
    }
#endif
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
    // Session +0x24.. (the copy the scenario start reads).
    SessionCredits = Current.Credits;
    SessionUnitCount = Current.UnitCount;
    SessionCrates = Current.Crates;
    // m5.9: 0x00A3D2C2 / 0x00A3D2C3 (Super.h).
    SessionShortGame = Current.ShortGame;
    SessionSuperWeapons = Current.SuperWeapons;
    // Phase 7 (m7.4): 0x006829F0 also takes the other flags (0x00A3D2C4 build off
    // ally, 0x00A3D340 MCV repacks, 0x00A3D2C0 bases on) and puts
    // the speed slider into Options.GameSpeed (0x00A40B18), which the
    // game loop's frame timer reads.
    SessionBuildOffAlly = Current.BuildOffAlly;
    SessionMCVRepacks = Current.MCVRepacks;
    SessionBases = true;
    Options.GameSpeed = Current.GameSpeed;
    if (id == kStart)  // port: the autotests check the settings taken
        RA2LogAlways("Skirmish settings: mode %d (%s), credits %d, units %d, speed %d, short %d, super %d, ally %d, "
                     "mcv %d, crates %d, computers %d", SessionGameModeID,
                     SessionGameMode != 0 ? SessionGameMode->RulesFile : "-", SessionCredits, SessionUnitCount,
                     Options.GameSpeed, SessionShortGame, SessionSuperWeapons, SessionBuildOffAlly, SessionMCVRepacks,
                     SessionCrates, SessionAICount);
    delete MapPreview;
    MapPreview = 0;
    *result = id;
}

// ---- Phase 7 (m7.4, port only): the skirmish test driver ----
// RA2_SKIRMISH_MAP=<map file, e.g. MP06T2.MAP, or list index> sets the
// dialog up as a player would and starts the game without input:
// RA2_SKIRMISH_MODE=<MPMODES.INI ID> (default: the first skirmish mode
// that offers the map), RA2_SKIRMISH_PLAYERS=<2..8> (default: the map's
// most), RA2_SKIRMISH_AI=easy|normal|hard (default easy), and
// RA2_SKIRMISH_OPTIONS=<key=value,...> with credits, units, speed, short,
// super, ally, mcv, crates (the sliders and check boxes). "list" logs
// every map ("Skirmish map <index>: ...") and leaves the dialog.
// tools/skirmish_maps.sh cycles the maps with it.
bool AutoStart = false;
bool AutoBack = false;

int Skirmish_Mode_For(MultiMission const *map, int wanted)
{
    MPGameModeClass *mode = wanted >= 0 ? MPGameModeClass::Get(wanted) : 0;
    if (mode != 0)
        return mode->ID;
    for (int i = 0; i < MPGameModeClass::Count(); i++) {
        MPGameModeClass *other = MPGameModeClass::Get_Index(i);
        if (other->Skirmish_Allowed() && other->Allows(map))
            return other->ID;
    }
    return -1;
}

void Auto_List(void)
{
    for (int i = 0; i < MultiMissionCount(); i++) {
        MultiMission const *map = MultiMissionAt(i);
        char modes[0x80];
        modes[0] = 0;
        for (int m = 0; m < MPGameModeClass::Count(); m++) {
            MPGameModeClass *mode = MPGameModeClass::Get_Index(m);
            if (mode->Skirmish_Allowed() && mode->Allows(map))
                sprintf(modes + strlen(modes), "%s%d", modes[0] != 0 ? "," : "", mode->ID);
        }
        CCFileClass file(map->ScenarioFile);
        bool present = file.Is_Available();
        char name[0x30];
        int n = 0;
        for (; map->Description[n] != 0 && n < (int)sizeof(name) - 1; n++)
            name[n] = map->Description[n] < 0x100 ? (char)map->Description[n] : '?';
        name[n] = 0;
        RA2LogAlways("Skirmish map %d: %s players %d-%d waypoints %d skirmish modes [%s] %s \"%s\"", i,
                     map->ScenarioFile, map->MinPlayers, map->MaxPlayers,
                     present ? Scenario_Max_Players(i) : 0, modes, present ? "present" : "missing", name);
    }
}

void Auto_Option(char const *options, char const *key, int &value)
{
    if (options == 0)
        return;
    int length = (int)strlen(key);
    for (char const *p = options; p != 0 && *p != 0;) {
        if (strncmp(p, key, length) == 0 && p[length] == '=') {
            value = atoi(p + length + 1);
            return;
        }
        p = strchr(p, ',');
        if (p != 0)
            p++;
    }
}

void Auto_Setup(HWND dialog)
{
    char const *wanted = RA2GetEnv("RA2_SKIRMISH_MAP");
    if (wanted == 0 || *wanted == 0)
        return;
    if (_stricmp(wanted, "list") == 0) {
        Auto_List();
        AutoBack = true;
        return;
    }
    int index = -1;
    for (int i = 0; i < MultiMissionCount() && index == -1; i++)
        if (_stricmp(MultiMissionAt(i)->ScenarioFile, wanted) == 0)
            index = i;
    if (index == -1 && wanted[0] >= '0' && wanted[0] <= '9')
        index = atoi(wanted);
    MultiMission *map = MultiMissionAt(index);
    if (map == 0) {
        RA2LogAlways("RA2_SKIRMISH_MAP: no map %s", wanted);
        AutoBack = true;
        return;
    }
    char const *modetext = RA2GetEnv("RA2_SKIRMISH_MODE");
    int modeid = Skirmish_Mode_For(map, modetext != 0 && *modetext != 0 ? atoi(modetext) : -1);
    MPGameModeClass *mode = MPGameModeClass::Get(modeid);
    if (mode == 0) {
        RA2LogAlways("RA2_SKIRMISH_MAP: no skirmish mode offers %s", map->ScenarioFile);
        AutoBack = true;
        return;
    }
    if (!Select_Scenario(index)) {
        RA2LogAlways("RA2_SKIRMISH_MAP: %s cannot be selected", map->ScenarioFile);
        AutoBack = true;
        return;
    }
    SessionScenarioIndex = index;
    SessionGameModeID = mode->ID;
    SessionGameMode = mode;
    mode->Setup();
    int most = Scenario_Max_Players(index);
    Hide_Rows(dialog, 1);
    Show_Rows(dialog, 1, most - 1);
    Set_Mode_Label(dialog, mode);
    Set_Map_Label(dialog);
    Show_Preview(dialog);
    int players = most;
    char const *count = RA2GetEnv("RA2_SKIRMISH_PLAYERS");
    if (count != 0 && *count != 0)
        players = atoi(count);
    if (players > most)
        players = most;
    if (players < 2)
        players = 2;
    int ai = 2;
    char const *level = RA2GetEnv("RA2_SKIRMISH_AI");
    if (level != 0 && _stricmp(level, "normal") == 0)
        ai = 1;
    else if (level != 0 && _stricmp(level, "hard") == 0)
        ai = 0;
    for (int slot = 0; slot < kRows; slot++) {
        Select_Data(dialog, AI_Combo(slot), slot < players - 1 ? ai : -1);
        Update_Row(dialog, slot);
    }
    char const *options = RA2GetEnv("RA2_SKIRMISH_OPTIONS");
    int credits = Current.Credits;
    int units = Current.UnitCount;
    int speed = Current.GameSpeed;
    Auto_Option(options, "credits", credits);
    Auto_Option(options, "units", units);
    Auto_Option(options, "speed", speed);
    SendDlgItemMessageA(dialog, 0x511, TBM_SETPOS, 1, credits);
    SendDlgItemMessageA(dialog, 0x50C, TBM_SETPOS, 1, units);
    SendDlgItemMessageA(dialog, 0x529, TBM_SETPOS, 1, 6 - speed);
    static char const *const keys[] = {"short", "super", "ally", "mcv", "crates"};
    for (unsigned i = 0; i < sizeof(Checks) / sizeof(Checks[0]); i++) {
        int on = Current.*Checks[i].Flag ? 1 : 0;
        Auto_Option(options, keys[i], on);
        SendDlgItemMessageA(dialog, Checks[i].Id, BM_SETCHECK, on != 0 ? 1 : 0, 0);
    }
    RA2LogAlways("RA2_SKIRMISH_MAP: %s (index %d), mode %d, %d players, AI %d", map->ScenarioFile, index, mode->ID,
                 players, ai);
    AutoStart = true;
}
// ---- end ----

// game.exe 0x006829F0 (inferred name Skirmish_Command, __fastcall
// dialog, id, lparam, code): WM_COMMAND.
void Skirmish_Command(HWND dialog, int id, int code)
{
    int *result = (int *)GetWindowLongA(dialog, DWL_USER);
    for (int slot = 0; slot < kRows; slot++)
        if (id == AI_Combo(slot)) {
            Update_Row(dialog, slot);
#if RA2_YURI
            Enable_Teams(dialog);  // gamemd.exe 0x006ACF2A
#endif
            return;
        }
#if RA2_YURI
    // gamemd.exe 0x006ADB92: a start position chosen (CBN_SELCHANGE).
    if (Start_Combo_Player(id) != -1) {
        if (code == CBN_SELCHANGE)
            Start_Changed(dialog, id);
        return;
    }
    if (Team_Combo_Player(id) != -1)
        return;
#endif
    if (id == kStart || id == kBack) {
        if (code == BN_CLICKED && result != 0)
            Skirmish_Leave(dialog, id, result);
        return;
    }
    if (id == kMapChoice) {
        Skirmish_Choose_Map(dialog);
        return;
    }
    if (Color_Combo_Player(id) != -1) {
        if (code == CBN_SELCHANGE)
            Color_Changed(dialog, id);
        return;
    }
    int player = Country_Combo_Player(id);
    if (player != -1)
        Show_Flag(dialog, player);
}

// game.exe 0x00683D10 (inferred name Skirmish_Procedure). 0x4E9 names
// the choice of an AI, country or colour combo in the status line.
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
        if (MapPreview != 0) {
            OwnerDrawData *data = OwnerDraw::Find_Data(GetDlgItem(dialog, kPreview));
            if (data == 0 || !data->PaintSuppressed)
                MapPreview->Draw(dialog);
        }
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
        wchar_t const *text = 0;
        bool ai = false;
        for (int slot = 0; slot < kRows; slot++)
            if (id == AI_Combo(slot))
                ai = true;
        if (ai) {
            LRESULT item = query->Value;
            if (item == -1)
                item = SendDlgItemMessageA(dialog, id, CB_GETCURSEL, 0, 0);
            LRESULT value = SendDlgItemMessageA(dialog, id, CB_GETITEMDATA, (WPARAM)item, 0);
            switch (value) {
            case -1:
                text = StringTable::LoadString("STT:PlayerNone", 0, kFile, 0x85);
                break;
            case 2:
                text = StringTable::LoadString("STT:PlayerDumbAI", 0, kFile, 0x87);
                break;
            case 1:
                text = StringTable::LoadString("STT:PlayerSmartAI", 0, kFile, 0x89);
                break;
            case 0:
                text = StringTable::LoadString("STT:PlayerGeniusAI", 0, kFile, 0x8B);
                break;
            default:
                break;
            }
        } else if (Country_Combo_Player(id) != -1) {
            int country = Country_Of(dialog, id, (int)query->Value);
            if (country != -1)
                text = Country_Tool_Tip(country);
        } else if (Color_Combo_Player(id) != -1) {
            text = Color_Tool_Tip(Color_Of(dialog, id, (int)query->Value));
        }
        if (text != 0) {
            int i = 0;
            for (; text[i] != 0 && i < kToolTipLength - 1; i++)
                query->Text[i] = text[i];
            query->Text[i] = 0;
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

// game.exe 0x0046AAB0 (inferred name, Object.cpp): a house type by name
// ("<random>" for -2 and -3, "<none>" for others out of range).
void Put_House_Type(CCINIClass &ini, char const *section, char const *entry, int index)
{
    if (index == -2 || index == -3) {
        ini.Put_String(section, entry, "<random>");
        return;
    }
    char const *name = "<none>";
    if (index != -1 && index >= 0 && index < HouseTypeClass::Count())
        name = HouseTypeClass::Get(index)->ID;
    ini.Put_String(section, entry, name);
}

// game.exe 0x00670380 (inferred name Session_Write_MultiPlayer_Settings,
// __thiscall Session). Partial: Handle, Color, ColorEx, Side, SideEx,
// GameMode and [Skirmish]; PhoneIndex, WOLLimitResolution, LastNickSlot,
// [LAN], [WonlinePref], [SerialDefaults], [InitStrings] and [PhoneBook]
// are left as they are in RA2.INI (the port does not hold them yet).
void Session_Write_MultiPlayer_Settings(void)
{
    RA2Log("unported: Session settings written to RA2.INI (0x00670380) except Handle, Color, Side, GameMode and "
           "[Skirmish]");
    wchar_t wide[0x14];
    int i = 0;
    for (; PlayerHandle[i] != 0 && i < 0x13; i++)
        wide[i] = (unsigned char)PlayerHandle[i];
    wide[i] = 0;
    RA2INI.Put_UnicodeString("MultiPlayer", "Handle", wide);
    RA2INI.Put_Int("MultiPlayer", "Color", SessionColor);
    RA2INI.Put_Int("MultiPlayer", "ColorEx", SessionColorEx);
    Put_House_Type(RA2INI, "MultiPlayer", "Side", SessionSide);
    RA2INI.Put_Int("MultiPlayer", "SideEx", SessionSideEx);
    RA2INI.Put_Int("MultiPlayer", "GameMode", SessionGameMode != 0 ? SessionGameMode->ID : 0);
    Write_Game_Prefs(SkirmishPrefs, RA2INI, "Skirmish");
    CCFileClass file(RA2_INI_NAME);
    RA2INI.Save(file, false);
}

} // namespace

bool Skirmish_AI_Beyond(int players)
{
    return AI_Beyond(players);
}

bool Skirmish_Dialog(void)
{
    int result = -1;
    // 0x0064BAC0 and the houses' vtable +0x64: the countries of the rules,
    // then RulesClass::Read_Sides 0x0064BC10 (the countries' side indices,
    // which Read_Scenario needs for the player's side).
    Rules_Read_Countries(*RuleINI);
    Read_House_Types(*RuleINI);
    Rules_Read_Sides(*RuleINI);
#if RA2_YURI
    Load_Coop_Setup_Art();  // gamemd.exe 0x006AE317
#endif
    HWND dialog = UI::BeginDialog(0x102, Skirmish_Procedure, 0);
    if (dialog != NULL) {
        SkirmishDialog = dialog;
        SetWindowLongA(dialog, DWL_USER, (LONG)&result);
        UI::FocusOnWindow(dialog);
        RA2LogAlways("Skirmish set-up shown");  // port: autotests (Phase 5 finishing pass, ui)
        while (result != kStart && result != kBack) {
            if (UI::Updated() == 1)
                break;
            // ---- Phase 7 (m7.4, port only): the test driver's start ----
            if (AutoStart || AutoBack) {
                bool start = AutoStart;
                AutoStart = AutoBack = false;
                Skirmish_Leave(dialog, start ? kStart : kBack, &result);
                continue;
            }
            // ---- end ----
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
        SkirmishDialog = NULL;
    }
    delete MapPreview;
    MapPreview = 0;
#if RA2_YURI
    Free_Coop_Setup_Art();  // gamemd.exe 0x006AE3B0
#endif
    Session_Write_MultiPlayer_Settings();
    if (result == kBack && MainWindow != NULL)
        Draw_Shell_Background(0, true);
    return result == kStart;
}
