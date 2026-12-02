/* RA2 PPC, GNU General Public License version 3 (LICENSE). */
/* RA2 PPC: a frame counter in the top left corner (port only, not in the
 * original). Switched on with `show_fps=1` in options.cfg and toggled with
 * Command-F (sdl.c; the game never sees that key).
 *
 * It counts the pictures that reach the screen (RA2DDrawPresent: one per
 * game frame in a game, fewer when nothing changes in the menus) and shows
 * their rate over the last second ("FPS 30") and the mean time per picture
 * in milliseconds ("33MS"). Like the Windows pointer (cursor.c) it is drawn
 * into the primary surface just before the present and the pixels under it
 * are put back right after, so the game's surfaces, its dirty rectangles
 * and autotest shots never contain it. Its own glyphs (3x5, drawn twice the
 * size) keep it independent of the game's fonts. It must not cost frame
 * rate: the box (about 110x14 pixels) is drawn and presented only when its
 * text changes (once a second) or the game's picture paints over it
 * (RA2FpsNeeded); otherwise the screen keeps the last one. Switched off it
 * costs a few calls per present. */

#include <string.h>

#include "win32.h"
#include "ddraw.h"
#include "ra2_platform.h"
#include "fps.h"

#define FPS_SCALE 2
#define FPS_GLYPH_W 3
#define FPS_GLYPH_H 5
#define FPS_PAD 2
#define FPS_MAX_CHARS 14
#define FPS_BOX_W (FPS_PAD * 2 + FPS_MAX_CHARS * (FPS_GLYPH_W + 1) * FPS_SCALE)
#define FPS_BOX_H (FPS_PAD * 2 + FPS_GLYPH_H * FPS_SCALE)

static int gShown;
static int gErase;              /* the box must go to the screen once more after switching off */
static RECT gLastBox;
static unsigned long gWindowStart;
static unsigned long gPictures;
static unsigned int gFps, gMilliseconds;
static char gText[FPS_MAX_CHARS + 1] = "FPS --";

static unsigned short gUnder[FPS_BOX_W * FPS_BOX_H];
static RECT gUnderRect;
static int gDrawn;
static int gChanged = 1;         /* the text changed since the box last reached the screen */

/* 3x5 glyphs, one row per entry, bit 2 = left column. */
static const unsigned char *Glyph(char c)
{
    static const unsigned char digits[10][5] = {
        {7, 5, 5, 5, 7}, {2, 6, 2, 2, 7}, {7, 1, 7, 4, 7}, {7, 1, 7, 1, 7}, {5, 5, 7, 1, 1},
        {7, 4, 7, 1, 7}, {7, 4, 7, 5, 7}, {7, 1, 1, 1, 1}, {7, 5, 7, 5, 7}, {7, 5, 7, 1, 7},
    };
    static const unsigned char F[5] = {7, 4, 6, 4, 4}, P[5] = {7, 5, 7, 4, 4}, S[5] = {3, 4, 2, 1, 6},
                               M[5] = {5, 7, 7, 5, 5}, dash[5] = {0, 0, 7, 0, 0};
    if (c >= '0' && c <= '9')
        return digits[c - '0'];
    switch (c) {
    case 'F': return F;
    case 'P': return P;
    case 'S': return S;
    case 'M': return M;
    case '-': return dash;
    default: return NULL; /* space */
    }
}

static void Format(void)
{
    /* "FPS nn  nnMS" without printf (cheap, no locale). */
    char *out = gText;
    unsigned int value;
    char digits[6];
    int count;

    memcpy(out, "FPS ", 4);
    out += 4;
    for (value = gFps > 999 ? 999 : gFps, count = 0; count == 0 || value != 0; value /= 10)
        digits[count++] = (char)('0' + value % 10);
    while (count > 0)
        *out++ = digits[--count];
    *out++ = ' ';
    for (value = gMilliseconds > 9999 ? 9999 : gMilliseconds, count = 0; count == 0 || value != 0; value /= 10)
        digits[count++] = (char)('0' + value % 10);
    while (count > 0)
        *out++ = digits[--count];
    *out++ = 'M';
    *out++ = 'S';
    *out = 0;
    gChanged = 1;
}

void RA2FpsSetShown(int shown)
{
    if (gShown && !shown)
        gErase = 1;
    gShown = shown != 0;
    gWindowStart = RA2Microseconds();
    gPictures = 0;
    memcpy(gText, "FPS --", 7);
    gChanged = 1;
    RA2Log("fps: counter %s", gShown ? "on" : "off");
}

int RA2FpsShown(void)
{
    return gShown;
}

void RA2FpsToggle(void)
{
    RA2FpsSetShown(!gShown);
}

void RA2FpsPicture(void)
{
    unsigned long now, elapsed;

    if (!gShown)
        return;
    ++gPictures;
    now = RA2Microseconds();
    elapsed = now - gWindowStart;
    if (elapsed >= 1000000UL) {
        gFps = (unsigned int)((gPictures * 1000000UL + elapsed / 2) / elapsed);
        gMilliseconds = (unsigned int)((elapsed / 1000UL + gPictures / 2) / gPictures);
        gWindowStart = now;
        gPictures = 0;
        Format();
    }
}

int RA2FpsNeeded(int allDirty, const RECT *rects, unsigned int count)
{
    unsigned int i;

    if (!gShown)
        return 0;
    if (allDirty || gChanged || gLastBox.right <= 0)
        return 1;
    /* The screen still shows the box unless this picture paints over it. */
    for (i = 0; i < count; ++i)
        if (rects[i].left < gLastBox.right && rects[i].top < gLastBox.bottom && rects[i].right > gLastBox.left &&
            rects[i].bottom > gLastBox.top)
            return 1;
    return 0;
}

int RA2FpsDraw(unsigned short *pixels, unsigned int pitch, unsigned int width, unsigned int height, RECT *area)
{
    unsigned short ink = RA2DDrawIsRGB555() ? 0x7FE0 : 0xFFE0; /* yellow */
    unsigned int length = (unsigned int)strlen(gText), row, column;
    int x, y, i;

    gDrawn = 0;
    if (!gShown || pixels == NULL)
        return 0;
    area->left = 0;
    area->top = 0;
    area->right = FPS_PAD * 2 + (LONG)length * (FPS_GLYPH_W + 1) * FPS_SCALE - FPS_SCALE;
    area->bottom = FPS_BOX_H;
    if (area->right > (LONG)width)
        area->right = (LONG)width;
    if (area->bottom > (LONG)height)
        area->bottom = (LONG)height;
    if (area->right <= 0 || area->bottom <= 0)
        return 0;
    /* Keep what is under the box, then a black box with the text. */
    for (row = 0; row < (unsigned int)area->bottom; ++row) {
        unsigned short *line = (unsigned short *)((unsigned char *)pixels + row * pitch);
        memcpy(gUnder + row * FPS_BOX_W, line, (size_t)area->right * 2);
        memset(line, 0, (size_t)area->right * 2);
    }
    for (i = 0; i < (int)length; ++i) {
        const unsigned char *glyph = Glyph(gText[i]);
        int left = FPS_PAD + i * (FPS_GLYPH_W + 1) * FPS_SCALE;

        if (glyph == NULL)
            continue;
        for (y = 0; y < FPS_GLYPH_H * FPS_SCALE; ++y) {
            unsigned short *line;
            unsigned char bits = glyph[y / FPS_SCALE];

            row = (unsigned int)(FPS_PAD + y);
            if (row >= (unsigned int)area->bottom)
                break;
            line = (unsigned short *)((unsigned char *)pixels + row * pitch);
            for (x = 0; x < FPS_GLYPH_W * FPS_SCALE; ++x) {
                column = (unsigned int)(left + x);
                if (column < (unsigned int)area->right && (bits & (4 >> (x / FPS_SCALE))))
                    line[column] = ink;
            }
        }
    }
    gUnderRect = *area;
    gLastBox = *area;
    gDrawn = 1;
    gChanged = 0;
    return 1;
}

void RA2FpsUndraw(unsigned short *pixels, unsigned int pitch)
{
    unsigned int row;

    if (!gDrawn || pixels == NULL)
        return;
    for (row = 0; row < (unsigned int)gUnderRect.bottom; ++row)
        memcpy((unsigned char *)pixels + row * pitch, gUnder + row * FPS_BOX_W, (size_t)gUnderRect.right * 2);
    gDrawn = 0;
}

int RA2FpsTakeErase(RECT *area)
{
    if (!gErase)
        return 0;
    gErase = 0;
    *area = gLastBox;
    return area->right > 0 && area->bottom > 0;
}
