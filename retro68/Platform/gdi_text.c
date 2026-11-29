/* RA2 PPC, GNU General Public License version 3 (LICENSE). */
/* RA2 PPC: the GDI text subset (see win32.h), taken over from Siedler 4
 * PPC. game.exe imports GDI32's font and text calls (CreateFontIndirectA,
 * TextOutA, GetTextMetricsA, ...) for its Windows dialogs; the game's own
 * text uses Westwood fonts. Fonts come pre-rasterised from RA2Fonts.dat
 * (tools/make_fonts.py: Liberation Sans, metric-compatible with Arial,
 * hinted and sized as Windows GDI does, 8-bit coverage), at Siedler 4's
 * Arial cell heights 12-29 (other heights use the nearest one) until the
 * faces game.exe asks for are known. Text is blended into 16-bit pixels
 * (RGB555 or RGB565 as the DirectDraw layer uses) with 32 coverage levels.
 *
 * Device contexts: the screen DC (GetDC(NULL), the platform's (HDC)1)
 * and memory DCs only measure; surface DCs (IDirectDrawSurface::GetDC)
 * draw into the surface's pixels, clipped to it. */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "win32.h"
#include "ddraw.h"
#include "ra2_platform.h"

#define FONT_MAGIC 0x52324654UL /* 'R2FT' */
#define DC_MAGIC 0x52324443UL   /* 'R2DC' */
#define FIRST_CHAR 0x20
#define GLYPHS 224

typedef struct {
    short left, top;            /* relative to pen x and baseline */
    unsigned short width, height;
    short advance;
    const unsigned char *coverage;
} Glyph;

typedef struct {
    int cell, height, bold, ppem, ascent, descent, average, maximum;
    Glyph glyph[GLYPHS];
} Face;

typedef struct {
    unsigned long magic;
    const Face *face;
    int weight;
} Font;

typedef struct {
    unsigned long magic;
    unsigned char *pixels;      /* NULL: measures only */
    long pitch, width, height;
    const Font *font;
    COLORREF text, back;
    int backMode;
    UINT align;
} DC;

static unsigned char *gData;
static Face *gFaces;
static int gFaceCount;
static Font gSystemFont = {FONT_MAGIC, NULL, 400};
static DC gScreen = {DC_MAGIC, NULL, 0, 0, 0, &gSystemFont, 0, 0xFFFFFF, OPAQUE, 0};

/* ------------------------------------------------------------------ */
/* Font data                                                           */

static int LoadFaces(void)
{
    FILE *file;
    long size, at;
    int index, glyph;

    if (gFaces)
        return 1;
    if ((file = RA2FOpen("RA2Fonts.dat", "rb")) == NULL) {
        RA2LogAlways("gdi: RA2Fonts.dat missing (tools/make_fonts.py)");
        return 0;
    }
    fseek(file, 0, SEEK_END);
    size = ftell(file);
    fseek(file, 0, SEEK_SET);
    gData = (unsigned char *)malloc((size_t)size);
    if (gData == NULL || fread(gData, 1, (size_t)size, file) != (size_t)size || memcmp(gData, "R2FN", 4)) {
        fclose(file);
        free(gData);
        gData = NULL;
        return 0;
    }
    fclose(file);
    gFaceCount = RA2ReadLE16(gData + 8);
    gFaces = (Face *)calloc((size_t)gFaceCount, sizeof(Face));
    at = 10;
    for (index = 0; index < gFaceCount && gFaces; ++index) {
        Face *face = &gFaces[index];
        const unsigned char *table, *block;
        unsigned int count;

        face->cell = RA2ReadLE16(gData + at);
        face->bold = gData[at + 2];
        face->ppem = gData[at + 3];
        face->ascent = (short)RA2ReadLE16(gData + at + 4);
        face->descent = (short)RA2ReadLE16(gData + at + 6);
        face->height = face->ascent + face->descent;
        face->average = (short)RA2ReadLE16(gData + at + 8);
        face->maximum = (short)RA2ReadLE16(gData + at + 10);
        count = RA2ReadLE16(gData + at + 12);
        table = gData + at + 14;
        block = table + count * 14 + 4;
        for (glyph = 0; glyph < GLYPHS && glyph < (int)count; ++glyph) {
            const unsigned char *g = table + glyph * 14;
            Glyph *out = &face->glyph[glyph];

            out->left = (short)RA2ReadLE16(g);
            out->top = (short)RA2ReadLE16(g + 2);
            out->width = RA2ReadLE16(g + 4);
            out->height = RA2ReadLE16(g + 6);
            out->advance = (short)RA2ReadLE16(g + 8);
            out->coverage = block + RA2ReadLE32(g + 10);
        }
        at = (long)(block - gData) + (long)RA2ReadLE32(table + count * 14);
    }
    RA2Log("gdi: %d font sizes loaded (%ld bytes)", gFaceCount, size);
    return gFaces != NULL;
}

/* The pre-rasterised face for a GDI height (positive: cell height;
   negative: character height, whose cell is ~1.15 times larger). */
static const Face *FindFace(int height, int weight)
{
    int bold = weight >= FW_SEMIBOLD, best = -1, index, cell;

    if (!LoadFaces() || gFaceCount == 0)
        return NULL;
    cell = height > 0 ? height : height < 0 ? (-height * 2288 + 1024) / 2048 : 16;
    for (index = 0; index < gFaceCount; ++index) {
        if (gFaces[index].bold != bold)
            continue;
        if (best < 0 || abs(gFaces[index].cell - cell) < abs(gFaces[best].cell - cell))
            best = index;
    }
    return best >= 0 ? &gFaces[best] : &gFaces[0];
}

static const Face *FaceOf(const DC *dc)
{
    if (dc->font && dc->font->face)
        return dc->font->face;
    return FindFace(16, 400);
}

static const Glyph *GlyphOf(const Face *face, unsigned char c)
{
    if (c < FIRST_CHAR)
        c = '?';
    return &face->glyph[c - FIRST_CHAR];
}

static DC *DcOf(HDC handle)
{
    DC *dc;

    if (handle == NULL)
        return NULL;
    if (handle == (HDC)1)
        return &gScreen;
    dc = (DC *)handle;
    return dc->magic == DC_MAGIC ? dc : NULL;
}

/* ------------------------------------------------------------------ */
/* Objects                                                             */

HFONT CreateFontA(int height, int width, int escapement, int orientation, int weight, DWORD italic,
                  DWORD underline, DWORD strikeOut, DWORD charSet, DWORD outPrecision, DWORD clipPrecision,
                  DWORD quality, DWORD pitchAndFamily, LPCSTR faceName)
{
    Font *font = (Font *)malloc(sizeof(Font));

    (void)width; (void)escapement; (void)orientation; (void)italic; (void)underline; (void)strikeOut;
    (void)charSet; (void)outPrecision; (void)clipPrecision; (void)quality; (void)pitchAndFamily;
    if (font == NULL)
        return NULL;
    font->magic = FONT_MAGIC;
    font->weight = weight;
    font->face = FindFace(height, weight);
    if (faceName && _stricmp(faceName, "Arial") != 0)
        RA2Log("gdi: font \"%s\" drawn as Arial", faceName);
    return font->face ? (HFONT)font : (free(font), (HFONT)NULL);
}

/* game.exe's form (GDI32 import); the same font from a LOGFONTA. */
HFONT CreateFontIndirectA(const LOGFONTA *logFont)
{
    if (logFont == NULL)
        return NULL;
    return CreateFontA((int)logFont->lfHeight, (int)logFont->lfWidth, (int)logFont->lfEscapement,
                       (int)logFont->lfOrientation, (int)logFont->lfWeight, logFont->lfItalic,
                       logFont->lfUnderline, logFont->lfStrikeOut, logFont->lfCharSet,
                       logFont->lfOutPrecision, logFont->lfClipPrecision, logFont->lfQuality,
                       logFont->lfPitchAndFamily, logFont->lfFaceName);
}

HGDIOBJ SelectObject(HDC handle, HGDIOBJ object)
{
    DC *dc = DcOf(handle);
    const Font *font = (const Font *)object;
    const Font *previous;

    if (dc == NULL || font == NULL || font->magic != FONT_MAGIC)
        return NULL;  /* bitmaps, pens, brushes: not used for text */
    previous = dc->font;
    dc->font = font;
    return (HGDIOBJ)previous;
}

/* A solid brush: only its colour (the game creates one for the combo
   drop-down, 0x005EAD20, and never paints with GDI). */
#define BRUSH_MAGIC 0x52324252UL /* "R2BR" */
typedef struct Brush {
    DWORD magic;
    COLORREF color;
} Brush;

HBRUSH CreateSolidBrush(COLORREF color)
{
    Brush *brush = (Brush *)calloc(1, sizeof(Brush));

    if (brush == NULL)
        return NULL;
    brush->magic = BRUSH_MAGIC;
    brush->color = color;
    return (HBRUSH)brush;
}

BOOL DeleteObject(HGDIOBJ object)
{
    Font *font = (Font *)object;

    /* Stock objects are small integers (GetStockObject). */
    if ((unsigned long)object < 0x10000UL)
        return FALSE;
    if (((Brush *)object)->magic == BRUSH_MAGIC) {
        ((Brush *)object)->magic = 0;
        free(object);
        return TRUE;
    }
    if (font == NULL || font == &gSystemFont || font->magic != FONT_MAGIC)
        return FALSE;
    font->magic = 0;
    free(font);
    return TRUE;
}

HDC CreateCompatibleDC(HDC handle)
{
    DC *dc = (DC *)calloc(1, sizeof(DC));

    (void)handle;
    if (dc == NULL)
        return NULL;
    *dc = gScreen;
    return (HDC)dc;
}

BOOL DeleteDC(HDC handle)
{
    DC *dc = DcOf(handle);

    if (dc == NULL || dc == &gScreen)
        return FALSE;
    dc->magic = 0;
    free(dc);
    return TRUE;
}

HANDLE LoadImageA(HINSTANCE instance, LPCSTR name, UINT type, int width, int height, UINT flags)
{
    (void)instance; (void)width; (void)height;
    if (name != NULL && type == IMAGE_BITMAP && (flags & LR_LOADFROMFILE) &&
        GetFileAttributesA(name) != INVALID_FILE_ATTRIBUTES)
        RA2Log("gdi: LoadImageA(%s): bitmap files not supported", name);
    return NULL;
}

BOOL BitBlt(HDC dc, int x, int y, int width, int height, HDC source, int sourceX, int sourceY, DWORD rop)
{
    (void)dc; (void)x; (void)y; (void)width; (void)height;
    (void)source; (void)sourceX; (void)sourceY; (void)rop;
    return FALSE;
}

HDC RA2GdiCreateSurfaceDC(void *pixels, LONG pitch, LONG width, LONG height)
{
    DC *dc = (DC *)CreateCompatibleDC(NULL);

    if (dc == NULL)
        return NULL;
    dc->pixels = (unsigned char *)pixels;
    dc->pitch = pitch;
    dc->width = width;
    dc->height = height;
    return (HDC)dc;
}

void RA2GdiDeleteSurfaceDC(HDC handle)
{
    DeleteDC(handle);
}

COLORREF SetTextColor(HDC handle, COLORREF color)
{
    DC *dc = DcOf(handle);
    COLORREF previous;

    if (dc == NULL)
        return CLR_INVALID;
    previous = dc->text;
    dc->text = color;
    return previous;
}

COLORREF SetBkColor(HDC handle, COLORREF color)
{
    DC *dc = DcOf(handle);
    COLORREF previous;

    if (dc == NULL)
        return CLR_INVALID;
    previous = dc->back;
    dc->back = color;
    return previous;
}

int SetBkMode(HDC handle, int mode)
{
    DC *dc = DcOf(handle);
    int previous;

    if (dc == NULL)
        return 0;
    previous = dc->backMode;
    dc->backMode = mode;
    return previous;
}

UINT SetTextAlign(HDC handle, UINT align)
{
    DC *dc = DcOf(handle);
    UINT previous;

    if (dc == NULL)
        return 0xFFFFFFFFu;
    previous = dc->align;
    dc->align = align;
    return previous;
}

/* ------------------------------------------------------------------ */
/* Measuring                                                           */

static long Width(const Face *face, const char *text, int count)
{
    long width = 0;
    int index;

    for (index = 0; index < count; ++index)
        width += GlyphOf(face, (unsigned char)text[index])->advance;
    return width;
}

BOOL GetTextExtentPoint32A(HDC handle, LPCSTR text, int count, LPSIZE size)
{
    DC *dc = DcOf(handle);
    const Face *face;

    if (dc == NULL || size == NULL || (face = FaceOf(dc)) == NULL)
        return FALSE;
    size->cx = text ? Width(face, text, count) : 0;
    size->cy = face->height;
    return TRUE;
}

BOOL GetTextMetricsA(HDC handle, TEXTMETRICA *metrics)
{
    DC *dc = DcOf(handle);
    const Face *face;

    if (dc == NULL || metrics == NULL || (face = FaceOf(dc)) == NULL)
        return FALSE;
    memset(metrics, 0, sizeof(*metrics));
    metrics->tmHeight = face->height;
    metrics->tmAscent = face->ascent;
    metrics->tmDescent = face->descent;
    metrics->tmInternalLeading = face->height - face->ppem;
    metrics->tmExternalLeading = (67 * face->ppem + 1024) / 2048;   /* hhea lineGap */
    metrics->tmAveCharWidth = face->average;
    metrics->tmMaxCharWidth = face->maximum;
    metrics->tmWeight = dc->font ? dc->font->weight : 400;
    metrics->tmDigitizedAspectX = metrics->tmDigitizedAspectY = 96;
    metrics->tmFirstChar = FIRST_CHAR;
    metrics->tmLastChar = 0xFF;
    metrics->tmDefaultChar = '?';
    metrics->tmBreakChar = ' ';
    metrics->tmPitchAndFamily = 0x26; /* variable pitch, TrueType, swiss */
    return TRUE;
}

/* ------------------------------------------------------------------ */
/* Drawing                                                             */

static unsigned short Pack(const DC *dc, COLORREF color)
{
    unsigned r = color & 0xFF, g = (color >> 8) & 0xFF, b = (color >> 16) & 0xFF;

    return RA2DDrawIsRGB555() ? (unsigned short)(((r >> 3) << 10) | ((g >> 3) << 5) | (b >> 3))
                             : (unsigned short)(((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3));
}

static void FillRect16(const DC *dc, long left, long top, long right, long bottom, COLORREF color)
{
    unsigned short value = Pack(dc, color);
    long x, y;

    if (dc->pixels == NULL)
        return;
    if (left < 0) left = 0;
    if (top < 0) top = 0;
    if (right > dc->width) right = dc->width;
    if (bottom > dc->height) bottom = dc->height;
    for (y = top; y < bottom; ++y) {
        unsigned short *row = (unsigned short *)(dc->pixels + y * dc->pitch);
        for (x = left; x < right; ++x)
            row[x] = value;
    }
}

/* One line of text with its baseline at (x, baseline), clipped to clip. */
static void DrawRun(const DC *dc, const Face *face, long x, long baseline, const char *text, int count,
                    const RECT *clip)
{
    const int rgb555 = RA2DDrawIsRGB555();
    const unsigned gShift = rgb555 ? 5 : 5, rShift = rgb555 ? 10 : 11;
    const unsigned gMask = rgb555 ? 0x1F : 0x3F;
    unsigned short colour = Pack(dc, dc->text);
    const int fr = colour >> rShift, fg = (colour >> gShift) & gMask, fb = colour & 0x1F;
    long left = clip->left > 0 ? clip->left : 0, top = clip->top > 0 ? clip->top : 0;
    long right = clip->right < dc->width ? clip->right : dc->width;
    long bottom = clip->bottom < dc->height ? clip->bottom : dc->height;
    int index;

    for (index = 0; index < count; ++index) {
        const Glyph *glyph = GlyphOf(face, (unsigned char)text[index]);
        long gx = x + glyph->left, gy = baseline + glyph->top, row, column;

        for (row = 0; row < glyph->height; ++row) {
            long py = gy + row;
            const unsigned char *coverage = glyph->coverage + row * glyph->width;
            unsigned short *pixels;

            if (py < top || py >= bottom)
                continue;
            pixels = (unsigned short *)(dc->pixels + py * dc->pitch);
            for (column = 0; column < glyph->width; ++column) {
                long px = gx + column;
                unsigned level = coverage[column] >> 3;   /* 0..31 */
                unsigned short p;
                int r, g, b;

                if (level == 0 || px < left || px >= right)
                    continue;
                if (level >= 31) {
                    pixels[px] = colour;
                    continue;
                }
                p = pixels[px];
                r = p >> rShift;
                g = (p >> gShift) & gMask;
                b = p & 0x1F;
                r += ((fr - r) * (int)level) >> 5;
                g += ((fg - g) * (int)level) >> 5;
                b += ((fb - b) * (int)level) >> 5;
                pixels[px] = (unsigned short)((r << rShift) | (g << gShift) | b);
            }
        }
        x += glyph->advance;
    }
}

BOOL ExtTextOutA(HDC handle, int x, int y, UINT options, const RECT *rect, LPCSTR text, UINT count,
                 const int *dx)
{
    DC *dc = DcOf(handle);
    const Face *face;
    RECT clip = {0, 0, 0x7FFF, 0x7FFF};
    long width, baseline, left;

    (void)dx;
    if (dc == NULL || (face = FaceOf(dc)) == NULL)
        return FALSE;
    if (dc->pixels == NULL)
        return TRUE;
    if ((options & ETO_OPAQUE) && rect)
        FillRect16(dc, rect->left, rect->top, rect->right, rect->bottom, dc->back);
    if ((options & ETO_CLIPPED) && rect)
        clip = *rect;
    if (text == NULL)
        return TRUE;
    width = Width(face, text, (int)count);
    left = (dc->align & TA_CENTER) == TA_CENTER ? x - width / 2 : (dc->align & TA_RIGHT) ? x - width : x;
    baseline = (dc->align & TA_BASELINE) == TA_BASELINE ? y
               : (dc->align & TA_BOTTOM) ? y - face->descent : y + face->ascent;
    if (dc->backMode == OPAQUE && !(options & ETO_OPAQUE))
        FillRect16(dc, left, baseline - face->ascent, left + width, baseline + face->descent, dc->back);
    DrawRun(dc, face, left, baseline, text, (int)count, &clip);
    return TRUE;
}

BOOL TextOutA(HDC handle, int x, int y, LPCSTR text, int count)
{
    return ExtTextOutA(handle, x, y, 0, NULL, text, (UINT)count, NULL);
}

/* Length of the next line from text[0..count): stops at '\n' and, with
   DT_WORDBREAK, at the last space that keeps it within width. */
static int LineLength(const Face *face, const char *text, int count, long width, UINT format, int *skip)
{
    int index, lastSpace = -1;
    long used = 0;

    *skip = 0;
    for (index = 0; index < count; ++index) {
        unsigned char c = (unsigned char)text[index];

        if (c == '\r' || c == '\n') {
            *skip = (c == '\r' && index + 1 < count && text[index + 1] == '\n') ? 2 : 1;
            return index;
        }
        if (format & DT_SINGLELINE)
            continue;
        if (c == ' ')
            lastSpace = index;
        used += GlyphOf(face, c)->advance;
        if ((format & DT_WORDBREAK) && used > width && index > 0) {
            if (lastSpace > 0) {
                *skip = 1;
                return lastSpace;
            }
            return index;
        }
    }
    return count;
}

int DrawTextA(HDC handle, LPCSTR source, int count, LPRECT rect, UINT format)
{
    DC *dc = DcOf(handle);
    const Face *face;
    char text[1024];
    int length = 0, index, lines = 0, at, skip;
    long boxWidth, totalHeight, y, widest = 0;

    if (dc == NULL || rect == NULL || source == NULL || (face = FaceOf(dc)) == NULL)
        return 0;
    if (count < 0)
        count = (int)strlen(source);
    /* '&' prefixes: "&x" -> "x" (underline not drawn), "&&" -> "&". */
    for (index = 0; index < count && length < (int)sizeof(text) - 1; ++index) {
        if (!(format & DT_NOPREFIX) && source[index] == '&' && index + 1 < count) {
            ++index;
        }
        text[length++] = source[index];
    }
    boxWidth = rect->right - rect->left;
    /* First pass: line count and widest line. */
    for (at = 0; at < length || (at == length && lines == 0);) {
        int n = LineLength(face, text + at, length - at, boxWidth, format, &skip);
        long w = Width(face, text + at, n);

        if (w > widest)
            widest = w;
        ++lines;
        at += n + skip;
        if (n + skip == 0)
            break;
    }
    totalHeight = (long)lines * face->height;
    if (format & DT_CALCRECT) {
        if (!(format & DT_WORDBREAK) || widest < boxWidth)
            rect->right = rect->left + widest;
        rect->bottom = rect->top + totalHeight;
        return (int)totalHeight;
    }
    y = rect->top;
    if (format & DT_SINGLELINE) {
        if (format & DT_VCENTER)
            y = rect->top + (rect->bottom - rect->top - face->height) / 2;
        else if (format & DT_BOTTOM)
            y = rect->bottom - face->height;
    }
    for (at = 0; at < length;) {
        int n = LineLength(face, text + at, length - at, boxWidth, format, &skip);
        long w = Width(face, text + at, n), x = rect->left;
        RECT clip = *rect;

        if (format & DT_CENTER)
            x = rect->left + (boxWidth - w) / 2;
        else if (format & DT_RIGHT)
            x = rect->right - w;
        if (format & DT_NOCLIP) {
            clip.left = clip.top = 0;
            clip.right = clip.bottom = 0x7FFF;
        }
        if (dc->pixels) {
            if (dc->backMode == OPAQUE)
                FillRect16(dc, x, y, x + w, y + face->height, dc->back);
            DrawRun(dc, face, x, y + face->ascent, text + at, n, &clip);
        }
        y += face->height;
        at += n + skip;
        if (n + skip == 0)
            break;
    }
    return (int)totalHeight;
}
