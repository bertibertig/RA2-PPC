// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// LoadDlg.CPP of game.exe 1.006: LoadOptionsClass, the load / save /
// delete dialogs over the save games (*.SAV) of the game folder. So far
// the load dialog of the front end (mode 1, dialog 0xB7): the list of
// save games with their descriptions and dates. Loading a game, the save
// (mode 2, 0x0053B1B0) and delete (mode 3) dialogs follow with the game.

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
    void Add_File(FileEntryClass *entry);

    int Mode;                    // +0x04 1 load, 2 save, 3 delete
    char const *Extension;       // +0x08 "SAV" (0x007DF9E8)
    FileEntryClass **Files;      // +0x20 DynamicVectorClass<FileEntryClass *>
    int FileCount;
    int FileCapacity;
};

#endif
