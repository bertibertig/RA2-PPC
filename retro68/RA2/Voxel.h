// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// The interface between the type classes (Object.cpp, the voxel images of
// ObjectTypeClass) and the voxel library (VXL/HVA loading and drawing,
// VoxLib and MotLib in game.exe 1.006; written separately). The type
// classes only hold the pointers and ask for a load; everything inside the
// voxel files is the library's.
//
// The exe (ObjectTypeClass::Load_Voxel, 0x005D6730) opens NAME.VXL with
// CCFileClass; when it is available it builds a VoxLib (0x1C bytes) from
// it and a MotLib (0x10 bytes) from NAME.HVA; a "failed" flag in the first
// byte of either marks a bad file. The largest x/y/z size of the VXL's
// section tailers (bytes +0xA0..+0xA2 of each tailer) becomes the type's
// MaxDimension (at least 8).
//
// Until the library is linked, Object.cpp provides weak stand-ins that log
// and report every voxel as missing; the library's definitions replace
// them at link time (no other change needed).

#ifndef RA2_VOXEL_H
#define RA2_VOXEL_H

class VoxelLibraryClass;  // a loaded .VXL (VoxLib)
class MotionLibraryClass; // a loaded .HVA (MotLib)

// YRpp VoxelStruct: one voxel image, 8 bytes in the exe.
struct VoxelStruct {
    VoxelLibraryClass *VXL;   // +0x00
    MotionLibraryClass *HVA;  // +0x04
};

enum VoxelLoadResult {
    VOXEL_MISSING,  // NAME.VXL is not available (nothing loaded)
    VOXEL_LOADED,   // both files loaded
    VOXEL_FAILED    // a file exists but failed to load (what loaded stays in `voxel`)
};

// Frees what `voxel` holds, then loads NAME.VXL and NAME.HVA (`name`
// without extension, as written in art.ini, e.g. "HTNK" or "HTNKTUR").
VoxelLoadResult Voxel_Load(VoxelStruct &voxel, char const *name);
// Deletes both and sets them to 0.
void Voxel_Free(VoxelStruct &voxel);
// The number of sections of the VXL (0 without one).
int Voxel_Section_Count(VoxelStruct const &voxel);
// The x, y, z sizes of a section's tailer (bytes +0xA0..+0xA2); false when
// there is no such section.
bool Voxel_Section_Size(VoxelStruct const &voxel, int section, int size[3]);

#endif
