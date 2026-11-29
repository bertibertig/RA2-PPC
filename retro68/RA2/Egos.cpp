// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// Egos.CPP of game.exe 1.006 (assert path D:\Ra2\Egos.CPP): the credits
// ("Team ansehen" in Videos & Team). CREDITS.TXT is laid out into lines
// (EgoClass, 0x10 bytes: text, x, y, flags) that scroll up two pixels a
// frame over black, faded in and out at the top and bottom edges, while
// the CREDITS theme plays; Escape ends them. The descendant of RA1's
// EGOS.CPP (Show_Who_Was_Responsible); the code here follows game.exe.
// docs/findings.md "Message box and Videos & Team (m3.6)".

#include "Egos.h"

#include <string.h>

#include "Ccfile.h"
#include "Dsurface.h"
#include "Externs.h"
#include "Gscreen.h"
#include "Keyboard.h"
#include "Options.h"
#include "Ownrdraw.h"
#include "Stringtable.h"
#include "Theme.h"
#include "Video.h"
#include "Wwmous.h"
#include "ra2_platform.h"

namespace {

// EgoClass (0x10 bytes). Flags (from the column the text starts in):
// 0x100 centred, 0x200 right-aligned; 0x20/0x80 and 0x48 are kept as the
// exe sets them but the drawing only reads 0x100/0x200.
struct EgoClass {
    wchar_t *Text;  // +0x00
    int X;          // +0x04 always 0
    int Y;          // +0x08 screen line
    int Flags;      // +0x0C
};

// DynamicVectorClass<EgoClass *> 0x00855930 (items 0x00855934, count
// 0x00855940).
EgoClass **Egos = 0;
int EgoCount = 0;
int EgoCapacity = 0;

void Add_Ego(EgoClass *ego)
{
    if (EgoCount >= EgoCapacity) {
        int capacity = EgoCapacity + 64;
        EgoClass **items = new EgoClass *[capacity];
        for (int i = 0; i < EgoCount; i++)
            items[i] = Egos[i];
        delete[] Egos;
        Egos = items;
        EgoCapacity = capacity;
    }
    Egos[EgoCount++] = ego;
}

void Delete_Ego(int index)
{
    EgoClass *ego = Egos[index];
    if (ego != 0) {
        delete[] ego->Text;
        delete ego;
    }
    if (index < EgoCount) {
        EgoCount--;
        for (int i = index; i < EgoCount; i++)
            Egos[i] = Egos[i + 1];
    }
}

DSurface *CreditSurface = 0;  // 0x00853118

// wcslen of the exe's 16-bit wide strings.
int Wide_Length(wchar_t const *text)
{
    int length = 0;
    while (text[length] != 0)
        length++;
    return length;
}

// 0x0085311C: the text of one line widened, labels replaced.
wchar_t LineBuffer[512];

int Timer_Now(void)
{
    return (int)(timeGetTime() >> 4);  // the system timer 0x00839980
}

const int TicksPerFrame = 2;  // 0x007D6430

// game.exe 0x004B3690 (inferred name EgoClass::Render): drawn when it is
// near the bottom (entering) or near the top (leaving), or everywhere
// after a focus change.
void Render(EgoClass const *ego, bool refresh)
{
    int y = ego->Y;
    bool bottom = y < TempSurface->Get_Height() && y > TempSurface->Get_Height() - 0x34;
    bool top = y >= -0x10 && y <= 0x20;
    if (!bottom && !top && !refresh)
        return;
    Rect rect = Make_Rect((VideoWidth - 0x208) / 2, y, 0x208, VideoHeight);
    int align = 0;
    if (ego->Flags & 0x100)
        align = 1;
    else if (ego->Flags & 0x200)
        align = 4;
    if (!GameInFocus)
        return;
    OwnerDraw::PrintTextFixedLength(0x80FFFF, 0, rect, ego->Text, (int)Wide_Length(ego->Text), align, 0, CreditSurface, 0);
}

// The fade of 0x004B3E82..0x004B4034: rows 0..31 from the top and from
// the bottom of the credit surface darkened, row 0 to black, each next
// row 8/256 brighter.
void Fade_Edges(void)
{
    unsigned short *bits = (unsigned short *)CreditSurface->Lock(0, 0);
    if (bits == 0)
        return;
    int pitch = CreditSurface->Get_Pitch() / 2;
    // 0x00A763DC..0x00A763E0: the channel masks of the pixel format.
    unsigned short mask1 = (unsigned short)((0xFFu >> DSurface_RedRight) << DSurface_RedLeft);
    unsigned short mask2 = (unsigned short)((0xFFu >> DSurface_GreenRight) << DSurface_GreenLeft);
    unsigned short mask3 = (unsigned short)((0xFFu >> DSurface_BlueRight) << DSurface_BlueLeft);
    int row = 0;
    for (int level = 0x100; level > 0; level -= 8, row++) {
        int alpha = level > 0xFE ? 0xFF : level;
        unsigned weight = 0xFF - (alpha & 0xFF);
        unsigned short *upper = bits + row * pitch;
        unsigned short *lower = bits + (VideoHeight - row - 1) * pitch;
        for (int x = 0; x < VideoWidth; x++) {
            unsigned p = upper[x];
            upper[x] = (unsigned short)(((((p & mask1) * weight) >> 8) & mask1) |
                                        ((((p & mask2) * weight) >> 8) & mask2) | (((p & mask3) * weight) >> 8));
            p = lower[x];
            lower[x] = (unsigned short)(((((p & mask1) * weight) >> 8) & mask1) |
                                        ((((p & mask2) * weight) >> 8) & mask2) | (((p & mask3) * weight) >> 8));
        }
    }
    CreditSurface->Unlock();
}

// Lay out the file's text (0x004B38C2..0x004B3BC2): columns count spaces
// (a tab to the next multiple of 8), CR ends a line (16 pixels), LF is
// ignored; a run of text ends at a tab, CR, LF, a double space or the end
// of the file (the run at the very end is dropped). {Label} is replaced
// by the label's string (blanks inside the braces dropped).
void Lay_Out(char *text, int size)
{
    int column = 0;
    int line = 0;
    // The exe keeps the last line as a float that starts as NaN; its
    // integer (0x80000000) makes the first difference overflow, so the
    // first run counts as close to the one before.
    bool first = true;
    int lastline = 0;
    int y = HiddenSurface->Get_Height() + 2;
    char *cursor = text;
    int left = size;
    while (left > 0) {
        char *next = cursor + 1;
        int rest = left - 1;
        char ch = *cursor;
        if (ch == '\t') {
            column = (column + 8) & ~7;
        } else if (ch == '\n') {
        } else if (ch == '\r') {
            line++;
            y += 0x10;
            column = 0;
        } else if (ch == ' ') {
            column++;
        } else {
            // One run of text.
            char *end = cursor;
            char previous = *cursor;
            char last;
            bool done = false;
            char *limit = next + rest;  // the end of the file
            do {
                last = *end;
                end++;
                if (last == '\t' || last == '\n' || last == '\r' || (last == ' ' && previous == ' '))
                    done = true;
                if (end >= limit)
                    done = true;
                previous = last;
            } while (!done);
            if (end < limit) {
                char *stop = end;
                if (end[-2] == ' ')
                    stop = end - 1;
                int flags = 0x48;
                if (column >= 4 && column <= 7)
                    flags = 0x148;
                else if (column > 8)
                    flags = 0x248;
                if (column < 4 || column > 7 || first || line - lastline < 2)
                    flags |= 0x20;
                else
                    flags |= 0x80;
                lastline = line;
                first = false;
                char saved = stop[-1];
                stop[-1] = 0;

                // Widen, with the labels.
                wchar_t *out = LineBuffer;
                wchar_t *outend = LineBuffer + (sizeof(LineBuffer) / sizeof(LineBuffer[0])) - 1;
                char const *in = cursor;
                while (*in != 0) {
                    if (*in == '{') {
                        in++;
                        char const *start = in;
                        unsigned count = 0;
                        while (*in != 0 && *in != '}') {
                            in++;
                            count++;
                        }
                        wchar_t const *string;
                        // Only a good label skips its closing brace.
                        if (count == 0) {
                            string = L"{Missing Label}";  // 0x007D64D4
                        } else if (count < 0x20) {
                            char label[0x20];
                            char *to = label;
                            for (char const *from = start; from < in; from++)
                                if (*from != ' ' && *from != '\t')
                                    *to++ = *from;
                            *to = 0;
                            string = StringTable::LoadString(label, 0, "D:\\Ra2\\Egos.CPP", 0x11C);
                            if (*in == '}')
                                in++;
                        } else {
                            string = L"{Bad Label}";  // 0x007D64BC
                        }
                        while (string != 0 && *string != 0 && out < outend)
                            *out++ = *string++;
                    } else {
                        if (out < outend)
                            *out++ = (unsigned char)*in;
                        in++;
                    }
                }
                *out = 0;
                EgoClass *ego = new EgoClass;
                ego->X = 0;
                ego->Y = y;
                ego->Flags = flags;
                ego->Text = new wchar_t[Wide_Length(LineBuffer) + 1];
                memcpy(ego->Text, LineBuffer, (Wide_Length(LineBuffer) + 1) * sizeof(wchar_t));
                Add_Ego(ego);

                column += (int)(stop - cursor);
                stop[-1] = saved;
                rest -= (int)(stop - next);
                next = stop;
                if (last == '\r') {
                    line++;
                    y += 0x10;
                    column = 0;
                } else if (last == '\t') {
                    column = (column + 7) & ~7;
                }
            }
        }
        cursor = next;
        left = rest;
    }
}

// The waits of the loops: until the frame's time or a key.
void Wait_For_Frame(int start, int frame)
{
    while (Timer_Now() - start < TicksPerFrame * frame && WWKeyboard->Check() == 0) {
        // Port only: the main window is gone.
        if (MainWindow == NULL)
            return;
        Sleep(1);
    }
}

} // namespace

// game.exe 0x004B37C0 (inferred name Show_Credits, RA1's
// Show_Who_Was_Responsible). Port differences: the text colour scheme
// pointer 0x007D83B4 ("Green" for the credits, "Blue" after) and the
// " " print of 0x00497B40 at the start, which draws nothing, are left
// out.
void Show_Credits(void)
{
    TempSurface = AlternateSurface;
    CCFileClass file("CREDITS.TXT");
    if (!file.Is_Available()) {
        RA2Log("Show_Credits: no CREDITS.TXT");
        return;
    }
    int size = (int)file.Size();
    char *text = new char[size + 1];
    file.Read(text, size);
    text[size] = 0;
    Lay_Out(text, size);
    RA2Log("Show_Credits: %d lines", EgoCount);

    Theme.Stop(false);
    HiddenSurface->Fill(0);
    GScreenClass::DoBlit(true, HiddenSurface, 0);
    CreditSurface = new DSurface(ScreenRect.Width, ScreenRect.Height, false);
    CreditSurface->Copy_From(*HiddenSurface, false, true);
    WWKeyboard->Clear();
    float volume = Options.ScoreVolume;
    TempSurface = HiddenSurface;
    if (volume == 0.0f)
        Options.Set_Score_Volume(0.4f, false);
    Theme.Queue(Theme.Find_Index("CREDITS"));
    int start = Timer_Now();
    int frame = 0;
    int counter = 0;
    int stage = 0;
    bool refresh = false;
    WWMouse->Hide_Mouse();

    if (EgoCount != 0) {
        Rect top = Make_Rect(0, 0, VideoWidth, 0x22);
        Rect bottom = Make_Rect(0, VideoHeight - 0x22, VideoWidth, 0x22);
        Rect from = Make_Rect(0, 0x22, VideoWidth, VideoHeight - 0x42);
        Rect to = Make_Rect(0, 0x20, VideoWidth, VideoHeight - 0x42);
        for (;;) {
            frame++;
            if (FocusChanged) {
                FocusChanged = false;
                refresh = true;
                if (!Windowed) {
                    PrimarySurface->Fill(0);
                    CreditSurface->Fill(0);
                }
                WWMouse->Show_Mouse();
                WWMouse->Hide_Mouse();
            }
            counter++;
            if (counter > 200 && stage < 0x10) {
                stage++;
                counter = 0;
            }
            // Up two pixels; the first line past the top goes.
            for (int i = EgoCount - 1; i >= 0; i--) {
                Egos[i]->Y -= 2;
                if (Egos[i]->Y < -0x14) {
                    Delete_Ego(i);
                    break;
                }
            }
            CreditSurface->Fill_Rect(top, 0);
            CreditSurface->Fill_Rect(bottom, 0);
            for (int i = EgoCount - 1; i >= 0; i--)
                Render(Egos[i], refresh);
            Fade_Edges();
            if (GameInFocus) {
                if (refresh) {
                    PrimarySurface->Copy_From(*CreditSurface, false, true);
                } else {
                    PrimarySurface->Copy_From(top, *CreditSurface, top, false, true);
                    PrimarySurface->Copy_From(to, *PrimarySurface, from, false, true);
                    PrimarySurface->Copy_From(bottom, *CreditSurface, bottom, false, true);
                }
            }
            refresh = false;
            Call_Back();
            Wait_For_Frame(start, frame);
            if (WWKeyboard->Check() != 0 && WWKeyboard->Get() == 0x1B)
                break;
            if (EgoCount == 0)
                break;
            // Port only: the window is gone.
            if (MainWindow == NULL)
                break;
        }
    }
    // The music's tail (0x004B4139): about 38 more frames.
    if (counter <= 0xBB) {
        do {
            if (counter < 0x96 && counter > 0x2F)
                counter = 0x96;
            frame++;
            counter++;
            Call_Back();
            Wait_For_Frame(start, frame);
            if (MainWindow == NULL)
                break;
        } while (counter <= 0xBB);
    }

    HiddenSurface->Fill(0);
    GScreenClass::DoBlit(true, HiddenSurface, 0);
    WWMouse->Show_Mouse();
    Theme.Stop(false);
    Options.Set_Score_Volume(volume, false);
    delete CreditSurface;
    CreditSurface = 0;
    delete[] text;
    while (EgoCount > 0)
        Delete_Ego(0);
    delete[] Egos;
    Egos = 0;
    EgoCapacity = 0;
}
