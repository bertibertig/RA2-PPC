// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// The owner-drawn front-end dialogs of game.exe 1.006 (ownrdraw.cpp; see
// Ownrdraw.h). Phase 3 m3.1/m3.2: what the main menu (dialog 0xE2) and
// the single-player menu (0x100) need to appear and work as on Windows:
// painting, the column transitions, the tool tips, the clicks. The
// dialog-id tables are complete where the exe's function is small; the
// long per-control tables of other dialogs (0x005E0760, 0x005E6450,
// 0x005E22B0) hold the ported menus' entries only and say so. Unported
// here: the IME, the PCX
// button art (style 0), the in-game art (style 2), the popup background,
// images (effect 2), and the classes other than buttons, statics and the
// dialog.

#include "Ownrdraw.h"

#include <stdio.h>
#include <string.h>

#include "Bitfont.h"
#include "Convert.h"
#include "Dsurface.h"
#include "Externs.h"
#include "Keyboard.h"
#include "Movie.h"
#include "Ownrctrl.h"
#include "Pcx.h"
#include "Shape.h"
#include "Shell.h"
#include "Stringtable.h"
#include "Surface.h"
#include "Video.h"
#include "Audio.h"
#include "Vocclass.h"
#include "Wwmous.h"
#include "UICmnds.h"  // Phase 5 finishing pass (ui): the in-game frame
#include "Scenario.h"  // campaign pass 3 (the score dialog 0x103: Scen.IsAllied)
#include "ra2_autotest.h"
#include "ra2_platform.h"

namespace OwnerDraw {

unsigned TextColor = 0;           // 0x00A733E4
unsigned DisabledTextColor = 0;   // 0x00A737EC
unsigned DisabledFrameColor = 0;  // 0x00A737E0
unsigned FrameColor = 0;          // 0x00A76158
int DisabledAlpha = 0;            // 0x00A763B8
int BevelAlpha = 0;               // 0x00A733D0
unsigned LightTextColor = 0;      // 0x00A737E8
unsigned CaretColor = 0;          // 0x00A7338C
unsigned SelectColor = 0;         // 0x00A7613C
unsigned GreySelectColor = 0;     // 0x00A763B0
unsigned GreyFrameColor = 0;      // 0x00A73910
unsigned GreyDisabledText = 0;    // 0x00A7363C
unsigned GreyDisabledFrame = 0;   // 0x00A76154
#if RA2_YURI
unsigned BevelLightColor = 0xC5BEA7;  // gamemd.exe 0x00AC1B98 (set in 0x0060F9A0)
unsigned BevelDarkColor = 0x807A68;   // gamemd.exe 0x00AC1B94
#endif

} // namespace OwnerDraw

int OpenDialogs = 0;  // 0x00A40D34 (the open dialogs; GScreenClass::DoBlit reads it)

namespace {

using OwnerDraw::TextColor;
using OwnerDraw::DisabledTextColor;

// The record behind every subclassed window (0x208 bytes in the exe).
struct ControlRecord
{
    HWND Window;
    OwnerDrawData Data;
    ControlRecord *Next;
};

typedef char OwnerDrawDataSize[sizeof(OwnerDrawData) == 0x200 ? 1 : -1];
typedef char OwnerDrawDataEffect[__builtin_offsetof(OwnerDrawData, Effect) == 0x70 ? 1 : -1];
typedef char OwnerDrawDataArt[__builtin_offsetof(OwnerDrawData, ArtStyle) == 0xB0 ? 1 : -1];
typedef char OwnerDrawDataMargin[__builtin_offsetof(OwnerDrawData, Margin) == 0xDC ? 1 : -1];
typedef char OwnerDrawDataState[__builtin_offsetof(OwnerDrawData, PaintState) == 0x1FC ? 1 : -1];

// The exe keeps three hash tables keyed by the HWND (0x00A73400 window ->
// class paint procedure, 0x00A73688 window -> original procedure,
// 0x00A73640 window -> record); the port uses fixed chained buckets.
const int kBuckets = 64;

inline unsigned Bucket(HWND window)
{
    unsigned long value = (unsigned long)window;
    return (unsigned)((value >> 4) ^ (value >> 10)) & (kBuckets - 1);
}

struct ProcNode
{
    HWND Window;
    WNDPROC Proc;
    ProcNode *Next;
};

class Proc_Table
{
public:
    WNDPROC Find(HWND window) const
    {
        for (ProcNode *node = Buckets[Bucket(window)]; node != 0; node = node->Next)
            if (node->Window == window)
                return node->Proc;
        return 0;
    }
    bool Contains(HWND window) const
    {
        for (ProcNode *node = Buckets[Bucket(window)]; node != 0; node = node->Next)
            if (node->Window == window)
                return true;
        return false;
    }
    void Add(HWND window, WNDPROC proc)
    {
        ProcNode *node = new ProcNode;
        node->Window = window;
        node->Proc = proc;
        node->Next = Buckets[Bucket(window)];
        Buckets[Bucket(window)] = node;
    }
    void Remove(HWND window)
    {
        ProcNode **link = &Buckets[Bucket(window)];
        while (*link != 0) {
            if ((*link)->Window == window) {
                ProcNode *gone = *link;
                *link = gone->Next;
                delete gone;
                return;
            }
            link = &(*link)->Next;
        }
    }

private:
    ProcNode *Buckets[kBuckets];
};

Proc_Table ClassProcs;     // 0x00A73400
Proc_Table OriginalProcs;  // 0x00A73688
ControlRecord *Records[kBuckets];  // 0x00A73640

// The default colours are set once by RegisterChildControlProc (Ownrdraw.h;
// the ones no reconstructed code uses yet: 0x00A73928 1, 0x00A76150
// 0x9F9F, 0x00A7615C 0x808080, 0x00A76140 0xAAAA, 0x00A763D4 0x221B0B,
// 0x00A736D0 0x443716).
bool ColorsSet = false;

HWND InitDialog = NULL;          // 0x00A763CC the dialog being set up
int BackgroundCount = 0;         // 0x00A763D8 (surfaces made for controls)

// WM_PAINT of the common subclass: nesting and the union of the painted
// rectangles (main-window client coordinates).
int PaintNesting = 0;            // 0x00A76400
int UnionLeft = 0xFFFFFF;        // 0x007E8D44
int UnionTop = 0xFFFFFF;         // 0x007E8D48
int UnionRight = 0;              // 0x00A76404
int UnionBottom = 0;             // 0x00A76408
bool WasInFocus = true;          // 0x007E8D40

// The windows mouse and keyboard input is held to (0x4A9; count
// 0x00A73918, vector 0x00A73920).
const int kCaptureMax = 32;
HWND CaptureStack[kCaptureMax];
int CaptureCount = 0;

// The {message, window} pairs being handled (the exe's re-entry guard,
// a hash at 0x00A73398).
const int kActiveMax = 64;
struct Active_Message
{
    UINT Message;
    HWND Window;
};
Active_Message ActiveMessages[kActiveMax];
int ActiveCount = 0;

// The dialogs UI::BeginDialog opened (0x00B25BB8 {hwnd, id}[], count
// 0x00B25DE0; the top also at 0x00B25DD4/0x00B25DD8).
const int kDialogMax = 64;
struct Open_Dialog
{
    HWND Window;
    int ID;
};
Open_Dialog DialogStack[kDialogMax];
int DialogCount = 0;

// The reference dialog 0xC6's client size for ScaleControls (0x00B25DE4,
// 0x00B25DE8) and the pixel size it maps to (0x007FD048, 0x007FD04C).
int ReferenceWidth = 0;
int ReferenceHeight = 0;
const int kScaleWidth = 300;
const int kScaleHeight = 163;

// The design resolution and the frame's sizes (0x007ADD68.. 0x007ADD80).
const int kDesignWidth = 640;
const int kDesignHeight = 480;
const int kFrameWidth = 800;
const int kFrameHeight = 600;

const int kTypeButton = 0;
const int kTypeStatic = 2;
const int kTypeOther = 0xB;

void Log_Once(bool &done, char const *text)
{
    if (!done) {
        RA2Log("%s", text);
        done = true;
    }
}

// Session +0x3080 (Phase 5 finishing pass, ui): set by 0x00672DE0 when
// the game loop starts and after the in-game menu, cleared by 0x00672E70
// when the game ends (Conquer.cpp Run_Game).
} // namespace
bool SessionInGame = false;
namespace {

// game.exe 0x00672F10 (inferred): whether a game is running (Session data
// 0x00A3D290 +0x3080): the dialogs of the in-game menu take the game's
// interface as their frame.
bool In_Game(void)
{
    return SessionInGame;
}

int Wide_Length(wchar_t const *text)
{
    int length = 0;
    while (text[length] != 0)
        length++;
    return length;
}

int Dialog_ID_Of(HWND dialog)
{
    OwnerDrawData *data = OwnerDraw::Find_Data(dialog);
    return data != 0 ? data->DialogID : 0;
}

// The pixel value of an R | G << 8 | B << 16 colour on the primary.
unsigned short Pixel_Of(unsigned color)
{
    return (unsigned short)((((color & 0xFF) >> DSurface_RedRight) << DSurface_RedLeft)
                            | ((((color >> 8) & 0xFF) >> DSurface_GreenRight) << DSurface_GreenLeft)
                            | ((((color >> 16) & 0xFF) >> DSurface_BlueRight) << DSurface_BlueLeft));
}

Rect Rect_Of(RECT const &r)
{
    return Make_Rect(r.left, r.top, r.right - r.left, r.bottom - r.top);
}

// Lock both, copy `from` of the Alternate surface to `to` of the
// Primary, unlock (the exe's sequence around Copy_From).
void Blit_To_Primary(Rect const &to, Rect const &from)
{
    if (PrimarySurface == 0 || AlternateSurface == 0)
        return;
    PrimarySurface->Lock(0, 0);
    AlternateSurface->Lock(0, 0);
    PrimarySurface->Copy_From(to, *AlternateSurface, from, false, true);
    AlternateSurface->Unlock();
    PrimarySurface->Unlock();
}

// Copy the Alternate pixels at `area` into a new surface (the control's
// background, +0x10).
BSurface *Save_Background(Rect const &area)
{
    BSurface *surface = new BSurface(area.Width, area.Height, 2);
    BackgroundCount++;
    surface->Copy_From(Make_Rect(0, 0, area.Width, area.Height), *AlternateSurface, area, false, true);
    return surface;
}

// --- Dialog and control tables ----------------------------------------

bool In_List(int value, int const *list, int count)
{
    for (int i = 0; i < count; i++)
        if (list[i] == value)
            return true;
    return false;
}

#define IN_LIST(value, list) In_List((value), (list), (int)(sizeof(list) / sizeof((list)[0])))

// The shell dialogs with the warning-box animation 0x71C (0x005E8590,
// also inlined in 0x005E1A80, 0x005E8720 and the static's 0x4D3).
int const WarningBoxDialogs[] = {
    0x94, 0xD8, 0xF5, 0xE2, 0xD5, 0x101, 0x129, 0xD7, 0xBB, 0x100, 0xD6, 0x125, 0x122, 0x112, 0xE7,
    0x116, 0x11D, 0x11C, 0xFE, 0x10F, 0x117, 0x114, 0xE6, 0xF3, 0xF4, 700, 0x10E, 0xBC6, 0xBC7};

// game.exe 0x005E9FA0 (OwnerDraw::TrySetDialogLayoutBand1): the shell
// dialogs.
int const ShellDialogs[] = {
    0x10C, 0x94, 0xB6, 0xA3, 0x73, 0xD8, 0xBBB, 0xF5, 0x105, 0xD5, 0xE2, 0x2B5, 0xB7, 0x2B4, 0x101,
    0x129, 0xBC6, 0xBC7, 0x10B, 0xD7, 0x108, 0xBC, 0xBD, 0xBB, 0xB5, 0xBBA, 0xFF, 0xEA, 0x6B, 0x100,
    0x102, 0xB8, 0xD6, 0x103, 0xD4, 0x125, 0x122, 0x112, 0xE7, 0x116, 0xC2, 0xC9, 0x113, 0xFE, 0x10F,
    0x11D, 0x11C, 0x117, 0x114, 0xE6, 0xF3, 0xF4, 700, 0x10E, 0xFB};

// game.exe 0x005EA230 (OwnerDraw::TrySetDialogLayoutBand2): the popups.
int const PopupDialogs[] = {
    0x10D, 0xD9, 0xF0, 0xCE, 0x120, 0x121, 0x115, 0xD3, 0xCF, 0x11F, 0xC3, 0x11B, 0xE1, 0x11E, 0xC4,
    300, 0xD0, 0xFC, 0x126};

// game.exe 0x005DF660: the dialogs with a status line 0x695.
int const StatusLineDialogs[] = {
    0x10C, 0x94, 0xB6, 0xA3, 0x73, 0xD8, 0xBBB, 0xF5, 0x105, 0xE2, 0xD5, 0x2B5, 0xB7, 0x2B4, 0x101,
    0x129, 0xBC7, 0xBC6, 0xD7, 0x108, 0xBC, 0xBD, 0xBB, 0xB5, 0xBBA, 0xFF, 0xEA, 0x6B, 0x100, 0x102,
    0xB8, 0xD6, 0x103, 0x11F, 0x125, 0x115, 0x122, 0x112, 0xE7, 0x116, 0xC2, 0xC9, 0x11D, 0x11C, 0x113,
    0xFE, 0x109, 0x10F, 0x117, 0x114, 0xC3, 0x124, 0xE6, 0xF3, 0xF4, 700, 0x11B, 0x10E};

// The dialogs whose title 0x694 types itself (0x005E0760, first clause;
// 0x005E0DA0 adds more, not ported).
int const TypedTitleDialogs[] = {
    0x10C, 0x94, 0xA3, 0x73, 0xD8, 0xBBB, 0xF5, 0x105, 0xE2, 0xD5, 0x2B5, 0xB7, 0x2B4, 0xBC7, 0x101,
    0x129, 0xBC6, 0xD7, 0x108, 0xBC, 0xBD, 0xBB, 0xB5, 0xBBA, 0xFF, 0x6B, 0x100, 0x102, 0xB8, 0xD6,
    0x103};

bool Is_Warning_Box_Dialog(int id) { return IN_LIST(id, WarningBoxDialogs); }

// One dialog's controls in a table.
struct Dialog_Controls
{
    int Dialog;
    int Controls[6];
};

bool In_Table(Dialog_Controls const *table, int count, int id, int ctrl)
{
    for (int i = 0; i < count; i++) {
        if (table[i].Dialog != id)
            continue;
        for (int j = 0; j < 6 && table[i].Controls[j] != 0; j++)
            if (table[i].Controls[j] == ctrl)
                return true;
        return false;
    }
    return false;
}

// The shell dialogs whose title 0x694 sits in the column (0x005E6860's
// first clause).
int const ColumnTitleDialogs[] = {
    0x10C, 0x94, 0xA3, 0x73, 0xD8, 0xBBB, 0xF5, 0x105, 0xE2, 0xD5, 0x2B5, 0xB7, 0x2B4, 0xBC7, 0x101, 0x129,
    0xBC6, 0xD7, 0x108, 0xBC, 0xBD, 0xBB, 0xB5, 0xBBA, 0xFF, 0x6B, 0x100, 0x102, 0xB8, 0xD6, 0x103, 0x125,
    0xE7, 0x116, 0xC2, 0xC9, 0x11D, 0x11C, 0x114, 700, 0x113, 0x109, 0x10F, 0x117, 0xE6, 0xF3, 0xF4, 0x10E};

// The dialogs with the top-panel control 0x468 (also 0x005E4780).
int const TopPanelDialogs[] = {0xBC, 0xBD, 0x102, 0xC2, 0xC9, 0x105, 0x6B, 0x113};

// The column controls of each dialog (0x005E6860, the per-dialog part;
// the order of the exe's comparisons).
Dialog_Controls const ColumnControls[] = {
    {0xE2, {0x686, 0x578, 0x55C, 0x683, 0x684}},
    {0x101, {0x68E, 0x68D, 0x68F}},
    {0x129, {0x745}},
    {0x100, {0x689, 0x688, 0x579}},
    {0x94, {0x40E}},
    {0xB7, {0x40F}},
    {0x2B4, {0x6C7}},
    {0x2B5, {0x6C8}},
    {0x105, {0x6C4, 0x6C2, 0x6C3, 0x6C5}},
    {0x102, {0x6EC, 0x5AA, 0x5A8, 0x617}},
    {0xB5, {0x522, 0x521, 0x51E, 0x51F, 0x520}},
    {0xBBA, {0x522, 0x521}},
    {0xBBB, {0x52C, 0x52D}},
    {0xD5, {0x5CE, 0x5CD}},
    {0xFB, {6, 1}},
    {0xD8, {0x6CB}},
    {0xD7, {1}},
    {0xBC, {0x6EC, 0x588, 0x5AA, 0x5A8}},
    {0xC2, {0x6EC, 0x588, 0x5AA, 0x5A8}},
    {0xBD, {0x59F, 0x6EC, 0x5A8}},
    {0xC9, {0x59F, 0x6EC, 0x5A8}},
    {0xBB, {0x6CD, 0x6CC, 0x6CE}},
    {0xB6, {0x6C9, 0x712, 0x524}},
    {0x6B, {0x583, 0x6C5}},
    {0xBC6, {0x6D1}},
    {0xBC7, {0x6D1}},
    {0x10F, {0x539, 0x6EA, 0x6EC, 0x6EB}},
    {0x11D, {0x539, 0x6EA, 0x6EC, 0x6EB}},
    {0x109, {1, 0x625, 0x53B}},
    {0x10E, {0x6E0, 0x6E1, 0x6E2, 0x6E4, 0x6E3}},
    {0x11C, {0x6E0, 0x6E1, 0x6E2, 0x6E4, 0x6E3}},
    {0x114, {0x687, 0x6EA, 0x6EC, 0x6EB, 0x688}},
    {0x113, {0x61F, 0x558, 0x689, 0x62D, 0x62B, 0x53D}},
    {700, {1, 0x63A}},
    {0x116, {0x62B, 0x62D, 0x5C2, 0x702, 0x703}},
    {0xFF, {0x521, 0x522}},
    {0x122, {1, 2}},
    {0x112, {1}},
    {0xE7, {1, 0x576}},
    {0xFE, {1}},
    {0xE6, {1}},
    {0xF3, {1}},
    {0xF4, {1}}};

// game.exe 0x005E6860 (inferred name Is_Column_Control, __fastcall
// dialog, control): whether `control` sits in the shell's right-hand
// column (the title, the warning box, the top panel and the column
// buttons).
bool Is_Column_Control(HWND dialog, HWND control)
{
    int id = Dialog_ID_Of(dialog);
    int ctrl = GetDlgCtrlID(control);
    if (ctrl == 0x694 && IN_LIST(id, ColumnTitleDialogs))
        return true;
    if (ctrl == 0x71C && IN_LIST(id, WarningBoxDialogs))
        return true;
    if (ctrl == 0x468 && IN_LIST(id, TopPanelDialogs))
        return true;
    return In_Table(ColumnControls, (int)(sizeof(ColumnControls) / sizeof(ColumnControls[0])), id, ctrl);
}

// game.exe 0x005E72C0 (inferred name Is_Bottom_Button): the button at the
// bottom of the column (Back/Exit).
bool Is_Bottom_Button(HWND dialog, HWND control)
{
    static int const back[] = {0x94, 0xB6, 0xA3, 0xD8, 0xBBB, 0xF5, 0xD5, 0x2B5, 0xB7, 0x2B4, 0x101,
                               0x129, 0xB5, 0xBBA, 0x100, 0xB8, 0xD6, 0x125, 0x116, 0x11D, 0x11C,
                               0x113, 0x109, 0x10F, 0x114, 0x10E};
    static int const continue_[] = {0x102, 0x105, 0x6B, 0xBB, 0x117, 0xBC6};
    static int const cancel[] = {0xBC, 0xBD, 0xEA, 0xD7, 0xC2, 0xC9, 700, 0xE7, 0xE6, 0xF3, 0xF4,
                                 0x122, 0x112, 0xFE, 0xFC};
    int id = Dialog_ID_Of(dialog);
    int ctrl = GetDlgCtrlID(control);
    if (id == 0xE2)
        return ctrl == 0x3EE;
    if (id == 0x73 || id == 0x10C || id == 0x103)
        return ctrl == 0x423;
    if (id == 0x108)
        return ctrl == 0x6D1;
    if (IN_LIST(id, back))
        return ctrl == 0x686;
    if (IN_LIST(id, continue_))
        return ctrl == 0x5C0;
    if (IN_LIST(id, cancel))
        return ctrl == 2;
    if (id == 0xD4)
        return ctrl == 1;
    if (id == 0xFB)
        return ctrl == 7;
    if (id == 0xFF)
        return ctrl == 0x675;
    return false;
}

// game.exe 0x005E0760 (inferred name Is_Typed_Text): whether the static
// types its text in after the transition. Partial: the per-control
// tables of dialogs 0x103/0xBC7/0x108/0xBC6 are not ported.
bool Is_Typed_Text(HWND dialog, HWND control)
{
    int id = Dialog_ID_Of(dialog);
    int ctrl = GetDlgCtrlID(control);
    if (ctrl == 0x694 && IN_LIST(id, TypedTitleDialogs))
        return true;
    if ((id == 0xBC || id == 0xBD || id == 0x102 || id == 0xC2 || id == 0xC9) && (ctrl == 0x6EC || ctrl == 0x5A8))
        return true;
    return ctrl == 0x695 && IN_LIST(id, StatusLineDialogs) && !In_Game();
}

// game.exe 0x005DEFB0, 0x005DF8E0, 0x005E0010 (inferred names): the
// typewriter's timer, step and fade. Partial: the values of the shell
// titles and the default (other dialogs use 15/60 ms, step 3, fade 16/32).
int Typewriter_Interval(HWND dialog, HWND control) { return 30; }
int Typewriter_Step(HWND dialog, HWND control) { return 1; }
int Typewriter_Fade(HWND dialog, HWND control) { return 8; }

// game.exe 0x005E1A80 (inferred name): the animation shape of a static:
// SDWRNANM.SHP for the warning box 0x71C of the shell dialogs, the
// faction emblems of dialog 0x94 (Load_Faction_Art). Partial: the shape
// of dialogs 0x103/0xBC7 (0x72B, 0x00AC1108) is not loaded yet.
SHPStruct *Static_Animation_Shape(HWND dialog, HWND control, bool *allocated)
{
    *allocated = false;
    int id = Dialog_ID_Of(dialog);
    int ctrl = GetDlgCtrlID(control);
    if (Is_Warning_Box_Dialog(id) && ctrl == 0x71C)
        return (SHPStruct *)Load_Whole_File_Ex("SDWRNANM.SHP", allocated);
    if (id == 0x94)
        return Faction_Shape(ctrl);
    // ---- campaign pass 3: the campaign score's animation ----
    if ((id == 0x103 || id == 0xBC7) && ctrl == 0x72B)
        return Campaign_Score_Animation();
    // ---- end ----
    return 0;
}

// The statics of effect 4 besides the warning box (0x005E8130, the 0x4D3
// case of 0x005F2B50): the faction emblems of dialog 0x94 and 0x72B of
// dialogs 0x103/0xBC7.
bool Is_Emblem_Static(int id, int ctrl)
{
    if (id == 0x94)
        return ctrl == 0x6EA || ctrl == 0x6EB || ctrl == 0x6EC;
    return (id == 0x103 || id == 0xBC7) && ctrl == 0x72B;
}

// game.exe 0x005E6450 (inferred name): the fixed rectangles (x, y,
// width, height in the 800x600 design) of some controls: those of the
// faction choice 0x94 from 800x600 on (the emblems, the difficulty slider
// and its labels). Partial: those of dialogs 0x103/0xBC7 (0x72B) and
// 0xBC/0xBD/0xC2/0xC9 (0x72F) are not ported.
bool Custom_Control_Rect(HWND dialog, HWND control, RECT *rect)
{
    int id = Dialog_ID_Of(dialog);
    int ctrl = GetDlgCtrlID(control);
    if (id == 0x94) {
        if (VideoWidth < 800)
            return false;
        int x, y, w, h;
        switch (ctrl) {
#if RA2_YURI
        // gamemd.exe 0x00608500: two emblems, the slider between them and
        // the two hints (0x7A7, 0x7A8) under them.
        case 0x6EA: x = 0x8D; y = 0x3A; w = 0x15C; h = 0x88; break;
        case 0x6EC: x = 0x8D; y = 0x16C; w = 0x15C; h = 0x88; break;
        case 0x50F: x = 0xB1; y = 0x109; w = 0x110; h = 0x16; break;
        case 0x71E: x = 0xB1; y = 0x123; w = 0x8D; h = 0x14; break;
        case 0x670: x = 0x135; y = 0x123; w = 0x8D; h = 0x14; break;
        case 0x7A7: x = 10; y = 0xC6; w = 0x262; h = 0x14; break;
        case 0x7A8: x = 10; y = 0x1F9; w = 0x262; h = 0x14; break;
#else
        case 0x6EA: x = 0x1E; y = 0x1A; w = 0x23A; h = 0x87; break;
        case 0x6EB: x = 0x52; y = 0xBB; w = 0x1D4; h = 0x6C; break;
        case 0x6EC: x = 0x62; y = 0x12A; w = 0x1BC; h = 0x95; break;
        case 0x50F: x = 0xB1; y = 0x1FD; w = 0x110; h = 0x15; break;
        case 0x71E: x = 0xB1; y = 0x1DC; w = 0x8D; h = 0x14; break;
        case 0x670: x = 0x135; y = 0x1DC; w = 0x8D; h = 0x14; break;
#endif
        default: return false;
        }
        rect->left = x;
        rect->top = y;
        rect->right = w;
        rect->bottom = h;
        return true;
    }
    // ---- campaign pass 3: 0x72B of 0x103/0xBC7 (the side by Scen
    // +0x2239; from 800 pixels wide 0x50 further right) ----
    if ((id == 0x103 || id == 0xBC7) && ctrl == 0x72B) {
        bool wide = VideoWidth >= kFrameWidth;
        if (Scen.IsAllied) {
            rect->left = wide ? 0x68 : 0x18;
            rect->top = 0x8E;
            rect->right = 0x1A8;
            rect->bottom = 0xDC;
        } else {
            rect->left = wide ? 0x67 : 0x17;
            rect->top = 0x82;
            rect->right = 0x1A8;
            rect->bottom = 0xE6;
        }
        return true;
    }
    // ---- end ----
    if (id == 0x103 || id == 0xBC7 || id == 0xBC || id == 0xBD || id == 0xC2 || id == 0xC9) {
        static bool logged = false;
        Log_Once(logged, "unported: fixed control rectangles of dialogs 0x103/0xBC7/0xBC/0xBD/0xC2/0xC9 (0x005E6450)");
    }
    return false;
}

// --- Records ------------------------------------------------------------

ControlRecord *Find_Record(HWND window)
{
    for (ControlRecord *record = Records[Bucket(window)]; record != 0; record = record->Next)
        if (record->Window == window)
            return record;
    return 0;
}

// game.exe 0x006002F0 / 0x006005C0 (inferred): a new record, its data from
// the default template.
OwnerDrawData *Create_Data(HWND window)
{
    ControlRecord *record = new ControlRecord;
    memset(record, 0, sizeof(*record));
    record->Window = window;
    OwnerDrawData &data = record->Data;
    data.Type = kTypeOther;
    data.Font = BitFont::Instance;
    data.TextObject = operator new(4);
    data.MovieLoops = 0;
    data.Sound = -1;
    record->Next = Records[Bucket(window)];
    Records[Bucket(window)] = record;
    return &record->Data;
}

void Remove_Record(HWND window)
{
    ControlRecord **link = &Records[Bucket(window)];
    while (*link != 0) {
        if ((*link)->Window == window) {
            ControlRecord *gone = *link;
            *link = gone->Next;
            delete[] gone->Data.Text;
            operator delete(gone->Data.TextObject);
            delete gone;
            return;
        }
        link = &(*link)->Next;
    }
}

// game.exe 0x00600510 (inferred name): replace the data's wide text with a
// copy of `text`.
void Set_Text(OwnerDrawData *data, wchar_t const *text)
{
    delete[] data->Text;
    data->Text = 0;
    if (text == 0)
        return;
    int length = Wide_Length(text);
    data->Text = new wchar_t[length + 1];
    memcpy(data->Text, text, (size_t)(length + 1) * sizeof(wchar_t));
}

WNDPROC Class_Proc_Of(HWND window) { return ClassProcs.Find(window); }
WNDPROC Original_Proc_Of(HWND window) { return OriginalProcs.Find(window); }

LRESULT Call_Original(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    WNDPROC proc = Original_Proc_Of(window);
    if (proc == 0)
        return 0;
    return CallWindowProcA(proc, window, message, wparam, lparam);
}

// Collect the children of a window (0x005FF430 fills a vector).
struct Child_List
{
    HWND Windows[128];
    int Count;
};

BOOL CALLBACK Collect_Child(HWND window, LPARAM param)
{
    Child_List *list = (Child_List *)param;
    if (list->Count < 128)
        list->Windows[list->Count++] = window;
    return TRUE;
}

// --- Transitions -----------------------------------------------------------

// The controls of the shell dialogs that are not painted while the
// column moves (0x005E4780), besides the column and bottom buttons.
int const Dialog103Hidden[] = {
    0x6F3, 0x6F4, 0x72B, 0x6EF, 0x6F1, 0x6F0, 0x6F2, 0x69F, 0x6F6, 0x733, 0x735, 0x732, 0x3EA, 0x736, 0x737,
    0x73C, 0x73D, 0x73E, 0x73F, 0x740, 0x411, 0x412, 0x419, 0x41A, 0x6A3, 0x6A4, 0x6A5, 0x6A7, 0x6A6, 0x6A8,
    0x73A, 0x739, 0x73B, 0x738};
int const Dialog108Hidden[] = {
    0x6D2, 0x3EA, 0x69D, 0x69F, 0x69E, 0x6A0, 0x6A1, 0x5C8, 0x411, 0x412, 0x413, 0x414, 0x415, 0x416, 0x417,
    0x418, 0x419, 0x41A, 0x41B, 0x41C, 0x41D, 0x41E, 0x41F, 0x420, 0x6A3, 0x6A4, 0x6A9, 0x6AC, 0x6AF, 0x6B2,
    0x6B5, 0x6B8, 0x6A5, 0x6A7, 0x6AA, 0x6AD, 0x6B0, 0x6B3, 0x6B6, 0x6B9, 0x6A6, 0x6A8, 0x6AB, 0x6AE, 0x6B1,
    0x6B4, 0x6B7, 0x6BA, 0x70A, 0x70B, 0x70C, 0x70D, 0x70E, 0x70F, 0x710, 0x711, 0x733, 0x732, 0x71B, 0x735};
int const TextBoxDialogs[] = {0xBC, 0xBD, 0x102, 0xC2, 0xC9};

bool Is_Owner_Drawn_Button(HWND window)
{
    if ((GetWindowLongA(window, GWL_STYLE) & 0xB) != 0xB)
        return false;
    OwnerDrawData *data = OwnerDraw::Find_Data(window);
    return data != 0 && data->Type == kTypeButton;
}

// game.exe 0x005E4780 (inferred name Suppress_Transition_Paint, an
// EnumChildWindows callback): the paint-suppressed flag (+0xBC) of the
// controls a transition draws over: the typed title and status line, the
// warning box, the top panel, the text boxes of some dialogs, the
// listed controls of 0x103/0xBC7 and 0x108/0xBC6, and the owner-drawn
// column and bottom buttons. Partial: the titles 0x005E0DA0 adds.
BOOL CALLBACK Suppress_Transition_Paint(HWND window, LPARAM suppress)
{
    HWND parent = GetParent(window);
    int id = Dialog_ID_Of(parent);
    int ctrl = GetDlgCtrlID(window);
    bool listed = (ctrl == 0x694 && IN_LIST(id, TypedTitleDialogs))
                  || (ctrl == 0x695 && IN_LIST(id, StatusLineDialogs))
                  || (ctrl == 0x71C && IN_LIST(id, WarningBoxDialogs))
                  || (ctrl == 0x468 && IN_LIST(id, TopPanelDialogs))
                  || ((ctrl == 0x6EC || ctrl == 0x5A8) && IN_LIST(id, TextBoxDialogs))
                  || ((id == 0x103 || id == 0xBC7) && IN_LIST(ctrl, Dialog103Hidden))
                  || ((id == 0x108 || id == 0xBC6) && IN_LIST(ctrl, Dialog108Hidden));
    if (!listed) {
        if (!Is_Owner_Drawn_Button(window))
            return TRUE;
        if (!Is_Column_Control(parent, window) && !Is_Bottom_Button(parent, window))
            return TRUE;
    }
    OwnerDrawData *data = OwnerDraw::Find_Data(window);
    if (data != 0)
        data->PaintSuppressed = suppress != 0;
    return TRUE;
}

int VisibleColumnButtons = 0;  // 0x00A737E4
int VisibleBottomButtons = 0;  // 0x00A763B4

// game.exe 0x005E7D00 (inferred name, an EnumChildWindows callback):
// counts the visible owner-drawn column buttons.
BOOL CALLBACK Count_Column_Button(HWND window, LPARAM param)
{
    HWND parent = GetParent(window);
    if (Is_Owner_Drawn_Button(window) && Is_Column_Control(parent, window) && IsWindowVisible(window))
        VisibleColumnButtons++;
    return TRUE;
}

// game.exe 0x005E7DD0 (inferred name, an EnumChildWindows callback):
// counts the visible owner-drawn bottom buttons.
BOOL CALLBACK Count_Bottom_Button(HWND window, LPARAM param)
{
    HWND parent = GetParent(window);
    if (Is_Owner_Drawn_Button(window) && Is_Bottom_Button(parent, window) && IsWindowVisible(window))
        VisibleBottomButtons++;
    return TRUE;
}

void Draw_Piece(SHPStruct const *shape, ConvertClass *convert, int frame, int x, int y, Rect const &clip)
{
    if (shape == 0 || convert == 0)
        return;
    Point2D point;
    point.X = x;
    point.Y = y;
    CC_Draw_Shape(AlternateSurface, convert, shape, frame, point, clip, SHAPE_0x400, 0, 0, 0, 1000, 0, 0, 0, 0);
}

// A piece's frame at `delay` steps after its start (each piece moves for
// six steps): `before` until it starts, `base + delay * direction` while
// it moves, `after` once done.
int Piece_Frame(int delay, int before, int base, int direction, int after)
{
    if (delay < 0)
        return before;
    if (delay >= 6)
        return after;
    return base + delay * direction;
}

} // namespace


// game.exe 0x005E5150 (OwnerDraw::DrawCampaignMenuTransition, __fastcall
// dialog, opening): the shell column opens (true) or closes, piece by
// piece: the column buttons from the top, the empty slots, the bottom
// button, and on the dialogs that have them the map button (+0xD6), the
// top panel (+0xD5) and the main-screen animation (+0xD7). Each step
// draws every piece's SDBTNANM/SDMPBTN/SDTP/SDWRNTMP frame into the
// Alternate surface, copies the column (and the main screen) to the
// Primary surface and waits 30 ms. At the end an opening plays its sound,
// shows the mouse and sends 0x4EC (start the typed texts); a closing
// sends 0x4ED. Partial: the main-screen animation's shapes 0x00AC10F0 and
// 0x00AC110C (dialogs 0x103/0xBC7) are not loaded yet.
void OwnerDraw::DrawCampaignMenuTransition(HWND dialog, bool opening)
{
    OwnerDrawData *data = Find_Data(dialog);
    bool screen_anim = data != 0 && data->MainScreenAnim;
    bool map_anim = data != 0 && data->MapButtonAnim;
    bool top_anim = data != 0 && data->TopPanelAnim;
    ConvertClass *shell = Shell_Convert();
    ConvertClass *buttons = Small_Button_Anim_Convert();
    int slots = Shell_Button_Count();
    Rect clip = AlternateSurface->Get_Rect();
    Rect const anim = *ButtonAnimRect;

    // The window's offset on the screen (the main window's client origin).
    RECT area, screen;
    GetRectangle(dialog, &area);
    GetWindowRect(dialog, &screen);
    int offx = screen.left - area.left;
    int offy = screen.top - area.top;
    Rect column = top_anim ? Make_Rect(WarningRect->X, WarningRect->Y, WarningRect->Width,
                                       anim.Height * slots + anim.Y)
                           : Make_Rect(anim.X, anim.Y, anim.Width, anim.Height * slots);
    Rect column_to = Make_Rect(column.X + offx, column.Y + offy, column.Width, column.Height);
    Rect main_screen = *MainScreenRect;
    Rect main_screen_to = Make_Rect(main_screen.X + offx, main_screen.Y + offy, main_screen.Width,
                                    main_screen.Height);

    int direction = opening ? -1 : 1;
    int button_base = opening ? 10 : 5;
    int empty_base = opening ? 16 : 11;
    int map_base = opening ? 6 : 1;
    int warning_base = opening ? 5 : 0;

    VisibleColumnButtons = 0;
    EnumChildWindows(dialog, Count_Column_Button, 0);
    int count = VisibleColumnButtons;
    int last = slots - 1;  // the slots above the bottom button
    int top = map_anim ? anim.Y + anim.Height : anim.Y;
    VisibleBottomButtons = 0;
    EnumChildWindows(dialog, Count_Bottom_Button, 0);
    bool bottom = VisibleBottomButtons >= 1;
    if (!bottom)
        last++;

    // When each piece starts: slot k at step k + 1; the map button and
    // the main screen at once, the top panel last.
    int *start = new int[slots + 3];
    for (int i = 0; i <= slots; i++)
        start[i] = i + 1;
    start[slots + 2] = 0;
    start[slots + 1] = slots + 3;
    start[slots] = 0;
    int steps = 0;
    for (int i = 0; i < slots + 3; i++)
        if (steps <= start[i])
            steps = start[i];
    steps += 6;

    for (int step = 0; step < steps; step++) {
        if (map_anim) {
            int delay = step - start[slots];
            if (delay < 0)
                Draw_Piece(SideMapButton, shell, opening ? 6 : 0, MapButtonRect->X, MapButtonRect->Y, clip);
            else if (delay >= 6 && !opening)
                Draw_Piece(SideMapButton, shell, 6, MapButtonRect->X, MapButtonRect->Y, clip);
        }
        if (top_anim) {
            int delay = step - start[slots + 1];
            if (delay < 0) {
                Draw_Piece(SideTop, shell, opening ? 0 : 1, WarningRect->X, WarningRect->Y, clip);
            } else if (delay >= 6) {
                Draw_Piece(SideTop, shell, opening ? 1 : 0, WarningRect->X, WarningRect->Y, clip);
            } else {
                Draw_Piece(SideTop, shell, 1, SideTopRect->X, SideTopRect->Y, clip);
                Draw_Piece(SideWarning, shell, delay * direction + warning_base, WarningRect->X, WarningRect->Y,
                           clip);
            }
        }
        if (map_anim) {
            int delay = step - start[slots];
            if (delay < 0)
                Draw_Piece(SideMapButton, shell, map_base - direction, MapButtonRect->X, MapButtonRect->Y, clip);
            else if (delay < 6)
                Draw_Piece(SideMapButton, shell, delay * direction + map_base, MapButtonRect->X, MapButtonRect->Y,
                           clip);
            else if (opening)
                Draw_Piece(SideMapButton, shell, 0, MapButtonRect->X, MapButtonRect->Y, clip);
        }
        for (int k = 0; k < count; k++)
            Draw_Piece(SideButtonAnim, buttons,
                       Piece_Frame(step - start[k], opening ? 10 : 1, button_base, direction, opening ? 1 : 10),
                       anim.X, top + k * anim.Height, clip);
        for (int k = count; k < last; k++)
            Draw_Piece(SideButtonAnim, buttons,
                       Piece_Frame(step - start[k], opening ? 10 : 0, empty_base, direction, opening ? 0 : 10),
                       anim.X, top + k * anim.Height, clip);
        if (bottom)
            Draw_Piece(SideButtonAnim, buttons,
                       Piece_Frame(step - start[slots - 1], opening ? 10 : 1, button_base, direction,
                                   opening ? 1 : 10),
                       anim.X, SideBottomRect->Y - anim.Height, clip);
        if (screen_anim) {
            static bool logged = false;
            Log_Once(logged, "unported: main-screen animation of the transition (0x00AC10F0/0x00AC110C)");
        }

        PrimarySurface->Lock(0, 0);
        AlternateSurface->Lock(0, 0);
        PrimarySurface->Copy_From(column_to, *AlternateSurface, column, false, true);
        if (screen_anim)
            PrimarySurface->Copy_From(main_screen_to, *AlternateSurface, main_screen, false, true);
        AlternateSurface->Unlock();
        PrimarySurface->Unlock();
        Audio_Service();
        Sleep(30);
    }
    delete[] start;

    if (!opening) {
        SendMessageA(dialog, 0x4ED, 0, 0);
        return;
    }
    Play_Rules_Sound(0x670, 0x2000, 1.0f);
    if (WWMouse != 0)
        while (WWMouse->Get_Mouse_State() != 0)
            WWMouse->Show_Mouse();
    SendMessageA(dialog, 0x4EC, 0, 0);
}

namespace {

// Whether the dialog is a shell dialog with transitions that is shown
// (the test 0x005E61B0 and 0x005E5FC0 begin with).
bool Has_Transition(HWND dialog)
{
    if (In_Game())
        return false;
    OwnerDrawData *data = OwnerDraw::Find_Data(dialog);
    if (data == 0)
        return false;
    bool enabled = data->TransitionEnabled && data->ArtStyle == 1;
    bool visible = IsWindowVisible(dialog) != FALSE;
    return enabled && visible;
}

// game.exe 0x005E61B0 (inferred name Open_Transition): on a shell
// dialog's first paint the column opens (DrawCampaignMenuTransition,
// opening), the dialog disabled and its column controls unpainted
// meanwhile; then the dialog is painted again. True when it ran.
bool Open_Transition(HWND dialog)
{
    if (!Has_Transition(dialog))
        return false;
    Play_Rules_Sound(0x198, 0x2000, 1.0f);
    bool enabled = IsWindowEnabled(dialog) != FALSE;
    EnableWindow(dialog, FALSE);
    EnumChildWindows(dialog, Suppress_Transition_Paint, 1);
    OwnerDraw::DrawCampaignMenuTransition(dialog, true);
    EnumChildWindows(dialog, Suppress_Transition_Paint, 0);
    EnableWindow(dialog, enabled);
    InvalidateRect(dialog, NULL, FALSE);
    return true;
}

// game.exe 0x005E5FC0 (inferred name Close_Transition): sets the close
// transition pending (+0xBE), so that the dialog's next WM_PAINT runs it
// (UI::StandardWndProc), and pumps messages until it ran, at most 5 s.
// Partial: the in-game branch (0x0053F460/0x0053FBD0) of the pump. Port only: also leaves when the
// main window is gone.
bool Close_Transition(HWND dialog)
{
    if (!Has_Transition(dialog))
        return false;
    Play_Rules_Sound(0x194, 0x2000, 1.0f);
    bool enabled = IsWindowEnabled(dialog) != FALSE;
    EnableWindow(dialog, FALSE);
    EnumChildWindows(dialog, Suppress_Transition_Paint, 1);
    OwnerDrawData *data = OwnerDraw::Find_Data(dialog);
    if (data == 0)
        return false;
    data->ClosePending = true;
    InvalidateRect(dialog, NULL, FALSE);
    DWORD begin = GetTickCount();
    bool done;
    do {
        Process_Windows_Messages();
        Call_Back();
        done = !data->ClosePending;
        if (MainWindow == NULL)
            break;
    } while ((int)(GetTickCount() - begin) <= 5000 && !done);
    EnumChildWindows(dialog, Suppress_Transition_Paint, 0);
    EnableWindow(dialog, enabled);
    return true;
}

// game.exe 0x005E5F20 (inferred name Run_Close_Transition): the pending
// close transition of `dialog` now (what StandardWndProc's WM_PAINT does
// inline): the TV stopped, the column closed.
void Run_Close_Transition(HWND dialog)
{
    OwnerDrawData *data = OwnerDraw::Find_Data(dialog);
    if (data == 0 || !data->ClosePending)
        return;
    HWND tv = GetDlgItem(dialog, 0x71A);
    if (tv != NULL)
        SendMessageA(tv, 0x4E2, 0, 0);
    OwnerDraw::DrawCampaignMenuTransition(dialog, false);
    data->ClosePending = false;
}

// game.exe 0x005E86D0 (OwnerDraw::SendTransitionCompleteToCustomTextChildProc)
BOOL CALLBACK SendTransitionCompleteToCustomTextChildProc(HWND window, LPARAM param)
{
    if (Is_Typed_Text(GetParent(window), window))
        SendMessageA(window, 0x4EE, 0, 0);
    return TRUE;
}

// --- Set-up of a dialog's controls (UI::StandardWndProc, WM_INITDIALOG) --

// game.exe 0x005EAC30 (UI::RegisterComboDropAndNewEditClasses): once,
// the window classes "ComboDropWin" (CS_VREDRAW | CS_HREDRAW, the
// drop-down list of a ComboBox, 0x005EAD20) and "NewEdit" (0x83, a
// DefWindowProc class, 0x005EAD00).
void RegisterComboDropAndNewEditClasses(void)
{
    static bool registered = false;  // 0x00A763F0
    if (registered)
        return;
    registered = true;
    WNDCLASSA drop;
    memset(&drop, 0, sizeof(drop));
    drop.style = CS_VREDRAW | CS_HREDRAW;
    drop.lpfnWndProc = OwnerDraw::Combo_Drop_Proc;
    drop.hInstance = ProgramInstance;
    drop.lpszMenuName = "ComboDropWin";
    drop.lpszClassName = "ComboDropWin";
    RegisterClassA(&drop);
    WNDCLASSA edit;
    memset(&edit, 0, sizeof(edit));
    edit.style = 0x83;
    edit.lpfnWndProc = OwnerDraw::New_Edit_Window_Proc;
    edit.hInstance = ProgramInstance;
    edit.lpszClassName = "NewEdit";
    RegisterClassA(&edit);
}

// The class override ReplaceEditWithListboxProc leaves in GWL_USERDATA
// (8 bytes in the exe, never freed): the class name RegisterChildControlProc
// uses instead of the window's, and the replaced edit's style.
struct Class_Override
{
    char const *Name;
    LONG Style;
};

// game.exe 0x005ECB00 (OwnerDraw::ReplaceEditWithListboxProc, an
// EnumChildWindows callback): every visible, enabled "Edit" is replaced
// by a "ListBox" window (0x40000110, WS_TABSTOP kept) at its place whose
// class override is "NewEdit" with the edit's style; the edit is hidden
// and disabled, the two swap their ids. Every child's GWL_USERDATA is
// cleared first.
BOOL CALLBACK ReplaceEditWithListboxProc(HWND window, LPARAM param)
{
    LONG style = GetWindowLongA(window, GWL_STYLE);
    SetWindowLongA(window, GWL_USERDATA, 0);
    if ((style & WS_VISIBLE) == 0 || (style & WS_DISABLED) != 0)
        return TRUE;
    char name[0x80];
    GetClassNameA(window, name, sizeof(name));
    if (strcmp(name, "Edit") != 0)
        return TRUE;
    HWND parent = GetParent(window);
    RECT area, parentarea;
    OwnerDraw::GetRectangle(window, &area);
    OwnerDraw::GetRectangle(parent, &parentarea);
    DWORD hoststyle = (style & WS_TABSTOP) != 0 ? 0x40010110 : 0x40000110;
    HWND host = CreateWindowExA(0, "ListBox", 0, hoststyle, area.left - parentarea.left, area.top - parentarea.top,
                                area.right - area.left, area.bottom - area.top, parent, 0, ProgramInstance, 0);
    Class_Override *override = new Class_Override;
    override->Name = "NewEdit";
    override->Style = GetWindowLongA(window, GWL_STYLE);
    SetWindowLongA(host, GWL_USERDATA, (LONG)override);
    EnableWindow(window, FALSE);
    ShowWindow(window, SW_HIDE);
    EnableWindow(host, TRUE);
    ShowWindow(host, SW_SHOW);
    LONG id = GetWindowLongA(window, GWL_ID);
    SetWindowLongA(window, GWL_ID, GetWindowLongA(host, GWL_ID));
    SetWindowLongA(host, GWL_ID, id);
    return TRUE;
}

// game.exe 0x005EAAA0 (OwnerDraw::SetDialogID)
void SetDialogID(HWND dialog, int id)
{
    OwnerDrawData *data = OwnerDraw::Find_Data(dialog);
    if (data != 0)
        data->DialogID = id;
}

// game.exe 0x005EA960 (inferred name Set_Dialog_Art): the main-screen
// shapes of a shell dialog: for the faction choice 0x94 its background
// FSBKGD (in both sizes) with FSSCRN.PAL, else MNSCRN with SHELL.PAL.
// Partial: the screens of dialogs 0x103/0xBC7, 0x108 and 0xBC6 are not
// loaded yet; they get the default.
void Set_Dialog_Art(HWND dialog)
{
    OwnerDrawData *data = OwnerDraw::Find_Data(dialog);
    if (data == 0)
        return;
    int id = data->DialogID;
    if (id == 0x94) {
#if RA2_YURI
        data->Convert = Faction_Background_Convert();  // gamemd.exe 0x0060CF00
#else
        data->Convert = Faction_Convert();
#endif
        data->ScreenSmall = FactionBackground;
        data->ScreenLarge = FactionBackground;
        return;
    }
#if RA2_YURI
    // gamemd.exe 0x0060CF00: the map choice and the skirmish set-up have
    // their own large picture and palette (the small one is MNSCRNS).
    // Partial: the network, WOL and score screens of Yuri's Revenge.
    if (id == 0x6B) {
        data->Convert = Customize_Battle_Convert();
        data->ScreenSmall = MainScreenSmall;
        data->ScreenLarge = Customize_Battle_Screen();
        return;
    }
    if (id == 0x102 || id == 0xBC || id == 0xBD || id == 0xC2 || id == 0xC9) {
        data->Convert = Coop_Setup_Convert();
        data->ScreenSmall = MainScreenSmall;
        data->ScreenLarge = Coop_Setup_Screen();
        return;
    }
#endif
    // ---- campaign pass 3: the campaign score's background ----
    if (id == 0x103 || id == 0xBC7 || id == 0xBC6) {
        data->Convert = Campaign_Score_Convert();
        data->ScreenSmall = Campaign_Score_Background();
        data->ScreenLarge = Campaign_Score_Background();
        return;
    }
    // ---- end ----
    if (id == 0x108) {
        RA2Log("unported: main-screen art of dialog 0x%X (0x005EA960)", id);
    }
    data->Convert = Shell_Convert();
    data->ScreenSmall = MainScreenSmall;
    data->ScreenLarge = MainScreenLarge;
}

// game.exe 0x005EA550, 0x005EA390, 0x005EA720, 0x005EA810
// (OwnerDraw::UpdateTopPanelAnimationFlag, UpdateButtonAnimationFlag,
// UpdateMainScreenAnimationFlag, UpdateFlagD8FromDialogID)
void Update_Dialog_Flags(HWND dialog)
{
    static int const top_panel[] = {0xBC, 0xBD, 0x102, 0xC2, 0xC9, 0x105, 0x6B, 0x113};
    static int const map_button[] = {0xBC, 0xBD, 0x102, 0xC2, 0xC9};
    OwnerDrawData *data = OwnerDraw::Find_Data(dialog);
    if (data == 0)
        return;
    int id = data->DialogID;
    data->TopPanelAnim = IN_LIST(id, top_panel);
    data->MapButtonAnim = IN_LIST(id, map_button);
    data->MainScreenAnim = id == 0x103 || id == 0xBC7;
    data->FlagD8 = id == 0x108 || id == 0xBC6;
}

// game.exe 0x005E8720 (inferred name Set_Child_Margin, an EnumChildWindows
// callback): the warning box's distance from the frame's right edge.
// In a popup dialog (PopupDialogs) the control also gets ArtStyle 2 and,
// for an Edit, a NewEdit, a ListBox hosting a NewEdit (Type 1) or a
// ComboBox that is not a drop-down list, background dim 0xC0 (+0xC8);
// every other control gets 0.
BOOL CALLBACK Set_Child_Margin(HWND window, LPARAM param)
{
    OwnerDrawData *data = OwnerDraw::Find_Data(window);
    if (data == 0)
        return TRUE;
    int id = Dialog_ID_Of(GetParent(window));
    int ctrl = GetDlgCtrlID(window);
    if (Is_Warning_Box_Dialog(id) && ctrl == 0x71C)
        data->Margin = 0x25;
    else if ((id == 0xBC || id == 0xBD || id == 0xC2 || id == 0xC9 || id == 0x102) && (ctrl == 0x6EC || ctrl == 0x5A8))
        data->Margin = 0xE;
    else
        data->Margin = 0;
    int dim = 0;
    if (IN_LIST(id, PopupDialogs)) {
        data->ArtStyle = 2;
        char name[0x80];
        GetClassNameA(window, name, sizeof(name));
        if (strcmp(name, "Edit") == 0 || strcmp(name, "NewEdit") == 0)
            dim = 0xC0;
        else if (strcmp(name, "ListBox") == 0)
            dim = data->Type == 1 ? 0xC0 : 0;
        else if (strcmp(name, "ComboBox") == 0)
            dim = (GetWindowLongA(window, GWL_STYLE) & 3) != 3 ? 0xC0 : 0;
    }
    data->ValueC8 = dim;
    return TRUE;
}

bool TrySetDialogLayoutBand1(HWND dialog)
{
    OwnerDrawData *data = OwnerDraw::Find_Data(dialog);
    if (data == 0 || !IN_LIST(data->DialogID, ShellDialogs))
        return false;
    data->ArtStyle = 1;
    data->TransitionEnabled = true;
    return true;
}

bool TrySetDialogLayoutBand2(HWND dialog)
{
    OwnerDrawData *data = OwnerDraw::Find_Data(dialog);
    if (data == 0 || !IN_LIST(data->DialogID, PopupDialogs))
        return false;
    data->ArtStyle = 2;
    return true;
}

// The frame's offset in a window wider/higher than 800x600, as the
// layout helpers compute it (0 in game).
int Frame_Offset_X(RECT const &parent)
{
    if (In_Game())
        return 0;
    int offset = ((parent.right - parent.left) - kFrameWidth) / 2;
    return offset < 0 ? 0 : offset;
}

int Frame_Offset_Y(RECT const &parent, int design_height)
{
    if (In_Game())
        return 0;
    int offset = ((parent.bottom - parent.top) - kFrameHeight) / 2;
    int design = (design_height - kFrameHeight) / 2;
    return (offset < 0 ? 0 : offset) - (design < 0 ? 0 : design);
}

int Column_Margin(HWND window, int width)
{
    OwnerDrawData *data = OwnerDraw::Find_Data(window);
    if (data != 0 && data->Margin != 0)
        return data->Margin;
    return (SidebarWidth - width) / 2;
}

// game.exe 0x005E8BA0 (inferred name, __fastcall window, rect): move a
// control to its fixed rectangle (x, y, width, height in the 800x600
// design; the RECT's fields hold them in that order), outside the game
// shifted by the centred 800x600 frame's offset in the parent.
void Move_To_Custom_Rect(HWND window, RECT const &rect)
{
    RECT parent;
    GetWindowRect(GetParent(window), &parent);
    int offx = 0;
    int offy = 0;
    if (!In_Game()) {
        offx = (parent.right - parent.left - 800) / 2;
        if (offx < 0)
            offx = 0;
        offy = (parent.bottom - parent.top - 600) / 2;
        if (offy < 0)
            offy = 0;
    }
    MoveWindow(window, rect.left + offx, rect.top + offy, rect.right, rect.bottom, FALSE);
}

// game.exe 0x005E8C50 (inferred name Place_Column_Button): a column button
// into the button slot nearest to its template position, at the frame's
// right edge, as large as SDBTNANM.SHP. In a game (Phase 5 finishing
// pass, ui): SIDEBTTN.SHP's size, 0x93 from the right edge, the row by
// the button's centre ((centre - 0xC6) / 0x2C) from the first SIDE2 row.
void Place_Column_Button(HWND window, int design_height)
{
    RECT parent, self;
    GetWindowRect(GetParent(window), &parent);
    GetWindowRect(window, &self);
    if (In_Game() && UISideButton != 0 && UISide2Rect != 0) {
        int height = SHP_Get_Height(UISideButton);
        int top = self.top - parent.top;
        int centre = (self.bottom - parent.top - top) / 2 + top;
        int y = ((centre - 0xC6) / 0x2C) * height + UISide2Rect->Y;
        MoveWindow(window, (parent.right - parent.left) - 0x93, y, SHP_Get_Width(UISideButton), height, FALSE);
        return;
    }
    int offx = Frame_Offset_X(parent);
    int offy = Frame_Offset_Y(parent, design_height);
    int x = (parent.right - offx - parent.left) - 0x9C;
    int slot = ButtonBackRect->Height;
    int distance = (self.top - ButtonBackRect->Y - parent.top) + offy;
    int row = distance / slot;
    int rest = distance - slot * row;
    int to_next = slot - distance + slot * row;
    if ((to_next < 0 ? -to_next : to_next) <= (rest < 0 ? -rest : rest))
        row++;
    int y = slot * row + ButtonBackRect->Y;
    MoveWindow(window, x, y, SHP_Get_Width(SideButtonAnim), SHP_Get_Height(SideButtonAnim), FALSE);
}

// game.exe 0x005E8E20 (inferred name Place_Column_Control): a column
// control centred in the 168-pixel column (or `Margin` from its right
// edge), keeping its height above the frame.
void Place_Column_Control(HWND window, int design_height)
{
    RECT parent, self;
    GetWindowRect(GetParent(window), &parent);
    GetWindowRect(window, &self);
    int offx = Frame_Offset_X(parent);
    int offy = Frame_Offset_Y(parent, design_height);
    int width = self.right - self.left;
    int height = self.bottom - self.top;
    int margin = Column_Margin(window, width);
    MoveWindow(window, ((parent.right - margin) - width - offx) - parent.left, (self.top - parent.top) + offy,
               width, height, FALSE);
}

// game.exe 0x005E8FA0 (inferred name Place_Bottom_Button): the bottom
// button into the last button slot above the column's bottom; in a game
// (Phase 5 finishing pass, ui) the SIDEBTTN.SHP button resting on SIDE3.
void Place_Bottom_Button(HWND window)
{
    RECT parent;
    GetWindowRect(GetParent(window), &parent);
    if (In_Game() && UISideButton != 0 && UISide3Rect != 0) {
        int height = SHP_Get_Height(UISideButton);
        MoveWindow(window, (parent.right - parent.left) - 0x93, UISide3Rect->Y - height,
                   SHP_Get_Width(UISideButton), height, FALSE);
        return;
    }
    int offx = Frame_Offset_X(parent);
    int x = (parent.right - offx - parent.left) - 0x9C;
    int slot = ButtonBackRect->Height;
    int y = ((SideBottomRect->Y - ButtonBackRect->Y) / slot - 1) * slot + ButtonBackRect->Y;
    MoveWindow(window, x, y, SHP_Get_Width(SideButtonAnim), SHP_Get_Height(SideButtonAnim), FALSE);
}

// game.exe 0x005E9070 (inferred name Place_Bottom_Control): a non-button
// bottom control resting on the column's bottom piece.
void Place_Bottom_Control(HWND window)
{
    RECT parent, self;
    GetClientRect(GetParent(window), &parent);
    GetWindowRect(window, &self);
    int offx = Frame_Offset_X(parent);
    int width = self.right - self.left;
    int height = self.bottom - self.top;
    int margin = Column_Margin(window, width);
    // In a game the control rests on ADDON (Phase 5 finishing pass, ui).
    int bottom = In_Game() && UIAddonRect != 0 ? UIAddonRect->Y : SideBottomRect->Y;
    MoveWindow(window, ((parent.right - margin) - width - offx) - parent.left, bottom - height,
               width, height, FALSE);
}

// game.exe 0x005E91A0 (inferred name Place_Status_Line): the status line
// 0x695 at the bottom left of the frame.
void Place_Status_Line(HWND window)
{
    RECT parent, self;
    GetClientRect(GetParent(window), &parent);
    GetWindowRect(window, &self);
    int offx = Frame_Offset_X(parent);
    int offy = 0;
    if (!In_Game()) {
        offy = ((parent.bottom - parent.top) - kFrameHeight) / 2;
        if (offy < 0)
            offy = 0;
    }
    int width = self.right - self.left;
    int height = self.bottom - self.top;
    MoveWindow(window, offx + 10 + parent.left, ((parent.bottom - height) - offy) - 1, width, height, FALSE);
}

// game.exe 0x005E9260 (inferred name Place_Version_Line): the main menu's
// version line 0x71D at the bottom of the column's bottom piece.
void Place_Version_Line(HWND window)
{
    RECT parent, self;
    GetClientRect(GetParent(window), &parent);
    GetWindowRect(window, &self);
    int offx = Frame_Offset_X(parent);
    int width = self.right - self.left;
    int height = self.bottom - self.top;
    int margin = Column_Margin(window, width);
    MoveWindow(window, ((parent.right - margin) - width - offx) - parent.left,
               (SideBottomRect->Height + SideBottomRect->Y) - height, width, height, FALSE);
}

// game.exe 0x005E9410 (inferred name Adjust_Control): per-dialog pixel
// corrections after the layout. Partial: the titles 0x694 of the shell
// dialogs (7 pixels lower and one higher, or 1 or 2 lower); the
// corrections of other controls of dialogs 0x102, 0xBB, 0x103, 0xBC7 and
// of the popups, and the titles 0x005E0DA0 adds, are not ported.
void Adjust_Control(HWND window)
{
    // The titles the first test lets through and the groups it sorts them
    // into.
    static int const lowered[] = {0x10C, 0x94, 0xA3, 0x73, 0xD8, 0xBBB, 0xF5, 0x105, 0xE2, 0xD5,
                                  0x2B5, 0xB7, 0x2B4, 0xBC7, 0x101, 0x129, 0xBC6, 0xD7, 0x108};
    static int const also_lowered[] = {0xBD, 0xBB, 0xB5, 0xBBA, 0xFF, 0x6B, 0x100, 0x102, 0xB8, 0xD6, 0x103};
    static int const one_lower[] = {0xBC, 0xBD, 0x102, 0xC2, 0xC9, 0x105, 0x6B, 0x113};
    static int const two_lower[] = {0x125, 0xE7, 0x116, 0x11D, 0x11C, 0x114, 700, 0x109, 0x10F, 0x117,
                                    0xE6, 0xF3, 0xF4, 0x10E};
    RECT parent, self;
    GetWindowRect(GetParent(window), &parent);
    GetWindowRect(window, &self);
    int x = self.left - parent.left;
    int y = self.top - parent.top;
    int width = self.right - self.left;
    int height = self.bottom - self.top;
    int id = Dialog_ID_Of(GetParent(window));
    int ctrl = GetDlgCtrlID(window);
    if (ctrl == 0x694 && IN_LIST(id, TypedTitleDialogs)) {
        if (IN_LIST(id, lowered) || (id != 0xBC && IN_LIST(id, also_lowered))) {
            if (!IN_LIST(id, one_lower)) {
                if (In_Game())
                    return;
                MoveWindow(window, x, y + 7, width, height + 1, FALSE);
                return;
            }
        } else if (id != 0xBC) {
            if (IN_LIST(id, two_lower))
                MoveWindow(window, x, y + 2, width, height, FALSE);
            return;
        }
        if (In_Game())
            return;
        MoveWindow(window, x, y + 1, width, height, FALSE);
        return;
    }
    if (id == 0x102 || id == 0xBB || id == 0xBC || id == 0xBD || id == 0x103 || id == 0xBC7 || ctrl == 0x694) {
        static bool logged = false;
        Log_Once(logged, "unported: control corrections of other dialogs (0x005E9410)");
    }
}

#if RA2_YURI
// gamemd.exe 0x0060C399: the popups Yuri's Revenge still centres (by
// dialog id); every other child stays where its template puts it.
static int const CentredPopupDialogs[] = {
    0xB7, 0x2B4, 0xBBB, 0xF5, 0x2B5, 0xB8, 0xA3, 0xB6, 0x10C, 0x73, 0xFF, 0xEA,
};

// gamemd.exe 0x0060B7A0 (inferred name Centre_Popup_Child): in the game,
// move a child of a listed popup by half the difference between the
// popup and the 640x480 design, clamped at the top left; in the front end
// leave it.
static void Centre_Popup_Child(HWND window)
{
    if (!In_Game())
        return;
    HWND parent = GetParent(window);
    RECT self, outer;
    GetWindowRect(window, &self);
    GetWindowRect(parent, &outer);
    int width = outer.right - outer.left;
    int height = outer.bottom - outer.top;
    int dx = 0;
    if (width > kDesignWidth) {
        dx = (width - kDesignWidth) / 2;
        if (dx < 0)
            dx = 0;
    } else if (width < kDesignWidth) {
        dx = (width - kDesignWidth) / 2;
    }
    int dy = 0;
    if (height > kDesignHeight) {
        dy = (height - kDesignHeight) / 2;
        if (dy < 0)
            dy = 0;
    } else if (height < kDesignHeight) {
        dy = (height - kDesignHeight) / 2;
    }
    int x = self.left + dx;
    int y = self.top + dy;
    if (x < 0)
        x = 0;
    if (y < 0)
        y = 0;
    MoveWindow(window, x, y, self.right - self.left, self.bottom - self.top, FALSE);
}
#endif

// game.exe 0x005E9BB0 (inferred name Layout_Child, an EnumChildWindows
// callback with the design size): put a direct child of the dialog being
// set up into its place in the shell frame, else centre the design area.
BOOL CALLBACK Layout_Child(HWND window, LPARAM param)
{
    HWND parent = GetParent(window);
    if (parent != InitDialog)
        return TRUE;
    int const *design = (int const *)param;
    RECT custom;
    if (Custom_Control_Rect(parent, window, &custom)) {
        Move_To_Custom_Rect(window, custom);
        Adjust_Control(window);
        return TRUE;
    }
    bool ownerdraw = (GetWindowLongA(window, GWL_STYLE) & 0xB) == 0xB;
    OwnerDrawData *data = OwnerDraw::Find_Data(window);
    bool button = ownerdraw && data != 0 && data->Type == kTypeButton;
    bool column = Is_Column_Control(parent, window);
    if (button && column) {
        Place_Column_Button(window, design[1]);
    } else if (column) {
        Place_Column_Control(window, design[1]);
    } else if (button && Is_Bottom_Button(parent, window)) {
        Place_Bottom_Button(window);
    } else if (Is_Bottom_Button(parent, window)) {
        Place_Bottom_Control(window);
    } else if (GetDlgCtrlID(window) == 0x695 && IN_LIST(Dialog_ID_Of(parent), StatusLineDialogs)) {
        Place_Status_Line(window);
    } else if (Dialog_ID_Of(parent) == 0xE2 && GetDlgCtrlID(window) == 0x71D) {
        Place_Version_Line(window);
#if RA2_YURI
    } else if (IN_LIST(Dialog_ID_Of(parent), CentredPopupDialogs)) {
        Centre_Popup_Child(window);
    } else {
        // gamemd.exe 0x0060C42E: Yuri's Revenge designs its dialogs for
        // the screen and leaves the children where the template puts
        // them; no centring of a design area.
        RECT outer, self;
        GetWindowRect(parent, &outer);
        GetWindowRect(window, &self);
        MoveWindow(window, self.left - outer.left, self.top - outer.top, self.right - self.left,
                   self.bottom - self.top, FALSE);
    }
#else
    } else {
        RECT outer, self;
        GetWindowRect(parent, &outer);
        GetWindowRect(window, &self);
        MoveWindow(window, ((ScreenRect.Width - design[0]) / 2 - outer.left) + self.left,
                   ((ScreenRect.Height - design[1]) / 2 - outer.top) + self.top, self.right - self.left,
                   self.bottom - self.top, FALSE);
    }
#endif
    Adjust_Control(window);
    return TRUE;
}

// game.exe 0x005E9F00 (OwnerDraw::UpdateControlPosition): the dialog over
// the whole screen, its children laid out for the design size.
void UpdateControlPosition(HWND dialog, int const *design)
{
    MoveWindow(dialog, 0, 0, ScreenRect.Width, ScreenRect.Height, FALSE);
    InitDialog = dialog;
    EnumChildWindows(dialog, Layout_Child, (LPARAM)design);
}

// game.exe 0x005E79A0 (inferred name Is_Main_Button, __fastcall parent,
// control): the buttons drawn with MNBTTN.SHP, the popups' OK/Cancel
// and a few others, by dialog id and control id.
static bool Is_Main_Button(HWND parent, HWND window)
{
    static int const table[][9] = {
        {0x10D, 0x5C1, 0x5C0}, {0xD9, 0x5C1, 0x6CA}, {0xA3, 0x4CF, 0x4D0}, {0x105, 0x620, 0x621},
        {0xF0, 0x5C0}, {0xCE, 0x5AE}, {0x120, 0x5AE, 2}, {0x121, 0x5AE, 0x5AF, 2},
        {0xEA, 0x640, 0x642, 0x641, 0x643, 0x644, 0x645, 0x646, 0x647}, {0xB8, 0x531, 0x535},
        {0x11F, 0x5C0}, {0x115, 0x702, 0x686}, {0xD3, 2}, {0xCF, 0x5C2, 2}, {0xC3, 1, 2},
        {0x11B, 0x5C2, 0x686}, {0xE1, 1, 2}, {0x11E, 0x5C2, 0x686}, {0xC4, 0x58D, 0x58E},
        {0xD0, 1}, {0xFC, 1, 2}, {0x126, 6, 7}};
    int id = Dialog_ID_Of(parent);
    int ctrl = GetDlgCtrlID(window);
    for (unsigned i = 0; i < sizeof(table) / sizeof(table[0]); i++) {
        if (table[i][0] != id)
            continue;
        for (int j = 1; j < 9 && table[i][j] != 0; j++)
            if (table[i][j] == ctrl)
                return true;
        return false;
    }
    return false;
}

// game.exe 0x005E7EB0 (inferred name Set_Button_Art, an EnumChildWindows
// callback): owner-drawn buttons in the shell column use SDBTNANM.SHP
// (1), the main buttons of Is_Main_Button MNBTTN.SHP (3; for any
// control, as in the exe); in a game the column's and the bottom's
// buttons take the sidebar's SIDEBTTN.SHP (2, Phase 5 finishing pass).
BOOL CALLBACK Set_Button_Art(HWND window, LPARAM param)
{
    OwnerDrawData *data = OwnerDraw::Find_Data(window);
    if (data == 0)
        return TRUE;
    HWND parent = GetParent(window);
    if (data->Type == kTypeButton && (GetWindowLongA(window, GWL_STYLE) & 0xB) == 0xB &&
        (Is_Column_Control(parent, window) || Is_Bottom_Button(parent, window))) {
        data->ArtStyle = In_Game() ? 2 : 1;
        return TRUE;
    }
    if (Is_Main_Button(parent, window))
        data->ArtStyle = 3;
    return TRUE;
}

// game.exe 0x005E8130 (inferred name Set_Static_Effect, an
// EnumChildWindows callback): typed texts and the warning-box animation.
// Partial: images (effect 2, 0x005E0E40) are not ported.
BOOL CALLBACK Set_Static_Effect(HWND window, LPARAM param)
{
    OwnerDrawData *data = OwnerDraw::Find_Data(window);
    if (data == 0)
        return TRUE;
    HWND parent = GetParent(window);
    int id = Dialog_ID_Of(parent);
    int ctrl = GetDlgCtrlID(window);
    if (Is_Typed_Text(parent, window)) {
        data->Effect = 1;
        data->Running = false;
        data->Shown = 1;
        data->Interval = Typewriter_Interval(parent, window);
        data->Step = Typewriter_Step(parent, window);
        data->Fade = Typewriter_Fade(parent, window);
        data->Sound = -1;
    } else if (ctrl == 0x71C && Is_Warning_Box_Dialog(id)) {
        data->Effect = 4;
        data->Shape = Static_Animation_Shape(parent, window, &data->ShapeAllocated);
        data->Convert = Shell2_Convert();
        data->Frame = 0;
        data->StartTick = GetTickCount();
        data->Delay = 1;
        SetTimer(window, 0, data->Delay, 0);
        data->Running = true;
    } else if (id == 0x94 && Is_Emblem_Static(id, ctrl)) {
        // The faction emblems: an SHP animation that waits for 0x4D3
        // (the pointer over it) to run.
        data->Effect = 4;
        data->Shape = Static_Animation_Shape(parent, window, &data->ShapeAllocated);
#if RA2_YURI
        // gamemd.exe 0x006035F0: each emblem with its picture's palette.
        data->Convert = ctrl == 0x6EA ? Faction_Allied_Convert()
                        : ctrl == 0x6EC ? Faction_Soviet_Convert() : Shell_Convert();
#else
        data->Convert = Faction_Convert();
#endif
        data->Frame = 0;
        data->StartTick = GetTickCount();
        data->Delay = 0;
        data->FrameCount = data->Shape != 0 ? SHP_Get_Frame_Count(data->Shape) : 0;
        data->Running = false;
    // ---- campaign pass 3: 0x72B of the campaign score (0x103/0xBC7): the
    // animation 0x00AC1108 with the score's convert (0x006F2830), started
    // by the dialog's 0x4D3 after the transition.
    } else if ((id == 0x103 || id == 0xBC7) && ctrl == 0x72B) {
        data->Effect = 4;
        data->Shape = Static_Animation_Shape(parent, window, &data->ShapeAllocated);
        data->Convert = Campaign_Score_Convert();
        data->Frame = 0;
        data->StartTick = GetTickCount();
        data->Delay = 0;
        data->FrameCount = data->Shape != 0 ? SHP_Get_Frame_Count(data->Shape) : 0;
        data->Running = false;
    // ---- end ----
    }
    return TRUE;
}

// game.exe 0x00735B40: the reference dialog's procedure.
INT_PTR CALLBACK Reference_Dialog_Procedure(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    return 0;
}

// game.exe 0x00735BC0 (inferred name Scale_Control, an EnumChildWindows
// callback; param: relative to the parent): map the window's template
// size to pixels through the reference dialog 0xC6 (200x100 units =
// 300x163 pixels with the game's dialog font).
BOOL CALLBACK Scale_Control(HWND window, LPARAM relative)
{
    RECT rect;
    GetWindowRect(window, &rect);
    char name[128];
    GetClassNameA(window, name, sizeof(name));
    if (strcmp(name, "ComboBox") == 0)
        SendMessageA(window, 0x152, 0, (LPARAM)&rect);  // CB_GETDROPPEDCONTROLRECT
    if (relative != 0) {
        RECT parent;
        GetWindowRect((HWND)GetWindowLongA(window, GWL_HWNDPARENT), &parent);
        rect.left -= parent.left;
        rect.right -= parent.left;
        rect.top -= parent.top;
        rect.bottom -= parent.top;
    }
    if (ReferenceWidth == 0) {
        HWND reference = CreateDialogParamA(ProgramInstance, MAKEINTRESOURCEA(0xC6), NULL,
                                            Reference_Dialog_Procedure, 0);
        RECT client;
        GetClientRect(reference, &client);
        DestroyWindow(reference);
        ReferenceWidth = client.right;
        ReferenceHeight = client.bottom;
    }
    int width = ((rect.right - rect.left) + 1) * kScaleWidth / ReferenceWidth;
    int height = ((rect.bottom - rect.top) + 1) * kScaleHeight / ReferenceHeight;
    int left = kScaleWidth * rect.left / ReferenceWidth;
    int top = kScaleHeight * rect.top / ReferenceHeight;
    MoveWindow(window, left, top, width, height, TRUE);
    return TRUE;
}

// The dialog art 0x005FC8A0 loads, in its order (the first name through
// the pointer 0x007E8D1C), all converted to 16-bit pixels (mode 2);
// DLGSYSI.PCX and DLGSYSA.PCX (after BAR_UR.PCX) keep their indices.
char const *const DialogArt[] = {
    "dbak6440.pcx", "gdii.pcx", "nodi.pcx", "rani.pcx", "usai.pcx", "japi.pcx", "frai.pcx",
    "geri.pcx", "gbri.pcx", "djbi.pcx", "arbi.pcx", "lati.pcx", "rusi.pcx", "obsi.pcx",
#if RA2_YURI
    "yrii.pcx",  // gamemd.exe 0x0061F324: Yuri's flag after the observer's
#endif
    "arrow_uu.pcx", "arrow_ud.pcx", "arrow_du.pcx", "arrow_dd.pcx", "leftbar.pcx", "rightbar.pcx",
    "trakgrip.pcx", "sbgript.pcx", "sbgripm.pcx", "sbgripb.pcx", "gsbgript.pcx", "gsbgripm.pcx",
    "gsbgripb.pcx", "bar_ll.pcx", "bar_lr.pcx", "bar_ul.pcx", "bar_ur.pcx", "wouban.pcx",
    "wodban.pcx", "wouleave.pcx", "wodleave.pcx", "wousqlch.pcx", "wodsqlch.pcx", "woudcon.pcx",
    "woddcon.pcx", "woukick.pcx", "wodkick.pcx", "wouhelp.pcx", "wodhelp.pcx", "woufind.pcx",
    "wodfind.pcx", "wouopt.pcx", "wodopt.pcx", "woutrny.pcx", "wodtrny.pcx", "wouclan.pcx",
    "wodclan.pcx", "woufgame.pcx", "wodfgame.pcx", "wouact.pcx", "wodact.pcx", "wouref.pcx",
    "wodref.pcx", "tab_tlu.pcx", "tab_tmu.pcx", "tab_tru.pcx", "tab_tld.pcx", "tab_tmd.pcx",
    "tab_trd.pcx", "tab_ftl.pcx", "tab_ftr.pcx", "tab_ftm.pcx", "tab_fbr.pcx", "tab_fbl.pcx",
    "tab_fbm.pcx", "tab_fmr.pcx", "tab_fml.pcx", "woloper.pcx", "wolsqlch.pcx", "woltrny.pcx",
    "woluser.pcx", "wolvoice.pcx", "wolpriv.pcx", "wolacpt.pcx", "wolhost.pcx", "wolclan.pcx",
    "wolob.pcx", "wolnob.pcx", "wolrslkob.pcx", "wolrslknob.pcx", "gt18.pcx", "dnarrowp.pcx",
    "uparrowp.pcx", "dnarrowr.pcx", "uparrowr.pcx", "gdnarrowp.pcx", "guparrowp.pcx",
    "gdnarrowr.pcx", "guparrowr.pcx", "trofl.pcx", "trofm.pcx", "trofr.pcx", "sb_psh_u.pcx",
    "sb_psh_d.pcx", "sb_rel_u.pcx", "sb_rel_d.pcx", "bst_chkd.pcx", "bst_uchk.pcx", "bst_chkg.pcx",
    "bst_uckg.pcx", "ccd_i.pcx", "cce_i.pcx", "cud_i.pcx", "cue_i.pcx", "cce_ir.pcx", "cce_il.pcx",
    "bue_li30.pcx", "bue_mi30.pcx", "bue_ri30.pcx", "bde_li30.pcx", "bde_mi30.pcx", "bde_ri30.pcx",
    "bud_li30.pcx", "bud_mi30.pcx", "bud_ri30.pcx", "bue_li24.pcx", "bue_mi24.pcx", "bue_ri24.pcx",
    "bde_li24.pcx", "bde_mi24.pcx", "bde_ri24.pcx", "bud_li24.pcx", "bud_mi24.pcx", "bud_ri24.pcx",
    "wolreslk.pcx", "pingg.pcx", "pingy.pcx", "pingr.pcx",
};

// game.exe 0x005FC8A0 (inferred name Preload_Dialog_Art): on the first
// registration the dialog art is loaded into the PCX cache: the plain
// background DBAK6440.PCX, flags, arrows, scroll bar, trackbar, check box,
// tab and WOL art.
void Preload_Dialog_Background(void)
{
    int const count = (int)(sizeof(DialogArt) / sizeof(DialogArt[0]));
    int loaded = 0;
    for (int i = 0; i < count; i++) {
        if (PCX::Instance.ForceLoadFile(DialogArt[i], 2, 0))
            loaded++;
        else
            RA2Log("dialog art: %s not found", DialogArt[i]);
        if (strcmp(DialogArt[i], "bar_ur.pcx") == 0) {
            PCX::Instance.ForceLoadFile("dlgsysi.pcx", 1, 0);
            PCX::Instance.ForceLoadFile("dlgsysa.pcx", 1, 1);
        }
    }
    RA2Log("dialog art: %d of %d PCX loaded (0x005FC8A0)", loaded, count);
}

// --- Painting ------------------------------------------------------------

// game.exe 0x005F0210 (inferred name Dialog_Control_Proc): the class
// procedure of dialogs and unknown classes.
LRESULT CALLBACK Dialog_Control_Proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    if (message == WM_CTLCOLOREDIT) {
        SetTextColor((HDC)wparam, TextColor);
        SetBkMode((HDC)wparam, TRANSPARENT);
        return (LRESULT)GetStockObject(NULL_BRUSH);
    }
    return Call_Original(window, message, wparam, lparam);
}

// game.exe 0x005F0320 (inferred name Owner_Draw_Button_Proc): the class
// procedure of owner-drawn buttons (the press sound Rules+0x180 through
// Vocclass.h). Partial: the PCX art and its sound Rules+0x62C
// (style 0), the in-game art (style 2) and the in-game colours of
// disabled text are not ported.
LRESULT CALLBACK Owner_Draw_Button_Proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    OwnerDrawData *data = OwnerDraw::Find_Data(window);
    if (data == 0)
        return Call_Original(window, message, wparam, lparam);

    RECT area;
    OwnerDraw::GetRectangle(window, &area);
    Rect rect = Rect_Of(area);
    RECT client;
    GetClientRect(window, &client);
    LONG style = GetWindowLongA(window, GWL_STYLE);

    switch (message) {
    case WM_TIMER:
        data->FlashPhase = !data->FlashPhase;
        InvalidateRect(window, NULL, TRUE);
        return Call_Original(window, message, wparam, lparam);
    case WM_ACTIVATE:
    case WM_KILLFOCUS:
    case WM_MOUSEACTIVATE:
        return 0;
    case WM_LBUTTONDOWN:
    case WM_LBUTTONDBLCLK:
        if (data->PaintSuppressed)
            return 0;
        Play_Rules_Sound(0x180, 0x2000, 1.0f);
        return Call_Original(window, message, wparam, lparam);
    case 0x4DC:
        if (lparam == 1) {
            if (!data->Flashing) {
                data->Flashing = true;
                SetTimer(window, 0, 1000, 0);
            }
        } else if (data->Flashing) {
            data->Flashing = false;
            data->FlashPhase = false;
            KillTimer(window, 0);
            InvalidateRect(window, NULL, TRUE);
        }
        return Call_Original(window, message, wparam, lparam);
    case WM_PAINT:
        break;
    default:
        return Call_Original(window, message, wparam, lparam);
    }

    if (data->PaintSuppressed) {
        ValidateRect(window, NULL);
        return 0;
    }
    if (data->Background == 0)
        data->Background = Save_Background(Make_Rect(rect.X, rect.Y, client.right + 1, client.bottom + 1));

    unsigned color = TextColor;
    bool pressed = (data->ItemState & ODS_SELECTED) != 0;
    if (data->ArtStyle == 0) {
        static bool logged = false;
        Log_Once(logged, "unported: PCX button art b?e_li/_mi/_ri (0x005F0320 style 0)");
    } else {
        ConvertClass *convert = 0;
        SHPStruct *shape = 0;
        int frame = 0;
        if (data->ArtStyle == 1) {
            convert = Small_Button_Anim_Convert();
            shape = SideButtonAnim;
            frame = pressed ? 4 : (data->FlashPhase ? 3 : 2);
        } else if (data->ArtStyle == 3) {
            convert = Main_Button_Convert();
            shape = MainButton;
            frame = pressed ? 1 : (data->FlashPhase ? 2 : 0);
        } else if (data->ArtStyle == 2) {
            // Phase 5 finishing pass (ui): the in-game buttons.
            convert = UI_Sidebar_Drawer();
            shape = UISideButton;
            frame = pressed ? 1 : (data->FlashPhase ? 2 : 0);
        }
        if ((style & WS_DISABLED) != 0) {
            // 0x005F070F: outside a game session (Session+0x3080 clear,
            // 0x00672F10; the in-game colours 0x00AC1008/0x00AC1100 are
            // not ported) the text takes the colour 0x00AC109C, RGB
            // 0x48,0,0 (set by 0x006F1A20), through the pixel format.
            color = 0x000048;
        }
        if (convert != 0 && shape != 0) {
            Point2D point;
            point.X = rect.X;
            point.Y = rect.Y;
            CC_Draw_Shape(AlternateSurface, convert, shape, frame, point, AlternateSurface->Get_Rect(), SHAPE_0x400,
                          0, 0, 0, 1000, 0, 0, 0, 0);
        }
    }

    if (data->Image == 0 && data->Text != 0) {
        RECT text;
        text.left = rect.X;
        text.top = rect.Y + 1;
        text.right = rect.X + rect.Width - 2;
        text.bottom = rect.Y + rect.Height;
        if (pressed) {
            text.left = rect.X + 2;
            text.top = rect.Y + 5;
        }
        OwnerDraw::DrawWideText(AlternateSurface, data->Text, &text, data->Font, color, 5, 0xC, 0, 0, 0);
    }
    if (data->ArtStyle == 0 && (style & WS_DISABLED) != 0)
        OwnerDraw::Shade_Rect(rect, AlternateSurface, 0, 0x80);
    ValidateRect(window, NULL);
    return 0;
}

// game.exe 0x005F2B50 (inferred name Static_Control_Proc): the class
// procedure of statics: text (plain or typed), the movie (the main
// menu's TV) and the shape animation. Partial: images (effect 2, 3) and
// the typewriter sound are not ported.
LRESULT CALLBACK Static_Control_Proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    OwnerDrawData *data = OwnerDraw::Find_Data(window);
    if (data == 0)
        return 0;

    switch (message) {
    case 0x497:
        data->Effect = 0;
        data->TextFlags = 0xC;
        data->TextColor = TextColor;
        return 0;
    case 0x498:
        if ((unsigned)lparam != data->TextColor)
            InvalidateRect(window, NULL, FALSE);
        data->TextColor = lparam == -1 ? TextColor : (unsigned)lparam;
        return 0;
    case 0x4B1:
        data->Fill = true;
        data->FillColor = (unsigned)lparam;
        return 0;
    case 0x4B2:
    case 0x4B4:
        // New text: the background back into the Alternate surface.
        if (data->Background != 0) {
            RECT area, client;
            OwnerDraw::GetRectangle(window, &area);
            GetClientRect(window, &client);
            Rect to = Make_Rect(area.left, area.top, client.right + 1, client.bottom + 1);
            AlternateSurface->Copy_From(to, *data->Background, Make_Rect(0, 0, to.Width, to.Height), false, true);
            InvalidateRect(window, NULL, FALSE);
        }
        return 1;
    case 0x4D3:
        if (data->Shape == 0 || data->Effect != 4 || data->Running)
            return 0;
        data->Running = true;
        {
            int id = Dialog_ID_Of(GetParent(window));
            int ctrl = GetDlgCtrlID(window);
            SetTimer(window, 0, (Is_Warning_Box_Dialog(id) && ctrl == 0x71C) || Is_Emblem_Static(id, ctrl) ? 100 : 0, 0);
        }
        return 0;
    case 0x4D4:
        if (data->Effect == 4 && data->Running) {
            KillTimer(window, 0);
            data->Running = false;
        }
        return 0;
    case 0x4D5:
        if (data->Effect == 4) {
            data->Frame = (int)lparam;
            InvalidateRect(window, NULL, TRUE);
        }
        return 0;
    case 0x4D6:
        return data->Effect == 4 ? data->Frame : -1;
    case 0x4D7:
        if (data->Effect == 4)
            data->Notify = (HWND)lparam;
        return 0;
    case 0x4DF:
    case 0x4E4: {
        // 0x4DF selects the movie by its index in the movie list (wparam;
        // m6.1, out of range: nothing), 0x4E4 by name (lparam).
        char const *name = (char const *)lparam;
        if (message == 0x4DF) {
            if ((int)wparam < 0 || (int)wparam >= MovieCount)
                return 0;
            name = MovieNames[wparam];
        }
        delete data->Movie;
        data->Movie = 0;
        KillTimer(window, 0x65);
        delete data->Movie2;
        data->Movie2 = 0;
        RECT area;
        OwnerDraw::GetRectangle(window, &area);
        data->Movie = Create_Movie_Handle(name, AlternateSurface, 0);
        if (data->Movie != 0) {
            data->Movie->Set_Position(area.left, area.top);
            // The exe moves the control to its own position (main-window
            // coordinates; the dialog sits at the window's origin) at the
            // movie's size.
            MoveWindow(window, area.left, area.top, data->Movie->Width, data->Movie->Height, FALSE);
            SetTimer(window, 0x65, 0x22, 0);
        } else {
            KillTimer(window, 0x65);
        }
        return 0;
    }
    case 0x4E0:
        if (data->Movie != 0)
            data->Movie->Pause(true);
        return 0;
    case 0x4E1:
        if (data->Movie != 0)
            data->Movie->Pause(false);
        return 0;
    case 0x4E2:
        delete data->Movie;
        data->Movie = 0;
        KillTimer(window, 0x65);
        delete data->Movie2;
        data->Movie2 = 0;
        return 0;
    case 0x4E3:
        data->MovieLoops = (int)wparam;
        return 0;
    case 0x4EE:
        if (data->Effect == 1 && !data->Running) {
            data->Running = true;
            data->Shown = 1;
            SetTimer(window, 0, data->Interval, 0);
            InvalidateRect(window, NULL, FALSE);
        }
        return 0;
    case 0x4F0:
        if (data->Movie != 0)
            data->Movie->Redraw();
        return 0;
    case WM_TIMER:
        if (wparam == 0x65) {
            if (data->Movie == 0)
                return 0;
            if (data->Movie->Advance())
                InvalidateRect(window, NULL, FALSE);
            if (!data->Movie->Is_Finished())
                return 0;
            if (data->MovieLoops != 0) {
                data->Movie->Goto(1);
                RA2Log("Looping movie");
                return 0;
            }
            delete data->Movie;
            data->Movie = 0;
            KillTimer(window, 0x65);
            return 0;
        }
        if (data->Effect == 1) {
            InvalidateRect(window, NULL, TRUE);
            return 0;
        }
        if (data->Effect >= 2 && data->Effect <= 4) {
            bool still = data->Effect == 2 || data->Effect == 3;
            if ((int)(GetTickCount() - data->StartTick) <= data->Delay)
                return 0;
            if (still || data->Running)
                InvalidateRect(window, NULL, TRUE);
            if (still) {
                KillTimer(window, 0);
                return 0;
            }
            if (data->FrameCount != 0)
                return 0;
            // The first tick after the delay: from now on one frame per
            // tick, the timer's interval being the shape's frame count.
            KillTimer(window, 0);
            if (data->Shape != 0) {
                data->FrameCount = SHP_Get_Frame_Count(data->Shape);
                SetTimer(window, 0, data->FrameCount, 0);
            }
        }
        return 0;
    case WM_PAINT:
        break;
    case WM_DESTROY:
        if (data->Background != 0) {
            delete data->Background;
            data->Background = 0;
        }
        if (data->ShapeAllocated) {
            operator delete(data->Shape);
            data->Shape = 0;
        }
        if ((data->Effect == 1 && data->Running) || data->Effect == 4)
            KillTimer(window, 0);
        delete data->Movie;
        data->Movie = 0;
        KillTimer(window, 0x65);
        delete data->Movie2;
        data->Movie2 = 0;
        return Call_Original(window, message, wparam, lparam);
    case WM_MOVE:
    case WM_SIZE:
    case WM_WINDOWPOSCHANGED:
        delete data->Background;
        data->Background = 0;
        InvalidateRect(window, NULL, FALSE);
        return 0;
    default:
        return Call_Original(window, message, wparam, lparam);
    }

    // WM_PAINT
    if (data->PaintSuppressed || data->Movie != 0) {
        ValidateRect(window, NULL);
        return 0;
    }
    RECT area, client;
    if (data->Background == 0) {
        OwnerDraw::GetRectangle(window, &area);
        GetClientRect(window, &client);
        data->Background = Save_Background(Make_Rect(area.left, area.top, client.right + 1, client.bottom + 1));
    }
    OwnerDraw::GetRectangle(window, &area);
    if (data->Fill)
        AlternateSurface->Fill_Rect(Rect_Of(area), Pixel_Of(data->FillColor));

    int effect = data->Effect;
    if (effect == 0 || effect == 1) {
        if (data->Text != 0 && (effect == 0 || data->Running)) {
            LONG style = GetWindowLongA(window, GWL_STYLE);
            int flags = 0x10;
            if ((style & SS_CENTER) != 0)
                flags = 0x11;
            else if ((style & SS_RIGHT) != 0)
                flags = 0x12;
            unsigned color = data->TextColor;
            if ((style & WS_DISABLED) != 0)
                color = DisabledTextColor;
            OwnerDraw::DrawWideText(AlternateSurface, data->Text, &area, data->Font, color, flags, data->TextFlags, 0,
                                    data->Shown, data->Fade);
            // m6.3: 0x005F325C, the typewriter's sound (+0x90) with every
            // drawn step, global, centre pan.
            if (data->Sound != -1)
                VocClass::Play_Global(data->Sound, 0x2000, 1.0f);
            if (effect == 1) {
                int end = Wide_Length(data->Text) + 1 + data->Fade;
                if (data->Shown < end) {
                    data->Shown += data->Step;
                    if (end <= data->Shown)
                        KillTimer(window, 0);
                }
            }
        }
    } else if ((effect == 2 || effect == 3 || effect == 4) && data->Delay < (int)(GetTickCount() - data->StartTick)) {
        Rect to = Rect_Of(area);
        GetClientRect(window, &client);
        AlternateSurface->Copy_From(to, *data->Background, Rect_Of(client), false, true);
        if (effect == 2) {
            // 0x005F2C9B: the picture (0x005E1F30) centred where it is
            // smaller than the control, magenta transparent.
            Surface *image = (Surface *)data->Image;
            if (image != 0) {
                Rect at = to;
                int width = image->Get_Width();
                int height = image->Get_Height();
                if (width < at.Width) {
                    at.X += (at.Width - width) / 2;
                    at.Width = width;
                }
                if (height < at.Height) {
                    at.Y += (at.Height - height) / 2;
                    at.Height = height;
                }
                PCX::BlitToSurface(at, *AlternateSurface, *image, Pixel_Of(0xFF00FF));
            }
        } else if (data->Shape != 0) {
            Point2D point;
            point.X = to.X;
            if (SHP_Get_Width(data->Shape) < to.Width)
                point.X = to.X + (to.Width - SHP_Get_Width(data->Shape)) / 2;
            point.Y = to.Y;
            if (SHP_Get_Height(data->Shape) < to.Height)
                point.Y = to.Y + (to.Height - SHP_Get_Height(data->Shape)) / 2;
            int frame = data->Frame;
            CC_Draw_Shape(AlternateSurface, data->Convert, data->Shape, frame, point, AlternateSurface->Get_Rect(),
                          SHAPE_0x400, 0, 0, 0, 1000, 0, 0, 0, 0);
            if (effect == 4 && data->Running) {
                int next = frame + 1;
                if (data->FrameCount <= next)
                    next = 0;
                data->Frame = next;
                if (data->Notify != NULL)
                    SendMessageA(data->Notify, 0x4D8, (WPARAM)next, (LPARAM)window);
            }
        }
    }
    ValidateRect(window, NULL);
    return 0;
}

// The class procedure of a window class name and button style
// (RegisterChildControlProc's table). Classes without a reconstructed
// procedure are logged and keep the original procedure.
WNDPROC Class_Proc_For(char const *name, LONG style, int *type)
{
    static bool logged = false;
    if (strcmp(name, "Static") == 0) {
        *type = kTypeStatic;
        return Static_Control_Proc;
    }
    if (strcmp(name, "Button") == 0) {
        *type = kTypeButton;
        if ((style & 7) == 7)
            return OwnerDraw::Group_Box_Proc;
        if ((style & 0xB) == 0xB)
            return Owner_Draw_Button_Proc;
        if ((style & 3) == 3)
            return OwnerDraw::Check_Box_Proc;
        // 0x005F42D0 radio button: not ported (no template of the ported
        // dialogs has one).
        if ((style & 9) == 9)
            Log_Once(logged, "unported: owner-draw procedures of other classes (0x005ED180)");
        return 0;
    }
    // The procedures 0 are not ported: 0x005FAFF0 progress, 0x005F1900
    // Edit (every visible edit becomes a NewEdit), 0x005F0F40 tab,
    // 0x005FC330 hot key.
    static char const *const others[] = {"ScrollBar", "ListBox", "ComboBox", "msctls_trackbar32",
                                         "msctls_progress32", "NewEdit", "Edit", "SysTabControl32",
                                         "msctls_hotkey32"};
    static int const other_types[] = {8, 4, 3, 7, 6, 1, 1, 10, 9};
    static WNDPROC const other_procs[] = {OwnerDraw::Scroll_Bar_Proc, OwnerDraw::List_Box_Proc,
                                          OwnerDraw::Combo_Box_Proc, OwnerDraw::Trackbar_Proc, 0,
                                          OwnerDraw::New_Edit_Proc, 0, 0, 0};
    for (int i = 0; i < (int)(sizeof(others) / sizeof(others[0])); i++) {
        if (strcmp(name, others[i]) == 0) {
            *type = other_types[i];
            if (other_procs[i] == 0)
                Log_Once(logged, "unported: owner-draw procedures of other classes (0x005ED180)");
            return other_procs[i];
        }
    }
    *type = kTypeOther;
    return Dialog_Control_Proc;
}

// The tool-tip labels of the controls (0x005E22B0's tables).
struct Tool_Tip
{
    int Dialog;
    int Control;
    char const *Label;
};

Tool_Tip const ToolTips[] = {
    {0xE2, 0x683, "STT:MainButtonSinglePlayer"},
    {0xE2, 0x684, "STT:MainButtonWWOnline"},
    {0xE2, 0x578, "STT:MainButtonNetwork"},
    {0xE2, 0x686, "STT:MainButtonMovies"},
    {0xE2, 0x55C, "STT:MainButtonOptions"},
    {0xE2, 0x3EE, "STT:MainButtonExitGame"},
    {0x100, 0x688, "STT:SingleButtonNewCampaign"},
    {0x100, 0x689, "STT:SingleButtonLoadSavedGame"},
    {0x100, 0x579, "STT:SingleButtonSkirmish"},
    {0x100, 0x686, "STT:SingleButtonBack"},
    {0x94, 0x6EA, "STT:CampaignAnimAllied"},
    {0x94, 0x6EB, "STT:CampaignAnimTutorial"},
    {0x94, 0x6EC, "STT:CampaignAnimSoviet"},
    {0x94, 0x50F, "STT:CampaignSliderDifficulty"},
    {0x94, 0x40E, "STT:CampaignButtonLoad"},
    {0x94, 0x455, "STT:CampaignList"},
    {0x94, 0x686, "STT:CampaignButtonBack"},
    {0xB7, 0x525, "STT:LoadList"},
    {0xB7, 0x40F, "STT:LoadButtonLoad"},
    {0xB7, 0x686, "STT:LoadButtonBack"},
    {0x102, 0x6A0, "STT:SkirmishEditPlayer"},
    {0x102, 0x50B, "STT:SkirmishComboAIPlayer"},
    {0x102, 0x50E, "STT:SkirmishComboAIPlayer"},
    {0x102, 0x516, "STT:SkirmishComboAIPlayer"},
    {0x102, 0x51A, "STT:SkirmishComboAIPlayer"},
    {0x102, 0x51B, "STT:SkirmishComboAIPlayer"},
    {0x102, 0x51C, "STT:SkirmishComboAIPlayer"},
    {0x102, 0x51D, "STT:SkirmishComboAIPlayer"},
    {0x102, 0x6DA, "STT:SkirmishPictureFlag"},
    {0x102, 0x6DB, "STT:SkirmishPictureFlag"},
    {0x102, 0x6DC, "STT:SkirmishPictureFlag"},
    {0x102, 0x6DD, "STT:SkirmishPictureFlag"},
    {0x102, 0x6DE, "STT:SkirmishPictureFlag"},
    {0x102, 0x6DF, "STT:SkirmishPictureFlag"},
    {0x102, 0x6E0, "STT:SkirmishPictureFlag"},
    {0x102, 0x6E1, "STT:SkirmishPictureFlag"},
    {0x102, 0x6A1, "STT:SkirmishComboCountry"},
    {0x102, 0x510, "STT:SkirmishComboCountry"},
    {0x102, 0x513, "STT:SkirmishComboCountry"},
    {0x102, 0x51E, "STT:SkirmishComboCountry"},
    {0x102, 0x514, "STT:SkirmishComboCountry"},
    {0x102, 0x51F, "STT:SkirmishComboCountry"},
    {0x102, 0x520, "STT:SkirmishComboCountry"},
    {0x102, 0x521, "STT:SkirmishComboCountry"},
    {0x102, 0x6A2, "STT:SkirmishComboColor"},
    {0x102, 0x522, "STT:SkirmishComboColor"},
    {0x102, 0x523, "STT:SkirmishComboColor"},
    {0x102, 0x524, "STT:SkirmishComboColor"},
    {0x102, 0x525, "STT:SkirmishComboColor"},
    {0x102, 0x526, "STT:SkirmishComboColor"},
    {0x102, 0x527, "STT:SkirmishComboColor"},
    {0x102, 0x528, "STT:SkirmishComboColor"},
    {0x102, 0x529, "STT:SkirmishSliderSpeed"},
    {0x102, 0x511, "STT:SkirmishSliderCredits"},
    {0x102, 0x50C, "STT:SkirmishSliderUnit"},
    {0x102, 0x5AA, "STT:SkirmishButtonChooseMap"},
    {0x102, 0x693, "STT:SkirmishCBoxRedeploys"},
    {0x102, 0x54E, "STT:SkirmishCBoxShortGame"},
    {0x102, 0x69A, "STT:SkirmishCBoxSWAllowed"},
    {0x102, 0x69D, "STT:SkirmishCBoxBuildOffAlly"},
    {0x102, 0x696, "STT:SkirmishCBoxCrates"},
    {0x102, 0x468, "STT:SkirmishMapThumbnail"},
    {0x102, 0x6EC, "STT:SkirmishLabelGameType"},
    {0x102, 0x5A8, "STT:SkirmishLabelScenario"},
    {0x102, 0x617, "STT:SkirmishButtonStartGame"},
    {0x102, 0x5C0, "STT:SkirmishButtonBack"},
    {0x6B, 0x6EB, "STT:ScenarioListGameType"},
    {0x6B, 0x553, "STT:ScenarioListMaps"},
    {0x6B, 0x468, "STT:ScenarioMapThumbnail"},
    {0x6B, 0x6C5, "STT:ScenarioButtonUseMap"},
    {0x6B, 0x583, "STT:ScenarioButtonRandom"},
    {0x6B, 0x5C0, "STT:ScenarioButtonCancel"}};

} // namespace

// game.exe 0x005E22B0 (OwnerDraw::GetTooltipStringLabel, __fastcall
// dialog, control): the CSF label of a control's tool tip, NULL if it has
// none. Partial: the main menu (0xE2), the single-player menu (0x100),
// the faction choice (0x94), the load dialog (0xB7), the skirmish setup
// (0x102) and its map choice (0x6B); the tables of the other dialogs (0x005E23CB..0x005E467F) are not ported.
char const *OwnerDraw::GetTooltipStringLabel(HWND dialog, HWND control)
{
    int id = Dialog_ID_Of(dialog);
    int ctrl = GetDlgCtrlID(control);
    if (id != 0xE2 && id != 0x100 && id != 0x94 && id != 0xB7 && id != 0x102 && id != 0x6B) {
        static int logged = 0;
        if (logged != id) {
            RA2Log("unported: tool tips of dialog 0x%X (0x005E22B0)", id);
            logged = id;
        }
        return 0;
    }
    for (int i = 0; i < (int)(sizeof(ToolTips) / sizeof(ToolTips[0])); i++)
        if (ToolTips[i].Dialog == id && ToolTips[i].Control == ctrl)
            return ToolTips[i].Label;
    return 0;
}

namespace {

// The tool tip of `control` (the exe's sequence in WM_MOUSEMOVE of
// 0x005EE460 and WM_NCHITTEST of 0x005FFB00, with 0x005E2100): the dialog
// is asked with 0x4E9 for the control and `value` (its answer to 0x4E8),
// then for the control and -1, and the label table last.
void Tool_Tip_Text(HWND dialog, HWND control, LRESULT value, wchar_t *text)
{
    ToolTipQuery query;
    query.Window = control;
    query.Value = value;
    query.Text[0] = 0;
    SendMessageA(dialog, 0x4E9, 0, (LPARAM)&query);
    if (query.Text[0] == 0) {
        query.Window = control;
        query.Value = -1;
        SendMessageA(dialog, 0x4E9, 0, (LPARAM)&query);
    }
    if (query.Text[0] == 0) {
        char const *label = OwnerDraw::GetTooltipStringLabel(dialog, control);
        if (label != 0) {
            wchar_t const *string = StringTable::LoadString(label, 0, "D:\\Ra2\\ownrdraw.cpp", 0x76E);
            int i = 0;
            for (; string != 0 && string[i] != 0 && i < kToolTipLength - 1; i++)
                query.Text[i] = string[i];
            query.Text[i] = 0;
        }
    }
    memcpy(text, query.Text, sizeof(query.Text));
}

// game.exe 0x005EE460 (inferred name Common_Control_Proc): the procedure
// every registered window gets. Private messages and WM_PAINT here, the
// rest through the class procedure. On the outermost WM_PAINT the painted
// area (the union of the painted windows) is copied from the Alternate to
// the Primary surface; a dialog's first paint runs its opening transition.
// WM_MOUSEMOVE puts the control's tool tip into the status line 0x695.
// Partial: the IME, the cursor overlay and the queue of paints while out
// of focus (0x00602040).
LRESULT CALLBACK Common_Control_Proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    if (message == WM_SETCURSOR)
        return 1;
    WNDPROC classproc = Class_Proc_Of(window);

    // Mouse and key input is held to the top captured window and its
    // descendants; windows without an id or a parent (the dialogs, the
    // main window) always get it.
    if (CaptureCount > 0) {
        HWND top = CaptureStack[CaptureCount - 1];
        bool allowed = GetWindowLongA(window, GWL_ID) < 1 || GetParent(window) == NULL;
        for (HWND up = window; up != NULL && !allowed; up = GetParent(up))
            if (up == top)
                allowed = true;
        bool input = (message >= 0x200 && message <= 0x209) || (message >= 0xA0 && message <= 0xA9)
                     || (message >= 0x100 && message <= 0x108);
        if (message == 0x104 || message == 0x105 || message == 0x106 || message == 0x112)
            input = false;
        if (!allowed && input)
            return 0;
    }

    // Re-entry guard.
    for (int i = 0; i < ActiveCount; i++) {
        if (ActiveMessages[i].Message == message && ActiveMessages[i].Window == window) {
            if (message != WM_COMMAND && message != WM_SYSKEYDOWN && message != WM_SYSKEYUP && message != WM_SYSCOMMAND
                && message != WM_SYSCHAR)
                return 0;
            break;
        }
    }
    bool guarded = ActiveCount < kActiveMax;
    if (guarded) {
        ActiveMessages[ActiveCount].Message = message;
        ActiveMessages[ActiveCount].Window = window;
        ActiveCount++;
    }

    RECT area;
    OwnerDraw::GetRectangle(window, &area);
    RECT screen;
    GetWindowRect(window, &screen);
    int offx = screen.left - area.left;  // the main window's client origin
    int offy = screen.top - area.top;

    bool painting = message == WM_PAINT;
    LRESULT result = 0;
    OwnerDrawData *data = OwnerDraw::Find_Data(window);
    int state = 0;  // the dialog's paint state for this paint

    if (painting && !GameInFocus) {
        ValidateRect(window, NULL);
        if (guarded)
            ActiveCount--;
        return 0;
    }
    if (GameInFocus && !WasInFocus)
        InvalidateRect(MainWindow, NULL, FALSE);
    WasInFocus = GameInFocus;
    if (painting)
        PaintNesting++;

    switch (message) {
    case 0x49C:
    case 0x4AA:
        if (data != 0) {
            result = (LRESULT)data->Image;
            data->Image = (void *)lparam;
            if (message == 0x4AA)
                data->Image2 = (void *)wparam;
        }
        break;
    case 0x49A:
        if (data != 0)
            data->Value24 = (int)lparam;
        break;
    case 0x49D:
        if (data != 0) {
            data->NoPaint = (int)lparam;
            OwnerDrawData *buddy = OwnerDraw::Find_Data((HWND)data->Buddy);
            if (buddy != 0)
                buddy->NoPaint = (int)lparam;
        }
        break;
    case 0x4A0:
        result = data != 0 && data->Value24 != 0 ? 1 : 0;
        break;
    case 0x4CE:
        result = data != 0 && data->TextIsAnsi == 0 ? 1 : 0;
        break;
    case 0x4D1:
        if (data != 0)
            data->Value30 = (int)lparam;
        break;
    case 0x4EB:
        if (data != 0)
            data->Value50 = (int)lparam;
        break;
    case 0x4A9: {
        // Hold input to wparam (or this window): move it to the top of
        // the stack (lparam != 0) or take it off.
        HWND target = wparam != 0 ? (HWND)wparam : window;
        OwnerDraw::Hold_Input(target, lparam != 0);
        break;
    }
    case 0x4B2:
    case 0x4B4:
        if (data != 0) {
            wchar_t const *text = (wchar_t const *)lparam;
            wchar_t widened[1024];
            if (message == 0x4B4) {
                char const *ansi = (char const *)lparam;
                int i = 0;
                for (; ansi != 0 && ansi[i] != 0 && i < 1023; i++)
                    widened[i] = (unsigned char)ansi[i];
                widened[i] = 0;
                text = widened;
            }
            bool changed = data->Text == 0 || text == 0 || Wide_Length(data->Text) != Wide_Length(text)
                           || memcmp(data->Text, text, (size_t)Wide_Length(text) * sizeof(wchar_t)) != 0;
            Set_Text(data, text);
            if (changed && data->Effect == 1 && data->Running) {
                KillTimer(window, 0);
                data->Running = false;
                SendMessageA(window, 0x4EE, 0, 0);
            }
            data->TextIsAnsi = message == 0x4B4;
            if (classproc != 0)
                result = CallWindowProcA(classproc, window, message, wparam, lparam);
        }
        break;
    case 0x4B3:
        if (data != 0 && data->Text != 0 && lparam != 0 && wparam > 0) {
            wchar_t *out = (wchar_t *)lparam;
            int i = 0;
            for (; i < (int)wparam - 1 && data->Text[i] != 0; i++)
                out[i] = data->Text[i];
            out[i] = 0;
            result = i;
        }
        break;
    case 0x4B5:
        if (data != 0 && data->Text != 0 && lparam != 0 && wparam > 0) {
            char *out = (char *)lparam;
            int i = 0;
            for (; i < (int)wparam - 1 && data->Text[i] != 0; i++)
                out[i] = (char)data->Text[i];
            out[i] = 0;
            result = i;
        }
        break;
    case WM_SETFOCUS:
        if (data != 0 && data->Type == kTypeButton && (GetWindowLongA(window, GWL_STYLE) & 0xB) == 0xB) {
            SetFocus((HWND)wparam);
            break;
        }
        if (classproc != 0)
            result = CallWindowProcA(classproc, window, message, wparam, lparam);
        break;
    case WM_DESTROY:
        // Off the capture stack.
        for (int i = 0; i < CaptureCount; i++) {
            if (CaptureStack[i] == window) {
                for (int j = i + 1; j < CaptureCount; j++)
                    CaptureStack[j - 1] = CaptureStack[j];
                CaptureCount--;
                break;
            }
        }
        if (classproc != 0)
            result = CallWindowProcA(classproc, window, message, wparam, lparam);
        else
            result = Call_Original(window, message, wparam, lparam);
        break;
    case WM_NCDESTROY: {
        if (data != 0 && data->Background != 0) {
            delete data->Background;
            data->Background = 0;
        }
        WNDPROC original = Original_Proc_Of(window);
        result = original != 0 ? CallWindowProcA(original, window, message, wparam, lparam) : 0;
        Remove_Record(window);
        ClassProcs.Remove(window);
        OriginalProcs.Remove(window);
        SetWindowLongA(window, GWL_USERDATA, 0);
        data = 0;
        break;
    }
    case WM_PAINT: {
        if (data == 0) {
            if (classproc != 0)
                result = CallWindowProcA(classproc, window, message, wparam, lparam);
            break;
        }
        if (data->NoPaint != 0) {
            ValidateRect(window, NULL);
            if (classproc != 0)
                result = CallWindowProcA(classproc, window, 0x4A5, wparam, lparam);
            break;
        }
        if (area.left <= UnionLeft)
            UnionLeft = area.left;
        if (area.top <= UnionTop)
            UnionTop = area.top;
        if (UnionRight <= area.right)
            UnionRight = area.right;
        if (UnionBottom <= area.bottom)
            UnionBottom = area.bottom;

        // The dialog this window belongs to (the first with a dialog
        // procedure).
        HWND dialog = window;
        while (dialog != NULL && GetWindowLongA(dialog, DWL_DLGPROC) == 0)
            dialog = GetParent(dialog);
        OwnerDrawData *dialogdata = dialog != NULL ? OwnerDraw::Find_Data(dialog) : 0;
        bool paint = false;
        if (dialog == window) {
            state = dialogdata->PaintState;
            if (state <= 0)
                state = 1;
            paint = true;
        } else if (dialogdata != 0) {
            state = dialogdata->PaintState;
            paint = state > 0;
        }
        if (paint) {
            if (classproc != 0)
                result = CallWindowProcA(classproc, window, message, wparam, lparam);
            if (dialogdata != 0)
                dialogdata->PaintState = state;
            // Then the children, a ComboDrop last.
            Child_List children;
            children.Count = 0;
            EnumChildWindows(window, Collect_Child, (LPARAM)&children);
            HWND drop = NULL;
            for (int i = 0; i < children.Count; i++) {
                if ((WNDPROC)GetWindowLongA(children.Windows[i], GWL_WNDPROC) == OwnerDraw::Combo_Drop_Proc) {
                    drop = children.Windows[i];
                    continue;
                }
                InvalidateRect(children.Windows[i], NULL, FALSE);
                UpdateWindow(children.Windows[i]);
            }
            // An open drop-down list over this window is painted again.
            HWND open = OwnerDraw::Combo_Drop_Window();
            if (drop == NULL && open != NULL && open != window) {
                RECT droparea, overlap;
                OwnerDraw::GetRectangle(open, &droparea);
                if (IntersectRect(&overlap, &area, &droparea))
                    drop = open;
            }
            if (drop != NULL) {
                InvalidateRect(drop, NULL, FALSE);
                UpdateWindow(drop);
            }
        } else {
            ValidateRect(window, NULL);
            result = 1;
        }
        // Dialogs below this one that overlap it are painted again.
        if (state > 0 && (window == dialog || PaintNesting == 1)) {
            HWND below = dialog;
            while (below != NULL && (below = GetWindow(below, GW_HWNDPREV)) != NULL) {
                if (GetWindowLongA(below, DWL_DLGPROC) == 0)
                    continue;
                RECT other, overlap;
                OwnerDraw::GetRectangle(below, &other);
                if (IntersectRect(&overlap, &area, &other)) {
                    InvalidateRect(below, NULL, FALSE);
                    UpdateWindow(below);
                }
            }
        }
        break;
    }
    case WM_GETTEXT:
    case WM_SETTEXT:
        result = Call_Original(window, message, wparam, lparam);
        break;
    default:
        if (message == WM_MOUSEMOVE) {
            // The control's tool tip into its dialog's status line.
            HWND parent = GetParent(window);
            HWND status = GetDlgItem(parent, 0x695);
            if (status != NULL) {
                LRESULT value = SendMessageA(window, 0x4E8, 0, lparam);
                wchar_t text[kToolTipLength];
                Tool_Tip_Text(parent, window, value, text);
                SendMessageA(status, 0x4B2, 0, (LPARAM)text);
            }
        }
        if (classproc != 0)
            result = CallWindowProcA(classproc, window, message, wparam, lparam);
        else
            result = Call_Original(window, message, wparam, lparam);
        break;
    }

    if (painting) {
        if (data != 0 && GetWindowLongA(window, DWL_DLGPROC) != 0 && PaintNesting > 1)
            data->PaintState = 2;
        PaintNesting--;
        if (PaintNesting == 0) {
            if (data != 0 && data->NoPaint == 0 && state > 0) {
                Rect from = Make_Rect(UnionLeft, UnionTop, UnionRight - UnionLeft, UnionBottom - UnionTop);
                Rect to = Make_Rect(UnionLeft + offx, UnionTop + offy, from.Width, from.Height);
                if (data->PaintState == 1) {
                    data->PaintState = 2;
                    if (GetWindowLongA(window, DWL_DLGPROC) != 0 && Open_Transition(window))
                        data->PaintState = 3;
                    Blit_To_Primary(to, from);
                    Child_List children;
                    children.Count = 0;
                    EnumChildWindows(window, Collect_Child, (LPARAM)&children);
                    for (int i = 0; i < children.Count; i++)
                        SendMessageA(children.Windows[i], 0x4AF, 0, 0);
                } else {
                    // A ComboBox's drop-down (0x006F1B30) is not ported.
                    Blit_To_Primary(to, from);
                }
            }
            UnionRight = 0;
            UnionLeft = 0xFFFFFF;
            UnionTop = 0xFFFFFF;
            UnionBottom = 0;
        }
    }

    if (guarded) {
        for (int i = ActiveCount - 1; i >= 0; i--) {
            if (ActiveMessages[i].Message == message && ActiveMessages[i].Window == window) {
                for (int j = i + 1; j < ActiveCount; j++)
                    ActiveMessages[j - 1] = ActiveMessages[j];
                ActiveCount--;
                break;
            }
        }
    }
    if (message == WM_INITDIALOG)
        return 0;
    return result;
}

} // namespace

// --- OwnerDraw ---------------------------------------------------------------

// game.exe 0x00601710 (inferred name Find_Data)
OwnerDrawData *OwnerDraw::Find_Data(HWND window)
{
    ControlRecord *record = Find_Record(window);
    return record != 0 ? &record->Data : 0;
}

// game.exe 0x00735690
BOOL OwnerDraw::GetRectangle(HWND window, RECT *rect)
{
    if (!GetWindowRect(window, rect))
        return FALSE;
    RECT client;
    GetClientRect(MainWindow, &client);
    ClientToScreen(MainWindow, (LPPOINT)&client);
    rect->left -= client.left;
    rect->right -= client.left;
    rect->top -= client.top;
    rect->bottom -= client.top;
    return TRUE;
}

// game.exe 0x005ECF40
BOOL CALLBACK OwnerDraw::SetNeedsControlImage(HWND window, LPARAM value)
{
    OwnerDrawData *data = Find_Data(window);
    if (data == 0)
        data = Create_Data(window);
    data->NoPaint = (int)value;
    return TRUE;
}

// game.exe 0x005ED180: subclass `window` (a dialog or one of its
// controls): the class procedure for its class, Common_Control_Proc as
// its procedure, its data, its template text translated through the
// string table, then 0x497 (set-up done). Partial: RegisterHwnd
// 0x00522B20 (the IME list) is not ported.
BOOL CALLBACK OwnerDraw::RegisterChildControlProc(HWND window, LPARAM param)
{
    char name[128];
    GetClassNameA(window, name, sizeof(name));
    LONG style = GetWindowLongA(window, GWL_STYLE);
    RECT area;
    GetRectangle(window, &area);

    if (!ColorsSet) {
        DisabledTextColor = 0x9F;
        DisabledFrameColor = 0x9F;
        BevelAlpha = 0x7F;
        LightTextColor = 0xEEEEEE;
        CaretColor = 0xFFFFFF;
        SelectColor = 0xFF;
        GreySelectColor = 0x626262;
        FrameColor = 0xFF;
        GreyFrameColor = 0x929292;
        GreyDisabledText = 0x8F8F8F;
        GreyDisabledFrame = 0x646464;
        DisabledAlpha = 0x60;
        TextColor = 0xFFFF;
        Preload_Dialog_Background();
        ColorsSet = true;
    }

    Class_Override const *override = (Class_Override const *)GetWindowLongA(window, GWL_USERDATA);
    if (override != 0 && override->Name != 0)
        strncpy(name, override->Name, sizeof(name) - 1);

    int type = kTypeOther;
    WNDPROC classproc = Class_Proc_For(name, style, &type);
    WNDPROC original = (WNDPROC)GetWindowLongA(window, GWL_WNDPROC);
    if (original != Common_Control_Proc) {
        SetWindowLongA(window, GWL_WNDPROC, (LONG)Common_Control_Proc);
        if (!ClassProcs.Contains(window))
            ClassProcs.Add(window, classproc);
        if (!OriginalProcs.Contains(window))
            OriginalProcs.Add(window, original);
    }

    OwnerDrawData *data = Find_Data(window);
    if (data == 0)
        data = Create_Data(window);
    data->Type = type;
    data->Param = (int)param;
    if (override != 0)
        data->ClassOverride = (char *)override->Style;

    char text[0x800];
    text[0] = 0;
    if (original != Common_Control_Proc)
        CallWindowProcA(original, window, WM_GETTEXT, sizeof(text), (LPARAM)text);
    else
        Call_Original(window, WM_GETTEXT, sizeof(text), (LPARAM)text);
    if (text[0] != 0)
        Set_Text(data, StringTable::LoadString(text, 0, "D:\\Ra2\\ownrdraw.cpp", 0x1A47));
    data->TextIsAnsi = 0;

    SendMessageA(window, 0x497, 0, 0);
    return TRUE;
}

// game.exe 0x00735BA0
void OwnerDraw::ScaleControls(HWND dialog)
{
    EnumChildWindows(dialog, Scale_Control, 1);
    Scale_Control(dialog, 0);
}

// game.exe 0x005FEE70: the dialog's background, drawn once into its own
// surface (+0x10) and copied into the Alternate surface at the dialog's
// rectangle. Partial: the popup background in game (style 2,
// PUDLGBGA/S.SHP) and the plain one (DBAK6440.PCX) are not ported.
void OwnerDraw::Paint(HWND dialog)
{
    OwnerDrawData *data = Find_Data(dialog);
    if (data == 0)
        return;
    RECT client, area;
    GetClientRect(dialog, &client);
    GetRectangle(dialog, &area);
    int width = area.right - area.left;
    int height = area.bottom - area.top;
    if (width <= client.right)
        width = client.right;
    if (height <= client.bottom)
        height = client.bottom;
    if (data->NoPaint != 0)
        return;
    if (data->Background == 0) {
        data->Background = new BSurface(client.right, client.bottom, 2);
        BackgroundCount++;
    }
    Surface *background = data->Background;
    Rect window = Make_Rect(0, 0, client.right, client.bottom);
    if (data->ArtStyle == 1) {
        if (In_Game()) {
            Draw_UI_Frame(background, window, false);  // Phase 5 finishing pass (ui)
        } else if (Shell_Loaded()) {
            Draw_Shell_Frame(background, window, !data->ButtonsShown);
            Draw_Shell_Screen(background, window, data->Convert, data->ScreenSmall, data->ScreenLarge);
            if (data->TopPanelAnim)
                Draw_Shell_Top_Panel(background, window);
            if (data->MapButtonAnim)
                Draw_Shell_Map_Button(background, window);
            if (data->MainScreenAnim)
                Draw_Shell_Main_Screen_Anim(background, window);
        }
    } else if (data->ArtStyle == 2) {
        // The popup over what the Alternate surface shows under it, then
        // PUDLGBGN (in game PUDLGBGA/PUDLGBGS by Scenario+0x2239, not
        // ported) at the dialog's origin.
        Rect whole = Make_Rect(0, 0, width, height);
        background->Copy_From(whole, *AlternateSurface, Make_Rect(area.left, area.top, width, height), false, true);
        SHPStruct *shape = DialogBackgroundN;
        ConvertClass *convert = Dialog_Convert();
#if RA2_YURI
        // gamemd.exe 0x0062225F: out of the game PUDLGBGN with DIALOGN.PAL.
        if (!In_Game())
            convert = Dialog_Convert_Neutral();
#endif
        if (In_Game()) {
            static bool logged = false;
            Log_Once(logged, "unported: in-game popup background PUDLGBGA/PUDLGBGS (0x005FEE70)");
        }
        if (shape != 0) {
            Point2D point;
            point.X = 0;
            point.Y = 0;
            CC_Draw_Shape(background, convert, shape, 0, point, whole, SHAPE_0x400, 0, 0, 0, 1000, 0, 0,
                          0, 0);
        }
    } else {
        static bool logged = false;
        Log_Once(logged, "unported: plain dialog background DBAK6440.PCX (0x005FEE70)");
    }
    AlternateSurface->Copy_From(Make_Rect(area.left, area.top, width, height), *background,
                                Make_Rect(0, 0, width, height), false, true);
}

// game.exe 0x005FE380
void OwnerDraw::DrawItem(DRAWITEMSTRUCT const *item)
{
    if (item->CtlType != ODT_BUTTON)
        return;
    OwnerDrawData *data = Find_Data(item->hwndItem);
    if (data != 0)
        data->ItemState = item->itemState;
    InvalidateRect(item->hwndItem, &item->rcItem, FALSE);
    UpdateWindow(item->hwndItem);
}

// game.exe 0x005FE020
int OwnerDraw::DrawWideText(Surface *surface, wchar_t const *text, RECT const *rect, BitFont *font,
                            unsigned color, int flags, int unused1, int unused2, int maxchars, int fade)
{
    int x = rect->left;
    int width = rect->right - rect->left;
    int y = rect->top;
    int height = rect->bottom - rect->top;
    if (font == 0)
        return 0;
    if ((flags & 4) != 0) {
        int textwidth = 0;
        int textheight = 0;
        font->GetTextDimension(text, &textwidth, &textheight, width);
        y += (height - textheight) / 2;
    }
    font->Set_Clip(true);
    LTRBRect bounds;
    bounds.Left = rect->left;
    bounds.Top = rect->top;
    bounds.Right = rect->right;
    bounds.Bottom = rect->bottom;
    font->Set_Bounds(&bounds);
    font->Set_Color(Pixel_Of(color));
    BitText::Print_In_Rect(font, surface, text, x, y, width, height, flags, maxchars, fade);
    return 0;
}

// game.exe 0x005FE1B0
int OwnerDraw::PrintTextFixedLength(unsigned color, BitFont *font, Rect const &rect, wchar_t const *text,
                                    int length, int halign, int valign, Surface *surface, int fade)
{
    if (!GameInFocus)
        return 0;
    if (surface == 0)
        surface = AlternateSurface;
    unsigned short pixel = Pixel_Of(color);
    if (font == 0)
        font = BitFont::Instance;
    int x = rect.X;
    int y = rect.Y;
    int textwidth = 0;
    int textheight = 0;
    font->GetTextDimension(text, &textwidth, &textheight, rect.Width);
    switch (halign) {
    case 1: x += (rect.Width - textwidth + 1) / 2; break;
    case 2: x -= (textwidth + 1) / 2; break;
    case 3: x += -1 - textwidth; break;
    case 4: x += rect.Width - textwidth - 1; break;
    default: break;
    }
    switch (valign) {
    case 1: y += (rect.Height - textheight + 1) / 2; break;
    case 2: y -= (textheight + 1) / 2; break;
    case 3: y += -1 - textheight; break;
    default: break;
    }
    LTRBRect bounds;
    bounds.Left = rect.X;
    bounds.Top = rect.Y;
    bounds.Right = rect.X + rect.Width;
    bounds.Bottom = rect.Y + rect.Height;
    font->Set_Clip(true);
    font->Set_Bounds(&bounds);
    font->Set_Color(pixel);
    return BitText::Print(font, surface, text, x, y, length, fade) - x;
}

// --- Shared with the control classes (Ownrctrl.cpp) -----------------------

unsigned short OwnerDraw::Pixel_Of(unsigned color)
{
    return ::Pixel_Of(color);
}

LRESULT OwnerDraw::Call_Original(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    return ::Call_Original(window, message, wparam, lparam);
}

WNDPROC OwnerDraw::Original_Proc_Of(HWND window)
{
    return ::Original_Proc_Of(window);
}

OwnerDrawData *OwnerDraw::Create_Data(HWND window)
{
    return ::Create_Data(window);
}

void OwnerDraw::Remove_Data(HWND window)
{
    OwnerDrawData *data = Find_Data(window);
    if (data != 0 && data->Background != 0) {
        delete data->Background;
        data->Background = 0;
    }
    Remove_Record(window);
}

void OwnerDraw::Hold_Input(HWND window, bool hold)
{
    for (int i = 0; i < CaptureCount; i++) {
        if (CaptureStack[i] == window) {
            for (int j = i + 1; j < CaptureCount; j++)
                CaptureStack[j - 1] = CaptureStack[j];
            CaptureCount--;
            break;
        }
    }
    if (hold && CaptureCount < kCaptureMax) {
        CaptureStack[CaptureCount++] = window;
        SetWindowPos(window, NULL, 0, 0, 0, 0, SWP_NOSIZE | SWP_NOMOVE);
    }
}

namespace {

// `rect` clipped to the surface; false when nothing is left.
bool Clip_To(Surface const *surface, Rect const &rect, Rect &clipped)
{
    int left = rect.X < 0 ? 0 : rect.X;
    int top = rect.Y < 0 ? 0 : rect.Y;
    int right = rect.X + rect.Width;
    int bottom = rect.Y + rect.Height;
    if (right > surface->Get_Width())
        right = surface->Get_Width();
    if (bottom > surface->Get_Height())
        bottom = surface->Get_Height();
    if (right <= left || bottom <= top)
        return false;
    clipped = Make_Rect(left, top, right - left, bottom - top);
    return true;
}

// The channel masks of the 16-bit pixel format.
unsigned Channel_Mask(int right, int left)
{
    return (0xFFu >> right) << left;
}

} // namespace

// game.exe 0x005FEB60
void OwnerDraw::Shade_Rect(Rect const &rect, Surface *surface, unsigned pixel, int alpha)
{
    Rect area;
    if (surface == 0 || !Clip_To(surface, rect, area))
        return;
    unsigned char *bits = (unsigned char *)surface->Lock(0, 0);
    if (bits == 0) {
        surface->Unlock();
        return;
    }
    unsigned const masks[3] = {Channel_Mask(DSurface_RedRight, DSurface_RedLeft),
                               Channel_Mask(DSurface_GreenRight, DSurface_GreenLeft),
                               Channel_Mask(DSurface_BlueRight, DSurface_BlueLeft)};
    unsigned keep = 255 - (unsigned)alpha;
    int pitch = surface->Get_Pitch();
    for (int y = 0; y < area.Height; y++) {
        unsigned short *row = (unsigned short *)(bits + (area.Y + y) * pitch) + area.X;
        for (int x = 0; x < area.Width; x++) {
            unsigned p = row[x];
            unsigned out = 0;
            for (int c = 0; c < 3; c++)
                out |= ((((p & masks[c]) * keep) + ((pixel & masks[c]) * (unsigned)alpha)) >> 8) & masks[c];
            row[x] = (unsigned short)out;
        }
    }
    surface->Unlock();
}

#if RA2_YURI
// gamemd.exe 0x006208F0, Yuri's Revenge's Draw_Frame: a frame two pixels
// thick is a bevel instead of FrameColor (the outer ring light at the top
// and left, dark at the bottom and right, the inner ring the other way
// round, the two odd corners of each ring in the mean colour); the
// controls ask for it (kControlFrame).
static void Draw_Bevel_Frame(Surface *surface, Rect const &rect)
{
    unsigned const colors[2] = {OwnerDraw::BevelLightColor, OwnerDraw::BevelDarkColor};
    unsigned mid = (((OwnerDraw::BevelDarkColor & 0xFF00) + (OwnerDraw::BevelLightColor & 0xFF00)) / 2 & 0xFF00)
                   + (((OwnerDraw::BevelDarkColor & 0xFF0000) + (OwnerDraw::BevelLightColor & 0xFF0000)) / 2 & 0xFF0000)
                   + ((OwnerDraw::BevelDarkColor & 0xFF) + (OwnerDraw::BevelLightColor & 0xFF)) / 2;
    unsigned midpixel = Pixel_Of(mid);
    int left = rect.X - 2;
    int top = rect.Y - 2;
    int right = rect.X + rect.Width + 1;
    int bottom = rect.Y + rect.Height + 1;
    for (int i = 0; i < 2; i++, left++, top++, right--, bottom--) {
        unsigned a = Pixel_Of(colors[i]);
        unsigned b = Pixel_Of(colors[1 - i]);
        Rect line;
        if (Clip_To(surface, Make_Rect(left, top, right - left, 1), line))
            surface->Fill_Rect(line, a);
        if (Clip_To(surface, Make_Rect(left, top + 1, 1, bottom - top), line))
            surface->Fill_Rect(line, a);
        if (Clip_To(surface, Make_Rect(left, bottom, right - left + 1, 1), line))
            surface->Fill_Rect(line, b);
        if (Clip_To(surface, Make_Rect(right, top, 1, bottom - top), line))
            surface->Fill_Rect(line, b);
        if (Clip_To(surface, Make_Rect(right, top, 1, 1), line))
            surface->Fill_Rect(line, midpixel);
        if (Clip_To(surface, Make_Rect(left, bottom, 1, 1), line))
            surface->Fill_Rect(line, midpixel);
    }
}
#endif

// game.exe 0x005FDB20
void OwnerDraw::Draw_Frame(Surface *surface, Rect const &rect, int thickness, int pixel)
{
    if (surface == 0)
        return;
#if RA2_YURI
    if (thickness == 2) {
        Draw_Bevel_Frame(surface, rect);
        return;
    }
#endif
    unsigned color = pixel == -1 ? Pixel_Of(FrameColor) : (unsigned)pixel;
    int left = rect.X - thickness;
    int top = rect.Y - thickness;
    int right = rect.X + rect.Width + thickness - 1;
    int bottom = rect.Y + rect.Height + thickness - 1;
    for (int i = 0; i < thickness; i++, left++, top++, right--, bottom--) {
        Rect line;
        if (Clip_To(surface, Make_Rect(left, top, right - left + 1, 1), line))
            surface->Fill_Rect(line, color);
        if (Clip_To(surface, Make_Rect(left, bottom, right - left + 1, 1), line))
            surface->Fill_Rect(line, color);
        if (Clip_To(surface, Make_Rect(left, top, 1, bottom - top + 1), line))
            surface->Fill_Rect(line, color);
        if (Clip_To(surface, Make_Rect(right, top, 1, bottom - top + 1), line))
            surface->Fill_Rect(line, color);
    }
}

// game.exe 0x005FE490
void OwnerDraw::CopyDimmedBackground(Rect const &rect, HWND window, int alpha)
{
    OwnerDrawData *data = Find_Data(window);
    if (data == 0 || AlternateSurface == 0)
        return;
    RECT area;
    GetRectangle(window, &area);
    if (data->Background == 0) {
        RECT client;
        GetClientRect(window, &client);
        int width = client.right + 1;
        int height = client.bottom + 1;
        data->Background = new BSurface(width, height, 2);
        BackgroundCount++;
        HWND parent = GetParent(window);
        OwnerDrawData *parentdata = parent != NULL ? Find_Data(parent) : 0;
        if (parentdata != 0 && parentdata->Background != 0) {
            RECT parentarea;
            GetRectangle(parent, &parentarea);
            data->Background->Copy_From(Make_Rect(0, 0, width, height), *parentdata->Background,
                                        Make_Rect(area.left - parentarea.left, area.top - parentarea.top, width,
                                                  height),
                                        false, true);
        } else {
            data->Background->Copy_From(Make_Rect(0, 0, width, height), *PrimarySurface,
                                        Make_Rect(area.left, area.top, width, height), false, true);
        }
        if (alpha != 0)
            Shade_Rect(Make_Rect(0, 0, width, height), data->Background, 0, alpha);
    }
    AlternateSurface->Copy_From(rect, *data->Background,
                                Make_Rect(rect.X - area.left, rect.Y - area.top, rect.Width, rect.Height), false,
                                true);
}

// game.exe 0x005FD960
void OwnerDraw::Draw_Arrow(Surface *surface, Rect const &rect, bool up, bool pressed, bool grey)
{
    char name[32];
    sprintf(name, up ? "guparrow%c.pcx" : "gdnarrow%c.pcx", pressed ? 'p' : 'r');
    BSurface *art = PCX::Instance.GetSurface(grey ? name : name + 1);
    if (art == 0 || surface == 0)
        return;
    surface->Copy_From(Make_Rect(rect.X, rect.Y, art->Get_Width(), art->Get_Height()), *art,
                       Make_Rect(0, 0, art->Get_Width(), art->Get_Height()), false, true);
}

// game.exe 0x005FD810. The lines are blended through 0x005FD290
// (inferred name Draw_Blended_Line), here a one-pixel Shade_Rect.
void OwnerDraw::Draw_Bevel(Surface *surface, Rect const &rect, bool raised, int thickness, int left, int top,
                           int bottom, int right)
{
    unsigned light = raised ? 0xFFFF : 0;
    unsigned dark = raised ? 0 : 0xFFFF;
    for (int i = 0; i < thickness; i++) {
        int x0 = rect.X + i;
        int y0 = rect.Y + i;
        int x1 = rect.X + rect.Width - 1 - i;
        int y1 = rect.Y + rect.Height - 1 - i;
        if (x1 < x0 || y1 < y0)
            break;
        Shade_Rect(Make_Rect(x0, y0, x1 - x0 + 1, 1), surface, light, top);
        Shade_Rect(Make_Rect(x1, y0 + 1, 1, y1 - y0), surface, dark, right);
        Shade_Rect(Make_Rect(x0, y0 + 1, 1, y1 - y0), surface, light, left);
        Shade_Rect(Make_Rect(x0 + 1, y1, x1 - x0 - 1, 1), surface, dark, bottom);
    }
}

// --- UI ----------------------------------------------------------------------

// game.exe 0x004954E0 (YRpp UI::GetResource): a resource of the exe.
static void *Get_Resource(int id, LPCSTR type)
{
    HRSRC resource = FindResourceA((HMODULE)ProgramInstance, MAKEINTRESOURCEA(id), type);
    if (resource == NULL)
        return 0;
    HGLOBAL handle = LoadResource((HMODULE)ProgramInstance, resource);
    return handle != NULL ? LockResource(handle) : 0;
}

// The parameter BeginDialog passes with WM_INITDIALOG (6 bytes in the exe:
// the template id and the caller's value).
struct Dialog_Init
{
    unsigned short ID;
    LPARAM Param;
};

// game.exe 0x005FF610: the template from the exe's resources, a modeless
// dialog of the main window, pushed on the dialog stack and the modeless list.
HWND UI::BeginDialog(int id, DLGPROC proc, LPARAM param)
{
    void *dialogtemplate = Get_Resource(id, RT_DIALOG);
    if (DialogCount >= kDialogMax)
        return NULL;
    DialogStack[DialogCount].Window = NULL;
    DialogStack[DialogCount].ID = 0;
    DialogCount++;
    Dialog_Init init;
    init.ID = (unsigned short)id;
    init.Param = param;
    HWND dialog = CreateDialogIndirectParamA(ProgramInstance, dialogtemplate, MainWindow, proc, (LPARAM)&init);
    if (dialog == NULL) {
        DialogCount--;
        return NULL;
    }
    DialogStack[DialogCount - 1].Window = dialog;
    DialogStack[DialogCount - 1].ID = id;
    Add_Modeless_Dialog(dialog);
    return dialog;
}

// game.exe 0x005FF6E0
void UI::EndDialog(HWND dialog)
{
    WWKeyboard->Clear();
    Close_Transition(dialog);
    DestroyWindow(dialog);
    for (int i = 0; i < DialogCount; i++) {
        if (DialogStack[i].Window == dialog) {
            for (int j = i + 1; j < DialogCount; j++)
                DialogStack[j - 1] = DialogStack[j];
            DialogCount--;
            break;
        }
    }
    if (DialogCount > 0) {
        SetForegroundWindow(DialogStack[DialogCount - 1].Window);
        SetFocus(DialogStack[DialogCount - 1].Window);
    } else {
        SetForegroundWindow(MainWindow);
        SetFocus(MainWindow);
    }
}

// game.exe 0x005FF7C0
void UI::FocusOnWindow(HWND window)
{
    ShowWindow(window, SW_SHOWNORMAL);
    SetForegroundWindow(window);
    WWKeyboard->Clear();
}

// game.exe 0x00737060
void UI::CenterWindow(HWND window)
{
    HWND parent = (HWND)GetWindowLongA(window, GWL_HWNDPARENT);
    if (parent != NULL)
        Center_Window_In(window, parent);
}

// game.exe 0x00737080: centre `window` in `parent` (in the screen for the
// main window), not above or left of its origin.
void Center_Window_In(HWND window, HWND parent)
{
    RECT inner, outer;
    GetClientRect(window, &inner);
    GetClientRect(parent, &outer);
    int width = outer.right;
    int height = outer.bottom;
    if (parent == MainWindow) {
        width = ScreenRect.Width;
        height = ScreenRect.Height;
    }
    int x = ((width - inner.right) + 1) / 2;
    int y = ((height - inner.bottom) + 1) / 2;
    if (x < 0)
        x = 0;
    if (y < 0)
        y = 0;
    SetWindowPos(window, NULL, x, y, -1, -1, SWP_NOSIZE | SWP_NOZORDER);
}

// game.exe 0x005FFB00. Partial: the set-up of dialogs without an id
// (lParam 0, PrepareDialogChildControls 0x005ECC90).
LRESULT UI::StandardWndProc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    switch (message) {
    case WM_NCHITTEST: {
        // The tool tip of the control under the pointer (none over the
        // dialog itself) into the status line.
        HWND status = GetDlgItem(window, 0x695);
        if (status == NULL)
            return 0;
        int x = (short)LOWORD(lparam);
        int y = (short)HIWORD(lparam);
        RECT rect;
        GetWindowRect(window, &rect);
        POINT point;
        point.x = x - rect.left;
        point.y = y - rect.top;
        wchar_t text[kToolTipLength];
        text[0] = 0;
        HWND child = ChildWindowFromPointEx(window, point, CWP_SKIPINVISIBLE);
        if (child != NULL) {
            LRESULT value = SendMessageA(child, 0x4E8, 0, MAKELPARAM(x, y));
            Tool_Tip_Text(window, child, value, text);
        }
        SendMessageA(status, 0x4B2, 0, (LPARAM)text);
        return 0;
    }
    case WM_DESTROY:
        Remove_Modeless_Dialog(window);
        OpenDialogs--;
        SetFocus(MainWindow);
        return 0;
    case WM_PAINT: {
        OwnerDrawData *data = OwnerDraw::Find_Data(window);
        if (data == 0)
            return 0;
        if (data->PaintSuppressed) {
            ValidateRect(window, NULL);
            return 1;
        }
        OwnerDraw::Paint(window);
        // The exe inlines 0x005E5F20 here.
        Run_Close_Transition(window);
        ValidateRect(window, NULL);
        return 0;
    }
    case WM_ERASEBKGND:
        return 1;
    case WM_DRAWITEM:
        OwnerDraw::DrawItem((DRAWITEMSTRUCT const *)lparam);
        return 1;
    case 0x497:
        SendMessageA(window, 0x4A9, (WPARAM)window, 1);
        return 0;
    case 0x4EC:
        EnumChildWindows(window, SendTransitionCompleteToCustomTextChildProc, 0);
        return 0;
    case WM_INITDIALOG:
        break;
    default:
        if (message >= WM_CTLCOLORMSGBOX && message <= WM_CTLCOLORSTATIC)
            return (LRESULT)GetStockObject(NULL_BRUSH);
        return 0;
    }

    // WM_INITDIALOG
    OpenDialogs++;
    if (lparam == 0) {
        RA2Log("unported: dialog set-up without an id (PrepareDialogChildControls 0x005ECC90)");
        return 0;
    }
    UI::RegisterWindow(window, ((Dialog_Init const *)lparam)->ID);
    SetFocus(window);
    return 0;
}

// game.exe 0x005FF7E0 (__fastcall window, id): the set-up of a dialog's
// controls, what StandardWndProc's WM_INITDIALOG does inline; the map
// choice (dialog 0x6B, netshare.cpp) calls it after creating its dialog
// without StandardWndProc.
void UI::RegisterWindow(HWND window, int id)
{
    RegisterComboDropAndNewEditClasses();
    InitDialog = window;
    EnumChildWindows(window, OwnerDraw::SetNeedsControlImage, 1);
    OwnerDraw::SetNeedsControlImage(window, 1);
    EnumChildWindows(window, ReplaceEditWithListboxProc, 1);
    EnumChildWindows(window, OwnerDraw::RegisterChildControlProc, 0);
    OwnerDraw::RegisterChildControlProc(window, 0);
    EnumChildWindows(window, OwnerDraw::SetNeedsControlImage, 0);
    OwnerDraw::SetNeedsControlImage(window, 0);
    OwnerDraw::ScaleControls(window);
    SetDialogID(window, id);
    if (!In_Game())
        Set_Dialog_Art(window);
    Update_Dialog_Flags(window);
    EnumChildWindows(window, Set_Child_Margin, 0);
    if (TrySetDialogLayoutBand1(window)) {
        static int const design[2] = {kDesignWidth, kDesignHeight};
        UpdateControlPosition(window, design);
    } else {
        TrySetDialogLayoutBand2(window);
    }
    EnumChildWindows(window, Set_Button_Art, 0);
    EnumChildWindows(window, Set_Static_Effect, 0);
    UI::CenterWindow(window);
}

bool OwnerDraw::Close_Transition(HWND dialog)
{
    return ::Close_Transition(dialog);
}

void OwnerDraw::Run_Close_Transition(HWND dialog)
{
    ::Run_Close_Transition(dialog);
}

// game.exe 0x005FF380
void OwnerDraw::Free_Background(HWND window)
{
    OwnerDrawData *data = Find_Data(window);
    if (data != 0 && data->Background != 0) {
        delete data->Background;
        data->Background = 0;
        BackgroundCount--;
    }
}

// game.exe 0x005E8710
void OwnerDraw::Transition_Complete(HWND dialog)
{
    EnumChildWindows(dialog, SendTransitionCompleteToCustomTextChildProc, 0);
}

// game.exe 0x005EAB60 (inferred name Run_Shell_Menu, __fastcall id,
// procedure; stack tv): a shell submenu: dialog `id` with its result
// (DWL_USER, 0 while open), shown, the TV started when `tv`, the messages
// pumped until the procedure sets a result; returns it. Partial: the
// keyboard queue is not cleared, the in-game branch (0x0053F460, Game::MainLoop 0x0053FBD0) are not ported.
// Port only: 7 (quit) when the main window is gone or the autotest ends.
int UI::Run_Shell_Menu(int id, DLGPROC proc, bool tv)
{
    static int results[8];
    static int depth = 0;
    if (depth >= 8)
        return 0;
    int &result = results[depth];
    HWND dialog = BeginDialog(id, proc, 0);
    result = 0;
    if (dialog == NULL)
        return 0;
    depth++;
    SetWindowLongA(dialog, DWL_USER, (LONG)&result);
    ShowWindow(dialog, SW_SHOWNORMAL);
    SetForegroundWindow(dialog);
    if (tv)
        Start_Menu_TV(dialog);
    while (result == 0) {
        Process_Windows_Messages();
        Call_Back();
        if (MainWindow == NULL || RA2AutotestShouldQuit())
            result = 7;
        Sleep(1);
    }
    if (MainWindow != NULL)
        EndDialog(dialog);
    depth--;
    return result;
}

// game.exe 0x006000D0. Partial: the in-game main loop is not ported;
// Game::CallBack is the port's partial one (Conquer.cpp).
int UI::Updated(void)
{
    Process_Windows_Messages();
    Call_Back();
    return 0;
}
