// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// LoadDlg.CPP of game.exe 1.006 (Loaddlg.h): the load dialog over the
// save games. Names are YRpp's where it has them, else inferred
// (re/symbols/functions.csv).

#include "Loaddlg.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

#include "Externs.h"
#include "Ownrdraw.h"
#include "Mschoice.h"
#include "Saveload.h"
#include "Scenario.h"
#include "Session.h"
#include "Stringtable.h"
#include "Widestr.h"
#include "ra2_autotest.h"
#include "ra2_platform.h"

namespace {

char const kFile[] = "D:\\Ra2\\LoadDlg.CPP";

// The cell 0x4A8 takes (type 1: text).
struct List_Cell
{
    int Type;
    wchar_t const *Text;
};

void Widen(char const *text, wchar_t *out, int size)
{
    int i = 0;
    for (; text[i] != 0 && i < size - 1; i++)
        out[i] = (unsigned char)text[i];
    out[i] = 0;
}

// game.exe 0x0053C650: newest first.
int Compare_Entries(void const *left, void const *right)
{
    FileEntryClass const *a = *(FileEntryClass *const *)left;
    FileEntryClass const *b = *(FileEntryClass *const *)right;
    return -CompareFileTime(&a->DateTime, &b->DateTime);
}

// game.exe 0x0053B3D0 (inferred name Load_Dialog_Procedure): "Laden"
// (0x40F) or a double click on a list entry load, "Zurück" (0x686)
// leaves; 0x497 makes the list's columns: the description at 2 (0xF9
// wide), the date at 0xFF (0x38), the time at 0x13B (to the right).
// WM_PAINT runs a pending close transition (0x005E5F20), which the
// port's StandardWndProc has already done; WM_MOVING (0x216,
// Game::OnWindowMoving) does not occur on the Mac.
INT_PTR CALLBACK Load_Dialog_Procedure(HWND dialog, UINT message, WPARAM wparam, LPARAM lparam)
{
    LRESULT handled = UI::StandardWndProc(dialog, message, wparam, lparam);
    if (handled != 0)
        return (INT_PTR)handled;
    switch (message) {
    case WM_PAINT:
        return 1;
    case WM_COMMAND: {
        LoadOptionsClass *options = (LoadOptionsClass *)GetWindowLongA(dialog, DWL_USER);
        if (options == 0)
            break;
        int id = LOWORD(wparam);
        if (id == 0x40F) {
            if (HIWORD(wparam) == BN_CLICKED) {
                options->State = 0x40F;
                return 0;
            }
        } else if (id == 0x525) {
            if (HIWORD(wparam) == LBN_DBLCLK && SendMessageA((HWND)lparam, LB_GETCOUNT, 0, 0) > 0) {
                options->State = 0x40F;
                return 0;
            }
        } else if (id == 0x686) {
            options->State = 2;
            return 0;
        }
        break;
    }
    case 0x497:
        SendDlgItemMessageA(dialog, 0x525, 0x4A6, 0xF9, 2);
        SendDlgItemMessageA(dialog, 0x525, 0x4A6, 0x38, 0xFF);
        SendDlgItemMessageA(dialog, 0x525, 0x4A6, 0, 0x13B);
        break;
    default:
        break;
    }
    return 0;
}

// game.exe 0x0053B280 (__fastcall, the save dialog's WM_COMMAND): a new
// selection in the list 0x527 puts the entry's description (or, for the
// empty slot, the default description +0x0C) into the edit 0x526 and
// selects it; "Zurück" (0x686) leaves (2), "Speichern" (0x6C7) saves (1).
void Save_Dialog_Command(HWND dialog, int id, HWND control, int code)
{
    LoadOptionsClass *options = (LoadOptionsClass *)GetWindowLongA(dialog, DWL_USER);
    if (options == 0)
        return;
    if (id == 0x527) {
        if (code != LBN_SELCHANGE || SendMessageA(control, LB_GETCOUNT, 0, 0) <= 0)
            return;
        int row = (int)SendMessageA(control, LB_GETCURSEL, 0, 0);
        if (row == -1)
            return;
        FileEntryClass *file = (FileEntryClass *)SendMessageA(control, LB_GETITEMDATA, (WPARAM)row, 0);
        wchar_t const *text = 0;
        if (file != 0 && file->Valid && !file->OldVersion)
            text = file->Description;
        else
            text = options->Description;
        if (text != 0)
            SendMessageA(GetDlgItem(dialog, 0x526), 0x4B2, 0, (LPARAM)text);
        SetFocus(GetDlgItem(dialog, 0x526));
        SendMessageA(GetDlgItem(dialog, 0x526), EM_SETSEL, 0, -1);
    } else if (id == 0x686) {
        if (code == 0)
            options->State = 2;
    } else if (id == 0x6C7) {
        if (code == 0)
            options->State = 1;
    }
}

// game.exe 0x0053B530: the save dialog 0x2B4. 0x497 limits the edit to
// 0x4F characters and makes the list's columns; 0x4DA (Return in the
// edit) saves.
INT_PTR CALLBACK Save_Dialog_Procedure(HWND dialog, UINT message, WPARAM wparam, LPARAM lparam)
{
    LRESULT handled = UI::StandardWndProc(dialog, message, wparam, lparam);
    if (handled != 0)
        return (INT_PTR)handled;
    switch (message) {
    case WM_PAINT:
        return 1;
    case WM_COMMAND:
        Save_Dialog_Command(dialog, LOWORD(wparam), (HWND)lparam, HIWORD(wparam));
        return 0;
    case 0x497:
        SendMessageA(GetDlgItem(dialog, 0x526), EM_LIMITTEXT, 0x4F, 0);
        SendDlgItemMessageA(dialog, 0x527, 0x4A6, 0xF9, 2);
        SendDlgItemMessageA(dialog, 0x527, 0x4A6, 0x38, 0xFF);
        SendDlgItemMessageA(dialog, 0x527, 0x4A6, 0, 0x13B);
        return 0;
    case 0x4DA: {
        LoadOptionsClass *options = (LoadOptionsClass *)GetWindowLongA(dialog, DWL_USER);
        if (options != 0)
            options->State = 1;
        return 0;
    }
    default:
        return 0;
    }
}

// game.exe 0x0053B650: the delete dialog 0x2B5; "Löschen" (0x6C8) asks.
INT_PTR CALLBACK Delete_Dialog_Procedure(HWND dialog, UINT message, WPARAM wparam, LPARAM lparam)
{
    LRESULT handled = UI::StandardWndProc(dialog, message, wparam, lparam);
    if (handled != 0)
        return (INT_PTR)handled;
    switch (message) {
    case WM_PAINT:
        return 1;
    case WM_COMMAND: {
        LoadOptionsClass *options = (LoadOptionsClass *)GetWindowLongA(dialog, DWL_USER);
        if (options == 0 || HIWORD(wparam) != 0)
            return 0;
        if (LOWORD(wparam) == 0x686)
            options->State = 2;
        else if (LOWORD(wparam) == 0x6C8)
            options->State = 1;
        return 0;
    }
    case 0x497:
        SendDlgItemMessageA(dialog, 0x528, 0x4A6, 0xF9, 2);
        SendDlgItemMessageA(dialog, 0x528, 0x4A6, 0x38, 0xFF);
        SendDlgItemMessageA(dialog, 0x528, 0x4A6, 0, 0x13B);
        return 0;
    default:
        return 0;
    }
}

int Message(char const *label, int line, char const *button1, char const *button2 = 0)
{
    WWMessageBox box("");
    return box.Process(StringTable::LoadString(label, 0, kFile, line),
                       StringTable::LoadString(button1, 0, kFile, line),
                       button2 ? StringTable::LoadString(button2, 0, kFile, line) : 0, 0, 0);
}

} // namespace

// The inlined constructor of 0x0053C040.
FileEntryClass::FileEntryClass(void)
{
    Description[0] = 0;
    Filename[0] = 0;
    ScenarioNumber = 0;
    Scenario = -1;
    PlayerHouse[0] = 0;
    CampaignIndex = -1;
    DateTime.dwLowDateTime = 0;
    DateTime.dwHighDateTime = 0;
    Valid = true;
    OldVersion = false;
    GameType = 0;
}

// game.exe 0x0053B0E0
LoadOptionsClass::LoadOptionsClass(void)
{
    State = 0;
    Mode = 0;
    Description = 0;
    Extension = "SAV";
    Files = 0;
    FileCount = 0;
    FileCapacity = 0;
}

// game.exe 0x0053B130
LoadOptionsClass::~LoadOptionsClass(void)
{
    Clear_Files();
    delete[] Files;
}

// game.exe 0x0053C010
void LoadOptionsClass::Clear_Files(void)
{
    for (int i = 0; i < FileCount; i++)
        delete Files[i];
    FileCount = 0;
}

void LoadOptionsClass::Add_File(FileEntryClass *entry)
{
    if (FileCount >= FileCapacity) {
        int capacity = FileCapacity + 10;
        FileEntryClass **list = new FileEntryClass *[capacity];
        for (int i = 0; i < FileCount; i++)
            list[i] = Files[i];
        delete[] Files;
        Files = list;
        FileCapacity = capacity;
    }
    Files[FileCount++] = entry;
}

// game.exe 0x0053B190
bool LoadOptionsClass::LoadDialog(void)
{
    Mode = 1;
    return Process();
}

// game.exe 0x0053B1B0
void LoadOptionsClass::SaveDialog(wchar_t const *description)
{
    Mode = 2;
    Description = description != 0 ? description : Scen.UINameText;
    Process();
}

// game.exe 0x0053B1E0
void LoadOptionsClass::DeleteDialog(void)
{
    Mode = 3;
    Description = 0;
    Process();
}

// game.exe 0x0053C680 (LoadMission): the "loading" note (TXT_LOADING,
// 0x006001E0) over the mouse hidden, the end of the running game
// (0x00672E70; GameActive and the movie flags 0x00A40D04/0x00A40380
// cleared), LoadGame 0x00656890. The port shows no note.
bool LoadOptionsClass::Load_Mission(char const *file)
{
    return Load_Game(file);
}

// game.exe 0x0053C760: the "saving" note (TXT_SAVING_GAME) and
// SaveGame 0x006554A0.
bool LoadOptionsClass::Save_Mission(char const *file, wchar_t const *description)
{
    return Save_Game(file, description);
}

// game.exe 0x0053C7D0
bool LoadOptionsClass::Delete_Mission(char const *file)
{
    return DeleteFileA(file) == TRUE;
}

// game.exe 0x0053C5C0. Yuri's Revenge (gamemd.exe 0x00559C20) counts
// only a save whose summary reads and is of its own version, so Red
// Alert 2 saves beside it do not enable "Einsatz laden".
bool LoadOptionsClass::Has_Saved_Games(void) const
{
    char pattern[0x40];
    sprintf(pattern, "*.%.3s", Extension);
    WIN32_FIND_DATAA found;
    HANDLE search = FindFirstFileA(pattern, &found);
    bool any = false;
    if (search != INVALID_HANDLE_VALUE) {
        do {
            if ((found.dwFileAttributes & 0x116) == 0 && _stricmp(found.cFileName, "SAVEGAME.NET") != 0) {
#if RA2_YURI
                FileEntryClass entry;
                if (!const_cast<LoadOptionsClass *>(this)->Get_File_Entry(&entry, found) || entry.OldVersion)
                    continue;
#endif
                any = true;
                break;
            }
        } while (FindNextFileA(search, &found));
        FindClose(search);
    }
    return any;
}

// game.exe 0x0053C7F0: the save's summary (SavegameInformation); a save
// of another version is kept but marked (not listed); the file name
// (the short one when the long one is empty) and the write time.
bool LoadOptionsClass::Get_File_Entry(FileEntryClass *entry, WIN32_FIND_DATAA const &data)
{
    if (entry == 0 || _stricmp(data.cFileName, "SAVEGAME.NET") == 0)
        return false;
    SavegameInformation info;
    if (!info.ReadFromFile(data.cFileName))
        return false;
    memcpy(entry->Description, info.Description, sizeof(entry->Description));
    entry->OldVersion = info.InternalVersion != SAVEGAME_VERSION;
    entry->Valid = true;
    entry->ScenarioNumber = info.ScenarioNumber;
    entry->CampaignIndex = info.CampaignIndex;
    entry->GameType = info.GameType;
    strncpy(entry->Filename, data.cFileName, sizeof(entry->Filename) - 1);
    entry->Filename[sizeof(entry->Filename) - 1] = 0;
    memcpy(entry->PlayerHouse, info.PlayerHouse, sizeof(entry->PlayerHouse));
    if (entry->Filename[0] == 0) {
        strncpy(entry->Filename, data.cAlternateFileName, sizeof(entry->Filename) - 1);
        entry->Filename[sizeof(entry->Filename) - 1] = 0;
    }
    entry->DateTime = data.ftLastWriteTime;
    return true;
}

// game.exe 0x0053C040 (mode 1): every save game of the folder, newest
// first, its description, a "*" at 200 for a multiplayer save
// (GameType != 0), the local date at 0xFF and the time at 0x13B; the
// first loadable entry selected. Partial: the save mode's "new save"
// entry (0x0053C0AB..) follows with saving.
void LoadOptionsClass::Fill_List(HWND list)
{
    Clear_Files();
    if (Mode == 2) {
        // The empty slot ("[LEERER SLOT]", TXT_EMPTY_SLOT; not Valid, so
        // saving there makes a new file); dated now, so it sorts first.
        FileEntryClass *slot = new FileEntryClass;
        wchar_t const *empty = StringTable::LoadString("TXT_EMPTY_SLOT", 0, kFile, 0x2F8);
        int n = 0;
        for (; empty != 0 && empty[n] != 0 && n < 0x7F; n++)
            slot->Description[n] = empty[n];
        slot->Description[n] = 0;
        // Scen +0x834, +0x11FC, +0x224C as in 0x0053C0BB (the exe takes
        // the player's house name from the house type's UIName text in a
        // game; the port leaves it empty, the list does not show it).
        slot->ScenarioNumber = Scen.MissionNumber;
        slot->CampaignIndex = Scen.ScenarioIndex;
        SYSTEMTIME now;
        GetSystemTime(&now);
        SystemTimeToFileTime(&now, &slot->DateTime);
        slot->Valid = false;
        slot->GameType = SessionType;
        Add_File(slot);
    }
    char pattern[0x80];
    sprintf(pattern, "*.%.3s", Extension);
    WIN32_FIND_DATAA found;
    HANDLE search = FindFirstFileA(pattern, &found);
    FileEntryClass *entry = 0;
    if (search != INVALID_HANDLE_VALUE) {
        do {
            if ((found.dwFileAttributes & 0x116) != 0)
                continue;
            if (entry == 0)
                entry = new FileEntryClass;
            if (Get_File_Entry(entry, found)) {
                Add_File(entry);
                entry = 0;
            }
        } while (FindNextFileA(search, &found));
        delete entry;
        FindClose(search);
    }
    if (FileCount <= 0)
        return;
    qsort(Files, FileCount, sizeof(Files[0]), Compare_Entries);
    SendMessageA(list, LB_RESETCONTENT, 0, 0);
    for (int i = 0; i < FileCount; i++) {
        FileEntryClass *file = Files[i];
        if (file->OldVersion)
            continue;
        WPARAM row = (WPARAM)SendMessageA(list, 0x4CD, 0, (LPARAM)file->Description);
        if (file->GameType != 0) {
            List_Cell cell = {1, L"*"};
            SendMessageA(list, 0x4A8, row << 16 | 200, (LPARAM)&cell);
        }
        if (file->DateTime.dwHighDateTime != 0xFFFFFFFF && file->DateTime.dwLowDateTime != 0xFFFFFFFF) {
            FILETIME local;
            SYSTEMTIME time;
            char text[0x80];
            wchar_t wide[0x80];
            FileTimeToLocalFileTime(&file->DateTime, &local);
            FileTimeToSystemTime(&local, &time);
            GetDateFormatA(LOCALE_USER_DEFAULT, DATE_SHORTDATE, &time, NULL, text, sizeof(text));
            Widen(text, wide, 0x80);
            List_Cell date = {1, wide};
            SendMessageA(list, 0x4A8, (row << 16) | 0xFF, (LPARAM)&date);
            GetTimeFormatA(LOCALE_USER_DEFAULT, 0, &time, NULL, text, sizeof(text));
            Widen(text, wide, 0x80);
            List_Cell clock = {1, wide};
            SendMessageA(list, 0x4A8, (row << 16) | 0x13B, (LPARAM)&clock);
        }
        SendMessageA(list, LB_SETITEMDATA, row, (LPARAM)file);
    }
    if (Mode == 1) {
        for (int i = 0; i < FileCount; i++) {
            if (Files[i]->Valid && !Files[i]->OldVersion) {
                SendMessageA(list, LB_SETCURSEL, (WPARAM)i, 0);
                SendMessageA(list, LB_SETTOPINDEX, (WPARAM)i, 0);
                break;
            }
        }
    } else if (Mode == 2 || Mode == 3) {
        SendMessageA(list, LB_SETCURSEL, 0, 0);
        SendMessageA(list, LB_SETTOPINDEX, 0, 0);
    }
}

// game.exe 0x0053B770 (inferred name Process): the dialog of the mode:
// 1 load (0xB7, list 0x525, title vtable +0x14 GUI:LoadMissionMenu),
// 2 save (0x2B4, list 0x527, edit 0x526 with the default description,
// title GUI:SaveMissionMenu), 3 delete (0x2B5, list 0x528,
// GUI:DeleteMissionMenu); "Mission auswählen" (0x40C) hidden outside a
// game. The loop runs until a button answers; then:
//  load: the selected save (not of another version) is loaded (vtable +4)
//    after the CD check (not ported); failure: TXT_ERROR_LOADING_GAME.
//  save: the trimmed description (empty: TXT_MUSTENTER_DESCRIPTION); the
//    empty slot gets a new name SAVE%04lX.SAV from rand() that no file
//    has yet, an existing save its own file (TXT_CONFIRM_SAVE asks);
//    vtable +8 saves; TXT_ERROR_SAVING_GAME or TXT_GAME_WAS_SAVED.
//  delete: "TXT_DELETE_FILE_QUERY <description>", yes deletes (vtable
//    +0xC) and removes the row; the dialog stays while rows are left.
// Not ported: the free disk space check of mode 2 (0x00482C80 against
// +0x10, TXT_DISKFULL) and the callback +0x14.
bool LoadOptionsClass::Process(void)
{
    HWND dialog = NULL;
    HWND list = NULL;
    if (Mode == 1) {
        dialog = UI::BeginDialog(0xB7, Load_Dialog_Procedure, 0);
        list = GetDlgItem(dialog, 0x525);
        SendMessageA(GetDlgItem(dialog, 0x694), 0x4B2, 0,
                     (LPARAM)StringTable::LoadString("GUI:LoadMissionMenu", 0, kFile, 0x4C0));
    } else if (Mode == 2) {
        dialog = UI::BeginDialog(0x2B4, Save_Dialog_Procedure, 0);
        list = GetDlgItem(dialog, 0x527);
        SendMessageA(GetDlgItem(dialog, 0x526), 0x4B2, 0, (LPARAM)Description);
        SendMessageA(GetDlgItem(dialog, 0x694), 0x4B2, 0,
                     (LPARAM)StringTable::LoadString("GUI:SaveMissionMenu", 0, kFile, 0x4C6));
    } else if (Mode == 3) {
        dialog = UI::BeginDialog(0x2B5, Delete_Dialog_Procedure, 0);
        list = GetDlgItem(dialog, 0x528);
        SendMessageA(GetDlgItem(dialog, 0x694), 0x4B2, 0,
                     (LPARAM)StringTable::LoadString("GUI:DeleteMissionMenu", 0, kFile, 0x4CC));
    }
    // 0x00672F10 (In_Game): a game is running.
    if (!GameActive)
        ShowWindow(GetDlgItem(dialog, 0x40C), SW_HIDE);
    State = -1;
    if (dialog == NULL)
        return false;
    SetWindowLongA(dialog, DWL_USER, (LONG)this);
    if (list != NULL) {
        Fill_List(list);
        EnableWindow(GetDlgItem(dialog, 1), SendMessageA(list, LB_GETCOUNT, 0, 0) > 0);
    }
    UI::FocusOnWindow(dialog);
    for (;;) {
        while (State == -1) {
            if (UI::Updated() == 1)
                State = 2;
            Shell_Focus_Redraw(false);
            // Port only: the window is gone or the autotest ends.
            if (MainWindow == NULL || RA2AutotestShouldQuit()) {
                State = 2;
                break;
            }
            Sleep(1);
        }
        if (State != 1 && State != 0x40F)
            break;
        int selected = list != NULL ? (int)SendMessageA(list, LB_GETCURSEL, 0, 0) : -1;
        FileEntryClass *file = selected != -1 ? (FileEntryClass *)SendMessageA(list, LB_GETITEMDATA, (WPARAM)selected, 0) : 0;
        if (Mode == 1) {
            if (file != 0 && !file->OldVersion) {
                ShowWindow(dialog, SW_HIDE);
                if (Load_Mission(file->Filename))
                    break;
                ShowWindow(dialog, SW_SHOW);
                Message("TXT_ERROR_LOADING_GAME", 0x218, "TXT_OK");
                ShowWindow(dialog, SW_HIDE);
                ShowWindow(dialog, SW_SHOW);
            }
            State = -1;
        } else if (Mode == 2) {
            wchar_t text[0x51];
            text[0] = 0;
            SendMessageA(GetDlgItem(dialog, 0x526), 0x4B3, 0x50, (LPARAM)text);
            text[0x50] = 0;
            // CRT::wcstrim: the blanks at both ends.
            int start = 0, end = (int)wcslen(text);
            while (start < end && (text[start] == L' ' || text[start] == L'\t'))
                start++;
            while (end > start && (text[end - 1] == L' ' || text[end - 1] == L'\t'))
                end--;
            memmove(text, text + start, (size_t)(end - start) * sizeof(wchar_t));
            text[end - start] = 0;
            if (text[0] == 0) {
                Message("TXT_MUSTENTER_DESCRIPTION", 0x230, "TXT_OK");
                SetFocus(GetDlgItem(dialog, 0x526));
                SendMessageA(GetDlgItem(dialog, 0x526), EM_SETSEL, (WPARAM)-1, -1);
                State = -1;
                continue;
            }
            char name[0x100];
            if (file == 0 || !file->Valid) {
                for (;;) {
                    sprintf(name, "SAVE%04lX.%.3s", (unsigned long)(rand() & 0xFFFF), Extension);
                    WIN32_FIND_DATAA found;
                    HANDLE exists = FindFirstFileA(name, &found);
                    if (exists == INVALID_HANDLE_VALUE)
                        break;
                    FindClose(exists);
                }
            } else {
                strncpy(name, file->Filename, sizeof(name) - 1);
                name[sizeof(name) - 1] = 0;
                if (Message("TXT_CONFIRM_SAVE", 0x244, "TXT_YES", "TXT_NO") != 0) {
                    State = -1;
                    continue;
                }
            }
            ShowWindow(dialog, SW_HIDE);
            if (!Save_Mission(name, text)) {
                ShowWindow(dialog, SW_SHOW);
                Message("TXT_ERROR_SAVING_GAME", 0x253, "TXT_OK");
                State = -1;
            } else {
                ShowWindow(dialog, SW_SHOW);
                Message("TXT_GAME_WAS_SAVED", 0x4D2, "TXT_OK");
                ShowWindow(dialog, SW_HIDE);
            }
        } else if (Mode == 3) {
            if (file == 0) {
                State = -1;
                continue;
            }
            wchar_t question[0x180];
            // The exe's swprintf(L"%s %s"); the C library's swprintf
            // expects a 32-bit wchar_t (Widestr.h).
            Wide_Ncpy(question, StringTable::LoadString("TXT_DELETE_FILE_QUERY", 0, kFile, 0x26D), 0x17F);
            question[0x17F] = 0;
            Wide_Ncat(question, L" ", 0x17F - Wide_Len(question));
            Wide_Ncat(question, file->Description, 0x17F - Wide_Len(question));
            WWMessageBox box("");
            int answer = box.Process(question, StringTable::LoadString("TXT_YES", 0, kFile, 0x278),
                                     StringTable::LoadString("TXT_NO", 0, kFile, 0x278), 0, 0);
            if (answer == 0) {
                Delete_Mission(file->Filename);
                SendMessageA(list, LB_DELETESTRING, (WPARAM)selected, 0);
                SendMessageA(list, LB_SETCURSEL, 0, 0);
                if (SendMessageA(list, LB_GETCOUNT, 0, 0) > 0)
                    State = -1;
            } else {
                State = -1;
            }
        }
        if (State != -1)
            break;
    }
    Clear_Files();
    if (MainWindow != NULL)
        UI::EndDialog(dialog);
    return State == 0x40F;
}
