// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// WWMessageBox of game.exe 1.006 (file name from the module map:
// MSChoice.cpp; class name YRpp's). docs/findings.md "Front-end dialogs".

#ifndef RA2_MSCHOICE_H
#define RA2_MSCHOICE_H

class WWMessageBox
{
public:
    WWMessageBox(char const *caption) : Caption(caption) {}

    // game.exe 0x005B46B0 (__thiscall; ret 0x14): show `text` with up to
    // three buttons (NULL or empty: none) and wait for one; returns the
    // button's index (0 first). Template 0xCE (one button), 0x120 (two),
    // 0x121 (three); the procedure is 0x005B48C0. The last argument is
    // not read by the reconstructed part.
    int Process(wchar_t const *text, wchar_t const *button1, wchar_t const *button2,
                wchar_t const *button3, int unused);

private:
    char const *Caption;  // +0x00 (" " at the exit question)
};

#endif
