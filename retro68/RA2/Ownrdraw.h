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
struct Rect;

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
// game.exe 0x005E5FC0 (inferred name Close_Transition): the shell
// dialog's close transition, the messages pumped until it ran.
bool Close_Transition(HWND dialog);
// game.exe 0x005E5F20 (inferred name Run_Close_Transition): a pending
// close transition now (in WM_PAINT).
void Run_Close_Transition(HWND dialog);
// game.exe 0x005FF380 (inferred name, WM_NCDESTROY of a dialog): the
// saved background (+0x10) freed.
void Free_Background(HWND window);
// game.exe 0x005E8710 (inferred name, 0x4EC): the typed texts told that
// the transition is over.
void Transition_Complete(HWND dialog);
// game.exe 0x005FE020 (__fastcall surface, text; LTRB rect, font, colour
// R | G << 8 | B << 16, flags (1 centre, 2 right, 4 centre vertically),
// two unused values, maxchars, fade).
int DrawWideText(Surface *surface, wchar_t const *text, RECT const *rect, BitFont *font,
                 unsigned color, int flags, int unused1, int unused2, int maxchars, int fade);
// game.exe 0x005FE1B0 (inferred name; __fastcall color, font): one
// line of `length` characters in `rect` (X, Y, width, height), placed by
// halign (1 centred, 2 centred on X, 3 ending left of X, 4 right-aligned)
// and valign (1 centred, 2 centred on Y, 3 ending above Y), clipped to the
// rect; NULL font = the game font, NULL surface = the alternate surface.
// Nothing (0) while the game is out of focus; else the printed width.
int PrintTextFixedLength(unsigned color, BitFont *font, Rect const &rect, wchar_t const *text, int length,
                         int halign, int valign, Surface *surface, int fade);

// --- Shared with the control classes (Ownrctrl.cpp) ---------------------

// The default colours RegisterChildControlProc sets on the first
// registration, R | G << 8 | B << 16 (names inferred from their use).
extern unsigned TextColor;            // 0x00A733E4 0xFFFF (yellow)
extern unsigned DisabledTextColor;    // 0x00A737EC 0x9F
extern unsigned DisabledFrameColor;   // 0x00A737E0 0x9F
extern unsigned FrameColor;           // 0x00A76158 0xFF (red)
extern int DisabledAlpha;             // 0x00A763B8 0x60
extern int BevelAlpha;                // 0x00A733D0 0x7F
extern unsigned LightTextColor;       // 0x00A737E8 0xEEEEEE
extern unsigned CaretColor;           // 0x00A7338C 0xFFFFFF
extern unsigned SelectColor;          // 0x00A7613C 0xFF
extern unsigned GreySelectColor;      // 0x00A763B0 0x626262
extern unsigned GreyFrameColor;       // 0x00A73910 0x929292
extern unsigned GreyDisabledText;     // 0x00A7363C 0x8F8F8F
extern unsigned GreyDisabledFrame;    // 0x00A76154 0x646464

// The pixel of an R | G << 8 | B << 16 colour on the primary (the exe
// inlines it with the shifts 0x00852FB8..0x00852FCC).
unsigned short Pixel_Of(unsigned color);
// The window's procedure before it was subclassed, called with the message.
LRESULT Call_Original(HWND window, UINT message, WPARAM wparam, LPARAM lparam);
// The window's original procedure (0 when it is not subclassed).
WNDPROC Original_Proc_Of(HWND window);
// game.exe 0x006002F0 (inferred): a new record for `window`.
OwnerDrawData *Create_Data(HWND window);
// The record of `window` freed (what WM_NCDESTROY of the common
// subclass does; for windows that are not subclassed, the ComboDrop).
void Remove_Data(HWND window);
// Hold input to `window` (0x4A9 of the common subclass): on top of the
// capture stack (hold) or off it.
void Hold_Input(HWND window, bool hold);

// game.exe 0x005FEB60 (inferred name Shade_Rect, __fastcall rect,
// surface; stack pixel, alpha): blends the 16-bit `pixel` over `rect`
// with `alpha` (0..255). Port: clipped to the surface.
void Shade_Rect(Rect const &rect, Surface *surface, unsigned pixel, int alpha);
// game.exe 0x005FDB20 (inferred name Draw_Frame, __fastcall surface,
// rect; stack thickness, pixel): `thickness` outlines around `rect`
// (outside it); pixel -1 is FrameColor.
void Draw_Frame(Surface *surface, Rect const &rect, int thickness, int pixel);
// The frame thickness of the controls: 1 in Red Alert 2; 2 in Yuri's
// Revenge, which makes Draw_Frame draw its bevel (gamemd.exe pushes 2 at
// ten of the eleven call sites game.exe pushes 1).
#if RA2_YURI
const int kControlFrame = 2;
#else
const int kControlFrame = 1;
#endif
// game.exe 0x005FE490 (OwnerDraw::CopyDimmedBackground, __fastcall rect,
// window; stack alpha): the window's background (its parent's, dimmed by
// `alpha`, kept in the data +0x10) copied to `rect` of the Alternate
// surface.
void CopyDimmedBackground(Rect const &rect, HWND window, int alpha);
// game.exe 0x005FD960 (inferred name Draw_Arrow): the arrow
// [g]uparrow / [g]dnarrow (r released, p pressed) PCX at the rect's
// origin; the "g" (grey) art when `grey`.
void Draw_Arrow(Surface *surface, Rect const &rect, bool up, bool pressed, bool grey);
// game.exe 0x005FD810 (inferred name Draw_Bevel): `thickness` bevelled
// outlines inside `rect`, white top/left and black bottom/right when
// raised (swapped when not), each blended with its alpha.
void Draw_Bevel(Surface *surface, Rect const &rect, bool raised, int thickness, int left, int top,
                int bottom, int right);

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
// game.exe 0x005FF7E0 (UI::RegisterWindow, __fastcall window, id): the
// owner-draw set-up of a dialog and its controls (StandardWndProc's
// WM_INITDIALOG).
void RegisterWindow(HWND window, int id);
// game.exe 0x005EAB60 (__fastcall id, procedure; stack tv): run a shell
// submenu until its procedure sets a result (DWL_USER); returns it.
int Run_Shell_Menu(int id, DLGPROC proc, bool tv);
// game.exe 0x006000D0: one pass of the front end's message pump; non-zero
// ends the caller's dialog loop.
int Updated(void);

} // namespace UI

// The number of open dialogs (0x00A40D34).
extern int OpenDialogs;

// Session +0x3080 (Phase 5 finishing pass, ui): a game is running; the
// dialogs (the in-game menu) take the game's interface as their frame.
// Conquer.cpp sets it where the exe calls 0x00672DE0 / 0x00672E70.
extern bool SessionInGame;

// game.exe 0x00737080 (YRpp Game::CenterWindowIn)
void Center_Window_In(HWND window, HWND parent);

#endif
