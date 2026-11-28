// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// Host test of the reconstructed BitFont and text print functions
// (tests/font/run.sh): mounts LANGUAGE.MIX, RA2.MIX and LOCAL.MIX as the
// start-up does, creates BitText (which loads GAME.FNT through the MIX
// archives), prints test strings into an 800x600 16-bit BSurface with
// Fancy_Text_Print_Wide (colour 0xFFFF, TPF_TEXT = 0x16) and writes it as
// PPM; then draws the title screen's three texts the way Init.cpp's title
// (0x00516560) places them into a second surface. Prints only numbers
// (header fields, widths, positions); compare.py checks them and the
// pictures against an independent Python renderer and the Windows
// screenshot. This file is UTF-8 (run.sh compiles it so).
//
//   font_test GAME_EXE OUTDIR [TITLE_HEX...]   (RA2_ROOT = the install)
//
// TITLE_HEX: the title strings (TXT_COPYRIGHT, GUI:WWBrand,
// GUI:LoadingEx) as hex UTF-16 code units, read by compare.py from the
// user's ra2.csf.

#include "Bitfont.h"
#include "Dialog.h"
#include "Ini.h"
#include "Mixfile.h"
#include "Pk.h"
#include "Ramfile.h"
#include "Surface.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// Bit_Blit is defined with the blitters (another file, not linked here);
// XSurface's Copy_From references it. Weak, so a real one wins.
__attribute__((weak)) bool Bit_Blit(Surface &, Rect const &, Surface &, Rect const &, Blitter &)
{
    return false;
}
__attribute__((weak)) bool Bit_Blit(Surface &, Rect const &, Rect const &, Surface &, Rect const &,
                                    Rect const &, Blitter &)
{
    return false;
}

// As tests/wwlib/wwlib_test.cpp: the [PublicKey] text from the user's exe.
static bool Load_Key(char const *exe, PKey &key)
{
    FILE *f = fopen(exe, "rb");
    if (f == 0) return false;
    fseek(f, 0, SEEK_END);
    long len = ftell(f);
    fseek(f, 0, SEEK_SET);
    char *image = (char *)malloc((size_t)len + 1);
    if (fread(image, 1, (size_t)len, f) != (size_t)len) {
        fclose(f);
        free(image);
        return false;
    }
    fclose(f);
    image[len] = '\0';
    char *start = 0;
    for (long i = 0; i + 12 < len; i++) {
        if (memcmp(image + i, "[PublicKey]\n", 12) == 0) {
            start = image + i;
            break;
        }
    }
    if (start == 0) {
        free(image);
        return false;
    }
    RAMFileClass ram(start, (int)strlen(start));
    INIClass ini;
    ini.Load(ram, false);
    key = ini.Get_PKey(true);
    free(image);
    return true;
}

static bool Write_PPM(Surface &surface, char const *path)
{
    FILE *f = fopen(path, "wb");
    if (f == 0) return false;
    int w = surface.Get_Width();
    int h = surface.Get_Height();
    fprintf(f, "P6\n%d %d\n255\n", w, h);
    unsigned char *base = (unsigned char *)surface.Lock(0, 0);
    int pitch = surface.Get_Pitch();
    unsigned char *row = (unsigned char *)malloc((size_t)w * 3);
    for (int y = 0; y < h; y++) {
        unsigned short const *src = (unsigned short const *)(base + y * pitch);
        for (int x = 0; x < w; x++) {
            unsigned v = src[x];
            unsigned r = (v >> 11) & 31, g = (v >> 5) & 63, b = v & 31;
            row[3 * x] = (unsigned char)((r << 3) | (r >> 2));
            row[3 * x + 1] = (unsigned char)((g << 2) | (g >> 4));
            row[3 * x + 2] = (unsigned char)((b << 3) | (b >> 2));
        }
        fwrite(row, 1, (size_t)w * 3, f);
    }
    surface.Unlock();
    free(row);
    fclose(f);
    return true;
}

static wchar_t *From_Hex(char const *hex)
{
    size_t n = strlen(hex) / 4;
    wchar_t *text = new wchar_t[n + 1];
    for (size_t i = 0; i < n; i++) {
        char unit[5];
        memcpy(unit, hex + 4 * i, 4);
        unit[4] = '\0';
        text[i] = (wchar_t)strtoul(unit, 0, 16);
    }
    text[n] = 0;
    return text;
}

static void Print_Width(char const *label, wchar_t const *text, int maxwidth)
{
    int w = -1, h = -1;
    bool ok = BitFont::Instance->GetTextDimension(text, &w, &h, maxwidth);
    printf("DIM %s %d %d %d %d %d\n", label, maxwidth, ok ? 1 : 0, w, h,
           BitFont::Instance->Get_Text_Width(text, maxwidth));
}

int main(int argc, char **argv)
{
    if (argc < 3) {
        fprintf(stderr, "usage: font_test GAME_EXE OUTDIR [TITLE_HEX...]\n");
        return 2;
    }
    if (sizeof(wchar_t) != 2) {
        fprintf(stderr, "wchar_t must be 16-bit (-fshort-wchar)\n");
        return 2;
    }
    PKey key;
    if (!Load_Key(argv[1], key)) {
        fprintf(stderr, "no public key\n");
        return 1;
    }
    // Init_Bootstrap_Mixfiles order (0x00515C90).
    new MixFileClass("LANGUAGE.MIX", &key);
    new MixFileClass("RA2.MIX", &key);
    new MixFileClass("LOCAL.MIX", &key);

    // Init_Game 0x005117D1.
    BitText::Instance = new BitText;
    BitFont *font = Font_Ptr(TPF_TEXT);
    if (font == 0 || font->Get_Data() == 0) {
        printf("FONT missing\n");
        return 1;
    }
    BitFont::InternalData const *d = font->Get_Data();
    printf("FONT %d %d %d %d %d %d %d\n", d->FontWidth, d->Stride, d->FontHeight, d->LineHeight,
           d->Count, d->SymbolDataSize, d->ValidSymbolCount);

    wchar_t const *s1 = L"Wird geladen...";
    wchar_t const *s2 = L"0123456789 ÄÖÜäöüß";
    wchar_t const *s3 = L"Tab\tstop, line\r\nbreak and a long line that wraps at sixty pixels";
    wchar_t const *s4 = L"Missing \x0001\xFFFF glyphs";
    Print_Width("s1", s1, 0);
    Print_Width("s2", s2, 0);
    Print_Width("s3", s3, 0);
    Print_Width("s3", s3, 60);
    Print_Width("s4", s4, 0);

    Rect window = Make_Rect(0, 0, 800, 600);
    BSurface surface(800, 600, 2);
    surface.Fill(0);
    Point2D p1 = {10, 10};
    Point2D p2 = {10, 40};
    Point2D p3 = {790, 80};  // right-aligned, runs past nothing
    Point2D p4 = {-20, 590}; // clipped left and bottom
    Point2D p5 = {400, 120}; // centred, through the format path
    Point2D r;
    r = Fancy_Text_Print_Wide(s1, &surface, window, p1, 0xFFFF, 0, TPF_TEXT);
    printf("AT s1 %d %d\n", r.X, r.Y);
    r = Fancy_Text_Print_Wide(s2, &surface, window, p2, 0xFFFF, 0, TPF_TEXT);
    printf("AT s2 %d %d\n", r.X, r.Y);
    r = Fancy_Text_Print_Wide(s2, &surface, window, p3, 0xFFFF, 0, (TextPrintType)(TPF_TEXT | TPF_RIGHT));
    printf("AT s2r %d %d\n", r.X, r.Y);
    r = Fancy_Text_Print_Wide(s1, &surface, window, p4, 0xFFFF, 0, TPF_TEXT);
    printf("AT s1c %d %d\n", r.X, r.Y);
    r = Fancy_Text_Print_Wide(L"%s %d%%", &surface, window, p5, 0xFFFF, 0,
                              (TextPrintType)(TPF_TEXT | TPF_CENTER), L"Wird", 42);
    printf("AT fmt %d %d\n", r.X, r.Y);

    char path[1024];
    snprintf(path, sizeof(path), "%s/font_test.ppm", argv[2]);
    if (!Write_PPM(surface, path)) {
        fprintf(stderr, "cannot write %s\n", path);
        return 1;
    }

    if (argc >= 6) {
        // The title screen's texts (0x00516560, after the background).
        wchar_t *copyright = From_Hex(argv[3]);
        wchar_t *brand = From_Hex(argv[4]);
        wchar_t *loading = From_Hex(argv[5]);
        BSurface title(800, 600, 2);
        title.Fill(0);
        int width = 800, height = 600;
        Rect area = Make_Rect(0, 0, width, height);
        BitFont *f = Font_Ptr(TPF_TEXT);
        Point2D at;
        at.X = 0;
        at.Y = height - 60;
        if (f != 0)
            at.X = width - f->Get_Text_Width(copyright, 0) - 50;
        r = Fancy_Text_Print_Wide(copyright, &title, area, at, 0xFFFF, 0, TPF_TEXT);
        printf("TITLE copyright %d %d\n", r.X, r.Y);
        if (f != 0) {
            at.X = width - f->Get_Text_Width(brand, 0) - 50;
            at.Y = at.Y + f->Get_Line_Height() + 3;
        }
        r = Fancy_Text_Print_Wide(brand, &title, area, at, 0xFFFF, 0, TPF_TEXT);
        printf("TITLE brand %d %d\n", r.X, r.Y);
        at.X = 10;
        at.Y = 10;
        r = Fancy_Text_Print_Wide(loading, &title, area, at, 0xFFFF, 0, TPF_TEXT);
        printf("TITLE loading %d %d\n", r.X, r.Y);
        snprintf(path, sizeof(path), "%s/font_title.ppm", argv[2]);
        if (!Write_PPM(title, path)) {
            fprintf(stderr, "cannot write %s\n", path);
            return 1;
        }
        delete[] copyright;
        delete[] brand;
        delete[] loading;
    }

    delete BitText::Instance;
    BitText::Instance = 0;
    printf("DONE %d\n", BitFont::Instance == 0 ? 1 : 0);
    return 0;
}
