// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// BitFont and BitText of game.exe 1.006 (Bitfont.h), reconstructed from
// the exe. The font file is read field by field (little-endian, see
// re/formats/fnt.md); the code-point table is converted to native order
// once after loading, the glyph bitmaps are bytes. Drawing writes 16-bit
// pixels only, as in the exe (the game's surfaces are all 16-bit).

#include "Bitfont.h"

#include "Ccfile.h"
#include "Dsurface.h"
#include "Surface.h"
#include "Wwendian.h"
#include "ra2_platform.h"
#include "Dirtyrec.h"  // port (Phase 8 spike): render_dirty

#include <stdlib.h>
#include <string.h>

BitFont *BitFont::Instance = 0;  // 0x0084E9E8
BitText *BitText::Instance = 0;  // 0x0084E9D0

enum
{
    FONT_MAGIC_FONT = 0x546E6F66,  // "fonT": header, full table, glyphs
    FONT_MAGIC_RANGES = 0x744E6F46,  // "FoNt": header, code ranges, glyphs
    FONT_TABLE_ENTRIES = 0x10000,
    FONT_TABLE_BYTES = FONT_TABLE_ENTRIES * 2
};

// game.exe 0x00432000
bool LTRB_Intersect(LTRBRect &out, LTRBRect const &a, LTRBRect const &b)
{
    if (b.Bottom < a.Top || a.Bottom < b.Top || b.Right < a.Left || a.Right < b.Left) {
        out.Left = 0;
        out.Top = 0;
        out.Right = -1;
        out.Bottom = -1;
        return false;
    }
    out = a;
    if (out.Top < b.Top)
        out.Top = b.Top;
    if (out.Left < b.Left)
        out.Left = b.Left;
    if (b.Bottom < out.Bottom)
        out.Bottom = b.Bottom;
    if (b.Right < out.Right)
        out.Right = b.Right;
    return true;
}

// game.exe 0x00431150
BitFont::InternalData *BitFont::InternalData::Load(char const *filename)
{
    CCFileClass *file = new CCFileClass(filename);
    if (file == 0)
        return 0;

    InternalData *data = 0;
    if (!file->Is_Available(false) || !file->Open(READ)) {
        delete file;
        return 0;
    }
    data = new InternalData;
    if (data == 0) {
        delete file;
        return 0;
    }
    memset(data, 0, sizeof(*data));

    bool ok = false;
    data->SymbolTable = (unsigned short *)operator new(FONT_TABLE_BYTES);
    if (data->SymbolTable != 0) {
        memset(data->SymbolTable, 0, FONT_TABLE_BYTES);
        unsigned char header[0x24];
        bool common = false;
        if (file->Read(header, 0x1C) == 0x1C) {
            WWUInt32 magic = WW_Get_LE32(header);
            if (magic == FONT_MAGIC_FONT) {
                data->FontHeight = (int)WW_Get_LE32(header + 0x0C);
                data->LineHeight = (int)WW_Get_LE32(header + 0x10);
                data->Stride = (int)WW_Get_LE32(header + 0x08);
                data->FontWidth = (int)WW_Get_LE32(header + 0x04);
                data->SymbolDataSize = (int)WW_Get_LE32(header + 0x18);
                data->Count = (int)WW_Get_LE32(header + 0x14);
                if (file->Read(data->SymbolTable, FONT_TABLE_BYTES) == FONT_TABLE_BYTES) {
                    // The table is little-endian u16s on disk.
                    unsigned char *raw = (unsigned char *)data->SymbolTable;
                    for (int i = 0; i < FONT_TABLE_ENTRIES; i++) {
                        data->SymbolTable[i] = WW_Get_LE16(raw + 2 * i);
                    }
                    common = true;
                }
            } else if (magic == FONT_MAGIC_RANGES) {
                file->Seek(0, SEEK_SET);
                if (file->Read(header, 0x24) == 0x24) {
                    data->LineHeight = (int)WW_Get_LE32(header + 0x10);
                    data->Stride = (int)WW_Get_LE32(header + 0x08);
                    data->SymbolDataSize = (int)WW_Get_LE32(header + 0x18);
                    data->FontHeight = (int)WW_Get_LE32(header + 0x0C);
                    data->FontWidth = (int)WW_Get_LE32(header + 0x04);
                    unsigned ranges = WW_Get_LE32(header + 0x14);
                    unsigned char *list = (unsigned char *)malloc(ranges * 12);
                    if (list != 0) {
                        file->Seek((long)WW_Get_LE32(header + 0x1C), SEEK_SET);
                        if (file->Read(list, (long)(ranges * 12)) == (long)(ranges * 12)) {
                            data->Count = 0;
                            // {u32 glyph index before the first, u32 first
                            // code, u32 last code}; only the low half of the
                            // index is used.
                            for (unsigned r = 0; r < ranges; r++) {
                                unsigned char const *range = list + 12 * r;
                                unsigned short index = WW_Get_LE16(range);
                                int code = (int)WW_Get_LE32(range + 4);
                                int last = (int)WW_Get_LE32(range + 8);
                                for (; code <= last; code++) {
                                    index++;
                                    // The exe does not check the range.
                                    if (code >= 0 && code < FONT_TABLE_ENTRIES)
                                        data->SymbolTable[code] = index;
                                    data->Count++;
                                }
                            }
                            free(list);
                            file->Seek((long)WW_Get_LE32(header + 0x20), SEEK_SET);
                            common = true;
                        }
                        // The exe leaks `list` when the read fails.
                    }
                }
            }
        }

        if (common) {
            unsigned size = (unsigned)(data->Count * data->SymbolDataSize);
            data->ValidSymbolCount = 0;
            for (int i = 0; i < FONT_TABLE_ENTRIES; i++) {
                if (data->SymbolTable[i] != 0)
                    data->ValidSymbolCount++;
            }
            data->Bitmaps = (unsigned char *)operator new(size);
            if (data->Bitmaps != 0 && (unsigned)file->Read(data->Bitmaps, (long)size) == size)
                ok = true;
        }
    }

    if (!ok) {
        if (data->SymbolTable != 0)
            operator delete(data->SymbolTable);
        if (data->Bitmaps != 0)
            operator delete(data->Bitmaps);
        delete data;
        data = 0;
    }
    delete file;
    return data;
}

// game.exe 0x004313C0
void BitFont::InternalData::Free(void)
{
    if (SymbolTable != 0)
        operator delete(SymbolTable);
    if (Bitmaps != 0)
        operator delete(Bitmaps);
    delete this;
}

void BitFont::Init_Fields(void)
{
    Data = 0;
    Color = 0x7FFF;
    Color2 = 0x3555;
    TabWidth = 64;
    WideSpacing = true;
    Clip = true;
    Stride = 1;
    LineHeight = 1;
    TabOrigin = 0;
    Buffer = 0;
    DefaultGlyph = 0;
    Bounds.Left = 0;
    Bounds.Top = 0;
    Bounds.Right = 0;
    Bounds.Bottom = 0;
    Spacing = 1;
}

// game.exe 0x00431040
BitFont::BitFont(char const *filename)
{
    Init_Fields();
    PitchPixels = 0;  // not set by the exe
    Unknown14 = 0;    // not set by the exe
    Data = InternalData::Load(filename);
    if (Data == 0) {
        Init_Fields();
        return;
    }
    Stride = Data->Stride;
    LineHeight = Data->LineHeight;
    Make_Default_Glyph();
}

// game.exe 0x00431100
BitFont::~BitFont(void)
{
    if (DefaultGlyph != 0)
        free(DefaultGlyph);
    if (Data != 0)
        Data->Free();
}

// game.exe 0x004313F0. As in the exe, the previous font data and default
// glyph are not freed.
bool BitFont::Load_Font(char const *filename)
{
    Data = InternalData::Load(filename);
    if (Data == 0)
        return false;
    Stride = Data->Stride;
    LineHeight = Data->LineHeight;
    Make_Default_Glyph();
    return true;
}

// The lookup the exe inlines everywhere (0x00431E80's body).
inline unsigned char const *BitFont::Glyph(unsigned code) const
{
    if (Data == 0)
        return 0;
    unsigned index = Data->SymbolTable[code & 0xFFFF];
    if (index == 0)
        return 0;
    return Data->Bitmaps + Data->SymbolDataSize * (index - 1);
}

// game.exe 0x00431E80
unsigned char const *BitFont::GetCharacterBitmap(wchar_t ch) const
{
    return Glyph((unsigned short)ch);
}

// game.exe 0x00432170
int BitFont::Get_Char_Width(wchar_t ch) const
{
    unsigned char const *glyph = Glyph((unsigned short)ch);
    return glyph != 0 ? glyph[0] : 0;
}

// game.exe 0x00431EC0
void BitFont::Make_Default_Glyph(void)
{
    unsigned char *glyph = (unsigned char *)malloc(Data->FontHeight * Data->Stride + 2);
    DefaultGlyph = glyph;
    unsigned char const *source = Glyph('X');
    if (source == 0)
        return;
    *glyph++ = *source++;
    for (unsigned row = 0; row < (unsigned)Data->FontHeight; row++) {
        for (unsigned col = 0; col < (unsigned)Data->Stride; col++) {
            *glyph++ = (unsigned char)~*source++;
        }
    }
}

// game.exe 0x00431430
unsigned short BitFont::Set_Color(unsigned short color)
{
    unsigned short old = Color;
    Color = color;
    return old;
}

// game.exe 0x00431450
bool BitFont::Set_Clip(bool clip)
{
    bool old = Clip;
    Clip = clip;
    return old;
}

// game.exe 0x00431460
void BitFont::Set_Bounds(LTRBRect const *bounds)
{
    if (bounds == 0) {
        Bounds.Bottom = 0;
        Bounds.Right = 0;
        Bounds.Top = 0;
        Bounds.Left = 0;
        return;
    }
    Bounds = *bounds;
}

// game.exe 0x004314B0
bool BitFont::GetTextDimension(wchar_t const *text, int *width, int *height, int maxwidth)
{
    if (Data == 0 || text == 0) {
        if (height != 0)
            *height = 0;
        if (width != 0)
            *width = 0;
        return false;
    }

    int lineheight = LineHeight;
    int maxx = 0;                       // widest line so far
    int x = 0;
    int count = 0;                      // glyphs on this line
    int h = lineheight;
    wchar_t const *afterspace = 0;      // the character after the last space
    int maxxatspace = 0;                // `maxx` when that space was met
    unsigned short previous = 0;
    unsigned short ch = (unsigned short)*text++;

    while (ch != 0) {
        switch (ch) {
        case 9:
            x += TabWidth;
            x -= x % TabWidth;
            break;

        case 10:
        case 13:
            if (previous != 13) {
                x = 0;
                count = 0;
                h += lineheight;
            }
            break;

        case 0x20:
            afterspace = text;
            maxxatspace = maxx;
            // fall through
        default: {
            unsigned char const *glyph = Glyph(ch);
            if (glyph == 0)
                glyph = DefaultGlyph;
            if (glyph == 0)
                break;
            count++;
            int advance = Spacing + glyph[0];
            x += advance;
            if (maxwidth == 0 || x <= maxwidth) {
                if (x > maxx)
                    maxx = x;
                break;
            }
            // Wrap: back to the last space, or move this character to the
            // next line.
            if (afterspace != 0) {
                if (count > 1) {
                    text = afterspace;
                    maxx = maxxatspace;
                }
            } else {
                if (count > 1) {
                    x -= advance;
                    text--;
                }
                if (x > maxx)
                    maxx = x;
            }
            x = 0;
            count = 0;
            h += lineheight;
            afterspace = 0;
            break;
        }
        }
        previous = ch;
        ch = (unsigned short)*text++;
    }

    if (width != 0)
        *width = maxx;
    if (height != 0)
        *height = h;
    return true;
}

// game.exe 0x00431690
int BitFont::Get_Text_Width(wchar_t const *text, int maxwidth)
{
    int width = maxwidth;
    GetTextDimension(text, &width, 0, maxwidth);
    return width;
}

// game.exe 0x004318E0
int BitFont::Blit(wchar_t ch, int x, int y, int color)
{
    unsigned short code = (unsigned short)ch;
    if (code == 9) {
        int next = x + TabWidth;
        return next - (next - TabOrigin) % TabWidth;
    }

    unsigned short pen = Color;
    if (color != -1)
        pen = (unsigned short)color;

    unsigned char const *glyph = Glyph(code);
    if (glyph == 0) {
        pen ^= 0x5555;
        glyph = DefaultGlyph;
        if (glyph == 0)
            return x;
    }
    if (Buffer == 0)
        return x;

    unsigned char const *rows = glyph + 1;
    int height = Data->FontHeight;
    int width = glyph[0];

    if (Clip) {
        LTRBRect rect;
        rect.Left = x;
        rect.Top = y;
        rect.Right = width - 1 + x;
        rect.Bottom = height - 1 + y;
        LTRBRect clip;
        if (!LTRB_Intersect(clip, rect, Bounds))
            return Spacing + width + x;

        if (rect.Left < clip.Left || clip.Right < rect.Right || rect.Top < clip.Top
            || clip.Bottom < rect.Bottom) {
            int lines = clip.Bottom - clip.Top + 1;
            rows += Stride * (clip.Top - rect.Top);
            unsigned short *line = Buffer + PitchPixels * (y + (clip.Top - rect.Top)) + x;
            for (; lines != 0; lines--) {
                unsigned char const *src = rows;
                unsigned short *dst = line;
                int px = x;
                int left = width;
                do {
                    unsigned char bits = *src++;
                    if (bits != 0) {
                        for (int b = 0; b < 8; b++) {
                            if (b != 0 && left - b < 1)
                                break;
                            if (clip.Left <= px + b && px + b <= clip.Right
                                && (bits & (0x80 >> b)) != 0)
                                dst[b] = pen;
                        }
                    }
                    left -= 8;
                    dst += 8;
                    px += 8;
                } while (left > 0);
                rows += Stride;
                line += PitchPixels;
            }
            return Spacing + width + x;
        }
    }

    unsigned short *line = Buffer + PitchPixels * y + x;
    for (int lines = height; lines != 0; lines--) {
        unsigned char const *src = rows;
        unsigned short *dst = line;
        int left = width;
        do {
            unsigned char bits = *src++;
            if (bits != 0) {
                for (int b = 0; b < 8; b++) {
                    if (b != 0 && left - b < 1)
                        break;
                    if ((bits & (0x80 >> b)) != 0)
                        dst[b] = pen;
                }
            }
            left -= 8;
            dst += 8;
        } while (left > 0);
        rows += Stride;
        line += PitchPixels;
    }
    return Spacing + width + x;
}

// game.exe 0x00431CC0
int BitFont::Print(wchar_t const *text, int x, int y, int maxchars, int fade)
{
    unsigned short saved = Color;
    // The exe reads *text unchecked; no caller passes NULL.
    if (text == 0)
        return x;
    unsigned short ch = (unsigned short)*text++;
    int index = 0;
    if (ch != 0) {
        int steps = fade - 1;
        do {
            if (fade != 0) {
                if (index >= fade) {
                    // The rest is not drawn; return where it would end.
                    Color = saved;
                    int width;
                    GetTextDimension(text, &width, 0, 0);
                    return x + width;
                }
                if (steps < 8) {
                    // 0x0063CF20 darkens the colour by (9 - fade + index) * 31
                    // for the last 8 characters drawn.
                    static bool logged = false;
                    if (!logged) {
                        RA2Log("unported: BitFont::Print fade colour (0x0063CF20)");
                        logged = true;
                    }
                }
                index++;
                steps--;
            }
            if (ch != 13 && ch != 10)
                x = Blit((wchar_t)ch, x, y, -1);
            if (maxchars != 0 && --maxchars == 0)
                break;
            ch = (unsigned short)*text++;
        } while (ch != 0);
    }
    Color = saved;
    return x;
}

// game.exe 0x004320B0
void BitFont::Lock(Surface *surface)
{
    Buffer = (unsigned short *)surface->Lock(0, 0);
    PitchPixels = (int)((unsigned)surface->Get_Pitch() >> 1);
    LTRBRect whole;
    whole.Left = 0;
    whole.Top = 0;
    whole.Right = surface->Get_Width() - 1;
    whole.Bottom = surface->Get_Height() - 1;
    if (Bounds.Right == 0 && Bounds.Bottom == 0 && Bounds.Top == 0 && Bounds.Left == 0) {
        Bounds = whole;
        return;
    }
    LTRB_Intersect(Bounds, Bounds, whole);
}

// game.exe 0x00432150
void BitFont::UnLock(Surface *surface)
{
    surface->Unlock();
    Buffer = 0;
    PitchPixels = 0;
}

// game.exe 0x00432290
BitText::BitText(void)
{
    BitFont::Instance = new BitFont("GAME.FNT");
}

// game.exe 0x004322D0
BitText::~BitText(void)
{
    BitFont *font = BitFont::Instance;
    if (font != 0)
        delete font;
    if (font == BitFont::Instance)
        BitFont::Instance = 0;
}

// game.exe 0x00432350
int BitText::Print(BitFont *font, Surface *surface, wchar_t const *text, int x, int y,
                   int maxchars, int fade)
{
    if (font == 0)
        return x;
    font->Lock(surface);
    font->Set_Tab_Origin(x);
    int result = font->Print(text, x, y, maxchars, fade);
    font->UnLock(surface);
    Dirty_Note(surface, x, y, result - x, font->Get_Line_Height());  // port (render_dirty)
    return result;
}

// The colour of a typewriter character `step` of `fade` steps from the
// newest: the font colour moved towards white (0x00AB6849, set to
// 255,255,255 by 0x0063CBA0) by (255 / fade) * step / 256, through the
// 8-bit components (0x0063CF20 blends each one, rounding towards zero).
static unsigned short Fade_Color(unsigned short color, int fade, int step)
{
    int amount = (255 / fade) * step & 0xFF;
    int r = (unsigned char)((color >> DSurface_RedLeft) << DSurface_RedRight);
    int g = (unsigned char)((color >> DSurface_GreenLeft) << DSurface_GreenRight);
    int b = (unsigned char)((color >> DSurface_BlueLeft) << DSurface_BlueRight);
    r += ((255 - r) * amount) / 256;
    g += ((255 - g) * amount) / 256;
    b += ((255 - b) * amount) / 256;
    return (unsigned short)((((unsigned char)r >> DSurface_RedRight) << DSurface_RedLeft)
                            | (((unsigned char)g >> DSurface_GreenRight) << DSurface_GreenLeft)
                            | (((unsigned char)b >> DSurface_BlueRight) << DSurface_BlueLeft));
}

// game.exe 0x00432490. The text is scanned once; each finished line (at
// CR/LF, at a wrap and at the end) is drawn from `start` up to the scan
// position, aligned within `width`.
int BitText::Print_In_Rect(BitFont *font, Surface *surface, wchar_t const *text, int x, int y,
                           int width, int height, int flags, int maxchars, int fade)
{
    if (font == 0 || text == 0)
        return 0;
    font->Lock(surface);
    font->Set_Tab_Origin(x);
    Dirty_Note(surface, x, y, width, height);  // port (render_dirty)

    unsigned short color = font->Color;
    int linewidth = 0;              // width of the line so far
    int glyphs = 0;                 // characters measured on the line
    int used = 0;                   // height of the finished lines
    wchar_t const *space = 0;       // the last space met (not reset at CR/LF)
    int widthatspace = 0;
    int drawn = 0;                  // characters drawn in all
    wchar_t const *start = text;    // first character of the line
    wchar_t const *scan = text;
    unsigned short previous = 0;

    for (;;) {
        bool last = *scan == 0;
        unsigned short ch = (unsigned short)*scan;
        bool line_end = last;
        bool newline = false;
        if (!last) {
            switch (ch) {
            case 9:
                linewidth += font->TabWidth;
                linewidth -= linewidth % font->TabWidth;
                break;
            case 10:
            case 13:
                if (previous != 13) {
                    line_end = true;
                    newline = true;
                }
                break;
            case 0x20:
                space = scan;
                widthatspace = linewidth;
                // fall through
            default: {
                unsigned char const *glyph = font->GetCharacterBitmap((wchar_t)ch);
                if (glyph == 0)
                    glyph = font->GetCharacterBitmap(L'?');
                if (glyph == 0)
                    break;
                glyphs++;
                int advance = font->Spacing + glyph[0];
                linewidth += advance;
                if (width != 0 && width < linewidth) {
                    if (space == 0) {
                        if (glyphs > 1) {
                            linewidth -= advance;
                            scan--;
                        }
                    } else if (glyphs > 1) {
                        scan = space;
                        linewidth = widthatspace;
                    }
                    line_end = true;
                }
                break;
            }
            }
        }

        if (line_end) {
            int px = 0;
            if (linewidth < width) {
                if ((flags & 1) != 0)
                    px = (width - linewidth) / 2;
                else if ((flags & 2) != 0)
                    px = width - linewidth;
            }
            px += x;
            while (start < scan) {
                drawn++;
                unsigned short pen = color;
                if (maxchars != 0) {
                    if (maxchars <= drawn) {
                        font->UnLock(surface);
                        return 1;
                    }
                    int age = maxchars - drawn - 1;  // 0 = the newest
                    if (age < fade)
                        pen = Fade_Color(color, fade, fade - age);
                }
                px = font->Blit(*start++, px, y, pen);
            }
            if (last)
                break;
            if (newline) {
                start++;
            } else if (scan == space) {
                space = 0;
                start++;
            }
            linewidth = 0;
            glyphs = 0;
            used += font->LineHeight;
            if (height != 0 && height <= used) {
                font->UnLock(surface);
                return 1;
            }
            y += font->LineHeight;
        }
        previous = ch;
        scan++;
    }
    font->UnLock(surface);
    return 1;
}
