// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// The callers' side of the voxel library (Voxel.h): loading as
// ObjectTypeClass::LoadVoxel does, drawing as the Techno voxel code does.

#include "Voxel.h"

#include <stdio.h>
#include <string.h>

#include "Ccfile.h"
#include "Convert.h"
#include "Shape.h"
#include "Surface.h"
#include "ra2_platform.h"

namespace {

BSurface *VoxelSurface;

}  // namespace

// Init_Game 0x00511A18..: voxels.vpl (0x00716F40), the view, the light
// (0x00717FB0) and the rasterizer flags and tables (0x00718060).
bool Voxel_Init(void)
{
    CCFileClass file("voxels.vpl");
    bool ok = Load_Voxel_Palette(&file);
    if (!ok)
        RA2LogAlways("voxel: voxels.vpl missing");
    if (!Voxel_Init_Tables())
        ok = false;
    return ok;
}

// game.exe 0x005D6730 (the body's part; the turret, barrel and the other
// models of the type follow the same pattern there).
VoxelObject Load_Voxel(char const *base)
{
    VoxelObject object;
    object.VXL = 0;
    object.HVA = 0;
    char name[260];
    snprintf(name, sizeof(name), "%s.VXL", base);
    CCFileClass vxl(name);
    if (!vxl.Is_Available(false)) {
        RA2Log("voxel: %s missing", name);
        return object;
    }
    object.VXL = new VoxLib(&vxl, false);
    snprintf(name, sizeof(name), "%s.HVA", base);
    CCFileClass hva(name);
    object.HVA = new MotLib(&hva);
    if (!object.VXL->LoadFailed && !object.HVA->LoadFailed)
        object.HVA->Scale(object.VXL->Section_Tailer(0, 0)->HVAMultiplier);
    else
        RA2Log("voxel: %s failed (VXL %d, HVA %d)", base, (int)object.VXL->LoadFailed,
               (int)object.HVA->LoadFailed);
    return object;
}

void Free_Voxel(VoxelObject &object)
{
    delete object.VXL;
    object.VXL = 0;
    delete object.HVA;
    object.HVA = 0;
}

VoxelLoadResult Voxel_Load(VoxelStruct &voxel, char const *name)
{
    Free_Voxel(voxel);
    voxel = Load_Voxel(name);
    if (voxel.VXL == 0)
        return VOXEL_MISSING;
    return voxel.Is_Valid() ? VOXEL_LOADED : VOXEL_FAILED;
}

void Voxel_Free(VoxelStruct &voxel)
{
    Free_Voxel(voxel);
}

int Voxel_Section_Count(VoxelStruct const &voxel)
{
    return voxel.VXL != 0 && !voxel.VXL->LoadFailed ? (int)voxel.VXL->CountHeaders : 0;
}

bool Voxel_Section_Size(VoxelStruct const &voxel, int section, int size[3])
{
    if (section < 0 || section >= Voxel_Section_Count(voxel)) {
        size[0] = size[1] = size[2] = 0;
        return false;
    }
    VoxelSectionTailer const *tailer = voxel.VXL->Section_Tailer(section, 0);
    size[0] = tailer->SizeX;
    size[1] = tailer->SizeY;
    size[2] = tailer->SizeZ;
    return true;
}

Matrix3D Voxel_Facing_Matrix(int facing, int facings)
{
    Matrix3D m = VoxelCamera;
    m.Rotate_Z((float)facing * (float)(6.283185307179586 / facings));
    return m;
}

// game.exe 0x006D24E0 (the draw without the cache 0x006D1D00 around it)
void Voxel_Render(VoxelObject const &object, Matrix3D const &matrix, unsigned frame,
                  VoxelImageRect &rect)
{
    VoxLib const &lib = *object.VXL;
    Voxel_Setup_Light(lib, 0, 0, matrix, VoxelView, VoxelLight, 3.0f);
    Voxel_Clear();
    bool motion = object.HVA != 0 && !object.HVA->LoadFailed && object.HVA->FrameCount != 0;
    for (unsigned long i = 0; i < lib.CountHeaders; i++) {
        Matrix3D section = matrix;
        if (motion && i < object.HVA->SectionCount)
            Matrix3D::Multiply(section, matrix, object.HVA->Get(frame, (unsigned)i));
        Matrix3D full;
        Matrix3D::Multiply(full, VoxelView, section);
        Voxel_Add_Section(lib, (int)i, 0, full);
    }
    Voxel_Finish(rect);
}

// game.exe 0x006D2810 (the draw; the blit is Voxel_Blit)
void Voxel_Render_Shadow(VoxelObject const &object, Matrix3D const &matrix, int section, bool half,
                         Surface *mask, int mask_x, int mask_y, VoxelImageRect &rect)
{
    Matrix3D moved;
    Matrix3D::Multiply(moved, matrix, object.HVA->Get(0, (unsigned)section));
    Matrix3D scale;
    scale.Make_Identity();
    if (half)
        scale.Scale(0.5f);
    Voxel_Clear();
    Matrix3D view;
    Matrix3D::Multiply(view, VoxelView, scale);
    Voxel_Add_Shadow_Section(*object.VXL, section, 0, view, moved, VoxelShadowOffset, mask, mask_x,
                             mask_y);
    Voxel_Finish(rect);
}

// game.exe 0x00717040
Surface &Voxel_Surface(void)
{
    if (VoxelSurface == 0)
        VoxelSurface = new BSurface(VOXEL_BUFFER_SIZE, VOXEL_BUFFER_SIZE, 1, VoxelBuffer);
    return *VoxelSurface;
}

// game.exe 0x006D2810's tail (and 0x006D29D0's for the cached image)
void Voxel_Blit(Surface *surface, ConvertClass *convert, VoxelImageRect const &rect, int x, int y,
                Rect const &window, unsigned flags)
{
    Rect source = Make_Rect(rect.X, rect.Y, rect.Width, rect.Height);
    Point2D point = {x + rect.OffsetX, y + rect.OffsetY};
    Blitter *blitter = convert->Select_Plain_Blitter(flags & ~(unsigned)SHAPE_ZREMAP);
    Blit_With_Convert(surface, convert, Voxel_Surface(), source, point, window, 0, blitter);
}
