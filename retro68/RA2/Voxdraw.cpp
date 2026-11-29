// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// The voxel renderer of game.exe 1.006 (Voxdraw.h). The rasterizers are
// hand-written x86 assembly in the exe (0x00798C00 and its neighbours,
// called through the mode table 0x007F9DE0); here they are portable C++
// with the same 16.16-packed 8.8 fixed-point walk, so a pixel lands where
// the exe puts it, carries between the packed halves included.
//
// Floating point follows the exe's x87 code: double intermediates (53-bit
// precision), float where it stores floats, truncation for __ftol.

#include "Voxdraw.h"

#include <stdio.h>
#include <string.h>

#include "Surface.h"
#include "Voxlib.h"
#include "ra2_platform.h"

unsigned char VoxelBuffer[VOXEL_BUFFER_SIZE * VOXEL_BUFFER_SIZE + 4];
unsigned char VoxelDepth[VOXEL_BUFFER_SIZE * VOXEL_BUFFER_SIZE];
int VoxelUseZ = 0;
int VoxelFlag4 = 1;
unsigned char VoxelShade[256];
Matrix3D VoxelView;
Vector3 VoxelLight;
Vector3 VoxelShadowOffset;
Matrix3D VoxelCamera;
Vector3 const *VoxelNormals[5];
int VoxelNormalCount[5];

namespace {

// 0x00AE0DE8 (0x88 bytes each, count 0x00AE0CB0): a section's record.
struct SectionRecord
{
    VoxLib const *Lib;  // +0x00
    int Section;        // +0x04
    int Layer;          // +0x08
    int NearCorner;     // +0x0C: the corner with the smallest z
    Vector3 Min;        // +0x10
    Vector3 Max;        // +0x1C
    Vector3 Corner[8];  // +0x28: the projected bounds, y negated
};

// 0x00AF3408 (0x48 bytes each, count 0x00AE3000): a shadow's record.
struct ShadowRecord
{
    VoxLib const *Lib;  // +0x00
    int Section;        // +0x04
    int Layer;          // +0x08
    Vector3 Corner[4];  // +0x0C
    Surface *Mask;      // +0x3C
    int MaskX;          // +0x40
    int MaskY;          // +0x44
};

// What a rasterizer gets (the exe's 0x34-byte block on 0x00719940's
// stack; offsets in the comments).
struct RasterParams
{
    long const *Start;          // +0x00
    long const *End;            // +0x04
    unsigned char const *Data;  // +0x08
    long Column;                // +0x0C: the first column
    long ColumnStepX;           // +0x10
    long ColumnStepY;           // +0x14
    unsigned long Position;     // +0x18: x | y << 16, 8.8 fixed point
    unsigned long StepX;        // +0x1E: per column in x (dx | dy << 16)
    unsigned long StepY;        // +0x24: per column in y
    unsigned long StepZ;        // +0x2A: per voxel in z
    unsigned char SizeX;        // +0x30
    unsigned char SizeY;        // +0x31
    unsigned char SizeZ;        // +0x32
};

SectionRecord Sections[VOXEL_MAX_RECORDS];
int SectionCount;                            // 0x00AE0CB0
SectionRecord *SectionOrder[VOXEL_MAX_RECORDS];  // 0x00AE0CB4
ShadowRecord Shadows[VOXEL_MAX_RECORDS];
int ShadowCount;                             // 0x00AE3000
Vector3 BoundsMin;                           // 0x00AE0A70
Vector3 BoundsMax;                           // 0x00AE0DD8
int LastRect[4];                             // 0x00AE2FF0: x, y, width, height
bool FirstClear = true;                      // 0x007F9D80
unsigned long SpanSteps[256];                // 0x00AF8A10

// The corner table 0x007F9E60, per near corner: base mode (0 walks the
// columns up from the bottom, 1 down from the top), the corner the walk
// starts at, the corners along x, y and z from it, whether x and y start
// at the far end, and the column steps in x and y.
struct CornerWalk
{
    int Mode, Origin, AlongX, AlongY, AlongZ, FromEndX, FromEndY, StepX, StepY;
};
const CornerWalk CornerWalks[8] = {
    {0, 0, 3, 1, 4, 1, 1, -1, -1},
    {0, 1, 2, 0, 5, 1, 0, -1, 1},
    {0, 2, 1, 3, 6, 0, 0, 1, 1},
    {0, 3, 0, 2, 7, 0, 1, 1, -1},
    {1, 4, 7, 5, 0, 1, 1, -1, -1},
    {1, 5, 6, 4, 1, 1, 0, -1, 1},
    {1, 6, 5, 7, 2, 0, 0, 1, 1},
    {1, 7, 4, 6, 3, 0, 1, 1, -1},
};

// __ftol (0x0077F110): truncation toward zero.
inline long Ftol(double value)
{
    return (long)(long long)value;
}

inline unsigned long Pack(long low, long high)
{
    return (unsigned long)(low & 0xFFFF) | ((unsigned long)(high & 0xFFFF) << 16);
}

// The buffer index of a packed position: y's integer part * 256 + x's.
inline unsigned Pixel_Index(unsigned long position)
{
    return (unsigned)(((position >> 16) & 0xFF00) | ((position >> 8) & 0xFF));
}

inline unsigned long LE32(unsigned char const *p)
{
    return (unsigned long)p[0] | ((unsigned long)p[1] << 8) | ((unsigned long)p[2] << 16) |
           ((unsigned long)p[3] << 24);
}

// The z steps of a column: entry k = k voxels up (x | y << 16).
void Build_Span_Steps(RasterParams const &r, unsigned count)
{
    long dx = (short)(r.StepZ & 0xFFFF);
    long dy = (short)(r.StepZ >> 16);
    long x = 0, y = 0;
    count &= 0xFFFFFFFFUL;
    for (unsigned k = 0; k < count && k < 256; k++) {
        SpanSteps[k] = Pack(x, y);
        x += dx;
        y += dy;
    }
}

// game.exe 0x00798C00 (mode 4) and 0x00798E40 (mode 12, `flat`): the
// columns from their start, bottom up. A span: skip, count, count voxels
// (colour, normal; flat: colour only), count again.
void Raster_Up(RasterParams const &r, bool flat)
{
    Build_Span_Steps(r, flat ? (unsigned)(0xFF - r.SizeZ) & 0xFF : r.SizeZ);
    unsigned long position = r.Position;
    long column = r.Column;
    unsigned char const *table = VoxelPal.Table;
    unsigned char rows = r.SizeY;
    do {
        long row_column = column;
        unsigned long row_position = position;
        unsigned char columns = r.SizeX;
        do {
            long offset = r.Start[column];
            if (offset >= 0) {
                unsigned char const *p = r.Data + offset;
                unsigned long b = position;
                unsigned char left = r.SizeZ;
                while (left != 0) {
                    unsigned skip = *p++;
                    left = (unsigned char)(left - skip);
                    b += SpanSteps[skip];
                    unsigned char count = *p++;
                    if (flat) {
                        while (count != 0) {
                            unsigned index = Pixel_Index(b);
                            left--;
                            b += r.StepZ;
                            VoxelBuffer[index] = *p++;
                            count--;
                        }
                    } else {
                        while (count != 0) {
                            unsigned index = Pixel_Index(b);
                            left--;
                            unsigned shade = VoxelShade[p[1]];
                            unsigned colour = p[0];
                            b += r.StepZ;
                            p += 2;
                            VoxelBuffer[index] = table[(shade << 8) | colour];
                            count--;
                        }
                    }
                    p++;
                }
            }
            position += r.StepX;
            column += r.ColumnStepX;
        } while (--columns != 0);
        position = row_position + r.StepY;
        column = row_column + r.ColumnStepY;
    } while (--rows != 0);
}

// game.exe 0x00798D20 (mode 5) and 0x00798F40 (mode 13, `flat`): the
// columns from their end, top down.
void Raster_Down(RasterParams const &r, bool flat)
{
    Build_Span_Steps(r, flat ? (unsigned)(0xFF - r.SizeZ) & 0xFF : r.SizeZ);
    unsigned long position = r.Position;
    long column = r.Column;
    unsigned char const *table = VoxelPal.Table;
    unsigned char rows = r.SizeY;
    do {
        long row_column = column;
        unsigned long row_position = position;
        unsigned char columns = r.SizeX;
        do {
            long offset = r.End[column];
            if (offset >= 0) {
                long at = offset;  // index into r.Data (may step below 0 at the end)
                unsigned long b = position;
                unsigned char left = r.SizeZ;
                while (left != 0) {
                    unsigned char count = r.Data[at];
                    at--;
                    if (flat) {
                        while (count != 0) {
                            unsigned index = Pixel_Index(b);
                            left--;
                            unsigned char colour = r.Data[at];
                            at--;
                            b += r.StepZ;
                            count--;
                            VoxelBuffer[index] = colour;
                        }
                    } else {
                        while (count != 0) {
                            unsigned index = Pixel_Index(b);
                            left--;
                            unsigned shade = VoxelShade[r.Data[at]];
                            unsigned colour = r.Data[at - 1];
                            b += r.StepZ;
                            at -= 2;
                            count--;
                            VoxelBuffer[index] = table[(shade << 8) | colour];
                        }
                    }
                    at--;
                    unsigned skip = r.Data[at];
                    at--;
                    left = (unsigned char)(left - skip);
                    b += SpanSteps[skip];
                }
            }
            position += r.StepX;
            column += r.ColumnStepX;
        } while (--columns != 0);
        position = row_position + r.StepY;
        column = row_column + r.ColumnStepY;
    } while (--rows != 0);
}

// game.exe 0x00719940 (thiscall lib; record, center): the rasterizer's
// block from the record's corners, then the mode table 0x007F9DE0.
void Draw_Section(SectionRecord const &rec, Vector3 const &center)
{
    VoxelSectionTailer const *t = rec.Lib->Section_Tailer(rec.Section, rec.Layer);
    CornerWalk const &walk = CornerWalks[rec.NearCorner & 7];
    RasterParams r;
    r.SizeX = t->SizeX;
    r.SizeY = t->SizeY;
    r.SizeZ = t->SizeZ;
    r.Start = t->SpanStart;
    r.End = t->SpanEnd;
    r.Data = t->SpanData;
    Vector3 const &c0 = rec.Corner[walk.Origin];
    Vector3 const &cx = rec.Corner[walk.AlongX];
    Vector3 const &cy = rec.Corner[walk.AlongY];
    Vector3 const &cz = rec.Corner[walk.AlongZ];
    long sx = r.SizeX, sy = r.SizeY, sz = r.SizeZ;
    r.ColumnStepX = walk.StepX;
    r.ColumnStepY = walk.StepY * sx;
    r.Column = walk.FromEndY * (sy - 1) * sx + walk.FromEndX * (sx - 1);
    long ox = Ftol(((c0.X + 128.0) - center.X) * 256.0);
    long oy = Ftol(((c0.Y + 128.0) - center.Y) * 256.0);
    double dsx = (double)sx, dsy = (float)sy, dsz = (float)sz;
    long dxx = Ftol((cx.X - (double)c0.X) / dsx * 256.0);
    long dyx = Ftol((cy.X - (double)c0.X) / dsy * 256.0);
    long dzx = Ftol((cz.X - (double)c0.X) / dsz * 256.0);
    long dxy = Ftol((cx.Y - (double)c0.Y) / dsx * 256.0);
    long dyy = Ftol((cy.Y - (double)c0.Y) / dsy * 256.0);
    long dzy = Ftol((cz.Y - (double)c0.Y) / dsz * 256.0);
    r.Position = Pack(ox, oy);
    r.StepX = Pack(dxx, dxy);
    r.StepY = Pack(dyx, dyy);
    r.StepZ = Pack(dzx, dzy);
    int mode = walk.Mode;
    if (VoxelUseZ)
        mode |= 2;
    if (VoxelFlag4)
        mode |= 4;
    if (t->NormalsMode == 0)
        mode |= 8;
    switch (mode) {
    case 4: Raster_Up(r, false); break;
    case 5: Raster_Down(r, false); break;
    case 12: Raster_Up(r, true); break;
    case 13: Raster_Down(r, true); break;
    default: {
        // The Z-buffer modes (0x0071A180.., VoxelUseZ) and the ones
        // without bit 2 (0x00798A00/0x00798B00) are never selected by
        // game.exe; not reconstructed.
        static bool logged = false;
        if (!logged)
            RA2LogAlways("unported: voxel rasterizer mode %d", mode);
        logged = true;
        break;
    }
    }
}

// game.exe 0x00719C10 (thiscall lib; record, center): a 2-pixel-wide dot
// per non-empty column at the flattened position; 1 where the mask
// surface is 0 (everywhere without one). Only the low 16 bits of the x
// and y walks count.
void Draw_Shadow(ShadowRecord &rec, Vector3 const &center)
{
    VoxelSectionTailer const *t = rec.Lib->Section_Tailer(rec.Section, rec.Layer);
    unsigned sx = t->SizeX, sy = t->SizeY;
    long const *end = t->SpanEnd;
    Vector3 const &c0 = rec.Corner[2];
    Vector3 const &cx = rec.Corner[1];
    Vector3 const &cy = rec.Corner[3];
    long ox = Ftol(((c0.X + 128.0) - center.X) * 256.0);
    long oy = Ftol(((c0.Y + 128.0) - center.Y) * 256.0);
    rec.MaskX = (int)Ftol((double)rec.MaskX + center.X);
    rec.MaskY = (int)Ftol((double)rec.MaskY + center.Y);
    double dsx = (double)sx, dsy = (float)sy;
    long dxx = Ftol((cx.X - (double)c0.X) / dsx * 256.0);
    long dyx = Ftol((cy.X - (double)c0.X) / dsy * 256.0);
    long dxy = Ftol((cx.Y - (double)c0.Y) / dsx * 256.0);
    long dyy = Ftol((cy.Y - (double)c0.Y) / dsy * 256.0);
    unsigned long x = (unsigned long)ox, y = (unsigned long)oy;
    unsigned column = 0;
    for (unsigned row = 0; row < sy; row++) {
        unsigned long row_x = x, row_y = y;
        unsigned row_column = column;
        for (unsigned i = 0; i < sx; i++) {
            if (end[column] != -1) {
                unsigned index = (unsigned)(((x & 0xFFFF) >> 8) | (y & 0xFF00));
                if (rec.Mask != 0) {
                    int px = (int)((rec.MaskX + ((x >> 8) & 0xFF)) & 0xFFFF);
                    int py = (int)((rec.MaskY + ((y >> 8) & 0xFF)) & 0xFFFF);
                    Point2D a = {px, py};
                    Point2D b = {px + 1, py};
                    unsigned first = rec.Mask->Get_Pixel(a);
                    unsigned second = rec.Mask->Get_Pixel(b);
                    VoxelBuffer[index] = first == 0;
                    VoxelBuffer[index + 1] = second == 0;
                } else {
                    VoxelBuffer[index] = 1;
                    VoxelBuffer[index + 1] = 1;
                }
            }
            x += (unsigned long)dxx;
            y += (unsigned long)dxy;
            column++;
        }
        x = row_x + (unsigned long)dyx;
        y = row_y + (unsigned long)dyy;
        column = row_column + sx;
    }
}

// Clears rows y..y+h (inclusive), w+1 bytes from x, of `buffer`.
void Clear_Area(unsigned char *buffer, int x, int y, int w, int h)
{
    for (int row = y; row <= y + h; row++)
        memset(buffer + row * 256 + x, 0, (size_t)(w + 1));
}

Vector3 Normals[5][256];

}  // namespace

bool Voxel_Init_Tables(void)
{
    Init_Fast_Math();
    // RA2Voxel.dat (tools/make_voxeldata.py): "RA2VOX\0\0", u32 version
    // 1, u32 set count (4), per set u32 count, count x 3 floats (LE).
    bool ok = false;
    FILE *file = RA2FOpen("RA2Voxel.dat", "rb");
    if (file != NULL) {
        unsigned char head[16];
        if (fread(head, 1, 16, file) == 16 && memcmp(head, "RA2VOX\0\0", 8) == 0 && LE32(head + 8) == 1) {
            unsigned long sets = LE32(head + 12);
            ok = sets == 4;
            for (unsigned long s = 1; ok && s <= sets; s++) {
                unsigned char raw[4];
                if (fread(raw, 1, 4, file) != 4 || LE32(raw) > 256) {
                    ok = false;
                    break;
                }
                int count = (int)LE32(raw);
                for (int i = 0; i < count && ok; i++) {
                    unsigned char v[12];
                    if (fread(v, 1, 12, file) != 12) {
                        ok = false;
                        break;
                    }
                    unsigned long bits[3] = {LE32(v), LE32(v + 4), LE32(v + 8)};
                    memcpy(&Normals[s][i].X, &bits[0], 4);
                    memcpy(&Normals[s][i].Y, &bits[1], 4);
                    memcpy(&Normals[s][i].Z, &bits[2], 4);
                }
                VoxelNormals[s] = Normals[s];
                VoxelNormalCount[s] = count;
            }
        }
        fclose(file);
    }
    if (!ok)
        RA2LogAlways("voxel: RA2Voxel.dat missing or bad (tools/make_voxeldata.py); voxels unlit");
    VoxelNormals[0] = Normals[0];
    VoxelNormalCount[0] = 0;

    // 0x00511A18: the view matrix; 0x00717FB0 with 0x0079ACF0's angle:
    // the light, RotateY(angle) applied to (-1/sqrt 2, -1/sqrt 2, 0).
    VoxelView.Make_Identity();
    unsigned long angle_bits = 0x3F490E56UL;  // 0x0079ACF0: 0.7853750 (pi/4 in float)
    float angle;
    memcpy(&angle, &angle_bits, 4);
    Matrix3D m;
    m.Make_Identity();
    m.Rotate_Y(angle);
    unsigned long half_bits = 0xBF3504E6UL;  // -0.70710677
    float half;
    memcpy(&half, &half_bits, 4);
    Vector3 down = {half, half, 0.0f};
    VoxelLight = Matrix3D::Transform(m, down);
    VoxelShadowOffset.X = (float)((double)VoxelLight.X * -6.0);
    VoxelShadowOffset.Y = 0.0f;
    VoxelShadowOffset.Z = 0.0f;
    // 0x00718C7E..0x00718CAF: the camera; the angles from the static
    // initializers 0x00717D70 (60 deg) and 0x00717D50 (45 deg).
    VoxelCamera.Make_Identity();
    VoxelCamera.Rotate_X((float)-(0.017453292519943295 * 60.0));
    VoxelCamera.Rotate_Z((float)-(0.017453292519943295 * 45.0));
    VoxelUseZ = 0;
    VoxelFlag4 = 1;
    return ok;
}

// game.exe 0x007170D0
void Voxel_Setup_Light(VoxLib const &lib, int section, int layer, Matrix3D const &matrix,
                       Matrix3D const &view, Vector3 const &light, float specular)
{
    Matrix3D inverse, view_inverse;
    Matrix3D::Inverse_Orthogonal(inverse, matrix);
    Matrix3D::Inverse_Orthogonal(view_inverse, view);
    Vector3 l = Matrix3D::Rotate_Vector(inverse, light);
    Vector3 forward = {0.0f, 0.0f, 1.0f};
    Vector3 v = Matrix3D::Rotate_Vector(view_inverse, forward);
    VoxelSectionTailer const *t = lib.Section_Tailer(section, layer);
    Voxel_Make_Shade_Table(l, v, specular, t->NormalsMode);
}

// game.exe 0x0071BAA0: per normal n, diffuse n.l (at least 0) plus the
// specular term s / ((k - s k) + s) of s = n.h (at least 0), h the
// normalized half vector of l and v; shade = (int)(16 * sum).
void Voxel_Make_Shade_Table(Vector3 const &light, Vector3 const &view, float specular, int mode)
{
    float hx = (float)((double)light.X + view.X);
    float hy = (float)((double)view.Y + light.Y);
    double hz_wide = (double)view.Z + light.Z;
    float hz = (float)hz_wide;
    double square = hz_wide * hz;
    square = square + (double)hx * hx;
    square = square + (double)hy * hy;
    double length = Fast_Sqrt(square);
    if (length != 0.0) {
        hx = (float)(hx / length);
        hy = (float)(hy / length);
        hz = (float)(hz / length);
    }
    int count = (mode >= 0 && mode < 5) ? VoxelNormalCount[mode] : 0;
    Vector3 const *normals = VoxelNormals[(mode >= 0 && mode < 5) ? mode : 0];
    double k = specular;
    for (int i = 0; i < count; i++) {
        Vector3 const &n = normals[i];
        double d = (double)n.Z * light.Z + (double)n.Y * light.Y;
        d = d + (double)n.X * light.X;
        double s = (double)hx * n.X + (double)hy * n.Y;
        s = s + (double)hz * n.Z;
        float term = (float)(s / ((k - s * k) + s));
        if (term < 0.0f)
            term = 0.0f;
        if (d < 0.0)
            d = 0.0;
        double sum = d + term;
        if (sum < 0.0)
            VoxelShade[i] = 0;
        else
            VoxelShade[i] = (unsigned char)Ftol(sum * 16.0);
    }
    VoxelShade[0xFF] = 0x10;
    VoxelShade[0xFE] = 0x10;
    VoxelShade[0xFD] = 0x10;
}

// game.exe 0x0071BA20
void Voxel_Make_Diffuse_Table(Vector3 const &light, int mode)
{
    int count = (mode >= 0 && mode < 5) ? VoxelNormalCount[mode] : 0;
    Vector3 const *normals = VoxelNormals[(mode >= 0 && mode < 5) ? mode : 0];
    for (int i = 0; i < count; i++) {
        Vector3 const &n = normals[i];
        double d = (double)n.X * light.X + (double)n.Z * light.Z;
        d = d + (double)light.Y * n.Y;
        if (d < 0.0)
            VoxelShade[i] = 0;
        else
            VoxelShade[i] = (unsigned char)Ftol(d * 16.0);
    }
    VoxelShade[0xFF] = 0x10;
    VoxelShade[0xFE] = 0x10;
    VoxelShade[0xFD] = 0x10;
}

// game.exe 0x007171D0
void Voxel_Clear(void)
{
    SectionCount = 0;
    ShadowCount = 0;
    if (FirstClear) {
        FirstClear = false;
        memset(VoxelBuffer, 0, VOXEL_BUFFER_SIZE * VOXEL_BUFFER_SIZE);
        memset(VoxelDepth, 0, sizeof(VoxelDepth));
    } else {
        int x = LastRect[0], y = LastRect[1], w = LastRect[2], h = LastRect[3];
        if (x < 0 || y < 0 || x + w > 0xFF || y + h > 0xFF)
            memset(VoxelBuffer, 0, VOXEL_BUFFER_SIZE * VOXEL_BUFFER_SIZE);
        else
            Clear_Area(VoxelBuffer, x, y, w, h);
        // The exe clears the depth buffer's rectangle unchecked; the port
        // clips it (VoxelUseZ is 0 in game.exe anyway).
        if (VoxelUseZ) {
            if (x < 0 || y < 0 || x + w > 0xFF || y + h > 0xFF)
                memset(VoxelDepth, 0, sizeof(VoxelDepth));
            else
                Clear_Area(VoxelDepth, x, y, w, h);
        }
    }
    BoundsMin.X = BoundsMin.Y = BoundsMin.Z = 10000.0f;
    BoundsMax.X = BoundsMax.Y = BoundsMax.Z = -10000.0f;
}

// game.exe 0x007174C0
void Voxel_Add_Section(VoxLib const &lib, int section, int layer, Matrix3D const &matrix)
{
    VoxelSectionTailer const *t = lib.Section_Tailer(section, layer);
    if (SectionCount >= VOXEL_MAX_RECORDS) {
        RA2LogAlways("voxel: more than %d sections", VOXEL_MAX_RECORDS);
        return;
    }
    SectionRecord &rec = Sections[SectionCount];
    rec.Lib = &lib;
    rec.Section = section;
    rec.Layer = layer;
    rec.NearCorner = 0;  // the exe leaves it; the first corner always sets it
    rec.Min.X = rec.Min.Y = rec.Min.Z = 10000.0f;
    rec.Max.X = rec.Max.Y = rec.Max.Z = -10000.0f;
    for (int k = 0; k < 8; k++) {
        Vector3 c = Matrix3D::Transform(matrix, t->Bounds[k]);
        c.Y = -c.Y;
        rec.Corner[k] = c;
        if (c.X < rec.Min.X)
            rec.Min.X = c.X;
        if (c.X > rec.Max.X)
            rec.Max.X = c.X;
        if (c.Y < rec.Min.Y)
            rec.Min.Y = c.Y;
        if (c.Y > rec.Max.Y)
            rec.Max.Y = c.Y;
        if (c.Z < rec.Min.Z) {
            rec.NearCorner = k;
            rec.Min.Z = c.Z;
        }
        if (c.Z > rec.Max.Z)
            rec.Max.Z = c.Z;
    }
    if (rec.Min.X < BoundsMin.X)
        BoundsMin.X = rec.Min.X;
    if (rec.Min.Y < BoundsMin.Y)
        BoundsMin.Y = rec.Min.Y;
    if (rec.Min.Z < BoundsMin.Z)
        BoundsMin.Z = rec.Min.Z;
    if (rec.Max.X > BoundsMax.X)
        BoundsMax.X = rec.Max.X;
    if (rec.Max.Y > BoundsMax.Y)
        BoundsMax.Y = rec.Max.Y;
    if (rec.Max.Z > BoundsMax.Z)
        BoundsMax.Z = rec.Max.Z;
    SectionCount++;
}

// game.exe 0x00717360
void Voxel_Add_Shadow_Section(VoxLib const &lib, int section, int layer, Matrix3D const &view,
                              Matrix3D const &matrix, Vector3 const &offset, Surface *mask,
                              int mask_x, int mask_y)
{
    VoxelSectionTailer const *t = lib.Section_Tailer(section, layer);
    if (ShadowCount >= VOXEL_MAX_RECORDS) {
        RA2LogAlways("voxel: more than %d shadow sections", VOXEL_MAX_RECORDS);
        return;
    }
    ShadowRecord &rec = Shadows[ShadowCount];
    rec.Lib = &lib;
    rec.Section = section;
    rec.Layer = layer;
    rec.Mask = mask;
    rec.MaskX = mask_x;
    rec.MaskY = mask_y;
    for (int k = 0; k < 4; k++) {
        Vector3 c = Matrix3D::Transform(matrix, t->Bounds[k]);
        c.Z = 0.0f;
        c = Matrix3D::Transform(view, c);
        c.X = (float)((double)offset.X + c.X);
        c.Y = (float)((double)c.Y + offset.Y);
        c.Z = (float)((double)offset.Z + c.Z);
        c.Y = -c.Y;
        rec.Corner[k] = c;
        if (c.X < BoundsMin.X)
            BoundsMin.X = c.X;
        if (c.Y < BoundsMin.Y)
            BoundsMin.Y = c.Y;
        if (c.X > BoundsMax.X)
            BoundsMax.X = c.X;
        if (c.Y > BoundsMax.Y)
            BoundsMax.Y = c.Y;
    }
    ShadowCount++;
}

// game.exe 0x007178E0
void Voxel_Finish(VoxelImageRect &rect)
{
    Vector3 center;
    center.X = (float)(((double)BoundsMin.X + BoundsMax.X) * 0.5);
    center.Y = (float)(((double)BoundsMin.Y + BoundsMax.Y) * 0.5);
    center.Z = (float)(((double)BoundsMin.Z + BoundsMax.Z) * 0.5);
    for (int i = 0; i < ShadowCount; i++)
        Draw_Shadow(Shadows[i], center);
    int n = SectionCount;
    for (int i = 0; i < n; i++)
        SectionOrder[i] = &Sections[i];
    // The exe's exchange sort: ascending far z, a later record swapped in
    // whenever it is strictly nearer than the slot's.
    for (int i = 1; i - 1 < n - 1; i++) {
        for (int j = i; j < n; j++) {
            if (SectionOrder[i - 1]->Max.Z > SectionOrder[j]->Max.Z) {
                SectionRecord *swap = SectionOrder[i - 1];
                SectionOrder[i - 1] = SectionOrder[j];
                SectionOrder[j] = swap;
            }
        }
    }
    if (VoxelUseZ) {
        for (int i = n - 1; i >= 0; i--)
            Draw_Section(*SectionOrder[i], center);
    } else {
        for (int i = 0; i < n; i++)
            Draw_Section(*SectionOrder[i], center);
    }
    long width = Ftol((double)BoundsMax.X - BoundsMin.X);
    long height = Ftol((double)BoundsMax.Y - BoundsMin.Y);
    long x = 128 - width / 2 - 4;
    long y = 128 - height / 2 - 4;
    width += 8;
    height += 8;
    LastRect[0] = (int)x;
    LastRect[1] = (int)y;
    LastRect[2] = (int)width;
    LastRect[3] = (int)height;
    rect.OffsetX = (int)(Ftol(center.X) - width / 2);
    rect.OffsetY = (int)(Ftol(center.Y) - height / 2);
    rect.X = (int)x;
    rect.Y = (int)y;
    rect.Width = (int)width;
    rect.Height = (int)height;
}
