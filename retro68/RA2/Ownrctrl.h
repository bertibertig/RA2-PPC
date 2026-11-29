// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// The owner-drawn control classes of game.exe 1.006's front end (part of
// ownrdraw.cpp in the exe; a second file in the port): the class
// procedures RegisterChildControlProc (0x005ED180) gives check boxes,
// group boxes, trackbars, combo boxes and their drop-down lists, scroll
// bars, list boxes and the game's own edit control. Each keeps its state
// in the window's OwnerDrawData (offsets as in the exe) and paints itself
// into the Alternate surface; Common_Control_Proc (Ownrdraw.cpp) copies
// it to the Primary surface. docs/findings.md "Dialog controls".

#ifndef RA2_OWNRCTRL_H
#define RA2_OWNRCTRL_H

#include <windows.h>

namespace OwnerDraw {

// game.exe 0x005FC020 (inferred name Group_Box_Proc)
LRESULT CALLBACK Group_Box_Proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam);
// game.exe 0x005F3CF0 (inferred name Check_Box_Proc)
LRESULT CALLBACK Check_Box_Proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam);
// game.exe 0x005FB270 (inferred name Trackbar_Proc)
LRESULT CALLBACK Trackbar_Proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam);
// game.exe 0x005F4BA0 (inferred name Combo_Box_Proc)
LRESULT CALLBACK Combo_Box_Proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam);
// game.exe 0x005EAD20 (inferred name Combo_Drop_Proc): the window
// procedure of the class "ComboDropWin" (not a subclass).
LRESULT CALLBACK Combo_Drop_Proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam);
// game.exe 0x005F9FB0 (inferred name Scroll_Bar_Proc)
LRESULT CALLBACK Scroll_Bar_Proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam);
// game.exe 0x005F6690 (inferred name List_Box_Proc)
LRESULT CALLBACK List_Box_Proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam);
// game.exe 0x005F22A0 (inferred name New_Edit_Proc)
LRESULT CALLBACK New_Edit_Proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam);
// game.exe 0x005EAD00 (inferred name New_Edit_Window_Proc): the window
// procedure of the class "NewEdit" (DefWindowProcA).
LRESULT CALLBACK New_Edit_Window_Proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam);

// The open drop-down list (0x00A763E4), NULL when none is open.
HWND Combo_Drop_Window(void);

} // namespace OwnerDraw

#endif
