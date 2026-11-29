// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// The port's interface to game.exe's voxel library (VoxLib + MotLib,
// Voxdraw.h): load a model, render it at a facing/frame into the 256x256
// voxel buffer, blit the image's rectangle into a 16-bit surface through
// a ConvertClass. The functions follow the exe's callers:
// ObjectTypeClass::LoadVoxel (0x005D6730), the Techno voxel draw
// (0x006D24E0, its shadow 0x006D2810) and Init_Game's voxel part
// (0x00511A00..). Units, type classes and the locomotors build the
// matrices; this module only draws. docs/findings.md "Voxels (Phase 4)".
//
// Typical use (a unit body, no turret):
//
//     Voxel_Init();                                   // once, after the mixes
//     VoxelObject body = Load_Voxel("HTNK");          // HTNK.VXL + HTNK.HVA
//     Matrix3D m = Voxel_Facing_Matrix(facing, 32);   // camera * facing
//     VoxelImageRect rect;
//     Voxel_Render(body, m, frame, rect);
//     Voxel_Blit(surface, convert, rect, x, y, window, 0);

#ifndef RA2_VOXEL_H
#define RA2_VOXEL_H

#include "Matrix3d.h"
#include "Motlib.h"
#include "Voxdraw.h"
#include "Voxlib.h"

class ConvertClass;
class Surface;
struct Rect;

// YRpp's VoxelStruct (ObjectTypeClass +0xB0/+0xB4 for the body, +0xB8/
// +0xBC for the turret, ...): a model and its motion.
struct VoxelObject
{
    VoxLib *VXL;
    MotLib *HVA;

    // ObjectTypeClass::LoadVoxel's failure test: both loaded.
    bool Is_Valid(void) const
    {
        return VXL != 0 && !VXL->LoadFailed && HVA != 0 && !HVA->LoadFailed;
    }
};

// Init_Game's voxel part (0x005116A0, from 0x00511A18): voxels.vpl, the normal tables
// (RA2Voxel.dat), the light, the view and the camera. False when
// voxels.vpl or RA2Voxel.dat is missing (models then draw unlit/black).
bool Voxel_Init(void);

// game.exe 0x005D6730's part: <base>.VXL and <base>.HVA from the mixes,
// the HVA's translations scaled by the first section's HVAMultiplier.
// Pointers stay NULL for missing files; Is_Valid tells. Free with
// Free_Voxel.
VoxelObject Load_Voxel(char const *base);
void Free_Voxel(VoxelObject &object);

// The camera (0x00AF77A8) times a facing: RotateZ(facing * (float)(2 pi
// / facings)) after the camera's RotateX(-60 deg), RotateZ(-45 deg). A test
// helper; the game's locomotors build their own matrices (camera *
// locomotor matrix).
Matrix3D Voxel_Facing_Matrix(int facing, int facings);

// game.exe 0x006D24E0's draw: the light setup for section 0 (specular
// 3.0), then each section through matrix * HVA(frame, section) and the
// view, sorted and rasterized; `rect` as Voxel_Finish's. `matrix`: the
// model-to-screen matrix (camera * the unit's matrix; a turret adds its
// own offset/rotation before this call, as the Techno code does).
void Voxel_Render(VoxelObject const &object, Matrix3D const &matrix, unsigned frame,
                  VoxelImageRect &rect);
// game.exe 0x006D2810's draw: one section's shadow (values 1 where the
// shadow falls) through matrix * HVA(frame 0, section) (the exe divides 0
// by the frame count there: always the first frame), flattened, offset by
// VoxelShadowOffset; `half` scales it by 0.5 (the type's byte +0xB46).
void Voxel_Render_Shadow(VoxelObject const &object, Matrix3D const &matrix, int section, bool half,
                         Surface *mask, int mask_x, int mask_y, VoxelImageRect &rect);

// 0x00717040: the 8-bit surface over VoxelBuffer (BSurface 256x256).
Surface &Voxel_Surface(void);
// 0x006D2810's tail (0x0049F3A0): the rendered rectangle to (x, y) +
// the rect's offset inside `window` of `surface`, through `convert`'s
// plain blitter for `flags` (ShapeFlagsType, without SHAPE_ZREMAP).
void Voxel_Blit(Surface *surface, ConvertClass *convert, VoxelImageRect const &rect, int x, int y,
                Rect const &window, unsigned flags);

// The type classes' view (Object.cpp, ObjectTypeClass::Load_Voxel
// 0x005D6730): the 8-byte VoxelStruct of the exe is a VoxelObject.
typedef VoxelObject VoxelStruct;

enum VoxelLoadResult {
    VOXEL_MISSING,  // NAME.VXL is not available (nothing loaded)
    VOXEL_LOADED,   // both files loaded
    VOXEL_FAILED    // a file exists but failed to load (what loaded stays in `voxel`)
};

// Frees what `voxel` holds, then Load_Voxel(name) into it.
VoxelLoadResult Voxel_Load(VoxelStruct &voxel, char const *name);
// Free_Voxel.
void Voxel_Free(VoxelStruct &voxel);
// The number of sections of the VXL (0 without one).
int Voxel_Section_Count(VoxelStruct const &voxel);
// The x, y, z sizes of a section's tailer (bytes +0xA0..+0xA2); false when
// there is no such section.
bool Voxel_Section_Size(VoxelStruct const &voxel, int section, int size[3]);

// Port only (Voxtest.cpp): the host test, RA2_VOXEL_TEST / RA2_VOXEL_OUT.
void Voxel_Host_Test(void);

#endif
