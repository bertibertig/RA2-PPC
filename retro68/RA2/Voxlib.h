// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// The voxel library of game.exe 1.006: VoxLib (a .VXL model, the class
// name from the exe's "Failed to create VoxLib!"), its section headers and
// tailers (YRpp: VoxelSectionHeader, VoxelSectionTailer) and the voxel
// palette/shade table of voxels.vpl (class name inferred). File name
// inferred: the functions lie at 0x00719080..0x0071C340, among
// WalkLocomotion.cpp's in the module map. Format: re/formats/vxl.md.

#ifndef RA2_VOXLIB_H
#define RA2_VOXLIB_H

#include "Matrix3d.h"

class FileClass;

// One section header in memory (12 bytes in the exe): the file's limb
// header without the name.
struct VoxelSectionHeader
{
    int LimbNumber;          // +0x00: index of the first tailer
    int Unknown1;            // +0x04 (1 in all files)
    unsigned char Unknown2;  // +0x08 (0 in all files)
};

// One section tailer in memory (0xA4 bytes in the exe).
struct VoxelSectionTailer
{
    // +0x00/+0x04/+0x08: the body offsets made pointers. The span start
    // and end tables (SizeX * SizeY entries, -1 = empty column) are
    // converted to native byte order once at load time; each entry is the
    // offset of the column's first (start) or last (end) byte in SpanData.
    long *SpanStart;
    long *SpanEnd;
    unsigned char *SpanData;
    float HVAMultiplier;  // +0x0C: the file's scale (1/12)
    Matrix3D Transform;   // +0x10: the file's matrix (the renderer ignores it)
    // +0x40: the corners of the file's bounds: 0..3 at min z (max/max,
    // max/min, min/min, min/max in x/y), 4..7 the same at max z.
    Vector3 Bounds[8];
    unsigned char SizeX;        // +0xA0
    unsigned char SizeY;        // +0xA1
    unsigned char SizeZ;        // +0xA2
    unsigned char NormalsMode;  // +0xA3: 1..4 (2 TS, 4 RA2 normals); 0 flat
};

class VoxLib
{
public:
    // game.exe 0x00719080 (thiscall file, use_palette): LoadFailed is set
    // when Read_File fails.
    VoxLib(FileClass *file, bool use_palette = false);
    // game.exe 0x007190C0
    ~VoxLib(void);

    // game.exe 0x00719160 (thiscall, ret 8): true on success. With
    // `use_palette` the file's palette replaces the voxel palette (the
    // shade table is then rebuilt by 0x0071BF20, not reconstructed: no
    // caller in game.exe passes it).
    bool Read_File(FileClass *file, bool use_palette);

    // game.exe 0x00719850 (YRpp leaSectionHeader, thiscall, ret 4)
    VoxelSectionHeader *Section_Header(int section) const { return &HeaderData[section]; }
    // game.exe 0x00719860 (YRpp leaSectionTailer, thiscall, ret 8)
    VoxelSectionTailer *Section_Tailer(int section, int layer) const
    {
        return &TailerData[HeaderData[section].LimbNumber + layer];
    }

    bool LoadFailed;                   // +0x00
    unsigned long CountHeaders;        // +0x04 (sections)
    unsigned long CountTailers;        // +0x08
    unsigned long TotalSize;           // +0x0C (body bytes)
    VoxelSectionHeader *HeaderData;    // +0x10
    VoxelSectionTailer *TailerData;    // +0x14
    unsigned char *BodyData;           // +0x18

private:
    void Free(void);
};

// game.exe 0x0071BD00.. (inferred name VoxelPaletteClass): voxels.vpl,
// the palette the voxel colours index and `SectionCount` shade rows of
// 256 entries (row = shade level from the light, column = voxel colour,
// value = palette index). The exe keeps one in globals: remap start
// 0x00AE3004, remap end 0x00AF660C, row count 0x00AE2FE8, the fourth
// header word 0x00AF6608, palette 0x00AE3008, table 0x00AF4608.
struct VoxelPalette
{
    unsigned long RemapStart;      // +0x00 (16)
    unsigned long RemapEnd;        // +0x04 (31)
    unsigned long SectionCount;    // +0x08 (32)
    unsigned long Unknown;         // +0x0C
    unsigned char Palette[0x300];  // 8-bit RGB as in the file
    unsigned char Table[32 * 256];
};

extern VoxelPalette VoxelPal;

// game.exe 0x00716F40 (fastcall file) with 0x0071BDE0 (the reader): reads
// `file` into VoxelPal. False when it cannot be read whole.
bool Load_Voxel_Palette(FileClass *file);

#endif
