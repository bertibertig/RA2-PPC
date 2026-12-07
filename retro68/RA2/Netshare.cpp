// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// netshare.cpp of game.exe 1.006 (see Netshare.h), with the dialog stack
// of WinModem.cpp (0x00735700..0x00735B20) that the map choice opens its
// dialog on.

#include "Netshare.h"
#include "Shell.h"

#include <stdio.h>
#include <string.h>

#include "Ccfile.h"
#include "Ccini.h"
#include "Externs.h"
#include "Mschoice.h"
#include "Multiplayer.h"
#include "Ownrdraw.h"
#include "Preview.h"
#include "Session.h"
#include "Skirmish.h"
#include "Stringtable.h"
#include "Widestr.h"
#include "ra2_autotest.h"
#include "ra2_platform.h"

namespace {

char const kFile[] = "D:\\Ra2\\netshare.cpp";

int const kMapList = 0x553;
int const kModeList = 0x6EB;
int const kUseMap = 0x6C5;
int const kCreateMap = 0x583;
int const kCancel = 0x5C0;

// --- The dialog stack of WinModem.cpp ------------------------------------

struct ModemDialog
{
    HWND Window;
    int ID;
};
int const kModemMax = 0x40;
ModemDialog ModemStack[kModemMax];   // 0x00B25BB8
int ModemCount = 0;                  // 0x00B25DE0
HWND ModemTop = NULL;                // 0x00B25DD4
int ModemTopID = 0;                  // 0x00B25DD8
int ModemResult = 0;                 // 0x00B25DDC

bool Modem_Is_Open(HWND dialog)
{
    for (int i = 0; i < ModemCount; i++)
        if (ModemStack[i].Window == dialog)
            return true;
    return false;
}

// game.exe 0x00735700 (inferred name Modem_Create_Dialog, __fastcall
// instance, id; stack parent, procedure, show): template `id` of the exe
// as a modeless dialog of `parent` (WM_INITDIALOG gets 0), its controls
// scaled, on top of the stack.
HWND Modem_Create_Dialog(int id, HWND parent, DLGPROC procedure, bool show)
{
    if (ModemCount >= kModemMax)
        return NULL;
    int slot = ModemCount;
    ModemStack[slot].Window = NULL;
    ModemStack[slot].ID = 0;
    HRSRC resource = FindResourceA((HMODULE)ProgramInstance, MAKEINTRESOURCEA(id), RT_DIALOG);
    void *dialogtemplate = 0;
    if (resource != NULL) {
        HGLOBAL handle = LoadResource((HMODULE)ProgramInstance, resource);
        dialogtemplate = handle != NULL ? LockResource(handle) : 0;
    }
    if (dialogtemplate == 0)
        return NULL;
    ModemCount++;
    HWND dialog = CreateDialogIndirectParamA(ProgramInstance, dialogtemplate, parent, procedure, 0);
    if (dialog == NULL) {
        ModemCount--;
        return NULL;
    }
    OpenDialogs++;
    Add_Modeless_Dialog(dialog);
    OwnerDraw::ScaleControls(dialog);
    ModemStack[slot].Window = dialog;
    ModemStack[slot].ID = id;
    if (show)
        ShowWindow(dialog, SW_SHOWNORMAL);
    SetForegroundWindow(dialog);
    SetFocus(dialog);
    ModemTop = dialog;
    ModemTopID = id;
    return dialog;
}

// game.exe 0x007357E0 (inferred name Modem_End_Dialog, __fastcall dialog,
// result): closes `dialog` (the top one when NULL) and every dialog above
// it, with the close transition; the one below gets the focus and 0x4B0.
// The result goes to Modem_Dialog_Loop.
bool Modem_End_Dialog(HWND dialog, int result)
{
    if (dialog == NULL) {
        if (ModemCount == 0)
            return false;
        dialog = ModemStack[ModemCount - 1].Window;
        if (dialog == NULL)
            return false;
    }
    int at = -1;
    for (int i = 0; i < ModemCount; i++)
        if (ModemStack[i].Window == dialog) {
            at = i;
            break;
        }
    if (at == -1)
        return false;
    OwnerDraw::Close_Transition(dialog);
    for (int i = ModemCount - 1; i >= at; i--) {
        Remove_Modeless_Dialog(ModemStack[i].Window);
        DestroyWindow(ModemStack[i].Window);
        OpenDialogs--;
    }
    ModemCount = at;
    ModemResult = result;
    if (at == 0) {
        ModemTop = NULL;
        ModemTopID = 0;
        SetFocus(MainWindow);
        return true;
    }
    HWND below = ModemStack[at - 1].Window;
    SetForegroundWindow(below);
    InvalidateRect(below, NULL, FALSE);
    UpdateWindow(below);
    ModemTop = below;
    ModemTopID = ModemStack[at - 1].ID;
    SetFocus(below);
    SendMessageA(below, 0x4B0, 0, 0);
    return true;
}

// game.exe 0x00735940 (__fastcall id): the topmost dialog `id` of the
// stack, NULL when none is open.
HWND Modem_Find_Dialog(int id)
{
    for (int i = ModemCount - 1; i >= 0; i--)
        if (ModemStack[i].ID == id)
            return ModemStack[i].Window;
    return NULL;
}

// game.exe 0x007359E0 (inferred name Modem_Dialog_Loop, __fastcall
// dialog, poll; stack unused, hold, show): the messages pumped (and the
// shell redrawn after a focus change, 0x00517370) until `dialog` is off
// the stack; `poll` true ends it. Returns the result it ended with.
// Port only: ends with 2 when the main window is gone or the autotest
// ends.
int Modem_Dialog_Loop(HWND dialog, bool (*poll)(void), bool hold, bool show)
{
    if (hold) {
        SetForegroundWindow(dialog);
        SendMessageA(dialog, 0x4A9, 0, 1);
    }
    if (show)
        ShowWindow(dialog, SW_SHOWNORMAL);
    while (Modem_Is_Open(dialog)) {
        if (poll != 0 && poll())
            Modem_End_Dialog(NULL, 0);
        Shell_Focus_Redraw(false);
        MSG message;
        while (Modem_Is_Open(dialog) && PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) {
            TranslateMessage(&message);
            DispatchMessageA(&message);
        }
        if (MainWindow == NULL || RA2AutotestShouldQuit()) {
            if (Modem_Is_Open(dialog))
                Modem_End_Dialog(dialog, 2);
            break;
        }
        Sleep(1);
    }
    if (hold && IsWindow(dialog))
        SendMessageA(dialog, 0x4A9, 0, 0);
    return ModemResult;
}

// --- The map choice --------------------------------------------------------

HWND MapDialog = NULL;          // 0x00A728E0
int ShownMap = -1;              // 0x00A728D0 the map the preview shows
int KeptScenario = -1;          // 0x00A72C80 the session's map when the dialog opened
wchar_t ChosenName[0x2C];       // 0x00A72A68 the selected map's description
bool Filling = false;           // 0x00A72D58 the 0x497 set-up runs

int Map_Index_Of(LRESULT item)
{
    MultiMission *const *maps = MultiMissionList();
    for (int i = 0; i < MultiMissionCount(); i++)
        if ((LRESULT)maps[i] == item)
            return i;
    return -1;
}

// The maps `mode` allows (a VectorClass the exe builds in each caller).
int Allowed_Maps(MPGameModeClass const *mode, MultiMission **maps)
{
    int count = 0;
    for (int i = 0; i < MultiMissionCount(); i++)
        if (mode->Allows(MultiMissionAt(i)))
            maps[count++] = MultiMissionAt(i);
    return count;
}

MPGameModeClass *Selected_Mode(HWND dialog)
{
    LRESULT item = SendDlgItemMessageA(dialog, kModeList, LB_GETCURSEL, 0, 0);
    if (item == LB_ERR)
        return 0;
    return (MPGameModeClass *)SendDlgItemMessageA(dialog, kModeList, LB_GETITEMDATA, (WPARAM)item, 0);
}

void Remember_Selected_Name(HWND dialog)
{
    LRESULT item = SendDlgItemMessageA(dialog, kMapList, LB_GETCURSEL, 0, 0);
    MultiMission const *map =
        item == LB_ERR ? 0 : (MultiMission const *)SendDlgItemMessageA(dialog, kMapList, LB_GETITEMDATA, (WPARAM)item, 0);
    if (map == 0)
        ChosenName[0] = 0;
    else {
        Wide_Ncpy(ChosenName, map->Description, 0x2B);
        ChosenName[0x2B] = 0;
    }
}

// game.exe 0x005C7160 (__fastcall dialog, map): the list item of `map`
// selected and scrolled to.
int Select_Map_Item(HWND dialog, MultiMission const *map)
{
    if (map == 0)
        return -1;
    int at = 0;
    LRESULT count = SendDlgItemMessageA(dialog, kMapList, LB_GETCOUNT, 0, 0);
    for (int i = 0; i < count; i++)
        if (SendDlgItemMessageA(dialog, kMapList, LB_GETITEMDATA, (WPARAM)i, 0) == (LRESULT)map)
            at = i;
    SendDlgItemMessageA(dialog, kMapList, LB_SETCURSEL, (WPARAM)at, 0);
    SendDlgItemMessageA(dialog, kMapList, LB_SETTOPINDEX, (WPARAM)at, 0);
    return at;
}

// game.exe 0x005C67C0 (inferred name Map_Dialog_Poll): a newly selected
// map is shown in the preview (the session's scenario switched to it for
// the reading and back), its name kept for the mode list.
bool Map_Dialog_Poll(void)
{
    LRESULT item = SendDlgItemMessageA(MapDialog, kMapList, LB_GETCURSEL, 0, 0);
    if (item != LB_ERR) {
        int index = Map_Index_Of(SendDlgItemMessageA(MapDialog, kMapList, LB_GETITEMDATA, (WPARAM)item, 0));
        if (index != -1 && index != ShownMap) {
            Select_Scenario(index);
            if (!MultiMissionAt(index)->Is_Random_Map())
                Load_Preview(MapDialog);
            else
                RA2Log("unported: the random map preview (PreviewClass::ReadPCXPreview RandMap.img)");
            SessionScenarioIndex = KeptScenario;
            ShownMap = index;
            Select_Scenario(SessionScenarioIndex);
        }
    }
    Remember_Selected_Name(MapDialog);
    // LAN 0x005BBD10, WOL 0x0073E100 and modem 0x0059C880 keep their
    // connections alive here; the skirmish calls Game::CallBack.
    Call_Back();
    return false;
}

// game.exe 0x005C71F0 (inferred name Map_Dialog_Use): "Karte verwenden".
// The mode and map selected become the session's; a skirmish whose
// computer players do not fit on the map asks first. False when nothing
// is selected or the question was cancelled.
bool Map_Dialog_Use(void)
{
    LRESULT item = SendDlgItemMessageA(MapDialog, kMapList, LB_GETCURSEL, 0, 0);
    if (item == LB_ERR)
        return false;
    int index = Map_Index_Of(SendDlgItemMessageA(MapDialog, kMapList, LB_GETITEMDATA, (WPARAM)item, 0));
    if (index == -1)
        return false;
    MPGameModeClass *mode = Selected_Mode(MapDialog);
    MPGameModeClass *old = SessionGameMode;
    // 0x005C7280..: the players the new map and mode have room for
    // (vtable +0x30 and +0xA0 are asked as well; only the network setups
    // use the answers).
    SessionGameMode = mode;
    int players = Scenario_Max_Players(index);
    if (SessionGameMode != 0) {
        int most = SessionGameMode->Max_Players();
        if (most != -1 && most < players)
            players = most;
    }
    SessionGameMode = old;
    bool ask = false;
    if (SessionType == 3 || SessionType == 4)
        RA2Log("unported: the network setups' player check of the map choice (0x005BC430, 0x0075CA30)");
    else if (SessionType == 5)
        ask = Skirmish_AI_Beyond(players);
    if (ask) {
        wchar_t const *text = StringTable::LoadString("GUI:EjectAIPlayers", 0, kFile, 0xA5F);
        wchar_t const *ok = StringTable::LoadString("GUI:Ok", 0, kFile, 0xA60);
        wchar_t const *cancel = StringTable::LoadString("GUI:Cancel", 0, kFile, 0xA61);
        WWMessageBox box(" ");
        if (box.Process(text, ok, cancel, 0, 0) != 0)
            return false;
    }
    if (mode != SessionGameMode) {
        // vtable +0x84 of the old mode does nothing in 1.006.
        if (mode != 0) {
            SessionGameModeID = mode->ID;
            SessionGameMode = mode;
            SessionScenarioIndex = index;
            mode->Setup();
        }
    }
    SessionScenarioIndex = index;
    // vtable +0x24 and +0x18 do nothing in 1.006; +0x68 (0x005B7820)
    // clears the scenario flag 0x400 of the Scenario object 0x00A3D290,
    // which the port does not have yet.
    Modem_End_Dialog(MapDialog, 1);
    HWND setup = Modem_Find_Dialog(0xC2);
    if (setup == NULL)
        setup = Modem_Find_Dialog(0xC9);
    if (setup == NULL)
        setup = Modem_Find_Dialog(0xBC);
    if (setup == NULL)
        setup = Modem_Find_Dialog(0xBD);
    if (setup != NULL && mode != 0) {
        SendMessageA(GetDlgItem(setup, 0x6EC), 0x4B2, 0, (LPARAM)mode->UIName);
        SendMessageA(GetDlgItem(setup, 0x5A8), 0x4B2, 0, (LPARAM)MultiMissionAt(SessionScenarioIndex)->Description);
    }
    // vtable +0x50 does nothing in 1.006.
    return true;
}

void Fill_Map_List_For(HWND dialog, MPGameModeClass const *mode)
{
    static MultiMission *maps[256];
    int count = Allowed_Maps(mode, maps);
    mode->Fill_Map_List(GetDlgItem(dialog, kMapList), maps, count, 0);
}

// game.exe 0x005C69E0 (inferred name Map_Dialog_Procedure). It does not
// go through UI::StandardWndProc.
INT_PTR CALLBACK Map_Dialog_Procedure(HWND dialog, UINT message, WPARAM wparam, LPARAM lparam)
{
    switch (message) {
    case WM_PAINT:
        OwnerDraw::Paint(dialog);
        if (MapPreview != 0)
            MapPreview->Draw(dialog);
        OwnerDraw::Run_Close_Transition(dialog);
        ValidateRect(dialog, NULL);
        return 0;
    case WM_ERASEBKGND:
        return 1;
    case WM_DRAWITEM:
        OwnerDraw::DrawItem((DRAWITEMSTRUCT const *)lparam);
        return 1;
    case WM_NCDESTROY:
        OwnerDraw::Free_Background(dialog);
        return 0;
    case WM_COMMAND: {
        int id = LOWORD(wparam);
        if (id == kUseMap) {
            Map_Dialog_Use();
            return 0;
        }
        if (id == kCreateMap) {
            RA2Log("unported: the random map generator (dialog 0x6B button 0x583, 0x005C84E0)");
            return 0;
        }
        if (id == kCancel) {
            Modem_End_Dialog(dialog, 2);
            return 0;
        }
        if (id == kModeList && !Filling && HIWORD(wparam) == LBN_SELCHANGE) {
            MPGameModeClass *mode = Selected_Mode(dialog);
            if (mode == 0)
                return 0;
            // vtable +0x0C (always true in 1.006; else a message and the
            // first mode, 0x005C3230) and +0x10 (the house numbering of
            // the network players).
            Fill_Map_List_For(dialog, mode);
            EnableWindow(GetDlgItem(dialog, kCreateMap), mode->Random_Maps_Allowed());
            int at = 0;
            LRESULT count = SendDlgItemMessageA(dialog, kMapList, LB_GETCOUNT, 0, 0);
            for (int i = 0; i < count; i++) {
                MultiMission const *map =
                    (MultiMission const *)SendDlgItemMessageA(dialog, kMapList, LB_GETITEMDATA, (WPARAM)i, 0);
                if (map != 0 && Wide_Cmp(map->Description, ChosenName) == 0)
                    at = i;
            }
            SendDlgItemMessageA(dialog, kMapList, LB_SETCURSEL, (WPARAM)at, 0);
            SendDlgItemMessageA(dialog, kMapList, LB_SETTOPINDEX, (WPARAM)at, 0);
            Remember_Selected_Name(MapDialog);
            return 0;
        }
        return 0;
    }
    case 0x497: {
        Filling = true;
        MPGameModeClass *mode = MP_Game_Mode_Or_First(SessionGameModeID);
        Fill_Game_Mode_List(GetDlgItem(dialog, kModeList), SessionGameModeID);
        if (mode != 0)
            Fill_Map_List_For(dialog, mode);
        EnableWindow(GetDlgItem(dialog, kCreateMap), mode != 0 && mode->Random_Maps_Allowed());
        MultiMission const *current = MultiMissionAt(SessionScenarioIndex);
        if (SessionScenarioIndex != -1 && current != 0)
            Select_Map_Item(dialog, current);
        ShownMap = -1;
        Filling = false;
        KeptScenario = SessionScenarioIndex;
        return 0;
    }
    case 0x4E9: {
        ToolTipQuery *query = (ToolTipQuery *)lparam;
        query->Text[0] = 0;
        if (query->Window != NULL && GetDlgCtrlID(query->Window) == kModeList && query->Value != -1) {
            MPGameModeClass const *mode = (MPGameModeClass const *)SendDlgItemMessageA(
                dialog, kModeList, LB_GETITEMDATA, (WPARAM)query->Value, 0);
            if (mode != 0) {
                Wide_Ncpy(query->Text, mode->ToolTip, kToolTipLength - 1);
                query->Text[kToolTipLength - 1] = 0;
            }
        }
        return 1;
    }
    case 0x4EC:
        OwnerDraw::Transition_Complete(dialog);
        return 0;
    default:
        break;
    }
    return 0;
}

} // namespace

int Scenario_Max_Players(int index)
{
    MultiMission const *map = MultiMissionAt(index);
    if (map == 0)
        return 0;
    CCFileClass file(map->ScenarioFile);
    CCINIClass ini;
    if (ini.Load(file, false) == 0)
        return 0;
    int count = 0;
    for (int i = 0; i < 8; i++) {
        char entry[8];
        sprintf(entry, "%d", i);
        if (ini.Get_Int("Waypoints", entry, -1) != -1)
            count++;
    }
    if (count == 0)
        count = ini.Get_Int("RandomMap", "NumPlayers", 0);
    return count;
}

bool Select_Scenario(int index)
{
    if (index == -1) {
        ScenarioFileSize = 0;
        ScenarioOfficial = false;
        ScenarioMaxPlayers = 0;
        ScenarioDescription[0] = 0;
        ScenarioFile[0] = 0;
        ScenarioDigest[0] = 0;
        return false;
    }
    MultiMission const *map = MultiMissionAt(index);
    if (map == 0)
        return false;
    {
        CCFileClass file(map->ScenarioFile);
        if (!file.Is_Available()) {
            // The exe asks for the CD that has the map (0x00671F00,
            // 0x00671F90) or says it is missing (line 0xCF0).
            RA2Log("unported: the map %s is missing: the CD request (0x005C7C30)", map->ScenarioFile);
            return false;
        }
    }
    Wide_Ncpy(ScenarioDescription, map->Description, 0x2B);
    ScenarioDescription[0x2B] = 0;
    strcpy(ScenarioDigest, map->Digest);
    strcpy(ScenarioFile, map->ScenarioFile);
    // The exe also copies the file name to Scenario +0x83C (0x00A3D290),
    // which the port does not have yet.
    ScenarioOfficial = map->Official;
    int players = Scenario_Max_Players(index);
    if (SessionGameMode != 0) {
        int most = SessionGameMode->Max_Players();
        if (most != -1 && most < players)
            players = most;
    }
    if (SessionType == 4)
        RA2Log("unported: the Westwood Online player limits (0x0073C3A0, 0x0073C370)");
    ScenarioMaxPlayers = players;
    CCFileClass file(ScenarioFile);
    ScenarioFileSize = (int)file.Size();
    return true;
}

// Partial: the network cases (1/2 modem, 3 LAN, 4 WOL: the map is sent
// or checked against the host's digest) are not ported; the skirmish
// takes the default path.
void Load_Preview(HWND dialog)
{
    delete MapPreview;
    MapPreview = 0;
    if (SessionType >= 1 && SessionType <= 4)
        RA2Log("unported: the network map transfer of the preview (0x005C7570 case %d)", SessionType);
    CCFileClass file(ScenarioFile);
    if (file.Is_Available())
        MapPreview = new PreviewClass;
    if (MapPreview != 0) {
        MapPreview->Read_Preview(ScenarioFile);
        InvalidateRect(dialog, NULL, FALSE);
    }
}

void Set_Mode_Label(HWND dialog, MPGameModeClass const *mode)
{
    SendMessageA(GetDlgItem(dialog, 0x6EC), 0x4B2, 0, (LPARAM)(mode != 0 ? mode->UIName : L""));
}

void Set_Map_Label(HWND dialog)
{
    SendMessageA(GetDlgItem(dialog, 0x5A8), 0x4B2, 0, (LPARAM)ScenarioDescription);
}

int Map_Dialog(HWND parent)
{
    Draw_Shell_Background(0, true);
#if RA2_YURI
    Load_Customize_Battle_Art();  // gamemd.exe 0x005E68AC
#endif
    MapDialog = Modem_Create_Dialog(0x6B, MainWindow, Map_Dialog_Procedure, false);
    if (MapDialog == NULL)
        return 2;
    UI::RegisterWindow(MapDialog, 0x6B);
    SendMessageA(MapDialog, 0x4A9, 0, 1);
    ShowWindow(MapDialog, SW_SHOWNORMAL);
    int result = Modem_Dialog_Loop(MapDialog, Map_Dialog_Poll, true, true);
#if RA2_YURI
    Free_Customize_Battle_Art();  // gamemd.exe 0x005E6916
#endif
    return result;
}
