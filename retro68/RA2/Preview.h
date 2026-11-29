// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// PreviewClass of game.exe 1.006 (YRpp name; functions next to Power.CPP,
// 0x0061D430..0x0061E490): the small picture of a multiplayer map that
// the skirmish setup and the map choice show. The map file carries it in
// [Preview] Size= and [PreviewPack] (base64 of LZO blocks of 24-bit RGB);
// the start positions are part of the picture.

#ifndef RA2_PREVIEW_H
#define RA2_PREVIEW_H

#include <windows.h>

class CCINIClass;
class DSurface;

class PreviewClass
{
public:
    PreviewClass(void) : Image(0) {}   // game.exe 0x0061D430
    ~PreviewClass(void);               // game.exe 0x0061D440

    // game.exe 0x0061E2A0 (YRpp ReadPreview): the map's text up to its
    // [Map] section (the exe tries the first 25, 50, 75 and 100 percent
    // of the file) parsed as INI, then Read_INI.
    bool Read_Preview(char const *filename);
    // game.exe 0x0061DED0 (inferred name): the picture from [Preview] and
    // [PreviewPack] into a new surface in the primary's format.
    bool Read_INI(CCINIClass &ini);
    // game.exe 0x0061D460 (inferred name, __thiscall preview, dialog):
    // the picture scaled into control 0x468 of `dialog` on the Alternate
    // surface, centred on black.
    void Draw(HWND dialog);

    DSurface *Image;                   // +0x00
};

extern PreviewClass *MapPreview;      // 0x00A72CE8

#endif
