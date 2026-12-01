// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// The in-game options menu (GOptions.cpp, GameDlg.cpp) and the special
// dialog Conquer.cpp's runner (0x00481850) opens between two frames.

#ifndef RA2_GOPTIONS_H
#define RA2_GOPTIONS_H

// 0x00A40D48: the dialog to open after the frame (the OPTIONS event sets
// 1; the menus chain through it).
enum SpecialDialogType {
    SDLG_NONE = 0,
    SDLG_OPTIONS = 1,        // 0x004DD7D0 the menu
    SDLG_SURRENDER = 2,      // online: surrender after a message box (0x005A7430)
    SDLG_ABORT = 3,          // 0x004DDF20 the leave question
    SDLG_KEYBOARD = 4,       // 0x005DA360 then the game controls
    SDLG_GAME_CONTROLS = 5,  // 0x004CF920 then the menu again
    SDLG_SOUND = 6,          // 0x00688CD0 then the game controls
    SDLG_7 = 7,              // 0x0073C230 (online)
    SDLG_8 = 8,              // 0x00634A00
    SDLG_9 = 9               // 0x0063B090
};
extern int SpecialDialog;

void Game_Options_Process(void);  // game.exe 0x004DD7D0
int Leave_Dialog(void);           // game.exe 0x004DDF20
bool Queue_Exit(void);            // game.exe 0x006236B0
bool Queue_Options(void);         // game.exe 0x00623550
void Game_Controls_Dialog(void);  // game.exe 0x004CF920 (GameDlg.cpp)

#endif
