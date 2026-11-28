// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// BitFont (vtable 0x0079C788, 0x44 bytes) and BitText (vtable 0x0079C790,
// 4 bytes) of game.exe 1.006: Red Alert 2's Unicode bitmap font. There is
// one font, GAME.FNT (re/formats/fnt.md), loaded by BitText's constructor
// in Init_Game; every text the game draws goes through it into 16-bit
// surfaces. The class names are the exe's RTTI names; the file name and
// the member names are inferred (Westwood style, YRpp facts for offsets).
// Member offsets are the exe's.

#ifndef WWLIB_BITFONT_H
#define WWLIB_BITFONT_H

class Surface;

// Rectangle as left, top, right, bottom (inclusive), the Win32 RECT the
// font clips with.
struct LTRBRect
{
    int Left;
    int Top;
    int Right;
    int Bottom;
};

// game.exe 0x00432000: `out` = the part of `a` inside `b`; false (and
// {0,0,-1,-1}) when they do not overlap. `out` may be `a`.
bool LTRB_Intersect(LTRBRect &out, LTRBRect const &a, LTRBRect const &b);

class BitFont
{
public:
    // The loaded font file (0x24 bytes in the exe).
    struct InternalData
    {
        int FontWidth;            // +0x00 widest glyph (header)
        int Stride;               // +0x04 bytes per glyph row
        int FontHeight;           // +0x08 glyph rows
        int LineHeight;           // +0x0C line advance (YRpp "Lines")
        int Count;                // +0x10 glyphs
        int SymbolDataSize;       // +0x14 bytes per glyph: 1 width byte + Stride * FontHeight
        unsigned short *SymbolTable;  // +0x18 0x10000 entries: 1-based glyph index per code, 0 = none
        unsigned char *Bitmaps;   // +0x1C Count * SymbolDataSize
        int ValidSymbolCount;     // +0x20 codes with a glyph

        // game.exe 0x00431150 (__fastcall, filename in ECX)
        static InternalData *Load(char const *filename);
        // game.exe 0x004313C0
        void Free(void);
    };

    // game.exe 0x00431040
    BitFont(char const *filename);
    // game.exe 0x00431100 (vtable slot 0: scalar deleting 0x00432200)
    virtual ~BitFont(void);

    // game.exe 0x004313F0: load another font file into this object.
    bool Load_Font(char const *filename);

    // game.exe 0x004314B0: width (widest line) and height (lines x line
    // height) of `text`, wrapped at `maxwidth` pixels when non-zero.
    bool GetTextDimension(wchar_t const *text, int *width, int *height, int maxwidth);
    // game.exe 0x00431690
    int Get_Text_Width(wchar_t const *text, int maxwidth = 0);
    // game.exe 0x004318E0: draw one character at x,y in `color` (-1: the
    // font colour); returns the next x.
    int Blit(wchar_t ch, int x, int y, int color = -1);
    // game.exe 0x00431CC0: draw `text` at x,y; at most `maxchars`
    // characters when non-zero; `fade` > 0 is the fade-in effect.
    int Print(wchar_t const *text, int x, int y, int maxchars, int fade);
    // game.exe 0x00431E80: the glyph of `ch` (width byte, then the rows),
    // NULL when the font has none.
    unsigned char const *GetCharacterBitmap(wchar_t ch) const;
    // game.exe 0x00432170
    int Get_Char_Width(wchar_t ch) const;

    // game.exe 0x004320B0: take the surface's buffer; empty bounds become
    // the whole surface, else the bounds are clipped to it.
    void Lock(Surface *surface);
    // game.exe 0x00432150
    void UnLock(Surface *surface);

    // game.exe 0x00431430: returns the old colour.
    unsigned short Set_Color(unsigned short color);
    // game.exe 0x00431450: returns the old mode.
    bool Set_Clip(bool clip);
    // game.exe 0x00431460: NULL clears the bounds (whole surface).
    void Set_Bounds(LTRBRect const *bounds);
    // game.exe 0x004318D0: the x that tab stops count from.
    void Set_Tab_Origin(int x) { TabOrigin = x; }

    InternalData const *Get_Data(void) const { return Data; }
    int Get_Line_Height(void) const { return LineHeight; }

private:
    void Init_Fields(void);
    // game.exe 0x00431EC0: the glyph drawn for codes without one: 'X'
    // inverted.
    void Make_Default_Glyph(void);
    unsigned char const *Glyph(unsigned code) const;

    InternalData *Data;           // +0x04
    unsigned char *DefaultGlyph;  // +0x08
    unsigned short *Buffer;       // +0x0C locked surface
    int PitchPixels;              // +0x10
    int Unknown14;                // +0x14 (not used by the functions reconstructed)
    int Stride;                   // +0x18 = Data->Stride
    int LineHeight;               // +0x1C = Data->LineHeight
    int TabOrigin;                // +0x20
    unsigned short Color;         // +0x24 (0x7FFF)
    unsigned short Color2;        // +0x26 (0x3555; not used here)
    int TabWidth;                 // +0x28 (64)
    int Spacing;                  // +0x2C pixels after each glyph (1)
    LTRBRect Bounds;              // +0x30
    bool WideSpacing;             // +0x40 (1; 0x004316B0/0x00431860 measure with spacing 2)
    bool Clip;                    // +0x41 (1)

    friend class BitText;

public:
    // The font every text uses (0x0084E9E8; YRpp BitFont::Instance).
    static BitFont *Instance;
};

class BitText
{
public:
    // game.exe 0x00432290: loads GAME.FNT into BitFont::Instance.
    BitText(void);
    // game.exe 0x004322D0 (vtable slot 0: scalar deleting 0x00432D20)
    virtual ~BitText(void);

    // game.exe 0x00432350: lock `surface`, set the tab origin to x, print,
    // unlock; returns the next x (x when there is no font). A __thiscall
    // in the exe that never uses `this` (callers pass BitText::Instance).
    static int Print(BitFont *font, Surface *surface, wchar_t const *text, int x, int y,
              int maxchars, int fade);

    // game.exe 0x00432490 (inferred name): `text` in the box x,y,width,
    // height: wrapped at spaces when `width` is set, CR/LF start a new
    // line, lines stop when `height` (if set) is used up. flags & 1
    // centres each line, & 2 right-aligns it. With `maxchars` set only
    // maxchars - 1 characters are drawn (the typewriter), the last `fade`
    // of them blended from white into the font colour. Returns 0 without
    // a font or text, else 1. A __thiscall that never uses `this`.
    static int Print_In_Rect(BitFont *font, Surface *surface, wchar_t const *text, int x, int y,
                             int width, int height, int flags, int maxchars, int fade);

    // 0x0084E9D0 (YRpp BitText::Instance), created in Init_Game.
    static BitText *Instance;
};

#endif
