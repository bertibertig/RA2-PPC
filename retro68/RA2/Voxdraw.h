// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// The voxel renderer of game.exe 1.006 (file name inferred; the functions
// lie at 0x007170D0..0x0071BCE0 and the rasterizers, hand-written
// assembly in the exe, at 0x00798A00..0x00799160). A model is drawn
// section by section into a 256x256 8-bit buffer: the light setup builds
// a shade level per normal, each section adds a record with its eight
// projected bounding-box corners, and the finish stage sorts the records
// back to front, rasterizes them and returns the image's rectangle. The
// caller cuts the rectangle out (Voxel.h). docs/findings.md "Voxels".

#ifndef RA2_VOXDRAW_H
#define RA2_VOXDRAW_H

#include "Matrix3d.h"

class VoxLib;
class Surface;

enum {
    VOXEL_BUFFER_SIZE = 256,
    VOXEL_MAX_RECORDS = 64  // the exe's arrays (it does not check)
};

// The six ints the finish stage returns (0x007178E0).
struct VoxelImageRect
{
    int OffsetX;  // the image's top left relative to the model's origin
    int OffsetY;
    int X;        // the rectangle in the buffer (4 pixels of margin)
    int Y;
    int Width;
    int Height;
};

// 0x00AE3408: the colour buffer (palette indices of the voxel palette,
// pixel = y * 256 + x; one byte of slack for the shadow plotter, which
// writes two pixels). 0x00AD0A70: the depth buffer (cleared only; the
// exe's Z modes are never selected, VoxelUseZ is 0).
extern unsigned char VoxelBuffer[VOXEL_BUFFER_SIZE * VOXEL_BUFFER_SIZE + 4];
extern unsigned char VoxelDepth[VOXEL_BUFFER_SIZE * VOXEL_BUFFER_SIZE];
// 0x00AF6610 (0) and 0x00AF6614 (1), set by Init_Game and never changed.
extern int VoxelUseZ;
extern int VoxelFlag4;
// 0x00AF8E10: the shade level (a row of the voxel palette's table) per
// normal index; 253..255 are 16.
extern unsigned char VoxelShade[256];

// 0x00839A70: the identity "view" matrix; 0x00839AB0: the light
// direction; 0x00839A60: the shadow offset (light x * -6, 0, 0);
// 0x00AF77A8: the camera (RotateX(-60 deg), RotateZ(-45 deg)).
extern Matrix3D VoxelView;
extern Vector3 VoxelLight;
extern Vector3 VoxelShadowOffset;
extern Matrix3D VoxelCamera;

// The normal tables of game.exe (0x007F9F80 pointers, 0x007F9F94 counts:
// modes 1..4 with 16, 36, 64 and 245 normals). Pure data: tools/
// make_voxeldata.py copies them from the user's game.exe into
// RA2Voxel.dat; Voxel_Init_Tables loads it.
extern Vector3 const *VoxelNormals[5];
extern int VoxelNormalCount[5];

// RA2Voxel.dat, the fast-math tables, the light (0x00717FB0) and the
// camera (0x00718060's part); false without RA2Voxel.dat.
bool Voxel_Init_Tables(void);

// game.exe 0x007170D0 (fastcall lib, section; layer, matrix, view, light,
// specular): the light and the view direction into the model's space,
// then the shade table for the section's normals.
void Voxel_Setup_Light(VoxLib const &lib, int section, int layer, Matrix3D const &matrix,
                       Matrix3D const &view, Vector3 const &light, float specular);
// game.exe 0x0071BAA0 (fastcall light, view; specular, mode)
void Voxel_Make_Shade_Table(Vector3 const &light, Vector3 const &view, float specular, int mode);
// game.exe 0x0071BA20 (fastcall light, mode): diffuse only.
void Voxel_Make_Diffuse_Table(Vector3 const &light, int mode);
// game.exe 0x007171D0: the buffer's last image area (all of it the first
// time), the record lists and the bounds.
void Voxel_Clear(void);
// game.exe 0x007174C0 (fastcall lib, section; layer, matrix): one section
// record; `matrix` maps the section's bounds to the buffer (y down).
void Voxel_Add_Section(VoxLib const &lib, int section, int layer, Matrix3D const &matrix);
// game.exe 0x00717360 (fastcall lib, section; layer, view, matrix, offset,
// mask, mask_x, mask_y): one shadow record from the bottom four corners,
// flattened (z = 0) between `matrix` and `view`. `mask`: a surface whose
// non-zero pixels block the shadow (Get_Pixel), or NULL.
void Voxel_Add_Shadow_Section(VoxLib const &lib, int section, int layer, Matrix3D const &view,
                              Matrix3D const &matrix, Vector3 const &offset, Surface *mask,
                              int mask_x, int mask_y);
// game.exe 0x007178E0 (fastcall rect): shadows, then the sections sorted
// by their far z, into the buffer; the image's rectangle.
void Voxel_Finish(VoxelImageRect &rect);

#endif
