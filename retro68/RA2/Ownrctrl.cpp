// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// The owner-drawn control classes of game.exe 1.006 (ownrdraw.cpp in the
// exe; see Ownrctrl.h). Phase 3 m3.4/m3.5 step 1: what the options,
// skirmish, map and campaign dialogs need: check boxes, group boxes,
// trackbars, combo boxes with their drop-down lists, scroll bars, list
// boxes and the NewEdit control.
//
// Each class keeps its state in the window's OwnerDrawData at the exe's
// offsets (the accessors below name them per class); the native control
// (Platform/win32_window.c) keeps the items, the selection and the
// range, which the classes read through the original procedure, as the
// exe does. Partial: the radio button (0x005F42D0), progress, tab and hot
// key classes, the IME, the list box's columns (0x4A6/0x4A8) and item
// images, the edit's text selection and DrawEditText's IME string.

#include "Ownrctrl.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "Bitfont.h"
#include "Dsurface.h"
#include "Externs.h"
#include "Ownrdraw.h"
#include "Pcx.h"
#include "Surface.h"
#include "Vocclass.h"
#include "ra2_platform.h"

using namespace OwnerDraw;

namespace {

// --- Helpers -----------------------------------------------------------------

int &Int_At(OwnerDrawData *data, int offset)
{
    return *(int *)((char *)data + offset);
}

unsigned char &Byte_At(OwnerDrawData *data, int offset)
{
    return *((unsigned char *)data + offset);
}

Rect Rect_Of(RECT const &r)
{
    return Make_Rect(r.left, r.top, r.right - r.left, r.bottom - r.top);
}

bool Is_Disabled(HWND window)
{
    return (GetWindowLongA(window, GWL_STYLE) & WS_DISABLED) != 0;
}

int Wide_Length(wchar_t const *text)
{
    int length = 0;
    while (text != 0 && text[length] != 0)
        length++;
    return length;
}

wchar_t *Wide_Copy(wchar_t const *text)
{
    int length = Wide_Length(text);
    wchar_t *copy = new wchar_t[length + 1];
    for (int i = 0; i < length; i++)
        copy[i] = text[i];
    copy[length] = 0;
    return copy;
}

wchar_t *Widen_Copy(char const *text)
{
    int length = text != 0 ? (int)strlen(text) : 0;
    wchar_t *copy = new wchar_t[length + 1];
    for (int i = 0; i < length; i++)
        copy[i] = (unsigned char)text[i];
    copy[length] = 0;
    return copy;
}

// The string the native control keeps (ANSI; non-Latin-1 characters as '?').
void Narrow(wchar_t const *text, char *out, int size)
{
    int i = 0;
    for (; text != 0 && text[i] != 0 && i < size - 1; i++)
        out[i] = text[i] < 0x100 ? (char)text[i] : '?';
    out[i] = 0;
}

void Format_Number(int value, wchar_t *out)
{
    char digits[16];
    sprintf(digits, "%d", value);
    int i = 0;
    for (; digits[i] != 0; i++)
        out[i] = (unsigned char)digits[i];
    out[i] = 0;
}

// `text` cut to `width` pixels with "..." appended (the exe's sequence
// with BitFont::Get_Text_Width 0x00431690 in the combo box and its list).
void Fit_Text(BitFont *font, wchar_t const *text, int width, wchar_t *out, int size)
{
    int length = Wide_Length(text);
    if (length > size - 4)
        length = size - 4;
    for (int i = 0; i < length; i++)
        out[i] = text[i];
    out[length] = 0;
    if (font == 0 || font->Get_Text_Width(out) <= width)
        return;
    while (length > 0) {
        length--;
        out[length] = '.';
        out[length + 1] = '.';
        out[length + 2] = '.';
        out[length + 3] = 0;
        if (font->Get_Text_Width(out) <= width)
            return;
    }
}

void Sound(int rules_offset)
{
    Play_Rules_Sound(rules_offset, 0x2000, 1.0f);
}

BSurface *Art(char const *name)
{
    return PCX::Instance.GetSurface(name);
}

// A PCX picture at (x, y) of the Alternate surface, `width` x `height`
// of it (the whole picture when 0).
void Draw_Art(BSurface *art, int x, int y, int width = 0, int height = 0)
{
    if (art == 0)
        return;
    if (width <= 0 || width > art->Get_Width())
        width = art->Get_Width();
    if (height <= 0 || height > art->Get_Height())
        height = art->Get_Height();
    AlternateSurface->Copy_From(Make_Rect(x, y, width, height), *art, Make_Rect(0, 0, width, height), false, true);
}

void Draw_Text(wchar_t const *text, RECT const &rect, BitFont *font, unsigned color, int flags)
{
    if (text != 0 && text[0] != 0)
        DrawWideText(AlternateSurface, text, &rect, font, color, flags, 0xC, 0, 0, 0);
}

RECT Make_RECT(int left, int top, int right, int bottom)
{
    RECT r;
    r.left = left;
    r.top = top;
    r.right = right;
    r.bottom = bottom;
    return r;
}

// The control's background: the Alternate pixels under it saved on the
// first paint (dimmed by +0xC8), copied back before each paint.
void Restore_Background(OwnerDrawData *data, Rect const &area)
{
    if (data->Background == 0) {
        data->Background = new BSurface(area.Width, area.Height, 2);
        data->Background->Copy_From(Make_Rect(0, 0, area.Width, area.Height), *AlternateSurface, area, false, true);
        if (data->ValueC8 != 0)
            Shade_Rect(Make_Rect(0, 0, area.Width, area.Height), data->Background, 0, data->ValueC8);
    }
    AlternateSurface->Copy_From(area, *data->Background, Make_Rect(0, 0, area.Width, area.Height), false, true);
}

// The width of the scroll bars the lists create (the arrow art's).
int Scroll_Bar_Width(void)
{
    BSurface *arrow = Art("uparrowr.pcx");
    return arrow != 0 ? arrow->Get_Width() : 0x14;
}

// --- Items of combo and list boxes --------------------------------------------

// The record each item of a ComboBox or ListBox has as its native item
// data (the exe's 0x10 bytes and the text: next, user data, the wide
// text, whether it was added wide); the list's head at the data +0x34.
struct Item_Record
{
    Item_Record *Next;
    LPARAM User;
    wchar_t *Text;
    int IsWide;
};

Item_Record *&Items_Of(OwnerDrawData *data)
{
    return *(Item_Record **)((char *)data + 0x34);
}

Item_Record *New_Record(OwnerDrawData *data, wchar_t *text, bool wide)
{
    Item_Record *record = new Item_Record;
    record->User = 0;
    record->Text = text;
    record->IsWide = wide;
    record->Next = Items_Of(data);
    Items_Of(data) = record;
    return record;
}

void Free_Record(OwnerDrawData *data, Item_Record *record)
{
    for (Item_Record **link = &Items_Of(data); *link != 0; link = &(*link)->Next) {
        if (*link == record) {
            *link = record->Next;
            delete[] record->Text;
            delete record;
            return;
        }
    }
}

void Free_Records(OwnerDrawData *data)
{
    while (Items_Of(data) != 0)
        Free_Record(data, Items_Of(data));
}

// The record of item `index` (through the original procedure's item
// data), NULL when the item has none.
Item_Record *Record_At(HWND window, OwnerDrawData *data, int index, UINT getdata)
{
    if (index < 0)
        return 0;
    Item_Record *wanted = (Item_Record *)Call_Original(window, getdata, (WPARAM)index, 0);
    for (Item_Record *record = Items_Of(data); record != 0; record = record->Next)
        if (record == wanted)
            return record;
    return 0;
}

// Add (insert at `index` >= 0) an item with its record; the native
// control gets the ANSI text. Returns the native index.
LRESULT Add_Item(HWND window, OwnerDrawData *data, wchar_t *text, bool wide, int index, UINT add, UINT insert,
                 UINT setdata)
{
    char narrow[0x200];
    Narrow(text, narrow, sizeof(narrow));
    LRESULT at = index >= 0 ? Call_Original(window, insert, (WPARAM)index, (LPARAM)narrow)
                            : Call_Original(window, add, 0, (LPARAM)narrow);
    if (at < 0) {
        delete[] text;
        return at;
    }
    Item_Record *record = New_Record(data, text, wide);
    Call_Original(window, setdata, (WPARAM)at, (LPARAM)record);
    return at;
}

int Find_Item(HWND window, OwnerDrawData *data, wchar_t const *text, UINT count, UINT getdata)
{
    int items = (int)Call_Original(window, count, 0, 0);
    for (int i = 0; i < items; i++) {
        Item_Record *record = Record_At(window, data, i, getdata);
        if (record == 0 || record->Text == 0)
            continue;
        int j = 0;
        while (record->Text[j] != 0 && record->Text[j] == text[j])
            j++;
        if (record->Text[j] == 0 && text[j] == 0)
            return i;
    }
    return -1;
}

} // namespace

// --- Group box ------------------------------------------------------------------

// game.exe 0x005FC020: the text at the top left and a frame in FrameColor
// that starts at the text's middle, with a gap for the text (its right
// and bottom lines just outside the window, as Draw_Frame draws). The
// text's indent (10) and the gap (1 before, 2 after the text) are
// measured on the reference (dialog 0xD7).
LRESULT CALLBACK OwnerDraw::Group_Box_Proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    OwnerDrawData *data = Find_Data(window);
    if (data == 0)
        return Call_Original(window, message, wparam, lparam);
    switch (message) {
    case WM_ERASEBKGND:
        return 1;
    case WM_NCPAINT:
        return 0;
    case WM_PAINT: {
        RECT area;
        GetRectangle(window, &area);
        int textwidth = 0;
        int textheight = 0;
        if (data->Text != 0 && data->Font != 0)
            data->Font->GetTextDimension(data->Text, &textwidth, &textheight, area.right - area.left);
        int line = area.top + textheight / 2;
        unsigned pixel = Pixel_Of(FrameColor);
        int right = area.right;
        int bottom = area.bottom;
        int gapleft = area.left + 9;
        int gapright = textwidth > 0 ? area.left + 12 + textwidth : gapleft;
        if (gapleft > area.left)
            AlternateSurface->Fill_Rect(Make_Rect(area.left, line, gapleft - area.left, 1), pixel);
        if (right > gapright)
            AlternateSurface->Fill_Rect(Make_Rect(gapright, line, right - gapright + 1, 1), pixel);
        AlternateSurface->Fill_Rect(Make_Rect(area.left, line, 1, bottom - line + 1), pixel);
        AlternateSurface->Fill_Rect(Make_Rect(right, line, 1, bottom - line + 1), pixel);
        AlternateSurface->Fill_Rect(Make_Rect(area.left, bottom, right - area.left + 1, 1), pixel);
        if (data->Text != 0) {
            RECT text = Make_RECT(area.left + 10, area.top, area.right, area.top + textheight);
            Draw_Text(data->Text, text, data->Font, Is_Disabled(window) ? DisabledTextColor : TextColor, 0);
        }
        ValidateRect(window, NULL);
        return 0;
    }
    default:
        return Call_Original(window, message, wparam, lparam);
    }
}

// --- Check box ---------------------------------------------------------------------

namespace {

// The check box's data: +0xE8 the state (ItemState), +0xD9 the
// alternative art, +0xDA its right-hand variant.
const int kCheckBox = 18;

} // namespace

// game.exe 0x005F3CF0: the 18x18 box from C?E_I.PCX (checked/unchecked;
// 0x4E5/0x4E6 choose CCE_IL/CCE_IR/CUE_I), the text 0x1A pixels to its
// right. The game keeps the state itself (+0xE8, from the native state at
// 0x497); a click inside the box toggles it, sounds Rules+0x1A4 and tells
// the parent (WM_COMMAND, the new state in the high word); clicks on the
// text do nothing.
LRESULT CALLBACK OwnerDraw::Check_Box_Proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    OwnerDrawData *data = Find_Data(window);
    if (data == 0)
        return Call_Original(window, message, wparam, lparam);
    switch (message) {
    case WM_PAINT: {
        RECT area;
        GetRectangle(window, &area);
        bool checked = data->ItemState == 1;
        char name[32];
        if (Byte_At(data, 0xD9) == 0)
            sprintf(name, "c%ce_i.pcx", checked ? 'c' : 'u');
        else if (!checked)
            strcpy(name, Byte_At(data, 0xDA) != 0 ? "cce_ir.pcx" : "cue_i.pcx");
        else
            strcpy(name, Byte_At(data, 0xDA) != 0 ? "cce_i.pcx" : "cce_il.pcx");
        Rect box = Make_Rect(area.left, area.top, kCheckBox, kCheckBox);
        Draw_Art(Art(name), box.X, box.Y, box.Width, box.Height);
        bool disabled = Is_Disabled(window);
        if (disabled)
            Shade_Rect(box, AlternateSurface, 0, DisabledAlpha);
        if (data->Text != 0) {
            RECT text = area;
            text.left += 0x1A;
            Draw_Text(data->Text, text, data->Font, disabled ? DisabledTextColor : TextColor, 4);
        }
        ValidateRect(window, NULL);
        return 0;
    }
    case WM_LBUTTONDOWN:
    case WM_LBUTTONDBLCLK: {
        int x = (short)LOWORD(lparam);
        int y = (short)HIWORD(lparam);
        if (x < kCheckBox && y < kCheckBox) {
            unsigned state = data->ItemState != 1 ? 1 : 0;
            data->ItemState = state;
            InvalidateRect(window, NULL, FALSE);
            Sound(0x1A4);
            SendMessageA(GetParent(window), WM_COMMAND, (WPARAM)(GetDlgCtrlID(window) | (state << 16)),
                         (LPARAM)window);
        }
        return 0;
    }
    case BM_SETCHECK:
        data->ItemState = (unsigned)wparam;
        InvalidateRect(window, NULL, FALSE);
        return 0;
    case BM_GETCHECK:
        return (LRESULT)data->ItemState;
    case 0x497:
        data->ItemState = (unsigned)Call_Original(window, BM_GETCHECK, 0, 0);
        return 0;
    case 0x4E5:
        Byte_At(data, 0xD9) = lparam != 0;
        return 0;
    case 0x4E6: {
        unsigned char value = lparam != 0;
        if (Byte_At(data, 0xDA) != value) {
            Byte_At(data, 0xDA) = value;
            InvalidateRect(window, NULL, FALSE);
        }
        return 0;
    }
    case 0x4E7:
        return Byte_At(data, 0xDA);
    case WM_SETFOCUS:
    case WM_KILLFOCUS:
        InvalidateRect(window, NULL, FALSE);
        return Call_Original(window, message, wparam, lparam);
    default:
        return Call_Original(window, message, wparam, lparam);
    }
}

// --- Trackbar -------------------------------------------------------------------------

namespace {

// The trackbar's data.
const int kTrackTracking = 0xE8;   // the left button is down on it
const int kTrackDragging = 0xEC;   // the thumb follows the cursor
const int kTrackRange = 0xF0;      // maximum - minimum (0: not read yet)
const int kTrackPos = 0xF4;        // position - minimum
const int kTrackMin = 0xF8;
const int kTrackThumb = 0xFC;      // the thumb's offset in pixels
const int kTrackStep = 0x100;      // positions are multiples of it (0x4AB)
const int kTrackValueBox = 0x104;  // the value box on the right (0x4AC)
const int kTrackNoSound = 0x108;   // (0x4AE)
const int kValueBoxWidth = 50;
const int kThumbWidth = 12;

// The position under client x (the exe's formula for drags and jumps).
int Track_Position(int x, int width, int right, int valuebox, int range, int min, int step)
{
    if (x > right - valuebox - kThumbWidth)
        x = right - valuebox - kThumbWidth;
    if (x < 1)
        x = 1;
    int pos = (x - 1) * (range + 1) / width;
    if (pos > range)
        pos = range;
    return ((pos + min) / step) * step - min;
}

} // namespace

// game.exe 0x005FB270: the trackbar reads the native range and position
// once and then keeps its own (TBM_GETPOS/SETPOS/SETRANGE, the step
// 0x4AB, the value box 0x4AC, silence 0x4AE). Dragging the thumb (or a
// click beside it, which jumps there) moves it in steps; every change is
// painted and sent to the parent as WM_HSCROLL (TB_THUMBTRACK, the
// position in the high word); changes by the user sound Rules+0x62C.
// Art: TRAKGRIP.PCX, the value box TROFL/TROFM/TROFR.PCX.
LRESULT CALLBACK OwnerDraw::Trackbar_Proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    OwnerDrawData *data = Find_Data(window);
    if (data == 0)
        return Call_Original(window, message, wparam, lparam);
    RECT client;
    GetClientRect(window, &client);
    int tracking = Int_At(data, kTrackTracking);
    int dragging = Int_At(data, kTrackDragging);
    int range = Int_At(data, kTrackRange);
    int pos = Int_At(data, kTrackPos);
    int min = Int_At(data, kTrackMin);
    int thumb = Int_At(data, kTrackThumb);
    int step = Int_At(data, kTrackStep);
    int valuebox = Int_At(data, kTrackValueBox);
    int nosound = Int_At(data, kTrackNoSound);

    int boxwidth = valuebox != 0 ? kValueBoxWidth : 0;
    int width = client.right - boxwidth - 13;
    if (width < 1)
        width = 1;
    if (range == 0) {
        int max = (int)Call_Original(window, TBM_GETRANGEMAX, 0, 0);
        min = (int)Call_Original(window, TBM_GETRANGEMIN, 0, 0);
        pos = (int)Call_Original(window, TBM_GETPOS, 0, 0) - min;
        range = max - min;
        if (range == 0)
            range = 100;
        thumb = width * pos / range;
    }
    if (step == 0) {
        boxwidth = kValueBoxWidth;
        step = 1;
        valuebox = 1;
    }
    int oldpos = pos;
    int oldrange = range;
    int oldmin = min;
    bool user = false;
    if (dragging != 0) {
        POINT cursor;
        GetCursorPos(&cursor);
        ScreenToClient(window, &cursor);
        pos = Track_Position(cursor.x - 6, width, client.right, boxwidth, range, min, step);
        user = true;
    }
    int thumbleft = 1 + thumb;
    int thumbright = thumbleft + kThumbWidth;

    LRESULT result = 0;
    switch (message) {
    case WM_ERASEBKGND:
        result = 0;
        break;
    case WM_NCHITTEST:
        result = Call_Original(window, message, wparam, lparam);
        break;
    case WM_ENABLE:
        InvalidateRect(window, NULL, FALSE);
        break;
    case WM_MOUSEMOVE:
        if ((wparam & MK_LBUTTON) == 0) {
            if (tracking != 0 && GetCapture() == window)
                ReleaseCapture();
            tracking = 0;
            dragging = 0;
        }
        break;
    case WM_LBUTTONUP:
        tracking = 0;
        dragging = 0;
        if (GetCapture() == window)
            ReleaseCapture();
        break;
    case WM_LBUTTONDOWN:
    case WM_LBUTTONDBLCLK: {
        if (message == WM_LBUTTONDOWN) {
            tracking = 1;
            SetCapture(window);
        } else {
            tracking = 0;
            dragging = 0;
            if (GetCapture() == window)
                ReleaseCapture();
        }
        int x = (short)LOWORD(lparam);
        int y = (short)HIWORD(lparam);
        if (y > client.bottom - 18 && (x < thumbleft || x > thumbright)) {
            pos = Track_Position(x - 6, width, client.right, boxwidth, range, min, step);
            user = true;
        } else if (message == WM_LBUTTONDOWN) {
            dragging = 1;
        }
        break;
    }
    case TBM_GETPOS:
        result = ((min + pos) / step) * step;
        break;
    case TBM_SETPOS: {
        int value = (int)lparam - min;
        if (value >= 0 && value <= range)
            pos = value;
        break;
    }
    case TBM_SETRANGE:
        min = (short)LOWORD(lparam);
        range = (short)HIWORD(lparam) - min;
        if (range < pos)
            pos = range;
        if (pos < min)
            pos = min;
        break;
    case 0x4AB:
        step = (int)lparam > 0 ? (int)lparam : 1;
        break;
    case 0x4AC:
        valuebox = (int)lparam;
        break;
    case 0x4AE:
        nosound = wparam == 0;
        break;
    case WM_PAINT: {
        RECT area;
        GetRectangle(window, &area);
        Rect r = Rect_Of(area);
        bool disabled = Is_Disabled(window);
        Restore_Background(data, r);
        if (valuebox != 0) {
            BSurface *middle = Art("trofm.pcx");
            BSurface *left = Art("trofl.pcx");
            BSurface *right = Art("trofr.pcx");
            int boxleft = r.X + r.Width - kValueBoxWidth + 1;
            if (middle != 0)
                PCX::Blit_Tiled(Make_Rect(boxleft, r.Y - 1, kValueBoxWidth, middle->Get_Height()), *AlternateSurface,
                                *middle, 0, 0);
            Draw_Art(left, boxleft, r.Y - 1);
            if (right != 0)
                Draw_Art(right, r.X + r.Width - right->Get_Width() + 1, r.Y - 1);
        }
        Rect grip = Make_Rect(r.X + 1 + width * pos / (range != 0 ? range : 1), r.Y, kThumbWidth, r.Height);
        Draw_Art(Art("trakgrip.pcx"), grip.X, grip.Y, grip.Width, grip.Height);
        if (disabled)
            Shade_Rect(grip, AlternateSurface, 0, DisabledAlpha);
        int frame = Pixel_Of(disabled ? DisabledFrameColor : FrameColor);
        int box = valuebox != 0 ? kValueBoxWidth : 0;
        Draw_Frame(AlternateSurface, Make_Rect(r.X, r.Y, r.Width - box, r.Height), kControlFrame, frame);
        if (valuebox != 0) {
            Draw_Frame(AlternateSurface, Make_Rect(r.X + r.Width - box + 2, r.Y, box - 2, r.Height), kControlFrame, frame);
            wchar_t value[16];
            Format_Number(((min + pos) / step) * step, value);
            RECT text = Make_RECT(area.right - 0x31, area.top, area.right, area.bottom);
            Draw_Text(value, text, data->Font, disabled ? DisabledTextColor : TextColor, 5);
        }
        ValidateRect(window, NULL);
        break;
    }
    default:
        result = Call_Original(window, message, wparam, lparam);
        break;
    }

    // The new state; a changed position is painted and reported.
    boxwidth = valuebox != 0 ? kValueBoxWidth : 0;
    width = client.right - boxwidth - 13;
    if (width < 1)
        width = 1;
    if (range != 0)
        thumb = width * pos / range;
    Int_At(data, kTrackTracking) = tracking;
    Int_At(data, kTrackDragging) = dragging;
    Int_At(data, kTrackRange) = range;
    Int_At(data, kTrackPos) = pos;
    Int_At(data, kTrackMin) = min;
    Int_At(data, kTrackThumb) = thumb;
    Int_At(data, kTrackStep) = step;
    Int_At(data, kTrackValueBox) = valuebox;
    Int_At(data, kTrackNoSound) = nosound;
    if (pos != oldpos || range != oldrange || min != oldmin) {
        InvalidateRect(window, NULL, FALSE);
        SendMessageA(GetParent(window), WM_HSCROLL, (WPARAM)(((min + pos) << 16) | TB_THUMBTRACK), (LPARAM)window);
        if (user && nosound == 0)
            Sound(0x62C);
    }
    return result;
}

// --- Combo box ---------------------------------------------------------------------------

namespace {

// The combo box's data.
const int kComboHeightSet = 0x1C;  // the item heights were set (0x497)
const int kComboSwatch = 0xCC;     // byte: items are colours (0x4DD)
const int kComboGrey = 0xCD;       // byte: the grey look (0x4F1)
const int kComboMaxItems = 0xD0;   // the drop-down's height in items (0x4DE)
const int kComboDrop = 0xF4;       // the open drop-down list
const int kComboSel = 0xF8;        // the selection CB_SETCURSEL set
const int kComboColors = 0x110;    // 0x33 colours, R | G << 8 | B << 16, -1 none (0x498)
const int kComboColorCount = 0x33;
const int kComboArrow = 0x14;      // the arrow's width

HWND OpenDrop = NULL;        // 0x00A763E4
HWND OpenDropDialog = NULL;  // 0x00A763E8
HWND OpenDropCombo = NULL;   // 0x00A763F4

void Close_Drop_Down(HWND combo, OwnerDrawData *data)
{
    HWND drop = (HWND)Int_At(data, kComboDrop);
    ReleaseCapture();
    if (drop != NULL) {
        SendMessageA(GetParent(combo), 0x4A9, (WPARAM)drop, 0);
        DestroyWindow(drop);
    }
    Int_At(data, kComboDrop) = 0;
    InvalidateRect(combo, NULL, FALSE);
}

void Open_Drop_Down(HWND combo, OwnerDrawData *data)
{
    if (Int_At(data, kComboDrop) != 0)
        return;
    HWND dialog = GetParent(combo);
    RECT dropped, comboarea, dialogarea, client;
    Call_Original(combo, CB_GETDROPPEDCONTROLRECT, 0, (LPARAM)&dropped);
    GetRectangle(combo, &comboarea);
    GetRectangle(dialog, &dialogarea);
    GetClientRect(combo, &client);
    int itemheight = (int)Call_Original(combo, CB_GETITEMHEIGHT, 0, 0);
    if (itemheight < 1)
        itemheight = 1;
    int count = (int)Call_Original(combo, CB_GETCOUNT, 0, 0);
    if (count < 1)
        count = 1;
    // The list's height below the field: the template's, or the items'.
    int height = (dropped.bottom - dropped.top) - (client.bottom + 1);
    int maxitems = Int_At(data, kComboMaxItems);
    if (maxitems < 1) {
        if ((height - 1) / itemheight > count)
            height = count * itemheight + 1;
    } else {
        if (count > maxitems)
            count = maxitems;
        height = count * itemheight + 1;
    }
    int top = comboarea.top + client.bottom + 1;
    if (top + height > dialogarea.bottom)
        height = dialogarea.bottom - top;
    if (height < itemheight)
        height = itemheight;
    HWND drop = CreateWindowExA(0, "ComboDropWin", 0, WS_CHILD, comboarea.left - dialogarea.left,
                                top - dialogarea.top, client.right, height - height % itemheight, dialog, 0,
                                ProgramInstance, (LPVOID)combo);
    if (drop == NULL)
        return;
    OwnerDrawData *dropdata = Create_Data(drop);
    dropdata->Type = 3;
    Byte_At(dropdata, kComboGrey) = Byte_At(data, kComboGrey);
    SendMessageA(drop, 0x7E8, 0, 0);
    SendMessageA(dialog, 0x4A9, (WPARAM)drop, 1);
    SetCapture(drop);
    ShowWindow(drop, SW_SHOW);
    Int_At(data, kComboDrop) = (int)drop;
}

} // namespace

HWND OwnerDraw::Combo_Drop_Window(void)
{
    return OpenDrop;
}

// game.exe 0x005F4BA0: the items are kept with their wide text (records,
// 0x4BC/0x4C2 add, 0x4BB/0x4C1 insert, 0x4B8/0x4BE find; the item data
// messages read and write the records' user data); a click sounds
// Rules+0x19C and opens or closes the drop-down list (a "ComboDropWin"
// window below the field, 0x005EAD20). Painted: the frame, the arrow
// ([g]uparrow/[g]dnarrow), the selected item's text cut with "...", and
// in colour mode (0x4DD) the item's colour (0x498). Partial: the edit
// field of CBS_DROPDOWN, 0x4B9/0x4BA/0x4BD/0x4BF/0x4C0/0x4C3/0x4D0 and the
// tool tip of the selected item.
LRESULT CALLBACK OwnerDraw::Combo_Box_Proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    OwnerDrawData *data = Find_Data(window);
    if (data == 0)
        return Call_Original(window, message, wparam, lparam);
    switch (message) {
    case 0x4BC:
        return Add_Item(window, data, Widen_Copy((char const *)lparam), false, -1, CB_ADDSTRING, CB_INSERTSTRING,
                        CB_SETITEMDATA);
    case 0x4C2:
        return Add_Item(window, data, Wide_Copy((wchar_t const *)lparam), true, -1, CB_ADDSTRING,
                        CB_INSERTSTRING, CB_SETITEMDATA);
    case 0x4BB:
        return Add_Item(window, data, Widen_Copy((char const *)lparam), false, (int)wparam, CB_ADDSTRING,
                        CB_INSERTSTRING, CB_SETITEMDATA);
    case 0x4C1:
        return Add_Item(window, data, Wide_Copy((wchar_t const *)lparam), true, (int)wparam, CB_ADDSTRING,
                        CB_INSERTSTRING, CB_SETITEMDATA);
    case 0x4B8: {
        wchar_t *text = Widen_Copy((char const *)lparam);
        int found = Find_Item(window, data, text, CB_GETCOUNT, CB_GETITEMDATA);
        delete[] text;
        return found;
    }
    case 0x4BE:
        return Find_Item(window, data, (wchar_t const *)lparam, CB_GETCOUNT, CB_GETITEMDATA);
    case CB_GETITEMDATA:
    case LB_GETITEMDATA: {
        Item_Record *record = Record_At(window, data, (int)wparam, CB_GETITEMDATA);
        return record != 0 ? record->User : CB_ERR;
    }
    case CB_SETITEMDATA:
    case LB_SETITEMDATA: {
        Item_Record *record = Record_At(window, data, (int)wparam, CB_GETITEMDATA);
        if (record == 0)
            return CB_ERR;
        record->User = lparam;
        return 0;
    }
    case CB_DELETESTRING: {
        Item_Record *record = Record_At(window, data, (int)wparam, CB_GETITEMDATA);
        if (record != 0)
            Free_Record(data, record);
        LRESULT result = Call_Original(window, message, wparam, lparam);
        InvalidateRect(window, NULL, FALSE);
        return result;
    }
    case CB_RESETCONTENT:
        // Port: the exe leaves the records to the window's destruction.
        Free_Records(data);
        Int_At(data, kComboSel) = -1;
        InvalidateRect(window, NULL, FALSE);
        return Call_Original(window, message, wparam, lparam);
    case 0x497: {
        int line = data->Font != 0 ? data->Font->Get_Line_Height() : 12;
        if (Call_Original(window, CB_GETITEMHEIGHT, 0, 0) != line + 6) {
            Call_Original(window, CB_SETITEMHEIGHT, (WPARAM)-1, line + 2);
            Call_Original(window, CB_SETITEMHEIGHT, 0, line + 6);
            Int_At(data, kComboHeightSet) = 1;
        }
        Int_At(data, kComboSel) = -1;
        for (int i = 0; i < kComboColorCount; i++)
            Int_At(data, kComboColors + i * 4) = -1;
        return 0;
    }
    case 0x498:
        if (wparam < (WPARAM)kComboColorCount)
            Int_At(data, kComboColors + (int)wparam * 4) = (int)lparam;
        return 0;
    case 0x4DD:
        Byte_At(data, kComboSwatch) = lparam == 1;
        return 0;
    case 0x4DE:
        Int_At(data, kComboMaxItems) = (int)lparam;
        return 0;
    case 0x4F1:
        Byte_At(data, kComboGrey) = lparam == 1;
        InvalidateRect(window, NULL, FALSE);
        return 0;
    case 0x4DA:
    case 0x4DB:
        return SendMessageA(GetParent(window), message, wparam, lparam);
    case 0x4B2:
    case 0x4B4:
        InvalidateRect(window, NULL, FALSE);
        return 0;
    case WM_LBUTTONDOWN:
    case WM_LBUTTONDBLCLK: {
        Sound(0x19C);
        RECT client;
        GetClientRect(window, &client);
        int x = (short)LOWORD(lparam);
        // A drop-down list (no edit field) opens on any click.
        bool list = (GetWindowLongA(window, GWL_STYLE) & 3) == CBS_DROPDOWNLIST;
        if (list || x > client.right - kComboArrow)
            PostMessageA(window, CB_SHOWDROPDOWN, Call_Original(window, CB_GETDROPPEDSTATE, 0, 0) != 1, 0);
        return 0;
    }
    case CB_SHOWDROPDOWN:
        if (wparam == 0)
            Close_Drop_Down(window, data);
        else
            Open_Drop_Down(window, data);
        {
            LRESULT result = Call_Original(window, message, wparam, lparam);
            InvalidateRect(window, NULL, FALSE);
            return result;
        }
    case CB_SETCURSEL: {
        LRESULT result = Call_Original(window, message, wparam, lparam);
        Int_At(data, kComboSel) = (int)wparam;
        Item_Record *record = Record_At(window, data, (int)wparam, CB_GETITEMDATA);
        if ((int)wparam == -1 || record == 0)
            SendMessageA(window, 0x4B4, 0, (LPARAM) "");
        else
            SendMessageA(window, 0x4B2, 0, (LPARAM)record->Text);
        InvalidateRect(window, NULL, FALSE);
        return result;
    }
    case WM_DESTROY:
        if (Int_At(data, kComboDrop) != 0)
            Close_Drop_Down(window, data);
        Free_Records(data);
        return Call_Original(window, message, wparam, lparam);
    case WM_ERASEBKGND:
        return 1;
    case WM_PAINT: {
        RECT area, client;
        GetRectangle(window, &area);
        GetClientRect(window, &client);
        Rect r = Rect_Of(area);
        bool disabled = Is_Disabled(window);
        bool grey = Byte_At(data, kComboGrey) != 0;
        int alpha = data->ValueC8;
        CopyDimmedBackground(r, window, alpha);
        if (alpha != 0)
            Shade_Rect(r, AlternateSurface, 0, alpha);
        unsigned frame = grey ? (disabled ? GreyDisabledFrame : GreyFrameColor)
                              : (disabled ? DisabledFrameColor : FrameColor);
        Draw_Frame(AlternateSurface, r, kControlFrame, Pixel_Of(frame));
        bool dropped = Call_Original(window, CB_GETDROPPEDSTATE, 0, 0) == 1;
        Rect arrow = Make_Rect(area.right - 0x13, area.top + 1, kComboArrow, r.Height - 2);
        Draw_Arrow(AlternateSurface, arrow, dropped, dropped, grey);
        if (disabled)
            Shade_Rect(arrow, AlternateSurface, 0, DisabledAlpha);
        int sel = (int)Call_Original(window, CB_GETCURSEL, 0, 0);
        Item_Record *record = Record_At(window, data, sel, CB_GETITEMDATA);
        unsigned color = grey ? (disabled ? GreyDisabledText : LightTextColor) : (disabled ? DisabledTextColor : TextColor);
        if (Byte_At(data, kComboSwatch) != 0 && sel >= 0 && sel < kComboColorCount
            && Int_At(data, kComboColors + sel * 4) >= 0) {
            // 0x005F53DB: the field less 2 pixels; the text then takes the
            // swatch's colour (it vanishes in it).
            Rect swatch = Make_Rect(r.X + 2, r.Y + 2, r.Width - kComboArrow - 4, r.Height - 4);
            color = (unsigned)Int_At(data, kComboColors + sel * 4);
            if (swatch.Width > 0 && swatch.Height > 0)
                AlternateSurface->Fill_Rect(swatch, Pixel_Of(color));
        }
        if (record != 0 && record->Text != 0) {
            wchar_t text[0x100];
            Fit_Text(data->Font, record->Text, client.right - kComboArrow, text, 0x100);
            // 0x005F54FF: the whole field from x+2 (the arrow not left out;
            // narrower rects make DrawWideText break "???" into two lines).
            RECT rect = Make_RECT(area.left + 2, area.top, area.right, area.bottom);
            Draw_Text(text, rect, data->Font, color, 4);
        }
        ValidateRect(window, NULL);
        return 0;
    }
    default:
        return Call_Original(window, message, wparam, lparam);
    }
}

// --- The drop-down list ------------------------------------------------------------------

namespace {

const int kDropScrollWidth = 0x04;  // the scroll bar's width
const int kDropScroll = 0x0C;       // the scroll bar (0 not yet, 1 none needed)
const int kDropHover = 0xE8;        // the item under the cursor
const int kDropTop = 0xF0;          // the first item shown

void Destroy_Drop_Scroll(OwnerDrawData *data)
{
    HWND scroll = (HWND)Int_At(data, kDropScroll);
    if ((int)scroll > 1)
        DestroyWindow(scroll);
    Int_At(data, kDropScroll) = 0;
}

} // namespace

// game.exe 0x005EAD20: the open list of a combo box (a child of the
// dialog, below the field). It holds the mouse while open (a 20 ms timer
// renews the capture), highlights the item under the cursor, adds a scroll
// bar (the dialog's child at its right edge) when the items do not fit,
// and on a click selects the item (CB_SETCURSEL, CBN_SELCHANGE posted to
// the dialog) or, outside, just closes; every click sounds Rules+0x1A0.
// Partial: the tool tip of the hovered item (0x4E9 into 0x695).
LRESULT CALLBACK OwnerDraw::Combo_Drop_Proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    if (message == WM_CREATE) {
        OpenDrop = window;
        OpenDropDialog = GetParent(window);
        OpenDropCombo = (HWND)((CREATESTRUCTA const *)lparam)->lpCreateParams;
        SetCapture(window);
        SetTimer(window, 0, 20, 0);
        return 0;
    }
    if (message == WM_NCDESTROY) {
        if (OpenDrop == window) {
            OpenDrop = NULL;
            OpenDropDialog = NULL;
            OpenDropCombo = NULL;
        }
        if (GetCapture() == window)
            ReleaseCapture();
        KillTimer(window, 0);
        Remove_Data(window);
        return DefWindowProcA(window, message, wparam, lparam);
    }
    OwnerDrawData *data = Find_Data(window);
    HWND combo = OpenDropCombo;
    if (data == 0 || combo == NULL || OpenDrop != window)
        return DefWindowProcA(window, message, wparam, lparam);
    OwnerDrawData *combodata = Find_Data(combo);

    RECT client;
    GetClientRect(window, &client);
    int count = (int)Call_Original(combo, CB_GETCOUNT, 0, 0);
    int itemheight = (int)Call_Original(combo, CB_GETITEMHEIGHT, 0, 0);
    if (itemheight < 1)
        itemheight = 1;
    int visible = client.bottom / itemheight;
    int maxtop = count - visible;
    if (maxtop < 0)
        maxtop = 0;
    int top = Int_At(data, kDropTop);

    if (message != CB_GETCOUNT && message != CB_GETITEMHEIGHT && message != WM_VSCROLL) {
        bool needscroll = client.bottom < itemheight * count;
        if (Int_At(data, kDropScroll) == 0) {
            if (!needscroll) {
                Int_At(data, kDropScroll) = 1;
            } else {
                // The scroll bar: the dialog's child over the list's right edge.
                RECT droparea, dialogarea;
                GetRectangle(window, &droparea);
                GetRectangle(OpenDropDialog, &dialogarea);
                int width = Scroll_Bar_Width();
                HWND scroll = CreateWindowExA(0, "Scrollbar", 0, 0x50010001,
                                              droparea.right - dialogarea.left - width, droparea.top - dialogarea.top,
                                              width, droparea.bottom - droparea.top, OpenDropDialog, 0,
                                              ProgramInstance, 0);
                Int_At(data, kDropScroll) = (int)scroll;
                Int_At(data, kDropScrollWidth) = width;
                if (scroll != NULL) {
                    RegisterChildControlProc(scroll, 0);
                    OwnerDrawData *scrolldata = Find_Data(scroll);
                    if (scrolldata != 0) {
                        Int_At(scrolldata, 8) = (int)window;
                        Byte_At(scrolldata, kComboGrey) = combodata != 0 ? Byte_At(combodata, kComboGrey) : 0;
                    }
                    SendMessageA(scroll, 0x4F1, 0, combodata != 0 ? Byte_At(combodata, kComboGrey) : 0);
                    SetWindowPos(window, NULL, 0, 0, client.right - width, client.bottom,
                                 SWP_NOMOVE | SWP_NOZORDER);
                    GetClientRect(window, &client);
                    ShowWindow(scroll, SW_SHOW);
                    SendMessageA(OpenDropDialog, 0x4A9, (WPARAM)scroll, 1);
                }
            }
        }
        HWND scroll = (HWND)Int_At(data, kDropScroll);
        if ((int)scroll > 1) {
            SCROLLINFO info;
            info.cbSize = 0x1C;
            info.fMask = SIF_RANGE | SIF_POS;
            info.nMin = 0;
            info.nMax = maxtop;
            info.nPage = 0;
            info.nPos = top;
            info.nTrackPos = 0;
            SendMessageA(scroll, SBM_SETSCROLLINFO, 0, (LPARAM)&info);
            BringWindowToTop(scroll);
        }
    }
    HWND scroll = (HWND)Int_At(data, kDropScroll);
    int scrollwidth = (int)scroll > 1 ? Int_At(data, kDropScrollWidth) : 0;

    switch (message) {
    case CB_GETTOPINDEX:
        return top;
    case WM_ERASEBKGND:
        return 0;
    case WM_TIMER:
        if (GetCapture() == window) {
            ReleaseCapture();
            Sleep(0);
            SetCapture(window);
        }
        return 0;
    case WM_VSCROLL: {
        int position = (int)SendMessageA(scroll, SBM_GETPOS, 0, 0);
        if (position != top)
            SendMessageA(window, CB_SETTOPINDEX, (WPARAM)position, 0);
        return 0;
    }
    case CB_SETTOPINDEX: {
        int value = (int)wparam;
        if (value > maxtop)
            value = maxtop;
        if (value < 0)
            value = 0;
        Int_At(data, kDropTop) = value;
        InvalidateRect(window, NULL, FALSE);
        return 0;
    }
    case 0x4E8: {
        int x = (short)LOWORD(lparam);
        int y = (short)HIWORD(lparam);
        if (x < 0 || x >= client.right || y < 0 || y >= client.bottom)
            return -1;
        int index = y / itemheight + top;
        if (index >= count)
            index = count - 1;
        return index;
    }
    case 0x7E8:
        Int_At(data, kDropHover) = (int)Call_Original(combo, CB_GETCURSEL, 0, 0);
        return 0;
    case WM_MOUSEMOVE:
    case WM_LBUTTONUP:
    case WM_LBUTTONDOWN:
    case WM_LBUTTONDBLCLK: {
        unsigned x = (unsigned)(int)(short)LOWORD(lparam);
        unsigned y = (unsigned)(int)(short)HIWORD(lparam);
        unsigned right = (unsigned)client.right;
        unsigned bottom = (unsigned)client.bottom;
        if (scrollwidth > 0 && right < x && x < right + (unsigned)scrollwidth && y < bottom) {
            // Over the scroll bar: its message.
            return SendMessageA(scroll, message, wparam, MAKELPARAM((int)x - (int)right, (int)y));
        }
        if (message == WM_MOUSEMOVE) {
            int hover = (int)SendMessageA(window, 0x4E8, 0, lparam);
            if (hover != Int_At(data, kDropHover)) {
                Int_At(data, kDropHover) = hover;
                InvalidateRect(window, NULL, FALSE);
            }
            return 0;
        }
        if (message == WM_LBUTTONUP)
            return 0;
        Sound(0x1A0);
        HWND dialog = OpenDropDialog;
        if (x > right || y > bottom) {
            Destroy_Drop_Scroll(data);
            ReleaseCapture();
            SendMessageA(combo, CB_SHOWDROPDOWN, 0, 0);
            return 0;
        }
        int index = (int)(y / (unsigned)itemheight) + top;
        if (index >= count)
            index = count - 1;
        if (index < 0)
            index = 0;
        SendMessageA(combo, CB_SETCURSEL, (WPARAM)index, 0);
        Destroy_Drop_Scroll(data);
        ReleaseCapture();
        SendMessageA(combo, CB_SHOWDROPDOWN, 0, 0);
        PostMessageA(dialog, WM_COMMAND, (WPARAM)(GetDlgCtrlID(combo) | (CBN_SELCHANGE << 16)), (LPARAM)combo);
        return 0;
    }
    case WM_DESTROY:
        Destroy_Drop_Scroll(data);
        return DefWindowProcA(window, message, wparam, lparam);
    case WM_PAINT: {
        RECT area;
        GetRectangle(window, &area);
        Rect r = Rect_Of(area);
        bool grey = combodata != 0 && Byte_At(combodata, kComboGrey) != 0;
        CopyDimmedBackground(r, window, combodata != 0 ? combodata->ValueC8 : 0);
        Draw_Frame(AlternateSurface, Make_Rect(r.X, r.Y, r.Width + scrollwidth, r.Height), kControlFrame,
                   Pixel_Of(grey ? GreyFrameColor : FrameColor));
        BitFont *font = combodata != 0 ? combodata->Font : 0;
        int hover = Int_At(data, kDropHover);
        for (int i = top; i < count; i++) {
            int y = r.Y + (i - top) * itemheight;
            if (y + itemheight > r.Y + r.Height)
                break;
            if (i == hover)
                AlternateSurface->Fill_Rect(Make_Rect(r.X + 1, y, r.Width - 2, itemheight),
                                            Pixel_Of(grey ? GreySelectColor : SelectColor));
            // 0x005EB640: an item with a colour has its text in that colour
            // (on its swatch, in colour mode: the text vanishes).
            unsigned textcolor = grey ? LightTextColor : TextColor;
            if (combodata != 0 && i < kComboColorCount && Int_At(combodata, kComboColors + i * 4) >= 0) {
                textcolor = (unsigned)Int_At(combodata, kComboColors + i * 4);
                if (Byte_At(combodata, kComboSwatch) != 0)
                    AlternateSurface->Fill_Rect(Make_Rect(r.X + 3, y + 2, r.Width - 6, itemheight - 4),
                                                Pixel_Of(textcolor));
            }
            Item_Record *record = combodata != 0 ? Record_At(combo, combodata, i, CB_GETITEMDATA) : 0;
            if (record != 0 && record->Text != 0) {
                wchar_t text[0x100];
                Fit_Text(font, record->Text, r.Width - 6, text, 0x100);
                RECT rect = Make_RECT(r.X + 3, y, r.X + r.Width, y + itemheight);
                Draw_Text(text, rect, font, textcolor, 4);
            }
        }
        // The list is not subclassed: it copies itself (with its frame,
        // which lies outside it) to the screen.
        RECT screen;
        GetWindowRect(window, &screen);
        Rect shown = Make_Rect(r.X - 1, r.Y - 1, r.Width + 2, r.Height + 2);
        PrimarySurface->Lock(0, 0);
        AlternateSurface->Lock(0, 0);
        PrimarySurface->Copy_From(Make_Rect(screen.left - area.left + shown.X, screen.top - area.top + shown.Y,
                                            shown.Width, shown.Height),
                                  *AlternateSurface, shown, false, true);
        AlternateSurface->Unlock();
        PrimarySurface->Unlock();
        ValidateRect(window, NULL);
        return 0;
    }
    default:
        return DefWindowProcA(window, message, wparam, lparam);
    }
}

// --- Scroll bar ------------------------------------------------------------------------------

namespace {

// The scroll bar's data.
const int kScrollOwner = 0x08;     // the window it reports to (0: the parent)
const int kScrollPart = 0xE8;      // what the button went down on (Scroll_Part)
const int kScrollGrab = 0xEC;      // dragging: 1 + the cursor's offset in the thumb
const int kScrollRange = 0xF0;     // (0 counts as 100)
const int kScrollPos = 0xF4;
const int kScrollUp = 0xF8;        // the up arrow is pressed
const int kScrollDown = 0xFC;      // the down arrow is pressed
const int kScrollRecapture = 0x100;  // the window that held the mouse before
const int kArrowHeight = 0x16;
const int kRepeatTimer = 1;

enum Scroll_Part
{
    PART_NONE,
    PART_UP,
    PART_DOWN,
    PART_THUMB,
    PART_PAGE_UP,
    PART_PAGE_DOWN
};

struct Scroll_Layout
{
    int Track;     // the thumb's travel in pixels
    int Thumb;     // its height
    int ThumbTop;  // client y
};

Scroll_Layout Layout_Of(int height, int range, int pos)
{
    Scroll_Layout layout;
    int inner = height - 2;  // inside the one-pixel border
    int track = inner - 0x2C;
    int thumb = (int)(track - track * log((double)(range + 1)) * 0.2);
    if (thumb < 14)
        thumb = 14;
    track -= thumb;
    if (track < 1)
        track = 1;
    layout.Track = track;
    layout.Thumb = thumb;
    layout.ThumbTop = 1 + kArrowHeight + (range != 0 ? track * pos / range : 0);
    return layout;
}

HWND Scroll_Owner(HWND window, OwnerDrawData *data)
{
    HWND owner = (HWND)Int_At(data, kScrollOwner);
    return owner != NULL ? owner : GetParent(window);
}

void Scroll_Notify(HWND window, OwnerDrawData *data, int code)
{
    SendMessageA(Scroll_Owner(window, data), WM_VSCROLL, (WPARAM)((Int_At(data, kScrollPos) << 16) | code),
                 (LPARAM)window);
}

int Scroll_Range(OwnerDrawData *data)
{
    int range = Int_At(data, kScrollRange);
    return range > 0 ? range : 0;
}

void Scroll_Set(HWND window, OwnerDrawData *data, int pos)
{
    int range = Scroll_Range(data);
    if (pos > range)
        pos = range;
    if (pos < 0)
        pos = 0;
    if (pos != Int_At(data, kScrollPos)) {
        Int_At(data, kScrollPos) = pos;
        InvalidateRect(window, NULL, FALSE);
    }
}

// One step of the pressed part (the click and the repeat timer).
void Scroll_Step(HWND window, OwnerDrawData *data, int part, int page)
{
    int pos = Int_At(data, kScrollPos);
    switch (part) {
    case PART_UP:
        Scroll_Set(window, data, pos - 1);
        Scroll_Notify(window, data, SB_LINEUP);
        break;
    case PART_DOWN:
        Scroll_Set(window, data, pos + 1);
        Scroll_Notify(window, data, SB_LINEDOWN);
        break;
    case PART_PAGE_UP:
        Scroll_Set(window, data, pos - page);
        Scroll_Notify(window, data, SB_PAGEUP);
        break;
    case PART_PAGE_DOWN:
        Scroll_Set(window, data, pos + page);
        Scroll_Notify(window, data, SB_PAGEDOWN);
        break;
    default:
        break;
    }
}

void Scroll_Release(HWND window, OwnerDrawData *data)
{
    KillTimer(window, kRepeatTimer);
    bool dragged = Int_At(data, kScrollGrab) != 0;
    Int_At(data, kScrollPart) = PART_NONE;
    Int_At(data, kScrollGrab) = 0;
    Int_At(data, kScrollUp) = 0;
    Int_At(data, kScrollDown) = 0;
    HWND previous = (HWND)Int_At(data, kScrollRecapture);
    Int_At(data, kScrollRecapture) = 0;
    if (previous != NULL && IsWindow(previous))
        SetCapture(previous);
    else if (GetCapture() == window)
        ReleaseCapture();
    InvalidateRect(window, NULL, FALSE);
    Scroll_Notify(window, data, dragged ? SB_THUMBPOSITION : SB_ENDSCROLL);
}

} // namespace

// game.exe 0x005F9FB0: a vertical scroll bar with its own range and
// position (SBM_SETPOS/GETPOS/SETRANGE/SETSCROLLINFO): arrows of 0x16
// pixels at both ends ([g]uparrow/[g]dnarrow on a bevel), the thumb
// SBGRIPT/SBGRIPM/SBGRIPB.PCX (GSBGRIP* grey) whose height shrinks with
// the logarithm of the range. Clicks on the arrows and beside the thumb
// step (repeated by a timer), the thumb drags; every change goes to the
// owner (+0x08, the list) as WM_VSCROLL. While pressed it holds the mouse
// and gives it back to the window that held it before (the drop-down
// list). Partial: the repeat delays (300/50 ms) and the page size (a
// tenth of the range) are inferred; 0x4D2 is ignored.
LRESULT CALLBACK OwnerDraw::Scroll_Bar_Proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    OwnerDrawData *data = Find_Data(window);
    if (data == 0)
        return Call_Original(window, message, wparam, lparam);
    RECT client;
    GetClientRect(window, &client);
    int range = Scroll_Range(data);
    int pos = Int_At(data, kScrollPos);
    Scroll_Layout layout = Layout_Of(client.bottom, range != 0 ? range : 100, pos);
    int page = range / 10 > 1 ? range / 10 : 1;

    switch (message) {
    case WM_ERASEBKGND:
        return 1;
    case WM_NCHITTEST:
        return HTCLIENT;
    case WM_GETDLGCODE:
        return 0;
    case SBM_SETPOS: {
        int old = pos;
        Scroll_Set(window, data, (int)wparam);
        return old;
    }
    case SBM_GETPOS:
        return pos;
    case SBM_SETRANGE:
        Int_At(data, kScrollRange) = (int)lparam - (int)wparam;
        Scroll_Set(window, data, pos);
        InvalidateRect(window, NULL, FALSE);
        return 1;
    case SBM_SETSCROLLINFO: {
        SCROLLINFO const *info = (SCROLLINFO const *)lparam;
        if (info == 0)
            return pos;
        if ((info->fMask & SIF_RANGE) != 0 && info->nMax - info->nMin != Int_At(data, kScrollRange)) {
            Int_At(data, kScrollRange) = info->nMax - info->nMin;
            InvalidateRect(window, NULL, FALSE);
        }
        if ((info->fMask & SIF_POS) != 0 && Int_At(data, kScrollGrab) == 0)
            Scroll_Set(window, data, info->nPos - info->nMin);
        return Int_At(data, kScrollPos);
    }
    case 0x4F1:
        Byte_At(data, kComboGrey) = lparam == 1;
        InvalidateRect(window, NULL, FALSE);
        return 0;
    case 0x4D2:
        return 0;
    case WM_LBUTTONDOWN:
    case WM_LBUTTONDBLCLK: {
        int y = (short)HIWORD(lparam);
        HWND previous = GetCapture();
        Int_At(data, kScrollRecapture) = previous != window ? (int)previous : 0;
        SetCapture(window);
        int part;
        if (y < 1 + kArrowHeight)
            part = PART_UP;
        else if (y >= client.bottom - 1 - kArrowHeight)
            part = PART_DOWN;
        else if (y < layout.ThumbTop)
            part = PART_PAGE_UP;
        else if (y >= layout.ThumbTop + layout.Thumb)
            part = PART_PAGE_DOWN;
        else
            part = PART_THUMB;
        Int_At(data, kScrollPart) = part;
        if (part == PART_THUMB) {
            Int_At(data, kScrollGrab) = 1 + y - layout.ThumbTop;
        } else {
            Int_At(data, kScrollUp) = part == PART_UP;
            Int_At(data, kScrollDown) = part == PART_DOWN;
            Scroll_Step(window, data, part, page);
            SetTimer(window, kRepeatTimer, 300, 0);
        }
        InvalidateRect(window, NULL, FALSE);
        return 0;
    }
    case WM_MOUSEMOVE:
        if (Int_At(data, kScrollGrab) != 0) {
            if ((wparam & MK_LBUTTON) == 0) {
                Scroll_Release(window, data);
                return 0;
            }
            int y = (short)HIWORD(lparam);
            int top = y - (Int_At(data, kScrollGrab) - 1) - (1 + kArrowHeight);
            int value = range != 0 ? (top * range + layout.Track / 2) / layout.Track : 0;
            int old = Int_At(data, kScrollPos);
            Scroll_Set(window, data, value);
            if (Int_At(data, kScrollPos) != old)
                Scroll_Notify(window, data, SB_THUMBTRACK);
        }
        return 0;
    case WM_LBUTTONUP:
        if (Int_At(data, kScrollPart) != PART_NONE)
            Scroll_Release(window, data);
        return 0;
    case WM_TIMER:
        if (Int_At(data, kScrollPart) != PART_NONE && Int_At(data, kScrollPart) != PART_THUMB) {
            Scroll_Step(window, data, Int_At(data, kScrollPart), page);
            SetTimer(window, kRepeatTimer, 50, 0);
        }
        return 0;
    case WM_PAINT: {
        RECT area;
        GetRectangle(window, &area);
        Rect a = Rect_Of(area);
        bool disabled = Is_Disabled(window);
        bool grey = Byte_At(data, kComboGrey) != 0;
        CopyDimmedBackground(a, window, data->ValueC8);
        Rect r = Make_Rect(a.X + 1, a.Y + 1, a.Width - 2, a.Height - 2);
        Draw_Frame(AlternateSurface, r, kControlFrame, Pixel_Of(grey ? GreyFrameColor : FrameColor));
        bool g = grey || disabled;
        BSurface *middle = Art(g ? "gsbgripm.pcx" : "sbgripm.pcx");
        BSurface *top = Art(g ? "gsbgript.pcx" : "sbgript.pcx");
        BSurface *bottom = Art(g ? "gsbgripb.pcx" : "sbgripb.pcx");
        int thumbtop = a.Y + layout.ThumbTop;
        if (middle != 0)
            PCX::Blit_Tiled(Make_Rect(r.X, thumbtop, r.Width, layout.Thumb), *AlternateSurface, *middle, 0, 0);
        Draw_Art(top, r.X, thumbtop, r.Width);
        if (bottom != 0)
            Draw_Art(bottom, r.X, thumbtop + layout.Thumb - bottom->Get_Height(), r.Width);
        bool up = Int_At(data, kScrollUp) != 0;
        bool down = Int_At(data, kScrollDown) != 0;
        Rect upbox = Make_Rect(r.X, r.Y, r.Width, kArrowHeight);
        Rect downbox = Make_Rect(r.X, r.Y + r.Height - kArrowHeight, r.Width, kArrowHeight);
        CopyDimmedBackground(upbox, window, data->ValueC8);
        Draw_Arrow(AlternateSurface, upbox, true, up, grey);
        Draw_Bevel(AlternateSurface, upbox, !up, 2, BevelAlpha, BevelAlpha, BevelAlpha, BevelAlpha);
        CopyDimmedBackground(downbox, window, data->ValueC8);
        Draw_Arrow(AlternateSurface, downbox, false, down, grey);
        Draw_Bevel(AlternateSurface, downbox, !down, 2, BevelAlpha, BevelAlpha, BevelAlpha, BevelAlpha);
        ValidateRect(window, NULL);
        return 0;
    }
    default:
        return Call_Original(window, message, wparam, lparam);
    }
}

// --- List box ----------------------------------------------------------------------------------

namespace {

const int kListScrollWidth = 0x04;
const int kListScroll = 0x0C;  // the scroll bar (0 none)

// The scroll bar of a list whose items do not fit: created at its right
// edge (the dialog's child) and kept in step with the top index; removed
// when they fit again.
void Update_List_Scroll(HWND list, OwnerDrawData *data)
{
    RECT client;
    GetClientRect(list, &client);
    int count = (int)Call_Original(list, LB_GETCOUNT, 0, 0);
    int itemheight = (int)Call_Original(list, LB_GETITEMHEIGHT, 0, 0);
    if (itemheight < 1)
        itemheight = 1;
    int visible = client.bottom / itemheight;
    HWND scroll = (HWND)Int_At(data, kListScroll);
    if (count <= visible) {
        if (scroll != NULL) {
            DestroyWindow(scroll);
            Int_At(data, kListScroll) = 0;
        }
        return;
    }
    if (scroll == NULL) {
        HWND parent = GetParent(list);
        RECT area, parentarea;
        GetRectangle(list, &area);
        GetRectangle(parent, &parentarea);
        int width = Scroll_Bar_Width();
        scroll = CreateWindowExA(0, "Scrollbar", 0, 0x50010001, area.right - parentarea.left - width,
                                 area.top - parentarea.top, width, area.bottom - area.top, parent, 0,
                                 ProgramInstance, 0);
        if (scroll == NULL)
            return;
        Int_At(data, kListScroll) = (int)scroll;
        Int_At(data, kListScrollWidth) = width;
        RegisterChildControlProc(scroll, 0);
        OwnerDrawData *scrolldata = Find_Data(scroll);
        if (scrolldata != 0)
            Int_At(scrolldata, kScrollOwner) = (int)list;
        ShowWindow(scroll, SW_SHOW);
    }
    SCROLLINFO info;
    info.cbSize = 0x1C;
    info.fMask = SIF_RANGE | SIF_POS;
    info.nMin = 0;
    info.nMax = count - visible;
    info.nPage = 0;
    info.nPos = (int)Call_Original(list, LB_GETTOPINDEX, 0, 0);
    info.nTrackPos = 0;
    SendMessageA(scroll, SBM_SETSCROLLINFO, 0, (LPARAM)&info);
}

// The columns of a list box (0x4A6; the exe's vector at the data +0xF8:
// 0x14 bytes each, X key, width, the cells of every row, 0x18 bytes
// each). The port keeps the text cells only.
const int kListColumns = 0xF8;

struct List_Column
{
    int X;           // the key 0x4A8 names it by; the text's x in the list
    int Width;       // 0: to the list's right edge
    int RowCount;
    wchar_t **Rows;  // the text of each row's cell, 0 none
};

struct List_Columns
{
    int Count;
    List_Column *Column;
};

List_Columns *Columns_Of(OwnerDrawData *data)
{
    return (List_Columns *)Int_At(data, kListColumns);
}

void Free_Columns(OwnerDrawData *data)
{
    List_Columns *columns = Columns_Of(data);
    if (columns == 0)
        return;
    for (int i = 0; i < columns->Count; i++) {
        for (int j = 0; j < columns->Column[i].RowCount; j++)
            delete[] columns->Column[i].Rows[j];
        delete[] columns->Column[i].Rows;
    }
    delete[] columns->Column;
    delete columns;
    Int_At(data, kListColumns) = 0;
}

// The cells of every column emptied (with LB_RESETCONTENT).
void Clear_Cells(OwnerDrawData *data)
{
    List_Columns *columns = Columns_Of(data);
    if (columns == 0)
        return;
    for (int i = 0; i < columns->Count; i++) {
        for (int j = 0; j < columns->Column[i].RowCount; j++)
            delete[] columns->Column[i].Rows[j];
        delete[] columns->Column[i].Rows;
        columns->Column[i].Rows = 0;
        columns->Column[i].RowCount = 0;
    }
}

// 0x4A6 (wparam the width, lparam the X key): a column added, kept in
// the order of X; a known X is left as it is.
LRESULT Add_Column(OwnerDrawData *data, int width, int x)
{
    List_Columns *columns = Columns_Of(data);
    if (columns == 0) {
        columns = new List_Columns;
        columns->Count = 0;
        columns->Column = 0;
        Int_At(data, kListColumns) = (int)columns;
    }
    int at = 0;
    for (; at < columns->Count; at++) {
        if (columns->Column[at].X == x)
            return x;
        if (columns->Column[at].X > x)
            break;
    }
    List_Column *list = new List_Column[columns->Count + 1];
    for (int i = 0, j = 0; i <= columns->Count; i++) {
        if (i == at) {
            list[i].X = x;
            list[i].Width = width;
            list[i].RowCount = 0;
            list[i].Rows = 0;
        } else {
            list[i] = columns->Column[j++];
        }
    }
    delete[] columns->Column;
    columns->Column = list;
    columns->Count++;
    return x;
}

// 0x4A8 (wparam row << 16 | X key, lparam {int type, wide text}): the
// text of a cell. Partial: types other than 1 (text), the images (2) and
// gradients (3) of the exe, are logged and ignored.
LRESULT Set_Cell(HWND window, OwnerDrawData *data, WPARAM wparam, LPARAM lparam)
{
    List_Columns *columns = Columns_Of(data);
    if (columns == 0)
        return -1;
    int key = (int)(wparam & 0xFFFF);
    int row = (int)(wparam >> 16);
    int index = 0;
    while (index < columns->Count && columns->Column[index].X != key)
        index++;
    if (index == columns->Count)
        return -1;
    if (row >= (int)Call_Original(window, LB_GETCOUNT, 0, 0))
        return -1;
    int const *cell = (int const *)lparam;
    if (cell == 0)
        return -1;
    if (cell[0] != 1) {
        static bool logged = false;
        if (!logged) {
            RA2Log("unported: list box cell type %d (0x005F6690 0x4A8)", cell[0]);
            logged = true;
        }
        return key;
    }
    List_Column &column = columns->Column[index];
    if (row >= column.RowCount) {
        wchar_t **rows = new wchar_t *[row + 1];
        for (int i = 0; i <= row; i++)
            rows[i] = i < column.RowCount ? column.Rows[i] : 0;
        delete[] column.Rows;
        column.Rows = rows;
        column.RowCount = row + 1;
    }
    delete[] column.Rows[row];
    column.Rows[row] = Wide_Copy(*(wchar_t const *const *)(cell + 1));
    InvalidateRect(window, NULL, FALSE);
    return key;
}

} // namespace

// game.exe 0x005F6690: the items with wide texts (0x4CD adds one; the
// records as with the combo box), painted on the dimmed background in a
// frame, the selection as a bar in SelectColor; a click selects
// (Rules+0x62C, LBN_SELCHANGE to the parent; a double click also
// LBN_DBLCLK); a scroll bar appears when the items do not fit; columns
// of text cells (0x4A6/0x4A8). Partial: cell images and gradients, the
// column queries (0x4A7, 0x4AD), item images and colours (0x4C4..0x4CC,
// 0x4EF), multiple selection and the keyboard.
LRESULT CALLBACK OwnerDraw::List_Box_Proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    OwnerDrawData *data = Find_Data(window);
    if (data == 0)
        return Call_Original(window, message, wparam, lparam);
    switch (message) {
    case WM_SETFONT:
    case 0x497: {
        int line = data->Font != 0 ? data->Font->Get_Line_Height() : 12;
        Call_Original(window, LB_SETITEMHEIGHT, 0, line + 2);
        return message == WM_SETFONT ? Call_Original(window, message, wparam, lparam) : 0;
    }
    case 0x4CD: {
        LRESULT at = Add_Item(window, data, Wide_Copy((wchar_t const *)lparam), true, -1, LB_ADDSTRING,
                              LB_INSERTSTRING, LB_SETITEMDATA);
        Update_List_Scroll(window, data);
        InvalidateRect(window, NULL, FALSE);
        return at;
    }
    case LB_GETITEMDATA:
    case CB_GETITEMDATA: {
        Item_Record *record = Record_At(window, data, (int)wparam, LB_GETITEMDATA);
        return record != 0 ? record->User : LB_ERR;
    }
    case LB_SETITEMDATA:
    case CB_SETITEMDATA: {
        Item_Record *record = Record_At(window, data, (int)wparam, LB_GETITEMDATA);
        if (record == 0)
            return Call_Original(window, LB_SETITEMDATA, wparam, lparam);
        record->User = lparam;
        return 0;
    }
    case LB_DELETESTRING: {
        Item_Record *record = Record_At(window, data, (int)wparam, LB_GETITEMDATA);
        if (record != 0)
            Free_Record(data, record);
        LRESULT result = Call_Original(window, message, wparam, lparam);
        Update_List_Scroll(window, data);
        InvalidateRect(window, NULL, FALSE);
        return result;
    }
    case LB_RESETCONTENT: {
        Free_Records(data);
        Clear_Cells(data);
        LRESULT result = Call_Original(window, message, wparam, lparam);
        Update_List_Scroll(window, data);
        InvalidateRect(window, NULL, FALSE);
        return result;
    }
    case LB_SETCURSEL:
    case LB_SETTOPINDEX: {
        LRESULT result = Call_Original(window, message, wparam, lparam);
        Update_List_Scroll(window, data);
        InvalidateRect(window, NULL, FALSE);
        return result;
    }
    case WM_VSCROLL: {
        HWND scroll = (HWND)Int_At(data, kListScroll);
        if (scroll != NULL) {
            int top = (int)SendMessageA(scroll, SBM_GETPOS, 0, 0);
            Call_Original(window, LB_SETTOPINDEX, (WPARAM)top, 0);
            InvalidateRect(window, NULL, FALSE);
        }
        return 0;
    }
    case 0x4E8: {
        int y = (short)HIWORD(lparam);
        int itemheight = (int)Call_Original(window, LB_GETITEMHEIGHT, 0, 0);
        if (itemheight < 1 || y < 0)
            return -1;
        int index = (int)Call_Original(window, LB_GETTOPINDEX, 0, 0) + y / itemheight;
        return index < (int)Call_Original(window, LB_GETCOUNT, 0, 0) ? index : -1;
    }
    case WM_LBUTTONDOWN:
    case WM_LBUTTONDBLCLK: {
        int index = (int)SendMessageA(window, 0x4E8, 0, lparam);
        if (index < 0)
            return 0;
        Call_Original(window, LB_SETCURSEL, (WPARAM)index, 0);
        Sound(0x62C);
        InvalidateRect(window, NULL, FALSE);
        HWND parent = GetParent(window);
        int id = GetDlgCtrlID(window);
        SendMessageA(parent, WM_COMMAND, (WPARAM)(id | (LBN_SELCHANGE << 16)), (LPARAM)window);
        if (message == WM_LBUTTONDBLCLK)
            SendMessageA(parent, WM_COMMAND, (WPARAM)(id | (LBN_DBLCLK << 16)), (LPARAM)window);
        return 0;
    }
    case 0x4A6:
        return Add_Column(data, (int)wparam, (int)lparam);
    case 0x4A8:
        return Set_Cell(window, data, wparam, lparam);
    case WM_DESTROY: {
        Free_Records(data);
        Free_Columns(data);
        HWND scroll = (HWND)Int_At(data, kListScroll);
        if (scroll != NULL && IsWindow(scroll))
            DestroyWindow(scroll);
        Int_At(data, kListScroll) = 0;
        return Call_Original(window, message, wparam, lparam);
    }
    case WM_ERASEBKGND:
        return 1;
    case WM_PAINT: {
        Update_List_Scroll(window, data);
        RECT area, client;
        GetRectangle(window, &area);
        GetClientRect(window, &client);
        // 0x005F67BB..: the rect inside the border (0x00A73928, 1)
        // gets the dimmed background and the frame around it (on the
        // window's edge); items and texts are placed from its corner.
        Rect a = Rect_Of(area);
        Rect inner = Make_Rect(a.X + 1, a.Y + 1, a.Width - 2, a.Height - 2);
        CopyDimmedBackground(inner, window, data->ValueC8);
        bool disabled = Is_Disabled(window);
        Draw_Frame(AlternateSurface, inner, kControlFrame,
                   Pixel_Of(disabled ? DisabledFrameColor : FrameColor));
        int right = area.right - 1;
        if (Int_At(data, kListScroll) != 0)
            right = area.right - Int_At(data, kListScrollWidth);
        int count = (int)Call_Original(window, LB_GETCOUNT, 0, 0);
        int sel = (int)Call_Original(window, LB_GETCURSEL, 0, 0);
        for (int i = (int)Call_Original(window, LB_GETTOPINDEX, 0, 0); i < count; i++) {
            RECT item;
            if (Call_Original(window, LB_GETITEMRECT, (WPARAM)i, (LPARAM)&item) == LB_ERR)
                break;
            if (item.bottom > client.bottom - 1)
                break;
            int top = inner.Y + item.top;
            int bottom = inner.Y + item.bottom;
            int x = inner.X + item.left;
            if (i == sel)
                AlternateSurface->Fill_Rect(Make_Rect(x, top, right - x, bottom - top), Pixel_Of(SelectColor));
            Item_Record *record = Record_At(window, data, i, LB_GETITEMDATA);
            List_Columns *columns = Columns_Of(data);
            // The texts at the top left of their rect (0x005FE1B0 without
            // alignment).
            if (columns != 0 && columns->Count > 0) {
                // One cell per column at its X, clipped to its width (0:
                // the list's right); the first column shows the item's
                // own text when it has no cell.
                for (int c = 0; c < columns->Count; c++) {
                    List_Column const &column = columns->Column[c];
                    wchar_t const *cell = i < column.RowCount ? column.Rows[i] : 0;
                    if (cell == 0 && c == 0 && record != 0)
                        cell = record->Text;
                    if (cell == 0)
                        continue;
                    int left = x + column.X;
                    int end = column.Width != 0 ? left + column.Width : right;
                    if (end > right)
                        end = right;
                    if (end <= left)
                        continue;
                    wchar_t text[0x100];
                    Fit_Text(data->Font, cell, end - left, text, 0x100);
                    RECT rect = Make_RECT(left, top, end, bottom);
                    Draw_Text(text, rect, data->Font, disabled ? DisabledTextColor : TextColor, 0);
                }
            } else if (record != 0 && record->Text != 0) {
                wchar_t text[0x100];
                Fit_Text(data->Font, record->Text, right - x - 2, text, 0x100);
                RECT rect = Make_RECT(x + 2, top, right, bottom);
                Draw_Text(text, rect, data->Font, disabled ? DisabledTextColor : TextColor, 0);
            }
        }
        ValidateRect(window, NULL);
        return 0;
    }
    default:
        return Call_Original(window, message, wparam, lparam);
    }
}

// --- NewEdit ------------------------------------------------------------------------------------------

namespace {

// The edit's data (the text is the data's Text, +0x28).
const int kEditAnsiOnly = 0x30;  // (0x4D1) characters below 0x100 only
const int kEditCaret = 0x40;
const int kEditScroll = 0x44;    // the first character shown
const int kEditLimit = 0x48;     // (EM_LIMITTEXT) 0: none
const int kEditBlink = 0x4C;     // the caret's blink phase
const int kEditForbidden = 0x50; // (0x4EB) a wide string of refused characters
const int kEditStyle = 0x54;     // the replaced edit's style

void Edit_Set_Text(OwnerDrawData *data, wchar_t const *text, int length)
{
    wchar_t *copy = new wchar_t[length + 1];
    for (int i = 0; i < length; i++)
        copy[i] = text[i];
    copy[length] = 0;
    delete[] data->Text;
    data->Text = copy;
}

void Edit_Changed(HWND window)
{
    HWND parent = GetParent(window);
    int id = GetDlgCtrlID(window);
    SendMessageA(parent, WM_COMMAND, (WPARAM)(id | (EN_CHANGE << 16)), (LPARAM)window);
    SendMessageA(parent, WM_COMMAND, (WPARAM)(id | (EN_UPDATE << 16)), (LPARAM)window);
}

bool Parent_Is_Combo(HWND window)
{
    char name[0x40];
    GetClassNameA(GetParent(window), name, sizeof(name));
    return strcmp(name, "ComboBox") == 0;
}

} // namespace

// game.exe 0x005F22A0: the game's own single-line edit (hosted in the
// list box window ReplaceEditWithListboxProc made): the text in the
// data, a caret that blinks every second while focused, Backspace, Delete,
// Home, End and the arrows, typed characters up to the limit (EM_LIMITTEXT)
// except the refused ones (0x4EB) and, when ANSI only (0x4D1), those
// from 0x100. Enter goes to the parent as 0x4DA (and WM_COMMAND 0x501
// with ES_MULTILINE's bit), Tab as 0x4DB (the shift state); changes as
// EN_CHANGE and EN_UPDATE. Painted on the dimmed background in a frame
// (none inside a combo box) by DrawEditText 0x00600830, here simplified:
// the text scrolls to keep the caret visible. Partial: the IME (0x286,
// ConvertIMECharToWide), the text selection and 0x4D9.
LRESULT CALLBACK OwnerDraw::New_Edit_Proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    OwnerDrawData *data = Find_Data(window);
    if (data == 0)
        return DefWindowProcA(window, message, wparam, lparam);
    int length = Wide_Length(data->Text);
    int caret = Int_At(data, kEditCaret);
    if (caret > length)
        caret = length;
    if (caret < 0)
        caret = 0;
    bool changed = false;
    bool repaint = false;
    LRESULT result = 0;

    switch (message) {
    case WM_ERASEBKGND:
        return 1;
    case WM_GETDLGCODE:
        return DLGC_WANTCHARS | DLGC_WANTARROWS;
    case 0x497: {
        HWND parent = GetParent(window);
        RECT area, parentarea;
        GetRectangle(window, &area);
        GetRectangle(parent, &parentarea);
        SetWindowPos(window, NULL, area.left - parentarea.left + 1, area.top - parentarea.top + 1,
                     area.right - area.left - 2, area.bottom - area.top - 2, SWP_NOZORDER);
        return 0;
    }
    case EM_LIMITTEXT:
        Int_At(data, kEditLimit) = (int)wparam;
        return 0;
    case WM_GETTEXTLENGTH:
        return length;
    case 0x4B2:
    case 0x4B4: {
        // The common subclass has set the text.
        int limit = Int_At(data, kEditLimit);
        if (limit > 0 && length > limit) {
            Edit_Set_Text(data, data->Text, limit);
            length = limit;
        }
        Int_At(data, kEditScroll) = 0;
        caret = length;
        repaint = true;
        break;
    }
    case WM_KEYDOWN:
        switch (wparam) {
        case VK_TAB:
            SendMessageA(GetParent(window), 0x4DB, (GetAsyncKeyState(VK_SHIFT) & 0x8000) != 0, (LPARAM)window);
            break;
        case VK_RETURN:
            SendMessageA(GetParent(window), 0x4DA, 0, (LPARAM)window);
            if ((Int_At(data, kEditStyle) & ES_MULTILINE) != 0)
                SendMessageA(GetParent(window), WM_COMMAND, (WPARAM)(GetDlgCtrlID(window) | (0x501 << 16)),
                             (LPARAM)window);
            break;
        case VK_BACK:
            if (caret > 0) {
                caret--;
                for (int i = caret; i < length; i++)
                    data->Text[i] = data->Text[i + 1];
                changed = true;
            }
            break;
        case VK_END:
            caret = length;
            break;
        case VK_HOME:
            caret = 0;
            break;
        case VK_LEFT:
            if (caret > 0)
                caret--;
            break;
        case VK_RIGHT:
            if (caret < length)
                caret++;
            break;
        case VK_DELETE:
            if (caret < length) {
                for (int i = caret; i < length; i++)
                    data->Text[i] = data->Text[i + 1];
                changed = true;
            }
            break;
        default:
            break;
        }
        repaint = true;
        break;
    case WM_CHAR: {
        wchar_t ch = (wchar_t)wparam;
        int limit = Int_At(data, kEditLimit);
        wchar_t const *forbidden = (wchar_t const *)Int_At(data, kEditForbidden);
        bool refused = false;
        for (int i = 0; forbidden != 0 && forbidden[i] != 0; i++)
            if (forbidden[i] == ch)
                refused = true;
        if (ch >= 0x20 && !refused && (limit <= 0 || length < limit)
            && (Int_At(data, kEditAnsiOnly) == 0 || ch < 0x100)) {
            wchar_t *text = new wchar_t[length + 2];
            for (int i = 0; i < caret; i++)
                text[i] = data->Text[i];
            text[caret] = ch;
            for (int i = caret; i < length; i++)
                text[i + 1] = data->Text[i];
            text[length + 1] = 0;
            delete[] data->Text;
            data->Text = text;
            caret++;
            changed = true;
        }
        repaint = true;
        break;
    }
    case WM_KEYUP:
    case WM_SYSKEYDOWN:
    case WM_SYSKEYUP:
        repaint = true;
        break;
    case WM_LBUTTONDOWN:
        SetFocus(window);
        repaint = true;
        break;
    case WM_SETFOCUS:
        Int_At(data, kEditBlink) = 0;
        SetTimer(window, 0, 1000, 0);
        InvalidateRect(window, NULL, FALSE);
        return 0;
    case WM_KILLFOCUS:
        KillTimer(window, 0);
        InvalidateRect(window, NULL, FALSE);
        return 0;
    case WM_TIMER:
        Int_At(data, kEditBlink) ^= 1;
        InvalidateRect(window, NULL, FALSE);
        return 0;
    case WM_PAINT: {
        RECT area;
        GetRectangle(window, &area);
        Rect a = Rect_Of(area);
        CopyDimmedBackground(a, window, data->ValueC8);
        if (!Parent_Is_Combo(window))
            Draw_Frame(AlternateSurface, a, kControlFrame, -1);
        BitFont *font = data->Font;
        // The shown text: from the scroll position, the caret in sight.
        wchar_t shown[0x200];
        int count = length < 0x1FF ? length : 0x1FF;
        bool password = (Int_At(data, kEditStyle) & ES_PASSWORD) != 0;
        for (int i = 0; i < count; i++)
            shown[i] = password ? '*' : data->Text[i];
        shown[count] = 0;
        int scroll = Int_At(data, kEditScroll);
        if (caret < scroll + 5)
            scroll = caret - 5 > 0 ? caret - 5 : 0;
        if (scroll > count)
            scroll = count;
        if (font != 0) {
            for (;;) {
                wchar_t saved = shown[caret < count ? caret : count];
                shown[caret < count ? caret : count] = 0;
                int width = font->Get_Text_Width(shown + scroll);
                shown[caret < count ? caret : count] = saved;
                if (width < a.Width - 5 || scroll >= caret)
                    break;
                scroll++;
            }
        }
        Int_At(data, kEditScroll) = scroll;
        RECT text = Make_RECT(area.left + 2, area.top, area.right, area.bottom);
        Draw_Text(shown + scroll, text, font, TextColor, 4);
        if (GetFocus() == window && Int_At(data, kEditBlink) == 0 && font != 0) {
            wchar_t saved = shown[caret];
            shown[caret] = 0;
            int x = area.left + 2 + font->Get_Text_Width(shown + scroll);
            shown[caret] = saved;
            if (x < area.right)
                AlternateSurface->Fill_Rect(Make_Rect(x, a.Y + 2, 1, a.Height - 4), Pixel_Of(CaretColor));
        }
        ValidateRect(window, NULL);
        return 0;
    }
    default:
        return DefWindowProcA(window, message, wparam, lparam);
    }

    Int_At(data, kEditCaret) = caret;
    if (changed)
        Edit_Changed(window);
    if (repaint) {
        if (Parent_Is_Combo(window))
            InvalidateRect(GetParent(window), NULL, FALSE);
        InvalidateRect(window, NULL, FALSE);
    }
    return result;
}

// game.exe 0x005EAD00
LRESULT CALLBACK OwnerDraw::New_Edit_Window_Proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    return DefWindowProcA(window, message, wparam, lparam);
}
