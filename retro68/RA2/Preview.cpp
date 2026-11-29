// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// PreviewClass of game.exe 1.006 (see Preview.h).

#include "Preview.h"

#include <stdio.h>
#include <string.h>

#include "Ccfile.h"
#include "Ccini.h"
#include "Dsurface.h"
#include "Externs.h"
#include "Lzostraw.h"
#include "Ownrdraw.h"
#include "Xstraw.h"
#include "ra2_platform.h"

PreviewClass *MapPreview = 0;

PreviewClass::~PreviewClass(void)
{
    delete Image;
    Image = 0;
}

bool PreviewClass::Read_Preview(char const *filename)
{
    CCFileClass file(filename);
    if (!file.Is_Available() || !file.Open())
        return false;
    int size = (int)file.Size();
    char *text = 0;
    for (int percent = 25; percent <= 100; percent += 25) {
        int length = (size * percent) / 100;
        delete[] text;
        text = new char[length + 1];
        file.Seek(0, SEEK_SET);
        file.Read(text, length);
        text[length] = 0;
        char *map = strstr(text, "[Map]");
        if (map != 0) {
            *map = 0;
            BufferStraw straw(text, (int)(map - text) - 1);
            CCINIClass ini;
            ini.Load(straw, false);
            bool ok = Read_INI(ini);
            delete[] text;
            return ok;
        }
    }
    delete[] text;
    return false;
}

// The rectangle "x,y,w,h" of an entry (game.exe 0x0050DD50, INIClass::
// Get_Rect).
static void Get_Rect(CCINIClass &ini, char const *section, char const *entry, int rect[4])
{
    char value[0x80];
    if (ini.Get_String(section, entry, "", value, sizeof(value)) == 0)
        return;
    sscanf(value, "%d,%d,%d,%d", &rect[0], &rect[1], &rect[2], &rect[3]);
}

bool PreviewClass::Read_INI(CCINIClass &ini)
{
    delete Image;
    Image = 0;
    int size[4] = {0, 0, 0, 0};
    Get_Rect(ini, "Preview", "Size", size);
    int width = size[2];
    int height = size[3];
    if (width <= 0 || height <= 0)
        return true;
    Image = new DSurface(width, height, false);
    Image->Fill(0);
    // The exe decodes into the Alternate surface's memory (its width x height
    // x bytes per pixel); the port uses a buffer of the same size.
    int room = AlternateSurface != 0
                   ? AlternateSurface->Get_Width() * AlternateSurface->Get_Height() * AlternateSurface->Get_Bytes_Per_Pixel()
                   : width * height * 3 * 2;
    unsigned char *packed = new unsigned char[room];
    int length = ini.Get_UUBlock("PreviewPack", packed, room);
    if (length > 0) {
        BufferStraw source(packed, length);
        LZOStraw lzo(LZOStraw::DECOMPRESS, 0x2000);
        lzo.Get_From(source);
        unsigned short *pixels = (unsigned short *)Image->Lock(0, 0);
        int pitch = Image->Get_Pitch() / 2;
        bool ok = pixels != 0;
        for (int y = 0; ok && y < height; y++)
            for (int x = 0; x < width; x++) {
                unsigned char rgb[3];
                if (lzo.Get(rgb, 3) != 3) {
                    ok = false;
                    break;
                }
                // The primary's format (Put_Pixel of the exe with the
                // shifts 0x00852FB8..).
                pixels[y * pitch + x] = OwnerDraw::Pixel_Of(rgb[0] | rgb[1] << 8 | rgb[2] << 16);
            }
        if (pixels != 0)
            Image->Unlock();
        delete[] packed;
        return ok;
    }
    delete[] packed;
    return true;
}

void PreviewClass::Draw(HWND dialog)
{
    ValidateRect(dialog, NULL);
    if (Image == 0)
        return;
    RECT ltrb;
    if (!OwnerDraw::GetRectangle(GetDlgItem(dialog, 0x468), &ltrb))
        return;
    Rect area = Make_Rect(ltrb.left, ltrb.top, ltrb.right - ltrb.left, ltrb.bottom - ltrb.top);
    Rect image = Image->Get_Rect();
    int scale = (area.Height * 1000) / image.Height;
    int across = (area.Width * 1000) / image.Width;
    if (scale < across)
        across = scale;
    scale = across;
    int width = image.Width * scale;
    int height = image.Height * scale;
    Rect dest = Make_Rect(area.Width / 2 - width / 2000 + area.X, area.Height / 2 - height / 2000 + area.Y,
                          width / 1000, height / 1000);
    AlternateSurface->Fill_Rect(area, 0);
    AlternateSurface->Copy_From(dest, *Image, Image->Get_Rect());
}
