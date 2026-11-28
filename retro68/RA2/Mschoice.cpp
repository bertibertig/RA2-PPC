// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// WWMessageBox (Mschoice.h). Stub: the box is a popup dialog with the
// style-2 art (PUDLGBGN/A/S.SHP), a picture and owner-drawn buttons,
// none of which the owner-draw layer draws yet; until then the stub logs
// the question and answers with the first button.

#include "Mschoice.h"

#include "ra2_platform.h"

static void Narrow(wchar_t const *text, char *out, int size)
{
    int i = 0;
    for (; text != 0 && text[i] != 0 && i < size - 1; i++)
        out[i] = text[i] < 0x100 ? (char)text[i] : '?';
    out[i] = 0;
}

static bool Present(wchar_t const *text)
{
    return text != 0 && text[0] != 0;
}

// game.exe 0x005B46B0. Stub (see above). The exe: remembers the mouse's
// hide count; Draw_Shell_Background(NULL, true); BeginDialog(0xCE with
// one button, 0x120 with two, 0x121 with three; procedure 0x005B48C0);
// DWL_USER = &result (-1); the text into 0x5B0 and the buttons into 0x5AE,
// 2 (IDCANCEL) and 0x5AF through 0x4B2;
// FocusOnWindow; shows the mouse; UI::Updated (and 0x00517370 unless
// 0x00A40958) until the procedure sets the result (at once 0 without
// buttons); EndDialog; hides the mouse back to its count.
int WWMessageBox::Process(wchar_t const *text, wchar_t const *button1, wchar_t const *button2,
                          wchar_t const *button3, int unused)
{
    (void)unused;
    char question[256], first[64], second[64], third[64];
    Narrow(text, question, sizeof(question));
    Narrow(button1, first, sizeof(first));
    Narrow(button2, second, sizeof(second));
    Narrow(button3, third, sizeof(third));
    int id = Present(button3) ? 0x121 : Present(button2) ? 0x120 : 0xCE;
    RA2Log("unported: WWMessageBox 0x005B46B0 (dialog 0x%X) \"%s\" [%s] [%s] [%s]: answering \"%s\"", id,
           question, first, second, third, first);
    return 0;
}
