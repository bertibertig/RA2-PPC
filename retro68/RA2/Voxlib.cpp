// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// The .VXL reader and voxels.vpl of game.exe 1.006 (Voxlib.h). All file
// fields are little-endian and read field by field; the span tables in
// the body are converted to native order once, so the rasterizers read
// them directly.

#include "Voxlib.h"

#include <string.h>

#include "Wwfile.h"
#include "ra2_platform.h"

VoxelPalette VoxelPal;

namespace {

inline unsigned long LE32(unsigned char const *p)
{
    return (unsigned long)p[0] | ((unsigned long)p[1] << 8) | ((unsigned long)p[2] << 16) |
           ((unsigned long)p[3] << 24);
}

inline float LEF(unsigned char const *p)
{
    unsigned long bits = LE32(p);
    float value;
    memcpy(&value, &bits, 4);
    return value;
}

// The file's 3x4 matrix (row-major floats).
void Read_Matrix(unsigned char const *p, Matrix3D &m)
{
    for (int r = 0; r < 3; r++)
        for (int c = 0; c < 4; c++)
            m.Row[r][c] = LEF(p + 16 * r + 4 * c);
}

// The span start/end table at `table` (`count` little-endian longs) in
// native order, in place.
void Swap_Span_Table(long *table, unsigned count)
{
    unsigned char *raw = (unsigned char *)table;
    for (unsigned i = 0; i < count; i++) {
        long value = (long)LE32(raw + 4 * i);
        memcpy(raw + 4 * i, &value, 4);
    }
}

}  // namespace

// game.exe 0x00719080
VoxLib::VoxLib(FileClass *file, bool use_palette)
    : LoadFailed(false), CountHeaders(0), CountTailers(0), TotalSize(0), HeaderData(0),
      TailerData(0), BodyData(0)
{
    if (!Read_File(file, use_palette))
        LoadFailed = true;
}

// game.exe 0x007190C0
VoxLib::~VoxLib(void)
{
    Free();
}

void VoxLib::Free(void)
{
    delete[] HeaderData;
    HeaderData = 0;
    delete[] TailerData;
    TailerData = 0;
    delete[] BodyData;
    BodyData = 0;
}

// game.exe 0x00719160. The exe neither checks the "Voxel Animation"
// signature nor the header read; it trusts the counts.
bool VoxLib::Read_File(FileClass *file, bool use_palette)
{
    Free();
    if (!file->Open(1))
        return false;
    unsigned char header[0x20];
    memset(header, 0, sizeof(header));
    file->Read(header, 0x20);
    unsigned long palettes = LE32(header + 0x10);
    CountHeaders = LE32(header + 0x14);
    CountTailers = LE32(header + 0x18);
    TotalSize = LE32(header + 0x1C);
    HeaderData = new VoxelSectionHeader[CountHeaders];
    TailerData = new VoxelSectionTailer[CountTailers];
    BodyData = new unsigned char[TotalSize];
    if (HeaderData == 0 || TailerData == 0 || BodyData == 0) {
        Free();
        file->Close();
        return false;
    }
    if (!use_palette) {
        // Each palette: remap start and end bytes, 256 RGB triples.
        file->Seek((long)(palettes * 0x302), SEEK_CUR);
    } else {
        // 0x00719286..0x007193DF: the remap bytes and the first palette
        // into the voxel palette, the others skipped; then 0x0071BF20
        // rebuilds the shade table from it (not reconstructed).
        unsigned char remap[2];
        if (file->Read(&remap[0], 1) != 1 || file->Read(&remap[1], 1) != 1) {
            file->Close();
            Free();
            return false;
        }
        VoxelPal.RemapStart = remap[0];
        VoxelPal.RemapEnd = remap[1];
        file->Read(VoxelPal.Palette, 0x300);
        if (palettes > 1)
            file->Seek((long)(palettes * 0x300 - 0x300), SEEK_CUR);
        RA2Log("unported: VoxLib palette shade table (0x0071BF20)");
    }
    for (unsigned long i = 0; i < CountHeaders; i++) {
        unsigned char raw[0x1C];
        if (file->Read(raw, 0x1C) != 0x1C) {
            Free();
            file->Close();
            return false;
        }
        HeaderData[i].LimbNumber = (int)LE32(raw + 0x10);
        HeaderData[i].Unknown1 = (int)LE32(raw + 0x14);
        HeaderData[i].Unknown2 = raw[0x18];
    }
    if (file->Read(BodyData, (long)TotalSize) != (long)TotalSize) {
        Free();
        file->Close();
        return false;
    }
    for (unsigned long i = 0; i < CountTailers; i++) {
        unsigned char raw[0x5C];
        if (file->Read(raw, 0x5C) != 0x5C) {
            Free();
            file->Close();
            return false;
        }
        VoxelSectionTailer &t = TailerData[i];
        unsigned long start = LE32(raw + 0x00), end = LE32(raw + 0x04), data = LE32(raw + 0x08);
        t.HVAMultiplier = LEF(raw + 0x0C);
        Read_Matrix(raw + 0x10, t.Transform);
        float minx = LEF(raw + 0x40), miny = LEF(raw + 0x44), minz = LEF(raw + 0x48);
        float maxx = LEF(raw + 0x4C), maxy = LEF(raw + 0x50), maxz = LEF(raw + 0x54);
        Vector3 corners[8] = {
            {maxx, maxy, minz}, {maxx, miny, minz}, {minx, miny, minz}, {minx, maxy, minz},
            {maxx, maxy, maxz}, {maxx, miny, maxz}, {minx, miny, maxz}, {minx, maxy, maxz},
        };
        memcpy(t.Bounds, corners, sizeof(corners));
        t.SizeX = raw[0x58];
        t.SizeY = raw[0x59];
        t.SizeZ = raw[0x5A];
        t.NormalsMode = raw[0x5B];
        unsigned columns = (unsigned)t.SizeX * t.SizeY;
        // Port: refuse offsets outside the body (the exe trusts them).
        if (start + 4UL * columns > TotalSize || end + 4UL * columns > TotalSize || data > TotalSize) {
            RA2LogAlways("VoxLib: section %lu offsets outside the body", i);
            Free();
            file->Close();
            return false;
        }
        t.SpanStart = (long *)(BodyData + start);
        t.SpanEnd = (long *)(BodyData + end);
        t.SpanData = BodyData + data;
        Swap_Span_Table(t.SpanStart, columns);
        Swap_Span_Table(t.SpanEnd, columns);
    }
    file->Close();
    return true;
}

// game.exe 0x00716F40 with the reader 0x0071BDE0: the 16-byte header,
// the palette, then `SectionCount` rows of 256 bytes.
bool Load_Voxel_Palette(FileClass *file)
{
    bool ok = false;
    if (file->Open(1)) {
        unsigned char header[16];
        if (file->Read(header, 16) == 16) {
            VoxelPal.RemapStart = LE32(header + 0);
            VoxelPal.RemapEnd = LE32(header + 4);
            VoxelPal.SectionCount = LE32(header + 8);
            VoxelPal.Unknown = LE32(header + 12);
            if (file->Read(VoxelPal.Palette, 0x300) == 0x300) {
                // Port: the exe's table holds 32 rows; it does not check.
                unsigned long rows = VoxelPal.SectionCount > 32 ? 32 : VoxelPal.SectionCount;
                ok = file->Read(VoxelPal.Table, (long)(rows << 8)) == (long)(rows << 8);
            }
        }
        file->Close();
    }
    return ok;
}
