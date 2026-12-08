// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// Drawing the objects of the tactical view (Objdraw.h). The functions keep
// the exe's order of operations; what the port does not have yet (the
// selection, fog, cloaking, disguise, harvester and bridge cases, the Z
// shapes, AnimClass) is listed where the exe would branch.

#include "Objdraw.h"
#include "CaptureManager.h"  // Phase 7 (mind control links)
#include "Target.h"
#include "Ebolt.h"  // m5.3 finishing

#include "Building.h"
#include "Ccini.h"
#include "Cell.h"
#include "ColorScheme.h"
#include "Convert.h"
#include "Dsurface.h"
#include "Externs.h"
#include "Foot.h"
#include "House.h"
#include "Infantry.h"
#include "Layer.h"
#include "LightConvert.h"
#include "Map.h"
#include "Matrix3d.h"
#include "Mixfile.h"
#include "Mouse.h"
#include "Rules.h"
#include "Shape.h"
#include "Options.h"
#include "Production.h"  // Palette_Drawer (NormalDrawer 0x008323C4)
#include "Tactical.h"
#include "Terrain.h"
#include "Type.h"
#include "Unit.h"
#include "Voxel.h"
#include "Zbuffer.h"
#include "ra2_platform.h"
#include "ra2_prof.h"

#include <stdlib.h>
#include <string.h>
#include "Dirtyrec.h"  // port (Phase 8 spike): render_dirty

/*
 * The rules values the drawers read (RulesClass +0x1418, +0x141C [AudioVisual]
 * ExtraUnitLight / ExtraInfantryLight as ftol(value * 1000) by 0x00643E10;
 * +0x1368 ConditionYellow). The port's RulesClass does not keep them yet;
 * they are read here once per rules file.
 */

static struct {
    CCINIClass const *Ini;
    int ExtraUnitLight;
    int ExtraInfantryLight;
    double ConditionYellow;
} DrawRules = {0, 0, 0, 0.5};

static void Read_Draw_Rules(void)
{
    static int DrawRulesIniGen = -1;  // campaign pass 2: the rules caches (Externs.h)
    if (RuleINI == 0 || (DrawRules.Ini == RuleINI && DrawRulesIniGen == RulesGeneration))
        return;
    DrawRules.Ini = RuleINI;
    DrawRulesIniGen = RulesGeneration;
    DrawRules.ExtraUnitLight = (int)(RuleINI->Get_Double("AudioVisual", "ExtraUnitLight", 0.0) * 1000.0);
    DrawRules.ExtraInfantryLight =
        (int)(RuleINI->Get_Double("AudioVisual", "ExtraInfantryLight", 0.0) * 1000.0);
    DrawRules.ConditionYellow = RuleINI->Get_Double("AudioVisual", "ConditionYellow", 0.5);
    RA2Log("Objdraw: ExtraUnitLight %d, ExtraInfantryLight %d, ConditionYellow %g",
           DrawRules.ExtraUnitLight, DrawRules.ExtraInfantryLight, DrawRules.ConditionYellow);
}

/*
 * Object_Blit: the Z/alpha/darken blits.
 */

// game.exe 0x007CE168: the Z gradients (six ints each): +4 the rounding
// step, +8/+0xC the row counter's step and period, +0x10 the change of the
// Z value per period, +0x14 (byte) 0 for the upright gradient whose value
// counts from the rectangle's bottom row.
struct ZGradientStruct {
    int Unused;
    int Step;
    int CountStep;
    int Period;
    int Change;
    int FromTop;
};
static ZGradientStruct const ZGradients[4] = {
    {1, 1, 1, 1, -1, 1},  // 0 flat (one less per row, as the tiles)
    {2, 3, 2, 3, -1, 1},  // 1
    {1, 3, 1, 3, 1, 0},   // 2 upright (one more per three rows from the top)
    {1, 1, -1, -1, -1, 1} // 3
};

// ---- m5.3 finishing (combat) ----
// The colour `c` over `d`: level 1 keeps 3/4 of `c`, 2 half, 3 a quarter
// (the masks clear the bits the shifts carry over from the next channel).
static inline unsigned short Blend_Translucent(unsigned short c, unsigned short d, int level,
                                               unsigned short mask7f, unsigned short mask3f)
{
    if (level == 2)
        return (unsigned short)(((c >> 1) & mask7f) + ((d >> 1) & mask7f));
    if (level == 1)
        return (unsigned short)(((c >> 1) & mask7f) + ((c >> 2) & mask3f) + ((d >> 2) & mask3f));
    return (unsigned short)(((c >> 2) & mask3f) + ((d >> 1) & mask7f) + ((d >> 2) & mask3f));
}
// ---- end ----

void Object_Blit(Surface &dest, Rect const &window, int x, int y, unsigned char const *pixels,
                 int pitch, int width, int height, unsigned flags, ConvertClass *convert,
                 int zadjust, int zgradient, int brightness, bool rle)
{
    if (pixels == 0 || width <= 0 || height <= 0 || convert == 0)
        return;
    if (dest.Get_Bytes_Per_Pixel() != 2)
        return;
    // Clip to the window and the surface (Blit_Clip 0x007753B0).
    int left = window.X + x;
    int top = window.Y + y;
    int x0 = left, y0 = top, x1 = left + width, y1 = top + height;
    if (x0 < window.X)
        x0 = window.X;
    if (y0 < window.Y)
        y0 = window.Y;
    if (x1 > window.X + window.Width)
        x1 = window.X + window.Width;
    if (y1 > window.Y + window.Height)
        y1 = window.Y + window.Height;
    if (x0 < 0)
        x0 = 0;
    if (y0 < 0)
        y0 = 0;
    if (x1 > dest.Get_Width())
        x1 = dest.Get_Width();
    if (y1 > dest.Get_Height())
        y1 = dest.Get_Height();
    if (x0 >= x1 || y0 >= y1)
        return;
    int w = x1 - x0;
    int h = y1 - y0;

    bool darken = (flags & SHAPE_DARKEN) != 0;
    bool zread = (flags & (SHAPE_ZREAD | SHAPE_ZREADWRITE)) != 0 && ZBuffer != 0;
    bool alpha = (flags & SHAPE_ALPHA) != 0;
    unsigned short const *colors = (unsigned short const *)convert->Get_Palette_Data();
    unsigned short const *remap = 0;
    if (!darken && alpha) {
        // BlitTransXlatAlphaZRead (0x00488870): the alpha level's row of
        // the shade table 0x0041E3E0, the shade per pixel from the alpha
        // buffer, the full tables.
        int level = (brightness < 0 ? 0 : brightness) * 0x105 >> 11;
        if (level > 0xFE)
            level = 0xFE;
        remap = Alpha_Lighting_Remap(convert->Get_Shade_Count()) + level * 256;
        colors = (unsigned short const *)convert->Get_Full_Color_Data();
    }
    if (colors == 0 && !darken)
        return;
    unsigned short mask = DSurface_ColorMask7F;
    // ---- m5.3 finishing (combat): the translucent blits (flags & 6 =
    // 2/4/6, 25/50/75 % see-through; BlitTransLucent25/50/75...) as
    // shift-and-mask blends, one test per pixel on the opaque path.
    int trans = darken ? 0 : (int)(flags & 6) >> 1;
    unsigned short mask3 = DSurface_ColorMask3F;
    // ---- end ----

    // Bit_Blit's Z value of the first row and its counter.
    ZGradientStruct const &g = ZGradients[zgradient & 3];
    int zval = 0;
    int counter = 0;
    if (zread) {
        int base = ZBuffer->MaxValue + ZBuffer->Bounds.Y;
        if (!g.FromTop) {
            int q = g.Period / g.CountStep;
            zval = ((int)(unsigned short)(base - (y0 + h - 1)) + zadjust) / q * q - h / q;
            counter = g.Period - h % q;
            if (counter == g.Period) {
                counter = 0;
                zval += g.Change;
            }
        } else {
            zval = ((int)(unsigned short)(base - y0) + zadjust) / g.Step * g.Step;
        }
    }

    Dirty_Note(&dest, x0, y0, w, h);  // port (render_dirty)
    unsigned short *base = (unsigned short *)dest.Lock(0, 0);
    if (base == 0)
        return;
    int dpitch = dest.Get_Pitch() / 2;
    // RLE: the first clipped row (each row starts with its length).
    unsigned char const *rlerow = pixels;
    bool rleend = false;
    if (rle) {
        for (int r = 0; r < y0 - top && !rleend; r++) {
            int length = WW_Get_LE16(rlerow);
            if (length <= 0)
                rleend = true;
            else
                rlerow += length;
        }
    }
    for (int row = 0; row < h; row++) {
        int sy = y0 + row;
        if (rle) {
            // The row's literal pixels inside columns [x0 - left, + w);
            // everything else is transparent (Unpack_RLE's rule: a row
            // ends at its length or the frame width, rows after a length
            // of 0 or less are empty).
            if (!rleend) {
                int length = WW_Get_LE16(rlerow);
                unsigned char const *p = rlerow + 2;
                unsigned char const *end = rlerow + length;
                int c0 = x0 - left;
                int c1 = c0 + w;
                unsigned short *to = base + sy * dpitch + x0;
                unsigned short *zrow = 0;
                unsigned short *arow = 0;
                if (zread)
                    zrow = ZBuffer->Get_Buffer(x0 - ZBuffer->Bounds.X, sy - ZBuffer->Bounds.Y);
                if (remap != 0 && ABuffer != 0)
                    arow = ABuffer->Get_Buffer(x0 - ABuffer->Bounds.X, sy - ABuffer->Bounds.Y);
                int col = 0;
                while (p < end && col < width && col < c1) {
                    if (*p == 0) {
                        if (p + 1 >= end)
                            break;
                        col += p[1];
                        p += 2;
                        continue;
                    }
                    unsigned char pixel = *p++;
                    int i = col++ - c0;
                    if (i < 0)
                        continue;
                    if (zrow != 0) {
                        unsigned short *zp = ZBuffer->Wrap(zrow + i);
                        if (!(zval < (int)*zp))
                            continue;
                    }
                    if (darken) {
                        to[i] = (unsigned short)((to[i] >> 1) & mask);
                    } else {
                        unsigned short c;
                        if (remap != 0) {
                            unsigned short shade = 0x7F;
                            if (arow != 0)
                                shade = *ABuffer->Wrap(arow + i);
                            c = colors[remap[shade] | pixel];
                        } else {
                            c = colors[pixel];
                        }
                        to[i] = trans == 0 ? c : Blend_Translucent(c, to[i], trans, mask, mask3);
                    }
                }
                if (length <= 0)
                    rleend = true;
                else
                    rlerow += length;
            }
            if (zread) {
                counter += g.CountStep;
                if (counter >= g.Period) {
                    zval += g.Change;
                    counter -= g.Period;
                }
            }
            continue;
        }
        unsigned char const *from = pixels + (sy - top) * pitch + (x0 - left);
        unsigned short *to = base + sy * dpitch + x0;
        unsigned short *zbuf = 0;
        unsigned short *abuf = 0;
        if (zread)
            zbuf = ZBuffer->Get_Buffer(x0 - ZBuffer->Bounds.X, sy - ZBuffer->Bounds.Y);
        if (remap != 0 && ABuffer != 0)
            abuf = ABuffer->Get_Buffer(x0 - ABuffer->Bounds.X, sy - ABuffer->Bounds.Y);
        for (int i = 0; i < w; i++) {
            unsigned char pixel = from[i];
            bool draw = pixel != 0;
            if (zbuf != 0) {
                if (draw && !(zval < (int)*zbuf))
                    draw = false;
                zbuf = ZBuffer->Wrap(zbuf + 1);
            }
            if (draw) {
                if (darken) {
                    to[i] = (unsigned short)((to[i] >> 1) & mask);
                } else {
                    unsigned short c = remap != 0 ? colors[remap[abuf != 0 ? *abuf : 0x7F] | pixel] : colors[pixel];
                    to[i] = trans == 0 ? c : Blend_Translucent(c, to[i], trans, mask, mask3);
                }
            }
            if (abuf != 0)
                abuf = ABuffer->Wrap(abuf + 1);
        }
        if (zread) {
            counter += g.CountStep;
            if (counter >= g.Period) {
                zval += g.Change;
                counter -= g.Period;
            }
        }
    }
    dest.Unlock();
}

// game.exe 0x0049EEA0 for the object blits
void Object_Draw_Shape(Surface &dest, ConvertClass *convert, SHPStruct const *shape, int frame,
                       Point2D const &point, Rect const &window, unsigned flags, int zadjust,
                       int zgradient, int brightness)
{
    if (shape == 0 || convert == 0)
        return;
    unsigned char const *data = SHP_Get_Frame_Data(shape, frame);
    if (data == 0)
        return;
    Rect bounds = SHP_Get_Frame_Bounds(shape, frame);
    if (bounds.Width <= 0 || bounds.Height <= 0)
        return;
    int x = point.X;
    int y = point.Y;
    if (flags & SHAPE_CENTER) {
        x -= SHP_Get_Width(shape) / 2;
        y -= SHP_Get_Height(shape) / 2;
    }
    x += bounds.X;
    y += bounds.Y;
    // Port: a frame that misses the window and the surface (Object_Blit's
    // clip) is left before it is unpacked; Object_Blit would draw nothing.
    int left = window.X + x;
    int top = window.Y + y;
    if (left >= window.X + window.Width || top >= window.Y + window.Height
        || left + bounds.Width <= window.X || top + bounds.Height <= window.Y
        || left >= dest.Get_Width() || top >= dest.Get_Height() || left + bounds.Width <= 0
        || top + bounds.Height <= 0)
        return;
    Object_Blit(dest, window, x, y, data, bounds.Width, bounds.Width, bounds.Height, flags,
                convert, zadjust, zgradient, brightness, SHP_Frame_Is_RLE(shape, frame));
}

// game.exe 0x006D1510 (the parts at rest; see Objdraw.h)
void Techno_Draw_Object(TechnoClass *techno, ConvertClass *convert, SHPStruct const *shape,
                        int frame, Point2D const &point, Rect const &window, int zadjust,
                        int zgradient, bool shadow, int intensity)
{
    if (shape == 0 || convert == 0 || TempSurface == 0)
        return;
    // Visual_Character 1..4 (translucent, cloaked), the selection
    // remap (vtable +0x3D0) and the staging case (+0x5BB) are not
    // ported: normal objects only.
    unsigned flags = SHAPE_ZREAD & 0x2000;  // 0x2000: the Z read
    flags |= SHAPE_ALPHA;
    Object_Draw_Shape(*TempSurface, convert, shape, frame, point, window,
                      flags | SHAPE_CENTER | SHAPE_0x400, zadjust - 2, zgradient, intensity);
    if (!shadow)
        return;
    int z = -TacticalClass::Adjust_For_Z(techno->Coord.Z) - 2;
    Object_Draw_Shape(*TempSurface, convert, shape, frame + SHP_Get_Frame_Count(shape) / 2, point,
                      window, (flags & ~6U) | SHAPE_CENTER | SHAPE_0x400 | SHAPE_DARKEN, z - 2, 0,
                      1000);
}

/*
 * The voxel image cache (TechnoClass vtable +0x3D8, 0x006D1D00): every
 * rendered part image of a type at a key, kept in the voxel arena
 * (0x0069A1D0) and drawn again from there (0x006D29D0). The exe keeps one
 * cache per type part (TechnoType +0x214 body, +0x228 turret, +0x23C
 * shadow, +0x250 barrel) keyed by the locomotor's key (ramp, facing,
 * frame). The port's key holds the same inputs explicitly.
 */

struct VoxelCacheEntry {
    void const *Type;
    int Part;
    unsigned Key1;
    unsigned Key2;
    VoxelImageRect Rect;
    unsigned char *Pixels;  // Rect.Width x Rect.Height
    VoxelCacheEntry *Next;
};

enum { VOXEL_CACHE_BUCKETS = 512 };
static VoxelCacheEntry *VoxelCache[VOXEL_CACHE_BUCKETS];
static int VoxelCacheImages = 0;
static int VoxelCacheBytes = 0;

static unsigned Voxel_Cache_Hash(void const *type, int part, unsigned key1, unsigned key2)
{
    unsigned h = (unsigned)(unsigned long)type * 2654435761U;
    h ^= (unsigned)part * 0x9E3779B9U;
    h ^= key1 * 0x85EBCA6BU;
    h ^= key2 * 0xC2B2AE35U;
    h ^= h >> 15;
    return h % VOXEL_CACHE_BUCKETS;
}

static VoxelCacheEntry *Voxel_Cache_Find(void const *type, int part, unsigned key1, unsigned key2)
{
    for (VoxelCacheEntry *e = VoxelCache[Voxel_Cache_Hash(type, part, key1, key2)]; e != 0;
         e = e->Next)
        if (e->Type == type && e->Part == part && e->Key1 == key1 && e->Key2 == key2)
            return e;
    return 0;
}

// The image just rendered into the voxel buffer copied into `e`.
static void Voxel_Copy_Image(VoxelCacheEntry &e, VoxelImageRect const &rect)
{
    e.Rect = rect;
    int w = rect.Width > 0 ? rect.Width : 0;
    int h = rect.Height > 0 ? rect.Height : 0;
    e.Rect.Width = w;
    e.Rect.Height = h;
    e.Pixels = new unsigned char[w * h > 0 ? w * h : 1];
    for (int y = 0; y < h; y++) {
        int sy = rect.Y + y;
        unsigned char *to = e.Pixels + y * w;
        for (int x = 0; x < w; x++) {
            int bx = rect.X + x;
            to[x] = (bx >= 0 && bx < VOXEL_BUFFER_SIZE && sy >= 0 && sy < VOXEL_BUFFER_SIZE)
                        ? VoxelBuffer[sy * VOXEL_BUFFER_SIZE + bx]
                        : 0;
        }
    }
}

// The image just rendered into the voxel buffer, stored.
static VoxelCacheEntry *Voxel_Cache_Store(void const *type, int part, unsigned key1, unsigned key2,
                                          VoxelImageRect const &rect)
{
    VoxelCacheEntry *e = new VoxelCacheEntry;
    e->Type = type;
    e->Part = part;
    e->Key1 = key1;
    e->Key2 = key2;
    Voxel_Copy_Image(*e, rect);
    unsigned bucket = Voxel_Cache_Hash(type, part, key1, key2);
    e->Next = VoxelCache[bucket];
    VoxelCache[bucket] = e;
    VoxelCacheImages++;
    VoxelCacheBytes += e->Rect.Width * e->Rect.Height;
    return e;
}

// An image that is not cached (DisableVoxelCache/DisableShadowCache): the
// one buffer, reused.
static VoxelCacheEntry *Voxel_Uncached(VoxelImageRect const &rect)
{
    static VoxelCacheEntry entry;
    delete[] entry.Pixels;
    entry.Pixels = 0;
    Voxel_Copy_Image(entry, rect);
    return &entry;
}

void Voxel_Cache_Stats(int &images, int &bytes)
{
    images = VoxelCacheImages;
    bytes = VoxelCacheBytes;
}

/*
 * The unit voxel draw (0x006FF690).
 */

// 0x00AD0604: the 256 x 256 8-bit staging surface the parts are drawn
// into (Fill(0) at creation, 0x0070A900), and 0x00AD0490..0x00AD049C its
// dirty rectangle.
static BSurface *Staging = 0;
static Rect StagingDirty = {0, 0, 0, 0};

static BSurface &Staging_Surface(void)
{
    if (Staging == 0) {
        Staging = new BSurface(256, 256, 1, 0);
        Staging->Fill(0);
    }
    return *Staging;
}

// The dirty rectangle's union with a drawn part (0x006D1D00's tail for
// units).
static void Staging_Add_Dirty(int x, int y, int w, int h)
{
    if (w <= 0 || h <= 0)
        return;
    if (StagingDirty.Width <= 0 || StagingDirty.Height <= 0) {
        StagingDirty = Make_Rect(x, y, w, h);
        return;
    }
    int x0 = StagingDirty.X < x ? StagingDirty.X : x;
    int y0 = StagingDirty.Y < y ? StagingDirty.Y : y;
    int x1 = StagingDirty.X + StagingDirty.Width;
    int y1 = StagingDirty.Y + StagingDirty.Height;
    if (x + w > x1)
        x1 = x + w;
    if (y + h > y1)
        y1 = y + h;
    StagingDirty = Make_Rect(x0, y0, x1 - x0, y1 - y0);
}

// A cached part image to the staging surface at the model origin (128,
// 128) (0x006D29D0 through the 8-bit convert 0x00AD0608, plain flags:
// index 0 transparent).
static void Staging_Draw(VoxelCacheEntry const *image)
{
    BSurface &staging = Staging_Surface();
    unsigned char *base = (unsigned char *)staging.Lock(0, 0);
    if (base == 0)
        return;
    int pitch = staging.Get_Pitch();
    int x = 128 + image->Rect.OffsetX;
    int y = 128 + image->Rect.OffsetY;
    int w = image->Rect.Width;
    int h = image->Rect.Height;
    int x0 = x < 0 ? 0 : x, y0 = y < 0 ? 0 : y;
    int x1 = x + w > 256 ? 256 : x + w, y1 = y + h > 256 ? 256 : y + h;
    for (int sy = y0; sy < y1; sy++) {
        unsigned char const *from = image->Pixels + (sy - y) * w + (x0 - x);
        unsigned char *to = base + sy * pitch + x0;
        for (int sx = x0; sx < x1; sx++, from++, to++)
            if (*from != 0)
                *to = *from;
    }
    staging.Unlock();
    if (x1 > x0 && y1 > y0)
        Staging_Add_Dirty(x0, y0, x1 - x0, y1 - y0);
}

// The 32-step facing index the voxel code uses everywhere: ((dir >> 10)
// + 1) >> 1 & 31 of FacingClass::Current (0x004B8BE0).
static int Facing32(FacingClass const &facing)
{
    unsigned dir = (unsigned short)facing.Current();
    return (int)(((dir >> 10) + 1) >> 1 & 0x1F);
}

// 0x0079D090: -pi/16, the angle of one of the 32 steps.
static double const FacingStep = -0.19634954084936207;

// 0x00AD04E0 (static initialisers 0x006FA1E0..): leptons to voxel units,
// 1 / (Fast_Sqrt(2 * 256 * 256) / 60).
static double Lepton_To_Voxel(void)
{
    static double value = 0.0;
    if (value == 0.0)
        value = 1.0 / ((double)Fast_Sqrt(2.0 * 256.0 * 256.0) / 60.0);
    return value;
}

// Matrix3D 0x00590180 / 0x005900F0 (thiscall; this = this * T(v)).
static void Translate_X(Matrix3D &m, float x)
{
    for (int r = 0; r < 3; r++)
        m.Row[r][3] = (float)((double)x * m.Row[r][0] + m.Row[r][3]);
}
static void Translate(Matrix3D &m, float x, float y, float z)
{
    for (int r = 0; r < 3; r++)
        m.Row[r][3] = (float)((double)x * m.Row[r][0] + m.Row[r][3]);
    for (int r = 0; r < 3; r++)
        m.Row[r][3] = (float)((double)y * m.Row[r][1] + m.Row[r][3]);
    for (int r = 0; r < 3; r++)
        m.Row[r][3] = (float)((double)z * m.Row[r][2] + m.Row[r][3]);
}

// The ramp matrix of a slope (0x00718D60: the table of 0x00718DF0 built at
// start-up). Flat ground (ramp 0) is the identity; the ramps are not
// ported yet (logged once).
static Matrix3D Slope_Matrix(int ramp)
{
    Matrix3D m;
    m.Make_Identity();
    if (ramp != 0) {
        static bool logged = false;
        if (!logged)
            RA2Log("unported: the voxel ramp matrices (0x00718D60), ramp %d drawn flat", ramp);
        logged = true;
    }
    return m;
}

// A voxel part through the cache: the cached image or a new render of
// `object` with `matrix` (camera included) at `frame`, into the staging
// surface (0x006D1D00; DisableVoxelCache renders every time).
enum { PART_BODY, PART_TURRET, PART_BARREL, PART_SHADOW };

static void Draw_Voxel_Part(TechnoTypeClass const *type, int part, unsigned key1, unsigned key2,
                            VoxelStruct const &object, Matrix3D const &matrix, unsigned frame)
{
    VoxelCacheEntry *image = 0;
    if (!type->DisableVoxelCache)
        image = Voxel_Cache_Find(type, part, key1, key2);
    if (image == 0) {
        VoxelImageRect rect;
        Voxel_Render(object, matrix, frame, rect);
        if (type->DisableVoxelCache)
            image = Voxel_Uncached(rect);
        else
            image = Voxel_Cache_Store(type, part, key1, key2, rect);
    }
    Staging_Draw(image);
}

// TechnoClass vtable +0x2C0 (0x006CFEA0 / FootClass 0x004C9930) on flat
// ground: -Adjust_For_Z(z) - 1 (the neighbour cliff and bridge cases are
// not ported).
static int Techno_Z_Adjust(TechnoClass const *techno)
{
    return -TacticalClass::Adjust_For_Z(techno->Coord.Z) - 1;
}

// The cell intensity an object is drawn with: the cell's IntensityNormal
// (+0x10A), 500 less in a shadowed cell (+0x140 bit 16), plus `extra`.
static int Object_Intensity(ObjectClass const *object, int extra)
{
    CellClass *cell = Map[Coord_Cell(object->Coord)];
    int intensity = cell->IntensityNormal;
    if ((cell->Flags & 0x10000) != 0 && !object->OnBridge)
        intensity -= 500;
    return intensity + extra;
}

// game.exe 0x006FF690 (UnitClass vtable +0x4D8) at rest on flat ground.
static void Draw_Unit_Voxel(UnitClass *unit, Point2D const &point, Rect const &window,
                            int intensity)
{
    UnitTypeClass const *type = unit->Type;
    VoxelStruct const &body = type->MainVoxel;
    BSurface &staging = Staging_Surface();
    (void)staging;
    StagingDirty = Make_Rect(0, 0, 0, 0);

    // The locomotor's draw matrix (DriveLocomotionClass 0x004A0050 at rest:
    // the ramp matrix times LocomotionClass::Draw_Matrix 0x0053D030, a
    // rotation by the body facing).
    CellClass *cell = Map[Coord_Cell(unit->Coord)];
    int ramp = 0;  // the locomotor's ramp (+0x18); the slopes are not ported
    int body32 = Facing32(unit->PrimaryFacing);
    Matrix3D rot;
    rot.Make_Identity();
    rot.Rotate_Z((float)((double)(body32 - 8) * FacingStep));
    Matrix3D slope = Slope_Matrix(ramp);
    Matrix3D m;
    Matrix3D::Multiply(m, slope, rot);

    unsigned frames = (body.HVA != 0 && body.HVA->FrameCount != 0) ? body.HVA->FrameCount : 1;
    unsigned frame = 0 % frames;  // +0x430, the HVA frame counter

    Matrix3D full;
    Matrix3D::Multiply(full, VoxelCamera, m);
    unsigned bodykey = (unsigned)(ramp << 10 | body32 << 5 | (frame & 0x1F));
    Draw_Voxel_Part(type, PART_BODY, bodykey, 0, body, full, frame);

    if (type->Turret && type->TurretVoxel.Is_Valid()) {
        // The turret matrix (0x006FFBF8..0x006FFDCD): the body matrix,
        // moved by TurretOffset along the body's X, turned by the turret's
        // facing relative to the body; the barrel's turned about the
        // turret's position by the barrel facing (+0x2C8).
        int turret32 = Facing32(unit->TurretFacing);
        Matrix3D t = m;
        Translate_X(t, (float)((double)type->TurretOffset * Lepton_To_Voxel()));
        double turretangle = (double)(turret32 - 8) * FacingStep;
        double bodyangle = (double)(body32 - 8) * FacingStep;
        t.Rotate_Z((float)(turretangle - bodyangle));
        Matrix3D b = t;
        float tx = t.Row[0][3], ty = t.Row[1][3], tz = t.Row[2][3];
        Translate(b, -tx, -ty, -tz);
        // BarrelFacing (+0x2C8): the constructor sets 0 (a pitch of -pi/2
        // through this formula); the reference shows the barrels level at
        // rest, so the setter that turns it to 0x4000 (step 8, pitch 0)
        // runs before the first draw (not found yet). Pitch 0 here.
        int barrel32 = 8;
        b.Rotate_Y((float)-((double)(barrel32 - 8) * FacingStep));
        Translate(b, tx, ty, tz);
        Matrix3D turretfull, barrelfull;
        Matrix3D::Multiply(turretfull, VoxelCamera, t);
        Matrix3D::Multiply(barrelfull, VoxelCamera, b);
        unsigned key = (unsigned)(ramp << 10 | body32 << 5 | (frame & 0x1F));
        bool barrel = type->BarrelVoxel.Is_Valid();
        unsigned dir = (unsigned short)unit->TurretFacing.Current();
        int quarter = (int)(((dir >> 13) + 1) >> 1 & 3);
        bool after = quarter > 0 && quarter < 3;
        if (barrel && !after)
            Draw_Voxel_Part(type, PART_BARREL, key, (unsigned)turret32, type->BarrelVoxel,
                            barrelfull, frame);
        Draw_Voxel_Part(type, PART_TURRET, key, (unsigned)turret32, type->TurretVoxel, turretfull,
                        frame);
        if (barrel && after)
            Draw_Voxel_Part(type, PART_BARREL, key, (unsigned)turret32, type->BarrelVoxel,
                            barrelfull, frame);
    }

    // 0x006FF3E0 (vtable +0x4E0): the staging surface's dirty rectangle to
    // the logic page through the house's light convert, ZRead | Alpha.
    ConvertClass *convert = House_Light_Convert(unit->House);
    int zadjust = Techno_Z_Adjust(unit);
    int zgradient = 2;  // the locomotor's Z_Gradient (0x0053D4B0)
    if (convert != 0 && StagingDirty.Width > 0 && StagingDirty.Height > 0) {
        unsigned char *base = (unsigned char *)Staging->Lock(0, 0);
        if (base != 0) {
            Object_Blit(*TempSurface, window, point.X + StagingDirty.X - 128,
                        point.Y + StagingDirty.Y - 128,
                        base + StagingDirty.Y * Staging->Get_Pitch() + StagingDirty.X,
                        Staging->Get_Pitch(), StagingDirty.Width, StagingDirty.Height,
                        0x2800, convert, zadjust, zgradient, intensity);
            Staging->Unlock();
        }
    }

    // The shadow (0x004C9A40 -> 0x006D21E0 / 0x006D2810): the body's
    // ShadowIndex section flattened through the locomotor's shadow matrix
    // (0x004A0500 -> 0x0053D0D0: the cell's ramp matrix times the body
    // rotation), not plotted where the staging surface holds the unit,
    // darkening with the Z read.
    if (!type->NoShadow && body.Is_Valid() && type->ShadowIndex >= 0 &&
        type->ShadowIndex < Voxel_Section_Count(body)) {
        Matrix3D shadowm;
        Matrix3D cellslope = Slope_Matrix(cell->SlopeIndex);
        Matrix3D::Multiply(shadowm, cellslope, rot);
        Matrix3D shadowfull;
        Matrix3D::Multiply(shadowfull, VoxelCamera, shadowm);
        unsigned key = (unsigned)(ramp << 10 | cell->SlopeIndex << 5 | body32);
        VoxelCacheEntry *image = 0;
        if (!type->DisableShadowCache)
            image = Voxel_Cache_Find(type, PART_SHADOW, key, 0);
        if (image == 0) {
            VoxelImageRect rect;
            // The shadow point (Shadow_Point 0x0053D1C0: the height's rise)
            // equals the unit's on the ground: the mask offset is 0.
            Voxel_Render_Shadow(body, shadowfull, type->ShadowIndex, type->ConsideredAircraft,
                                Staging, 0, 0, rect);
            if (type->DisableShadowCache)
                image = Voxel_Uncached(rect);
            else
                image = Voxel_Cache_Store(type, PART_SHADOW, key, 0, rect);
        }
        if (convert != 0)
            Object_Blit(*TempSurface, window, point.X + image->Rect.OffsetX,
                        point.Y + image->Rect.OffsetY, image->Pixels, image->Rect.Width,
                        image->Rect.Width, image->Rect.Height, SHAPE_DARKEN | 0x2000, convert,
                        zadjust, zgradient, 1000);
    }

    // The staging surface cleared where it was drawn.
    if (StagingDirty.Width > 0 && StagingDirty.Height > 0)
        Staging->Fill_Rect(StagingDirty, 0);
    StagingDirty = Make_Rect(0, 0, 0, 0);
}

// game.exe 0x00700E70 (vtable +0x10C)
void UnitClass::Draw_It(Point2D const &point, Rect const &clip)
{
    Read_Draw_Rules();
    // point.Y -= (char)+0x59E (the bob of hover units), +14 with +0x37C;
    // Visual_Character 5 (hidden) returns; AddSelectable; the harvester's
    // dig animation: not ported.
    int intensity = Object_Intensity(this, DrawRules.ExtraUnitLight);
    if (Type == 0)
        return;
    if (!Type->Voxel) {
        // 0x007005B0 (vtable +0x4DC): the SHP body. The frame: the
        // standing frames at the body facing (Facings steps clockwise from
        // north); the walk, firing and turret frames are not ported.
        SHPStruct const *shape = Type->Get_Image();
        if (shape == 0)
            return;
        int facings = Type->Facings > 0 ? Type->Facings : 8;
        unsigned dir = (unsigned short)PrimaryFacing.Current();
        int index = (int)((dir * (unsigned)facings + 0x8000U) >> 16) % facings;
        int frame = Type->StartStandFrame + index * (Type->StandingFrames > 0 ? Type->StandingFrames : 1);
        Techno_Draw_Object(this, House_Light_Convert(House), shape, frame, point, clip,
                           Techno_Z_Adjust(this), 2, !Type->NoShadow, intensity);
        return;
    }
    if (!Type->MainVoxel.Is_Valid())
        return;
    RA2_PROF_BEGIN(RA2_PROF_VOXEL);
    Draw_Unit_Voxel(this, point, clip, intensity);
    RA2_PROF_END(RA2_PROF_VOXEL);
}

// game.exe 0x00500550 (vtable +0x10C) on the ground, standing
void InfantryClass::Draw_It(Point2D const &point, Rect const &clip)
{
    Read_Draw_Rules();
    if (Type == 0)
        return;
    SHPStruct const *shape = Type->Get_Image();
    if (shape == 0)
        return;
    int intensity = Object_Intensity(this, DrawRules.ExtraInfantryLight);
    // m5.2-W: 0x00500350 (InfantryClass::Shape_Number, Infantry.cpp): the
    // sequence's frame at its stage and the facing's eighth.
    int frame = Shape_Number();
    // The parachute and the jumpjet shadow (heights above 0) are not
    // ported. Draw_Object with the Z adjust -10 (0x007DAEB8), gradient 2.
    int zadjust = Techno_Z_Adjust(this) + -10;
    bool shadow = !Type->NoShadow && Height() == 0;
    Techno_Draw_Object(this, House_Light_Convert(House), shape, frame, point, clip, zadjust, 2,
                       shadow, intensity);
}

// game.exe 0x0043BE20 at rest: the stage (+0xE0, 0) when healthy, the
// damaged frame 1 at or below ConditionYellow.
static int Building_Shape_Number(BuildingClass const *building)
{
    BuildingTypeClass const *type = building->Type;
    if (type->Strength > 0 &&
        (double)building->Strength / (double)type->Strength <= DrawRules.ConditionYellow)
        return 1;
    return 0;
}

// game.exe 0x0043A5E0 (vtable +0x10C) for a building standing idle
void BuildingClass::Draw_It(Point2D const &point, Rect const &clip)
{
    Read_Draw_Rules();
    if (Type == 0)
        return;
    SHPStruct const *shape = Type->Get_Image();
    if (shape == 0)
        return;
    // The gate (0x13) and wall (0x10/0x12) special cases, the buildup
    // (BState 0) and the Z shape (0x0085029C at ZShapePointMove,
    // AdjustForZShapeMove) are not ported.
    ConvertClass *convert = House_Light_Convert(House);
    CellClass *cell = Map[Coord_Cell(Coord)];
    int intensity = cell->IntensityNormal + Type->ExtraLight;
    if (Type->TerrainPalette) {
        // 0x006D1510's TerrainPalette case: the cell's light convert and
        // its terrain intensity.
        if (cell->LightConvert == 0)
            cell->Init_Light_Convert(0, 0x10000, 0, 1000, 1000, 1000);
        convert = cell->LightConvert;
        intensity = cell->IntensityTerrain;
    }
    if (convert == 0 || clip.Height <= 0)
        return;
    // --- m5.4: the buildup (BState 0; 0x0043BE20 gives the stage, the
    // shape is the type's Buildup=) while it is built or sold. ---
    if (Build.BState == 0 && Type->Buildup != 0) {
        int count = SHP_Get_Frame_Count(Type->Buildup) / 2;
        int stage = Build.Stage;
        if (stage >= count)
            stage = count - 1;
        if (stage < 0)
            stage = 0;
        Techno_Draw_Object(this, convert, Type->Buildup, stage, point, clip,
                           Type->NormalZAdjust - TacticalClass::Adjust_For_Z(Coord.Z), 2,
                           !Type->NoShadow, intensity);
        return;
    }
    // --- end m5.4 ---
    int frame = Building_Shape_Number(this);
    int half = SHP_Get_Frame_Count(shape) / 2;
    if (frame >= half)
        frame = half > 0 ? half - 1 : 0;
    int zadjust = Type->NormalZAdjust - TacticalClass::Adjust_For_Z(Coord.Z);
    Techno_Draw_Object(this, convert, shape, frame, point, clip, zadjust, 2, !Type->NoShadow,
                       intensity);
    if (Type->BibShape != 0) {
        int bibframe = frame;
        int bibhalf = SHP_Get_Frame_Count(Type->BibShape) / 2;
        if (bibframe >= bibhalf)
            bibframe = bibhalf > 0 ? bibhalf - 1 : 0;
        Techno_Draw_Object(this, convert, Type->BibShape, bibframe, point, clip,
                           -1 - TacticalClass::Adjust_For_Z(Coord.Z), 0, true, intensity);
    }
    // The active animations are AnimClass objects in the layers (not
    // ported yet).
}

/*
 * The layer pass.
 */

// game.exe 0x005D34E0 / 0x006FF350 / 0x0043A200 at rest
bool Render_Object(ObjectClass *object, bool force)
{
    if (object == 0 || object->IsInLimbo)
        return false;
    (void)force;
    Point2D point;
    bool visible = TacticalMap->Coords_To_Client(object->Render_Coord(), point);
    if (!visible && object->What_Am_I() != RTTI_BUILDING)
        return false;
    Rect rect = TacticalRect;
    object->Draw_It(point, rect);
    return true;
}

/*
 * The selected objects' health bars (Phase 6 playtest fixes).
 */

namespace {

// game.exe 0x005D5E00 (inferred name Init_Pip_Shapes): PIPBRD.SHP
// 0x00A72FE0 and PIPS.SHP 0x00A72FE4 (PIPS2.SHP and TALKBUBL.SHP, the
// other two, are not used yet). The exe reads them whole; the port keeps
// the MIX's own copy.
SHPStruct const *PipBoardShape = 0;
SHPStruct const *PipsShape = 0;

void Load_Pip_Shapes(void)
{
    static bool loaded = false;
    if (loaded)
        return;
    loaded = true;
    PipBoardShape = (SHPStruct const *)MixFileClass::Retrieve("PIPBRD.SHP");
    PipsShape = (SHPStruct const *)MixFileClass::Retrieve("PIPS.SHP");
    if (PipBoardShape == 0 || PipsShape == 0)
        RA2Log("Health bars: PIPBRD.SHP %p, PIPS.SHP %p", (void const *)PipBoardShape,
               (void const *)PipsShape);
}

void Draw_Pip(SHPStruct const *shape, int frame, int x, int y, unsigned flags)
{
    ConvertClass *drawer = Palette_Drawer();
    if (TempSurface == 0 || drawer == 0 || shape == 0)
        return;
    Point2D at;
    at.X = x;
    at.Y = y;
    CC_Draw_Shape(TempSurface, drawer, shape, frame, at, TacticalRect, flags, 0, 0, 0, 1000);
}

// max(1, ftol(ratio * count)), at most `count` (0x006C4037 / 0x006C4348).
int Filled_Pips(TechnoClass const *techno, int count)
{
    int filled = (int)(techno->Health_Ratio() * (double)count);
    if (filled < 1)
        filled = 1;
    return filled < count ? filled : count;
}

// game.exe 0x006C3F00 (TechnoClass vtable +0x3E0, inferred name
// Draw_Health_Bar; partial): `point` is the object's Center_Coord in
// view coordinates. A building gets a diagonal row of pips along its
// foundation's top edge (PIPS.SHP frame 1 green, 2 yellow, 4 red, 0
// empty); the others PIPBRD.SHP's board (frame 1 infantry, 0 the rest,
// only when selected) and 8 or 17 small pips (PIPS.SHP 15 green, 16
// yellow, 17 red). The passenger/ammo pips (vtable +0x3E4) are not
// ported.
void Draw_Health_Bar(TechnoClass *techno, Point2D const &point)
{
    Load_Pip_Shapes();
    double ratio = techno->Health_Ratio();
    if (techno->What_Am_I() == RTTI_BUILDING) {
        BuildingClass *building = static_cast<BuildingClass *>(techno);
        if (building->Type == 0)
            return;
        // The type's dimension (BuildingTypeClass vtable +0x7C,
        // 0x0045D8B0): the foundation in leptons and Height levels.
        int fw = 1;
        int fh = 1;
        Foundation_Size(building->Type->Foundation, fw, fh);
        int dx = fw * 256;
        int dy = fh * 256;
        int dz = building->Type->Height * CELL_HEIGHT;
        CoordStruct c;
        c.X = -(dx - dx / 2);
        c.Y = dy - dy / 2;
        c.Z = dz;
        Point2D top = TacticalClass::Coords_To_Screen(c);
        c.Y = -c.Y;
        Point2D far = TacticalClass::Coords_To_Screen(c);
        int count = (top.Y - far.Y) / 2;
        if (count <= 0)
            return;
        int filled = Filled_Pips(techno, count);
        int frame = 1;
        if (ratio <= Rule.ConditionRed && techno->Strength > 0)
            frame = 4;
        else if (ratio <= Rule.ConditionYellow)
            frame = 2;
        for (int i = 0; i < count; i++)
            Draw_Pip(PipsShape, i < filled ? frame : 0, point.X + top.X + 3 + count * 4 - i * 4,
                     point.Y + top.Y - count * 2 + 4 + i * 2, SHAPE_CENTER | SHAPE_0x400);
        return;
    }
    bool infantry = techno->What_Am_I() == RTTI_INFANTRY;
    if (techno->IsSelected) {
        if (infantry)
            Draw_Pip(PipBoardShape, 1, point.X + 11, point.Y - 25, SHAPE_CENTER | SHAPE_0x400 | SHAPE_ALPHA);
        else
            Draw_Pip(PipBoardShape, 0, point.X + 1, point.Y - 26, SHAPE_CENTER | SHAPE_0x400 | SHAPE_ALPHA);
    }
    int count = infantry ? 8 : 17;
    int x0 = infantry ? -5 : -15;
    int y0 = infantry ? -24 : -25;
    int filled = Filled_Pips(techno, count);
    int frame = 15;
    if (ratio <= Rule.ConditionYellow)
        frame = 16;
    if (ratio <= Rule.ConditionRed)
        frame = 17;
    for (int i = 0; i < filled; i++)
        Draw_Pip(PipsShape, frame, point.X + x0 + i * 2, point.Y + y0, SHAPE_CENTER | SHAPE_0x400);
}

}  // namespace

// game.exe 0x006A93F0's second pass (0x006A9C9B..): every techno drawn
// this frame whose Center_Coord lies in the view (the same margins as the
// layer pass) gets its extras (vtable +0x108, TechnoClass 0x006C2C40;
// partial: the health bar of a selected object, 0x006C3863). The
// building's selection box (+0x104, 0x006C3B30), the veterancy and
// primary-factory marks, the mouse-over bar and the talk bubble are not
// ported.
static void Draw_Object_Extras(TacticalClass &tactical)
{
    for (int layer = 0; layer < LAYER_COUNT; layer++) {
        for (int i = 0; i < Layers[layer].Count(); i++) {
            ObjectClass *object = Layers[layer][i];
            if (object == 0 || object->IsInLimbo || !object->Is_Techno() || !object->IsSelected)
                continue;
            Point2D screen = TacticalClass::Coords_To_Screen(object->Center_Coord());
            screen.X -= tactical.TacPos.X;
            screen.Y -= tactical.TacPos.Y;
            if (screen.X <= -0x169 || screen.X > TacticalView.Width + 0x168 ||
                screen.Y <= -0xB5 || screen.Y > TacticalView.Height + 0xB4)
                continue;
            Draw_Health_Bar(static_cast<TechnoClass *>(object), screen);
        }
    }
}

/*
 * The action lines (Phase 6 playtest fixes).
 */

// 0x00AC0178 / 0x00AC0180 (a frame timer: start, duration).
static int ActionLineStart = -1;
static int ActionLineDuration = 0;

// game.exe 0x006D7990 (TacticalClass::StartDrawActionLineTimer): 25
// frames from now.
void Start_Action_Line_Timer(void)
{
    ActionLineStart = Frame;
    ActionLineDuration = 0x19;
}

namespace {

// The colour of palette index `index` through the game's PALETTE.PAL
// drawer (0x008323C4 +0x174; the exe takes it apart into R, G, B with the
// pixel format's shifts and puts it together again, which gives the same
// pixel).
unsigned Drawer_Color(int index)
{
    ConvertClass *drawer = Palette_Drawer();
    if (drawer == 0 || drawer->Get_Palette_Data() == 0)
        return 0;
    if (drawer->Get_Bytes_Per_Pixel() == 1)
        return ((unsigned char const *)drawer->Get_Palette_Data())[index];
    return ((unsigned short const *)drawer->Get_Palette_Data())[index];
}

// game.exe 0x006D0510 (TechnoClass::DrawActionLineSegment; the black
// shadow copy and the dashed variant, both off at this caller, are not
// ported): a 3x3 dot at both ends and the line between them, in the
// view's coordinates on the composite surface, clipped to the view.
void Draw_Action_Line_Segment(CoordStruct const &from, CoordStruct const &to, unsigned color)
{
    if (TempSurface == 0 || TacticalMap == 0)
        return;
    Point2D a;
    Point2D b;
    TacticalMap->Coords_To_Client(from, a);
    TacticalMap->Coords_To_Client(to, b);
    Rect dot = Make_Rect(a.X - 1, a.Y - 1, 3, 3);
    TempSurface->Fill_Rect(TacticalRect, dot, color);
    dot = Make_Rect(b.X - 1, b.Y - 1, 3, 3);
    TempSurface->Fill_Rect(TacticalRect, dot, color);
    TempSurface->Draw_Line(TacticalRect, a, b, color);
}

// game.exe 0x004CA8B0 (FootClass vtable +0x3CC, Draw_Action_Lines; the
// argument `force` 0 from the tactical draw): while the timer runs, a
// line from the object to its target (palette index 8) or, without one,
// to the last queued navigation target or the NavCom (index 3). The
// bridge height of a bridge cell destination is not ported.
void Draw_Action_Lines(FootClass *foot)
{
    if (foot->TarCom == 0 && foot->Destination == 0)
        return;
    if (ActionLineStart == -1 || Frame - ActionLineStart >= ActionLineDuration)
        return;
    if (foot->TarCom != 0) {
        Draw_Action_Line_Segment(foot->Center_Coord(), foot->TarCom->Center_Coord(),
                                 Drawer_Color(8));
        return;
    }
    AbstractClass *to = foot->NavQueue.Count() > 0 ? foot->NavQueue[foot->NavQueue.Count() - 1]
                                                   : foot->Destination;
    if (to == 0)
        return;
    Draw_Action_Line_Segment(foot->Coord, to->Center_Coord(), Drawer_Color(3));
}

// ---- Phase 7: mind control ----
// game.exe 0x00468150 (CaptureManagerClass, inferred name Draw_Links;
// called by TacticalClass::Render 0x006A45A0 for a selected techno whose
// manager holds a victim, whatever the action line option): from the
// controller's fire coordinate (vtable +0xAC, weapon 0) to the victim's
// coordinate raised by 0x46, drawn by 0x006D0990 (an arc in the
// controller house's colour, +0x55E9). Port: a straight action line
// segment in palette index 8.
void Draw_Capture_Link(TechnoClass *techno)
{
    CaptureManagerClass *manager = techno->CaptureManager;
#if RA2_YURI
    // m9.3: gamemd.exe 0x00472160, a link to every node's victim.
    if (manager == 0)
        return;
    for (int i = 0; i < manager->ControlNodes.Count(); i++) {
        TechnoClass *victim = manager->ControlNodes[i]->Unit;
        if (victim == 0)
            continue;
        CoordStruct to = victim->Coord;
        to.Z += 0x46;
        Draw_Action_Line_Segment(techno->Fire_Coord(0), to, Drawer_Color(8));
    }
#else
    if (manager == 0 || manager->Controlled == 0)
        return;
    CoordStruct to = manager->Controlled->Coord;
    to.Z += 0x46;
    Draw_Action_Line_Segment(techno->Fire_Coord(0), to, Drawer_Color(8));
#endif
}
// ---- end ----

}  // namespace

// game.exe 0x006A45A0's loop after the layers (0x006A4F1D..): the
// player's selected technos draw their action lines (vtable +0x3CC) when
// Options.UnitActionLines (0x007F7110) is on; the buildings' (0x00453BE0)
// draw nothing yet in the port, the followed object (0x00468150) is not
// ported.
void Draw_All_Action_Lines(void)
{
    // Phase 7: the mind control links of the selection (0x00468150).
    for (int i = 0; i < CurrentObjects.Count(); i++) {
        ObjectClass *object = CurrentObjects[i];
        if (object != 0 && !object->IsInLimbo && Is_Techno_RTTI(object->What_Am_I()))
            Draw_Capture_Link(static_cast<TechnoClass *>(object));
    }
    if (!Options.UnitActionLines || PlayerPtr == 0)
        return;
    for (int i = 0; i < CurrentObjects.Count(); i++) {
        ObjectClass *object = CurrentObjects[i];
        if (object == 0 || object->IsInLimbo || object->Owner() != PlayerPtr)
            continue;
        RTTIType rtti = object->What_Am_I();
        if (rtti != RTTI_UNIT && rtti != RTTI_INFANTRY && rtti != RTTI_AIRCRAFT)
            continue;
        Draw_Action_Lines(static_cast<FootClass *>(object));
    }
}

// game.exe 0x006A93F0 (argument 1)
void Draw_Object_Layers(TacticalClass &tactical)
{
    if (TempSurface == 0)
        return;
    // Port test switch: RA2_DRAW_OBJECTS=0 leaves the objects out (the
    // comparisons with the reference mask the object pixels with it).
    static int enabled = -1;
    if (enabled < 0)
        enabled = getenv("RA2_DRAW_OBJECTS") == 0 || atoi(getenv("RA2_DRAW_OBJECTS")) != 0;
    if (!enabled)
        return;
    int w = TacticalRect.Width;
    int h = TacticalRect.Height;
    // The lepton box of the view (IsoMatrix: screen pixels to leptons).
    Vector3 p;
    p.X = (float)(tactical.TacPos.X + w / 2);
    p.Y = (float)(tactical.TacPos.Y - h);
    p.Z = 0.0f;
    Vector3 c0 = Matrix3D::Transform(tactical.IsoMatrix, p);
    p.X = (float)(tactical.TacPos.X + w * 2);
    p.Y = (float)(tactical.TacPos.Y + h / 2);
    Vector3 c1 = Matrix3D::Transform(tactical.IsoMatrix, p);
    p.X = (float)(tactical.TacPos.X - w);
    Vector3 c2 = Matrix3D::Transform(tactical.IsoMatrix, p);
    int x0 = (int)c0.X;
    int y0 = (int)c0.Y;
    int wx = ((int)c1.X - x0) * 2;
    int wy = ((int)c2.Y - y0) * 2;

    for (int layer = LAYER_UNDERGROUND; layer < LAYER_COUNT; layer++) {
        LayerClass &list = Layers[layer];
        for (int i = 0; i < list.Count(); i++) {
            ObjectClass *object = list[i];
            if (object == 0)
                continue;
            if (object->What_Am_I() == RTTI_TERRAIN) {
                // Animated or falling terrain (the rest is drawn by the
                // tile pass, 0x006A9E10) when its coordinate is in the box
                // (the fog test 0x005683C0 is not ported: no fog).
                TerrainClass *terrain = (TerrainClass *)object;
                CoordStruct const &c = object->Coord;
                if (terrain->Is_Drawn_In_Layers() && c.X >= x0 && c.X < x0 + wx && c.Y >= y0 &&
                    c.Y < y0 + wy)
                    terrain->Render(TacticalRect, true);
                continue;
            }
            // --- m5.3 combat: anims and bullets (0x006A93F0's non-techno
            // branch): the centre in the lepton box, then Render (an anim
            // still in its LoopDelay draws nothing, AnimClass::Draw_It). ---
            if (object->What_Am_I() == RTTI_ANIM || object->What_Am_I() == RTTI_BULLET
                || object->What_Am_I() == RTTI_PARTICLE) {  // m5.3 finishing
                CoordStruct c = object->Center_Coord();
                if (c.X >= x0 && c.X < x0 + wx && c.Y >= y0 && c.Y < y0 + wy)
                    Render_Object(object, true);
                continue;
            }
            // --- end m5.3 ---
            if (!object->Is_Techno())
                continue;  // the rest: other drawers
            RTTIType rtti = object->What_Am_I();
            bool foot = rtti == RTTI_UNIT || rtti == RTTI_INFANTRY || rtti == RTTI_AIRCRAFT;
            if (foot) {
                // The fog test (session flag 0x1000) is skipped for feet.
                Point2D screen = TacticalClass::Coords_To_Screen(object->Center_Coord());
                screen.X -= tactical.TacPos.X;
                screen.Y -= tactical.TacPos.Y;
                if (screen.X <= -0x169 || screen.X > TacticalView.Width + 0x168 ||
                    screen.Y <= -0xB5 || screen.Y > TacticalView.Height + 0xB4)
                    continue;
                // DrawBehind (+0x104, the selection brackets) and the
                // extras (+0x108, health and pips) draw nothing at rest.
                Render_Object(object, true);
            } else {
                CoordStruct const &c = object->Coord;
                if (c.X < x0 || c.X >= x0 + wx || c.Y < y0 || c.Y >= y0 + wy)
                    continue;
                Render_Object(object, true);
            }
        }
    }
    Beam_Draw(tactical);  // m5.3 finishing: the Tesla bolts and Prism lasers
    Draw_Object_Extras(tactical);  // the selected objects' health bars
}
