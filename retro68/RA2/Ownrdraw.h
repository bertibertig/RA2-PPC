// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// The owner-drawn front-end dialogs of game.exe 1.006 (ownrdraw.cpp, assert
// path D:\Ra2\ownrdraw.cpp): every dialog is a modeless Win32 dialog from
// the exe's RT_DIALOG templates whose controls are subclassed so that the
// game draws them itself, with BitFont text and shell shapes, into the
// Alternate surface, and copies the result to the Primary surface.
// docs/findings.md "Front-end dialogs". Names are YRpp's (UI::, OwnerDraw::)
// where it has them, else inferred (re/symbols/functions.csv).

#ifndef RA2_OWNRDRAW_H
#define RA2_OWNRDRAW_H

#include <windows.h>

class BitFont;
class BSurface;
class ConvertClass;
class MovieHandle;
class Surface;
struct SHPStruct;

// The 0x200 bytes the exe keeps per subclassed window (after the HWND in
// a 0x208-byte record: hwnd, data, next). Offsets are the exe's, relative
// to the data; the gaps are bytes no reconstructed function uses yet.
struct OwnerDrawData
{
    int Param;                    // +0x00 the enumeration parameter of the registration
    int Unknown04[2];             // +0x04
    int Buddy;                    // +0x0C (0x49D also sets the buddy's no-paint)
    BSurface *Background;         // +0x10 the Alternate pixels under the control
    void *Image;                  // +0x14 (0x49C/0x4AA)
    void *Image2;                 // +0x18 the pressed image
    int Unknown1C;                // +0x1C
    int NoPaint;                  // +0x20 (SetNeedsControlImage)
    int Value24;                  // +0x24 (0x49A)
    wchar_t *Text;                // +0x28
    int TextIsAnsi;               // +0x2C
    int Value30;                  // +0x30 (0x4D1)
    int Unknown34;                // +0x34
    int Ime;                      // +0x38
    void *TextObject;             // +0x3C a new(4) object
    int Unknown40[4];             // +0x40
    int Value50;                  // +0x50 (0x4EB)
    char *ClassOverride;          // +0x54 (GWL_USERDATA class name)
    MovieHandle *Movie;           // +0x58
    int MovieLoops;               // +0x5C (0x4E3)
    MovieHandle *Movie2;          // +0x60
    BitFont *Font;                // +0x64
    int Type;                     // +0x68 0 button, 1 edit, 2 static, 3 combo, 4 list,
                                  //       6 progress, 7 trackbar, 8 scroll bar,
                                  //       9 hot key, 10 tab, 0xB other (dialog)
    int DialogID;                 // +0x6C (dialogs)
    int Effect;                   // +0x70 statics: 0 text, 1 typewriter, 2 image, 3/4 animation
    ConvertClass *Convert;        // +0x74 animation/dialog-screen convert
    SHPStruct *Shape;             // +0x78 animation shape
    bool ShapeAllocated;          // +0x7C
    char Pad7D[3];
    int Shown;                    // +0x80 typewriter: characters shown + 1
    int Interval;                 // +0x84 typewriter timer (ms)
    int Step;                     // +0x88 characters per tick
    int Fade;                     // +0x8C characters fading in
    int Sound;                    // +0x90 typewriter sound (-1 none)
    int FrameCount;               // +0x94 animation frames (also its timer, ms)
    int Frame;                    // +0x98
    DWORD StartTick;              // +0x9C
    int Delay;                    // +0xA0
    HWND Notify;                  // +0xA4 (0x4D7: gets 0x4D8 per frame)
    bool Running;                 // +0xA8 typewriter/animation running
    char PadA9[3];
    int TextFlags;                // +0xAC (0xC)
    int ArtStyle;                 // +0xB0 dialogs: 1 shell, 2 popup; buttons: 0 PCX,
                                  //       1 SDBTNANM, 2 in-game, 3 MNBTTN
    bool Fill;                    // +0xB4 (0x4B1)
    char PadB5[3];
    unsigned FillColor;           // +0xB8 R | G << 8 | B << 16
    bool PaintSuppressed;         // +0xBC during a transition
    bool TransitionEnabled;       // +0xBD
    bool ClosePending;            // +0xBE
    char PadBF[5];
    bool Flashing;                // +0xC4 (0x4DC)
    bool FlashPhase;              // +0xC5
    char PadC6[2];
    int ValueC8;                  // +0xC8
    char PadCC[8];
    bool ButtonsShown;            // +0xD4 (0x005E6390/0x005E63F0)
    bool TopPanelAnim;            // +0xD5
    bool MapButtonAnim;           // +0xD6
    bool MainScreenAnim;          // +0xD7
    bool FlagD8;                  // +0xD8
    char PadD9[3];
    int Margin;                   // +0xDC distance from the frame's right edge
    SHPStruct *ScreenSmall;       // +0xE0 dialog: main screen 640x480
    SHPStruct *ScreenLarge;       // +0xE4
    unsigned ItemState;           // +0xE8 DRAWITEMSTRUCT.itemState
    unsigned TextColor;           // +0xEC R | G << 8 | B << 16
    char PadF0[0x1E8 - 0xF0];
    void *SavedFont;              // +0x1E8 (0x49F/0x49E)
    int SavedBkMode;              // +0x1EC
    COLORREF SavedBkColor;        // +0x1F0
    COLORREF SavedTextColor;      // +0x1F4
    int Unknown1F8;               // +0x1F8
    int PaintState;               // +0x1FC dialogs: 1 first paint, 2 painted,
                                  //        3 opened by a transition
};

// The question 0x4E9 asks a dialog for a control's tool tip: the
// control, its answer to 0x4E8 (or -1), the text the dialog fills in (a
// wide-string object at +8 in the exe; a buffer here).
const int kToolTipLength = 0x100;
struct ToolTipQuery
{
    HWND Window;
    LRESULT Value;
    wchar_t Text[kToolTipLength];
};

namespace OwnerDraw {

// game.exe 0x00601710 (inferred name): the data of `window`, or NULL.
OwnerDrawData *Find_Data(HWND window);
// game.exe 0x00735690: the window's rectangle in main-window client
// coordinates (LTRB).
BOOL GetRectangle(HWND window, RECT *rect);
// game.exe 0x005ECF40 (an EnumChildWindows callback).
BOOL CALLBACK SetNeedsControlImage(HWND window, LPARAM value);
// game.exe 0x005ED180 (an EnumChildWindows callback).
BOOL CALLBACK RegisterChildControlProc(HWND window, LPARAM param);
// game.exe 0x00735BA0
void ScaleControls(HWND dialog);
// game.exe 0x005FEE70: the dialog's background into the Alternate surface.
void Paint(HWND dialog);
// game.exe 0x005E5150 (__fastcall dialog, DL opening)
void DrawCampaignMenuTransition(HWND dialog, bool opening);
// game.exe 0x005E22B0 (__fastcall dialog, control): the control's
// tool-tip label (CSF), or NULL.
char const *GetTooltipStringLabel(HWND dialog, HWND control);
// game.exe 0x005FE380
void DrawItem(DRAWITEMSTRUCT const *item);
// game.exe 0x005FE020 (__fastcall surface, text; LTRB rect, font, colour
// R | G << 8 | B << 16, flags (1 centre, 2 right, 4 centre vertically),
// two unused values, maxchars, fade).
int DrawWideText(Surface *surface, wchar_t const *text, RECT const *rect, BitFont *font,
                 unsigned color, int flags, int unused1, int unused2, int maxchars, int fade);

} // namespace OwnerDraw

namespace UI {

// game.exe 0x005FF610 (__fastcall id, proc; stack param): open the
// template `id` as a modeless dialog of the main window.
HWND BeginDialog(int id, DLGPROC proc, LPARAM param);
// game.exe 0x005FF6E0
void EndDialog(HWND dialog);
// game.exe 0x005FF7C0
void FocusOnWindow(HWND window);
// game.exe 0x00737060
void CenterWindow(HWND window);
// game.exe 0x005FFB00 (__fastcall window, message; stack wparam, lparam):
// what every dialog procedure calls first; non-zero = handled.
LRESULT StandardWndProc(HWND window, UINT message, WPARAM wparam, LPARAM lparam);
// game.exe 0x005EAB60 (__fastcall id, procedure; stack tv): run a shell
// submenu until its procedure sets a result (DWL_USER); returns it.
int Run_Shell_Menu(int id, DLGPROC proc, bool tv);
// game.exe 0x006000D0: one pass of the front end's message pump; non-zero
// ends the caller's dialog loop.
int Updated(void);

} // namespace UI

// game.exe 0x00737080 (YRpp Game::CenterWindowIn)
void Center_Window_In(HWND window, HWND parent);

#endif
