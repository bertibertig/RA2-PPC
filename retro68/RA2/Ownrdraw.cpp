// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// The owner-drawn front-end dialogs of game.exe 1.006 (ownrdraw.cpp; see
// Ownrdraw.h). Phase 3 m3.1 step B: what the main menu (dialog 0xE2)
// needs to appear as on Windows. The dialog-id tables are complete where
// the exe's function is small; the long per-control tables of the other
// dialogs (0x005E6860, 0x005E0760, 0x005E6450) hold the main menu's
// entries only and say so. Unported here: the opening/closing transitions
// (DrawCampaignMenuTransition 0x005E5150), the sounds, the tool tips, the
// IME, the PCX button art (style 0), the in-game art (style 2), images
// (effect 2), and the classes other than buttons, statics and the dialog.

#include "Ownrdraw.h"

#include <string.h>

#include "Bitfont.h"
#include "Convert.h"
#include "Dsurface.h"
#include "Externs.h"
#include "Movie.h"
#include "Shape.h"
#include "Shell.h"
#include "Stringtable.h"
#include "Surface.h"
#include "ra2_platform.h"

namespace {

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

// Default colours, R | G << 8 | B << 16 (set by RegisterChildControlProc;
// the others it sets are not used by the reconstructed code yet:
// 0x00A737E0, 0x00A73928, 0x00A733D0, 0x00A737E8, 0x00A76150, 0x00A7338C,
// 0x00A7613C, 0x00A763B0, 0x00A76158, 0x00A76154, 0x00A763B8, 0x00A76140,
// 0x00A763D4).
unsigned TextColor = 0;          // 0x00A733E4 (0xFFFF: yellow)
unsigned DisabledTextColor = 0;  // 0x00A737EC (0x9F)
bool ColorsSet = false;

HWND InitDialog = NULL;          // 0x00A763CC the dialog being set up
int OpenDialogs = 0;             // 0x00A40D34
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

// game.exe 0x00672F10 (inferred): whether a game is running (Session data
// 0x00A3D290). Always false in the front end the port has.
bool In_Game(void)
{
    return false;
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

// game.exe 0x005E6860 (inferred name Is_Column_Control): whether `control`
// sits in the shell's right-hand column (title, warning box and the
// column buttons). Partial: the main menu's entries only.
bool Is_Column_Control(HWND dialog, HWND control)
{
    static bool logged = false;
    int id = Dialog_ID_Of(dialog);
    int ctrl = GetDlgCtrlID(control);
    if (id == 0xE2) {
        return ctrl == 0x694 || ctrl == 0x71C || ctrl == 0x686 || ctrl == 0x578 || ctrl == 0x55C
               || ctrl == 0x683 || ctrl == 0x684;
    }
    Log_Once(logged, "unported: column controls of dialogs other than 0xE2 (0x005E6860)");
    return false;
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
// SDWRNANM.SHP for the warning box 0x71C of the shell dialogs. Partial:
// the shapes of dialogs 0x94 and 0x103/0xBC7 are not loaded yet.
SHPStruct *Static_Animation_Shape(HWND dialog, HWND control, bool *allocated)
{
    *allocated = false;
    if (Is_Warning_Box_Dialog(Dialog_ID_Of(dialog)) && GetDlgCtrlID(control) == 0x71C)
        return (SHPStruct *)Load_Whole_File_Ex("SDWRNANM.SHP", allocated);
    return 0;
}

// game.exe 0x005E6450 (inferred name): the fixed rectangles of some
// controls of dialogs 0x94, 0xC2 and 0xC9. Not ported (none in 0xE2).
bool Custom_Control_Rect(HWND dialog, HWND control, RECT *rect)
{
    int id = Dialog_ID_Of(dialog);
    if (id == 0x94 || id == 0xC2 || id == 0xC9) {
        static bool logged = false;
        Log_Once(logged, "unported: fixed control rectangles (0x005E6450)");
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

// --- Transitions (unported) ----------------------------------------------

// game.exe 0x005E61B0 (inferred name Open_Transition): on a shell
// dialog's first paint the column buttons slide open
// (DrawCampaignMenuTransition 0x005E5150, direction 1), which ends by
// sending 0x4EC (start the typed texts). Unported: the port only sends
// 0x4EC and reports no transition, so the first paint is copied at once.
bool Open_Transition(HWND dialog)
{
    OwnerDrawData *data = OwnerDraw::Find_Data(dialog);
    if (In_Game() || data == 0 || !data->TransitionEnabled || data->ArtStyle != 1 || !IsWindowVisible(dialog))
        return false;
    RA2Log("unported: opening transition of dialog 0x%X (0x005E61B0/0x005E5150)", data->DialogID);
    SendMessageA(dialog, 0x4EC, 0, 0);
    return false;
}

// game.exe 0x005E5FC0 (inferred name Close_Transition): sets the close
// transition pending and pumps messages until it ran (at most 5 s).
// Unported (logged).
void Close_Transition(HWND dialog)
{
    OwnerDrawData *data = OwnerDraw::Find_Data(dialog);
    if (data != 0 && data->TransitionEnabled && data->ArtStyle == 1)
        RA2Log("unported: closing transition of dialog 0x%X (0x005E5FC0)", data->DialogID);
}

// game.exe 0x005E86D0 (OwnerDraw::SendTransitionCompleteToCustomTextChildProc)
BOOL CALLBACK SendTransitionCompleteToCustomTextChildProc(HWND window, LPARAM param)
{
    if (Is_Typed_Text(GetParent(window), window))
        SendMessageA(window, 0x4EE, 0, 0);
    return TRUE;
}

// --- Set-up of a dialog's controls (UI::StandardWndProc, WM_INITDIALOG) --

// game.exe 0x005EAC30 (UI::RegisterComboDropAndNewEditClasses): the
// window classes "ComboDrop" and "NewEdit". Minimal: no template of the
// main menu uses them; the port registers nothing (logged once).
void RegisterComboDropAndNewEditClasses(void)
{
    static bool logged = false;
    Log_Once(logged, "unported: ComboDrop/NewEdit classes (0x005EAC30)");
}

// game.exe 0x005ECB00 (OwnerDraw::ReplaceEditWithListboxProc): edits of
// some dialogs get a list box's procedure. Minimal: no edits in the main
// menu; nothing is replaced.
BOOL CALLBACK ReplaceEditWithListboxProc(HWND window, LPARAM param)
{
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
// shapes of a shell dialog. Partial: the other screens (dialogs 0x94,
// 0x103/0xBC7, 0x108, 0xBC6) are not loaded yet; they get the default.
void Set_Dialog_Art(HWND dialog)
{
    OwnerDrawData *data = OwnerDraw::Find_Data(dialog);
    if (data == 0)
        return;
    int id = data->DialogID;
    if (id == 0x94 || id == 0x103 || id == 0xBC7 || id == 0x108 || id == 0xBC6) {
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
// Partial: the second value it sets on some popups (+0xB0 = 2 of the
// dialog for listed popup ids, by control class) is not ported.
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

// game.exe 0x005E8BA0 (inferred name): move a control to its fixed
// rectangle. Not reached (0x005E6450 is not ported).
void Move_To_Custom_Rect(HWND window, RECT const &rect)
{
    MoveWindow(window, rect.left, rect.top, rect.right - rect.left, rect.bottom - rect.top, FALSE);
}

// game.exe 0x005E8C50 (inferred name Place_Column_Button): a column button
// into the button slot nearest to its template position, at the frame's
// right edge, as large as SDBTNANM.SHP. Partial: the in-game layout.
void Place_Column_Button(HWND window, int design_height)
{
    RECT parent, self;
    GetWindowRect(GetParent(window), &parent);
    GetWindowRect(window, &self);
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
// button into the last button slot above the column's bottom. Partial:
// the in-game layout.
void Place_Bottom_Button(HWND window)
{
    RECT parent;
    GetWindowRect(GetParent(window), &parent);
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
    MoveWindow(window, ((parent.right - margin) - width - offx) - parent.left, SideBottomRect->Y - height,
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
// corrections after the layout. Partial: the main menu's (the title
// 0x694 7 pixels lower, one higher); the corrections of dialogs 0x102,
// 0xBB, 0x103, 0xBC7 and of the popups are not ported.
void Adjust_Control(HWND window)
{
    static int const lowered[] = {0x10C, 0x94, 0xA3, 0x73, 0xD8, 0xBBB, 0xF5, 0x105, 0xE2, 0xD5,
                                  0x2B5, 0xB7, 0x2B4, 0xBC7, 0x101, 0x129, 0xBC6, 0xD7, 0x108};
    RECT parent, self;
    GetWindowRect(GetParent(window), &parent);
    GetWindowRect(window, &self);
    int x = self.left - parent.left;
    int y = self.top - parent.top;
    int width = self.right - self.left;
    int height = self.bottom - self.top;
    int id = Dialog_ID_Of(GetParent(window));
    int ctrl = GetDlgCtrlID(window);
    if (ctrl == 0x694 && IN_LIST(id, lowered)) {
        MoveWindow(window, x, y + 7, width, height + 1, FALSE);
        return;
    }
    if (id == 0x102 || id == 0xBB || id == 0xBC || id == 0xBD || id == 0x103 || id == 0xBC7 || ctrl == 0x694) {
        static bool logged = false;
        Log_Once(logged, "unported: control corrections of other dialogs (0x005E9410)");
    }
}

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
    } else {
        RECT outer, self;
        GetWindowRect(parent, &outer);
        GetWindowRect(window, &self);
        MoveWindow(window, ((ScreenRect.Width - design[0]) / 2 - outer.left) + self.left,
                   ((ScreenRect.Height - design[1]) / 2 - outer.top) + self.top, self.right - self.left,
                   self.bottom - self.top, FALSE);
    }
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

// game.exe 0x005E7EB0 (inferred name Set_Button_Art, an EnumChildWindows
// callback): owner-drawn buttons in the shell column use SDBTNANM.SHP.
// Partial: the in-game art (2) and MNBTTN (3, 0x005E79A0) are not
// selected yet.
BOOL CALLBACK Set_Button_Art(HWND window, LPARAM param)
{
    OwnerDrawData *data = OwnerDraw::Find_Data(window);
    if (data == 0 || data->Type != kTypeButton || (GetWindowLongA(window, GWL_STYLE) & 0xB) != 0xB)
        return TRUE;
    HWND parent = GetParent(window);
    if (!In_Game() && (Is_Column_Control(parent, window) || Is_Bottom_Button(parent, window)))
        data->ArtStyle = 1;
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

// game.exe 0x005FC8A0 (inferred): on the first registration the exe
// loads DBAK6440.PCX (the plain dialog background). Unported (PCX).
void Preload_Dialog_Background(void)
{
    static bool logged = false;
    Log_Once(logged, "unported: DBAK6440.PCX preload (0x005FC8A0)");
}

// --- Painting ------------------------------------------------------------

// game.exe 0x005FEB60 (inferred name Shade_Rect, __fastcall rect,
// surface; stack colour, alpha): blends a colour over the rectangle with
// the half/quarter masks 0x00A763DC/0x00A763E0. Unported: only the PCX
// buttons (style 0) use it.
void Shade_Rect(RECT const *rect, Surface *surface, unsigned color, int alpha)
{
    static bool logged = false;
    Log_Once(logged, "unported: disabled-control shading (0x005FEB60)");
}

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
// procedure of owner-drawn buttons. Partial: the press sound, the PCX art
// (style 0), the in-game art (style 2) and the colour of disabled text
// (0x00AC109C, from the colour scheme) are not ported.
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
        {
            static bool logged = false;
            Log_Once(logged, "unported: button press sound (0x005F0320)");
        }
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
        } else {
            static bool logged = false;
            Log_Once(logged, "unported: in-game button art (0x005F0320 style 2)");
        }
        if ((style & WS_DISABLED) != 0) {
            static bool logged = false;
            Log_Once(logged, "unported: disabled button text colour (0x00AC109C)");
            color = DisabledTextColor;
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
        Shade_Rect(&area, AlternateSurface, 0, 0x80);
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
        SetTimer(window, 0, Is_Warning_Box_Dialog(Dialog_ID_Of(GetParent(window))) && GetDlgCtrlID(window) == 0x71C
                                ? 100 : 0, 0);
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
        // 0x4DF selects the movie by its index (the table 0x00A71060
        // holds the names; not ported), 0x4E4 by name (lparam).
        if (message == 0x4DF) {
            static bool logged = false;
            Log_Once(logged, "unported: static movie by index (0x4DF)");
            return 0;
        }
        delete data->Movie;
        data->Movie = 0;
        KillTimer(window, 0x65);
        delete data->Movie2;
        data->Movie2 = 0;
        RECT area;
        OwnerDraw::GetRectangle(window, &area);
        data->Movie = Create_Movie_Handle((char const *)lparam, AlternateSurface, 0);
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
            if (data->Sound != -1) {
                static bool logged = false;
                Log_Once(logged, "unported: typewriter sound (0x005F2B50)");
            }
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
            static bool logged = false;
            Log_Once(logged, "unported: static images (0x005F2B50 effect 2)");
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
        if ((style & 0xB) == 0xB)
            return Owner_Draw_Button_Proc;
        // 0x005FC020 group box, 0x005F3CF0 check box, 0x005F42D0 radio
        // button: not ported.
        if ((style & 7) == 7 || (style & 3) == 3 || (style & 9) == 9)
            Log_Once(logged, "unported: owner-draw procedures of other classes (0x005ED180)");
        return 0;
    }
    static char const *const others[] = {"ScrollBar", "ListBox", "ComboBox", "msctls_trackbar32",
                                         "msctls_progress32", "NewEdit", "Edit", "SysTabControl32",
                                         "msctls_hotkey32"};
    static int const other_types[] = {8, 4, 3, 7, 6, 1, 1, 10, 9};
    for (int i = 0; i < (int)(sizeof(others) / sizeof(others[0])); i++) {
        if (strcmp(name, others[i]) == 0) {
            *type = other_types[i];
            Log_Once(logged, "unported: owner-draw procedures of other classes (0x005ED180)");
            return 0;
        }
    }
    *type = kTypeOther;
    return Dialog_Control_Proc;
}

// game.exe 0x005EE460 (inferred name Common_Control_Proc): the procedure
// every registered window gets. Private messages and WM_PAINT here, the
// rest through the class procedure. On the outermost WM_PAINT the painted
// area (the union of the painted windows) is copied from the Alternate to
// the Primary surface. Partial: the IME, the tool tips (WM_MOUSEMOVE), the
// cursor overlay and the queue of paints while out of focus (0x00602040).
LRESULT CALLBACK Common_Control_Proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    if (message == WM_SETCURSOR)
        return 1;
    WNDPROC classproc = Class_Proc_Of(window);

    // Input is held to the top captured window and its descendants.
    if (CaptureCount > 0 && ((message >= WM_MOUSEFIRST && message <= WM_MOUSELAST) || (message >= WM_KEYFIRST && message <= WM_KEYLAST))) {
        HWND top = CaptureStack[CaptureCount - 1];
        if (window != top && !IsChild(top, window))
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
        for (int i = 0; i < CaptureCount; i++) {
            if (CaptureStack[i] == target) {
                for (int j = i + 1; j < CaptureCount; j++)
                    CaptureStack[j - 1] = CaptureStack[j];
                CaptureCount--;
                break;
            }
        }
        if (lparam != 0 && CaptureCount < kCaptureMax) {
            CaptureStack[CaptureCount++] = target;
            SetWindowPos(target, NULL, 0, 0, 0, 0, SWP_NOSIZE | SWP_NOMOVE);
        }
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
            for (int i = 0; i < children.Count; i++) {
                InvalidateRect(children.Windows[i], NULL, FALSE);
                UpdateWindow(children.Windows[i]);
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
        TextColor = 0xFFFF;
        Preload_Dialog_Background();
        ColorsSet = true;
    }

    char **override = (char **)GetWindowLongA(window, GWL_USERDATA);
    if (override != 0 && override[0] != 0)
        strncpy(name, override[0], sizeof(name) - 1);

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
        data->ClassOverride = override[1];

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
// rectangle. Partial: the in-game frame (0x006F4620), the popup
// background (style 2, PUDLGBGN/A/S.SHP) and the plain one
// (DBAK6440.PCX) are not ported.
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
            RA2Log("unported: in-game dialog frame (0x006F4620)");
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
        static bool logged = false;
        Log_Once(logged, "unported: popup dialog background PUDLGBG?.SHP (0x005FEE70)");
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

// game.exe 0x005FF6E0. Partial: the keyboard queue is not cleared (no
// WWKeyboardClass yet).
void UI::EndDialog(HWND dialog)
{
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

// game.exe 0x005FF7C0. Partial: the keyboard queue is not cleared.
void UI::FocusOnWindow(HWND window)
{
    ShowWindow(window, SW_SHOWNORMAL);
    SetForegroundWindow(window);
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

// game.exe 0x005FFB00. Partial: the status-line tool tip on WM_NCHITTEST
// and the set-up of dialogs without an id (lParam 0,
// PrepareDialogChildControls 0x005ECC90).
LRESULT UI::StandardWndProc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    switch (message) {
    case WM_NCHITTEST:
        if (GetDlgItem(window, 0x695) != NULL) {
            static bool logged = false;
            Log_Once(logged, "unported: status-line tool tips (0x005FFB00 WM_NCHITTEST)");
        }
        return 0;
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
        if (data->ClosePending) {
            HWND tv = GetDlgItem(window, 0x71A);
            if (tv != NULL)
                SendMessageA(tv, 0x4E2, 0, 0);
            RA2Log("unported: closing transition (DrawCampaignMenuTransition 0x005E5150)");
            data->ClosePending = false;
        }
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
    SetDialogID(window, ((Dialog_Init const *)lparam)->ID);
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
    SetFocus(window);
    return 0;
}

// game.exe 0x006000D0. Partial: Game::CallBack (0x00481FB0: sound,
// network) and the in-game main loop are not ported.
int UI::Updated(void)
{
    Process_Windows_Messages();
    static bool logged = false;
    Log_Once(logged, "unported: Game::CallBack in UI::Updated (0x006000D0)");
    return 0;
}
