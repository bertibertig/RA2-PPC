// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// LoadDlg.CPP of game.exe 1.006: LoadOptionsClass, the load / save /
// delete dialogs over the save games (*.SAV) of the game folder. So far
// the load dialog of the front end (mode 1, dialog 0xB7): the list of
// save games with their descriptions and dates; Phase 7: loading a game,
// the save (mode 2, dialog 0x2B4) and delete (mode 3, 0x2B5) dialogs.

#ifndef RA2_LOADDLG_H
#define RA2_LOADDLG_H

#include <windows.h>

// One save game of the list (0x1BC bytes, built inline in 0x0053C040).
struct FileEntryClass
{
    FileEntryClass(void);

    wchar_t Description[0x80];   // +0x000 the save's title
    char Filename[0x20];         // +0x100
    int ScenarioNumber;          // +0x120
    int Scenario;                // +0x124 (-1)
    wchar_t PlayerHouse[0x40];   // +0x128
    int CampaignIndex;           // +0x1A8 (-1)
    FILETIME DateTime;           // +0x1AC the file's write time
    bool Valid;                  // +0x1B4 a save game (true in a new entry)
    bool OldVersion;             // +0x1B5 another version's save (not listed)
    int GameType;                // +0x1B8 non-zero: marked "*"
};

class LoadOptionsClass
{
public:
    // game.exe 0x0053B0E0
    LoadOptionsClass(void);
    // game.exe 0x0053B130
    ~LoadOptionsClass(void);

    // game.exe 0x0053B190 (YRpp LoadOptionsClass::LoadDialog): the load
    // dialog; true when a game was loaded.
    bool LoadDialog(void);
    // game.exe 0x0053B1B0 (mode 2): the save dialog; `description` is the
    // default text of the edit field (0: the scenario's UIName text,
    // Scen +0x940).
    void SaveDialog(wchar_t const *description = 0);
    // game.exe 0x0053B1E0 (mode 3): the delete dialog.
    void DeleteDialog(void);
    // game.exe 0x0053C5C0 (inferred name Has_Saved_Games): whether there
    // is a save game (but SAVEGAME.NET) to load.
    bool Has_Saved_Games(void) const;

    // The dialog procedure 0x0053B3D0 keeps its state here.
    int State;                   // +0x18 -1 while open, 2 back, 0x40F load

private:
    // game.exe 0x0053B770 (inferred name Process): the dialog of the mode.
    bool Process(void);
    // game.exe 0x0053C040 (inferred name Fill_List): the save games
    // listed, newest first.
    void Fill_List(HWND list);
    // game.exe 0x0053C010 / the inlined copies: the entries freed.
    void Clear_Files(void);
    // game.exe 0x0053C7F0 (YRpp LoadOptionsClass::GetFileEntry, vtable
    // +0x10): `entry` filled from the save game `data`; false when it is
    // none.
    bool Get_File_Entry(FileEntryClass *entry, WIN32_FIND_DATAA const &data);
    // vtable +4 (0x0053C680 LoadMission), +8 (0x0053C760, the save),
    // +0xC (0x0053C7D0 DeleteMission).
    bool Load_Mission(char const *file);
    bool Save_Mission(char const *file, wchar_t const *description);
    bool Delete_Mission(char const *file);
public:
    // The save procedure 0x0053B530 / 0x0053B280 reads these.
    wchar_t const *Description;  // +0x0C the default description (mode 2)
private:
    void Add_File(FileEntryClass *entry);

    int Mode;                    // +0x04 1 load, 2 save, 3 delete
    char const *Extension;       // +0x08 "SAV" (0x007DF9E8)
    FileEntryClass **Files;      // +0x20 DynamicVectorClass<FileEntryClass *>
    int FileCount;
    int FileCapacity;
};

#endif
