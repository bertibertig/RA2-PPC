// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// Port only: the voxel library's host test (Voxel.h). With RA2_VOXEL_TEST
// set, Init_Game calls Voxel_Host_Test right after the bootstrap mixes
// and the program ends. For each model of the comma-separated list
// (default "MCV,GTNK,GTNKTUR,HTNK"), facings 0..31 of 32 (frame = facing),
// in this order: the body render, then the shadow of section 0. Into
// RA2_VOXEL_OUT (a scratch directory, never the repository):
//
//   <model>_<facing>.bin    colour buffer (65536), depth buffer (65536),
//                           the six rect ints (LE)
//   <model>_<facing>s.bin   the same for the shadow
//   <model>.bmp             a 8x4 sheet of the 32 images (voxel palette)
//
// tools/x86oracle/test_voxel.py runs game.exe's functions in the same
// order and compares the dumps.

#include "Voxel.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ra2_platform.h"

namespace {

void Put32(unsigned char *p, unsigned long v)
{
    p[0] = (unsigned char)v;
    p[1] = (unsigned char)(v >> 8);
    p[2] = (unsigned char)(v >> 16);
    p[3] = (unsigned char)(v >> 24);
}

void Dump(char const *dir, char const *name, VoxelImageRect const &rect)
{
    char path[512];
    snprintf(path, sizeof(path), "%s/%s.bin", dir, name);
    FILE *f = fopen(path, "wb");
    if (f == NULL)
        return;
    fwrite(VoxelBuffer, 1, 65536, f);
    fwrite(VoxelDepth, 1, 65536, f);
    int values[6] = {rect.OffsetX, rect.OffsetY, rect.X, rect.Y, rect.Width, rect.Height};
    for (int i = 0; i < 6; i++) {
        unsigned char raw[4];
        Put32(raw, (unsigned long)values[i]);
        fwrite(raw, 1, 4, f);
    }
    fclose(f);
}

enum { SHEET_COLUMNS = 8, SHEET_ROWS = 4 };

void Write_Sheet(char const *dir, char const *model, unsigned char const *sheet)
{
    int width = SHEET_COLUMNS * 256, height = SHEET_ROWS * 256;
    char path[512];
    snprintf(path, sizeof(path), "%s/%s.bmp", dir, model);
    FILE *f = fopen(path, "wb");
    if (f == NULL)
        return;
    unsigned char head[54 + 1024];
    memset(head, 0, sizeof(head));
    head[0] = 'B';
    head[1] = 'M';
    Put32(head + 2, sizeof(head) + (unsigned long)width * height);
    Put32(head + 10, sizeof(head));
    Put32(head + 14, 40);
    Put32(head + 18, (unsigned long)width);
    Put32(head + 22, (unsigned long)height);
    head[26] = 1;
    head[28] = 8;
    Put32(head + 46, 256);
    // The voxel palette's 6-bit components, index 0 shown dark blue.
    for (int i = 0; i < 256; i++) {
        unsigned char *q = head + 54 + 4 * i;
        q[0] = (unsigned char)(VoxelPal.Palette[3 * i + 2] << 2);
        q[1] = (unsigned char)(VoxelPal.Palette[3 * i + 1] << 2);
        q[2] = (unsigned char)(VoxelPal.Palette[3 * i + 0] << 2);
    }
    head[54 + 0] = 0x60;
    head[54 + 1] = 0x20;
    head[54 + 2] = 0x20;
    fwrite(head, 1, sizeof(head), f);
    for (int y = height - 1; y >= 0; y--)
        fwrite(sheet + (size_t)y * width, 1, (size_t)width, f);
    fclose(f);
}

}  // namespace

void Voxel_Host_Test(void)
{
    char const *list = getenv("RA2_VOXEL_TEST");
    char const *dir = getenv("RA2_VOXEL_OUT");
    if (dir == NULL || *dir == 0)
        dir = ".";
    if (list == NULL || *list == 0 || strcmp(list, "1") == 0)
        list = "MCV,GTNK,GTNKTUR,HTNK";
    if (!Voxel_Init())
        RA2LogAlways("voxel test: init incomplete");
    unsigned char *sheet = (unsigned char *)malloc((size_t)SHEET_COLUMNS * SHEET_ROWS * 65536);
    char models[256];
    snprintf(models, sizeof(models), "%s", list);
    for (char *model = strtok(models, ","); model != NULL; model = strtok(NULL, ",")) {
        VoxelObject object = Load_Voxel(model);
        if (!object.Is_Valid()) {
            RA2LogAlways("voxel test: %s not loaded", model);
            Free_Voxel(object);
            continue;
        }
        RA2LogAlways("voxel test: %s, %lu sections, %lu frames", model, object.VXL->CountHeaders,
                     object.HVA->FrameCount);
        memset(sheet, 0, (size_t)SHEET_COLUMNS * SHEET_ROWS * 65536);
        for (int facing = 0; facing < 32; facing++) {
            Matrix3D m = Voxel_Facing_Matrix(facing, 32);
            VoxelImageRect rect;
            Voxel_Render(object, m, (unsigned)facing, rect);
            char name[64];
            snprintf(name, sizeof(name), "%s_%d", model, facing);
            Dump(dir, name, rect);
            int cx = (facing % SHEET_COLUMNS) * 256, cy = (facing / SHEET_COLUMNS) * 256;
            for (int y = 0; y < 256; y++)
                memcpy(sheet + (size_t)(cy + y) * SHEET_COLUMNS * 256 + cx, VoxelBuffer + y * 256, 256);
            Voxel_Render_Shadow(object, m, 0, false, NULL, 0, 0, rect);
            snprintf(name, sizeof(name), "%s_%ds", model, facing);
            Dump(dir, name, rect);
        }
        Write_Sheet(dir, model, sheet);
        Free_Voxel(object);
    }
    free(sheet);
}
