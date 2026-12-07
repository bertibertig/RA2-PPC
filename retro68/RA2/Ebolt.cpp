// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// EBolt and LaserDrawClass of game.exe 1.006 (see Ebolt.h). m5.3
// finishing.
//
// A laser is a line in its inner colour with two neighbours in its outer
// colour (LaserInnerColor=, LaserOuterColor=, the house colour with
// IsHouseColor=), half translucent in the second half of LaserDuration=.
// A bolt is three jagged lines (a white core and two blue ones) whose
// bends move every frame (the non-critical generator: no game state).

#include "Dirtyrec.h"  // port (Phase 8): render_dirty
#include "Ebolt.h"

#include <stdlib.h>
#include <string.h>

#include "ColorScheme.h"
#include "Dsurface.h"
#include "Externs.h"
#include "House.h"
#include "Mouse.h"
#include "Random.h"
#include "Tactical.h"
#include "Type.h"

namespace {

enum { MAX_BEAMS = 64, BOLT_LIFETIME = 17, BOLT_SEGMENTS = 8 };

struct BeamStruct {
    bool Active;
    bool IsBolt;
    CoordStruct From;
    CoordStruct To;
    unsigned char Inner[3];
    unsigned char Outer[3];
    int Duration;
    int Left;
};

BeamStruct Beams[MAX_BEAMS];

unsigned short Pixel(unsigned char const rgb[3])
{
    return (unsigned short)(((rgb[0] >> DSurface_RedRight) << DSurface_RedLeft)
                            | ((rgb[1] >> DSurface_GreenRight) << DSurface_GreenLeft)
                            | ((rgb[2] >> DSurface_BlueRight) << DSurface_BlueLeft));
}

// A line from (x0, y0) to (x1, y1) (window coordinates) clipped to the
// tactical window; half translucent with `half`.
void Draw_Line(unsigned short *base, int pitch, Rect const &window, int x0, int y0, int x1, int y1,
               unsigned short color, bool half)
{
    // Port (render_dirty, Dirtyrec.h): the line's box, clipped to the window.
    {
        int left = x0 < x1 ? x0 : x1, right = x0 < x1 ? x1 : x0;
        int top = y0 < y1 ? y0 : y1, bottom = y0 < y1 ? y1 : y0;
        if (left < 0) left = 0;
        if (top < 0) top = 0;
        if (right >= window.Width) right = window.Width - 1;
        if (bottom >= window.Height) bottom = window.Height - 1;
        if (left <= right && top <= bottom)
            Dirty_Note(TempSurface, window.X + left, window.Y + top, right - left + 1, bottom - top + 1);
    }
    int dx = abs(x1 - x0), sx = x0 < x1 ? 1 : -1;
    int dy = -abs(y1 - y0), sy = y0 < y1 ? 1 : -1;
    int err = dx + dy;
    unsigned short mask = DSurface_ColorMask7F;
    unsigned short c2 = (unsigned short)((color >> 1) & mask);
    for (int n = 0; n < 4096; n++) {
        if (x0 >= 0 && y0 >= 0 && x0 < window.Width && y0 < window.Height) {
            unsigned short *p = base + (window.Y + y0) * pitch + window.X + x0;
            *p = half ? (unsigned short)(c2 + ((*p >> 1) & mask)) : color;
        }
        if (x0 == x1 && y0 == y1)
            break;
        int e2 = 2 * err;
        if (e2 >= dy) {
            err += dy;
            x0 += sx;
        }
        if (e2 <= dx) {
            err += dx;
            y0 += sy;
        }
    }
}

BeamStruct *New_Beam(void)
{
    BeamStruct *oldest = &Beams[0];
    for (int i = 0; i < MAX_BEAMS; i++) {
        if (!Beams[i].Active)
            return &Beams[i];
        if (Beams[i].Left < oldest->Left)
            oldest = &Beams[i];
    }
    return oldest;
}

}  // namespace

void Beam_Fire(WeaponTypeClass const *weapon, HouseClass const *house, CoordStruct const &from,
               CoordStruct const &to)
{
    if (weapon == 0 || (!weapon->IsLaser && !weapon->IsElectricBolt))
        return;
    BeamStruct *b = New_Beam();
    memset(b, 0, sizeof(*b));
    b->Active = true;
    b->From = from;
    b->To = to;
    if (weapon->IsElectricBolt) {
        b->IsBolt = true;
        b->Duration = b->Left = BOLT_LIFETIME;
        return;
    }
    memcpy(b->Inner, weapon->LaserInnerColor, 3);
    memcpy(b->Outer, weapon->LaserOuterColor, 3);
    if (weapon->IsHouseColor && house != 0 && house->ColorSchemeIndex >= 0
        && house->ColorSchemeIndex < ColorSchemes.Count()) {
        // The scheme's brightest remap shade (palette index 16).
        unsigned char const *p = ColorSchemes[house->ColorSchemeIndex]->Palette + 16 * 3;
        memcpy(b->Inner, p, 3);
        for (int i = 0; i < 3; i++)
            b->Outer[i] = (unsigned char)(p[i] >> 1);
    }
    b->Duration = b->Left = weapon->LaserDuration > 0 ? weapon->LaserDuration : 1;
}

void Beam_AI(void)
{
    for (int i = 0; i < MAX_BEAMS; i++)
        if (Beams[i].Active && --Beams[i].Left <= 0)
            Beams[i].Active = false;
}

void Beam_Draw(TacticalClass &tactical)
{
    (void)tactical;
    if (TempSurface == 0 || TacticalMap == 0 || TempSurface->Get_Bytes_Per_Pixel() != 2)
        return;
    bool any = false;
    for (int i = 0; i < MAX_BEAMS && !any; i++)
        any = Beams[i].Active;
    if (!any)
        return;
    unsigned short *base = (unsigned short *)TempSurface->Lock(0, 0);
    if (base == 0)
        return;
    int pitch = TempSurface->Get_Pitch() / 2;
    Rect window = TacticalRect;
    if (window.X + window.Width > TempSurface->Get_Width())
        window.Width = TempSurface->Get_Width() - window.X;
    if (window.Y + window.Height > TempSurface->Get_Height())
        window.Height = TempSurface->Get_Height() - window.Y;
    static unsigned char const white[3] = {255, 255, 255};
    static unsigned char const blue[3] = {96, 128, 255};
    static unsigned char const deep[3] = {48, 64, 255};
    for (int i = 0; i < MAX_BEAMS; i++) {
        BeamStruct const &b = Beams[i];
        if (!b.Active)
            continue;
        Point2D p0, p1;
        TacticalMap->Coords_To_Client(b.From, p0);
        TacticalMap->Coords_To_Client(b.To, p1);
        if (!b.IsBolt) {
            bool half = b.Left * 2 <= b.Duration;
            unsigned short outer = Pixel(b.Outer);
            Draw_Line(base, pitch, window, p0.X, p0.Y - 1, p1.X, p1.Y - 1, outer, true);
            Draw_Line(base, pitch, window, p0.X, p0.Y + 1, p1.X, p1.Y + 1, outer, true);
            Draw_Line(base, pitch, window, p0.X, p0.Y, p1.X, p1.Y, Pixel(b.Inner), half);
            continue;
        }
        unsigned char const *colors[3] = {deep, blue, white};
        int spread = abs(p1.X - p0.X) + abs(p1.Y - p0.Y);
        spread = spread / 12 + 2;
        for (int k = 0; k < 3; k++) {
            unsigned short c = Pixel(colors[k]);
            int x = p0.X, y = p0.Y;
            for (int s = 1; s <= BOLT_SEGMENTS; s++) {
                int nx = p0.X + (p1.X - p0.X) * s / BOLT_SEGMENTS;
                int ny = p0.Y + (p1.Y - p0.Y) * s / BOLT_SEGMENTS;
                if (s < BOLT_SEGMENTS) {
                    nx += NonCriticalRandom.Random_Ranged(-spread, spread);
                    ny += NonCriticalRandom.Random_Ranged(-spread, spread);
                }
                Draw_Line(base, pitch, window, x, y, nx, ny, c, k < 2);
                x = nx;
                y = ny;
            }
        }
    }
    TempSurface->Unlock();
}
