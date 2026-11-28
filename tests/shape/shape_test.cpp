// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// Host test of ConvertClass, the blitters and CC_Draw_Shape
// (tests/shape/run.sh): opens the MIX archives as the game does, then runs
// a scene script from stdin and writes each scene as raw RGB565 (host
// order, 800x600) plus a PPM for viewing into OUTDIR. compare.py renders
// the same script with its own SHP/PAL decoder and compares pixel by
// pixel. Output stays outside the repository (game content).
//
//   shape_test GAME_EXE OUTDIR < script     (RA2_ROOT = the install directory)
//
// Script lines:
//   scene NAME                    clear the 800x600 16-bit surface to 0
//   pal FILE                      load a 6-bit palette, << 2, new ConvertClass
//   draw FILE FRAME X Y WX WY WW WH FLAGS [REMAP]
//   copy SX SY W H DX DY TRANS    XSurface::Copy_From within the surface
//   save                          write NAME.raw / NAME.ppm

#include "Ccfile.h"
#include "Convert.h"
#include "Ini.h"
#include "Mixfile.h"
#include "Pk.h"
#include "Ramfile.h"
#include "Shape.h"
#include "Surface.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// The primary's pixel format globals (Dsurface.cpp in the game), RGB565.
int DSurface_RedLeft = 11;
int DSurface_RedRight = 3;
int DSurface_GreenLeft = 5;
int DSurface_GreenRight = 2;
int DSurface_BlueLeft = 0;
int DSurface_BlueRight = 3;
unsigned short DSurface_ColorMask7F = 0x7BEF;
unsigned short DSurface_ColorMask3F = 0x39E7;
unsigned short DSurface_ColorMask1F = 0x18E3;
int DSurface_PixelFormat = 1;

static bool Load_Key(char const *exe, PKey &key)
{
    FILE *f = fopen(exe, "rb");
    if (f == 0)
        return false;
    fseek(f, 0, SEEK_END);
    long len = ftell(f);
    fseek(f, 0, SEEK_SET);
    char *image = (char *)malloc((size_t)len + 1);
    if (fread(image, 1, (size_t)len, f) != (size_t)len) {
        fclose(f);
        free(image);
        return false;
    }
    fclose(f);
    image[len] = '\0';
    char *start = 0;
    for (long i = 0; i + 12 < len; i++) {
        if (memcmp(image + i, "[PublicKey]\n", 12) == 0) {
            start = image + i;
            break;
        }
    }
    if (start == 0) {
        free(image);
        return false;
    }
    RAMFileClass ram(start, (int)strlen(start));
    INIClass ini;
    ini.Load(ram, false);
    key = ini.Get_PKey(true);
    free(image);
    return true;
}

static unsigned char *Load_File(char const *name, long *size)
{
    CCFileClass file(name);
    if (!file.Is_Available())
        return 0;
    long len = file.Size();
    unsigned char *data = new unsigned char[len > 0 ? len : 1];
    file.Open(READ);
    long got = file.Read(data, len);
    file.Close();
    if (got != len) {
        delete[] data;
        return 0;
    }
    if (size != 0)
        *size = len;
    return data;
}

// Loaded shapes by name (kept for the whole run).
struct LoadedShape {
    char Name[64];
    unsigned char *Data;
};
static LoadedShape Shapes[64];
static int ShapeCount = 0;

static SHPStruct const *Get_Shape(char const *name)
{
    for (int i = 0; i < ShapeCount; i++) {
        if (strcmp(Shapes[i].Name, name) == 0)
            return (SHPStruct const *)Shapes[i].Data;
    }
    if (ShapeCount >= 64)
        return 0;
    unsigned char *data = Load_File(name, 0);
    if (data == 0)
        return 0;
    strncpy(Shapes[ShapeCount].Name, name, sizeof(Shapes[0].Name) - 1);
    Shapes[ShapeCount].Data = data;
    return (SHPStruct const *)Shapes[ShapeCount++].Data;
}

static void Save(BSurface &surface, char const *outdir, char const *scene)
{
    char path[1024];
    unsigned short const *pixels = (unsigned short const *)surface.Lock(0, 0);
    int count = surface.Get_Width() * surface.Get_Height();
    sprintf(path, "%s/%s.raw", outdir, scene);
    FILE *f = fopen(path, "wb");
    if (f != 0) {
        fwrite(pixels, 2, (size_t)count, f);
        fclose(f);
    }
    sprintf(path, "%s/%s.ppm", outdir, scene);
    f = fopen(path, "wb");
    if (f != 0) {
        fprintf(f, "P6\n%d %d\n255\n", surface.Get_Width(), surface.Get_Height());
        for (int i = 0; i < count; i++) {
            unsigned p = pixels[i];
            unsigned char rgb[3];
            rgb[0] = (unsigned char)(((p >> 11) & 31) * 255 / 31);
            rgb[1] = (unsigned char)(((p >> 5) & 63) * 255 / 63);
            rgb[2] = (unsigned char)((p & 31) * 255 / 31);
            fwrite(rgb, 1, 3, f);
        }
        fclose(f);
    }
    surface.Unlock();
}

int main(int argc, char **argv)
{
    if (argc < 3) {
        fprintf(stderr, "usage: shape_test GAME_EXE OUTDIR < script\n");
        return 2;
    }
    PKey key;
    if (!Load_Key(argv[1], key)) {
        printf("KEY missing\n");
        return 1;
    }
    // LANGUAGE.MIX (WinMain), RA2.MIX, then the archives inside it.
    new MixFileClass("LANGUAGE.MIX", &key);
    new MixFileClass("RA2.MIX", &key);
    new MixFileClass("LOCAL.MIX", &key);
    new MixFileClass("CACHE.MIX", &key);
    new MixFileClass("NEUTRAL.MIX", &key);
    new MixFileClass("CONQUER.MIX", &key);

    BSurface surface(800, 600, 2);
    ConvertClass *convert = 0;
    char scene[64] = "scene";
    char line[512];
    int status = 0;
    while (fgets(line, sizeof(line), stdin) != 0) {
        char cmd[32], name[64];
        if (sscanf(line, "%31s", cmd) != 1)
            continue;
        if (strcmp(cmd, "scene") == 0) {
            sscanf(line, "%*s %63s", scene);
            surface.Fill(0);
        } else if (strcmp(cmd, "pal") == 0) {
            sscanf(line, "%*s %63s", name);
            long size = 0;
            unsigned char *pal = Load_File(name, &size);
            if (pal == 0 || size < 768) {
                printf("MISSING %s\n", name);
                status = 1;
                continue;
            }
            // Init.cpp / ConvertClass::CreateFromFile: 6-bit values << 2.
            for (int i = 0; i < 768; i++)
                pal[i] = (unsigned char)(pal[i] << 2);
            convert = new ConvertClass(pal, pal, &surface, 1, false);
            delete[] pal;
        } else if (strcmp(cmd, "draw") == 0) {
            int frame, x, y, wx, wy, ww, wh, remap = 0;
            unsigned flags;
            if (sscanf(line, "%*s %63s %d %d %d %d %d %d %d %i %d", name, &frame, &x, &y, &wx, &wy,
                       &ww, &wh, &flags, &remap) < 9) {
                continue;
            }
            SHPStruct const *shape = Get_Shape(name);
            if (shape == 0 || convert == 0) {
                printf("MISSING %s\n", name);
                status = 1;
                continue;
            }
            Point2D point;
            point.X = x;
            point.Y = y;
            Rect window = Make_Rect(wx, wy, ww, wh);
            CC_Draw_Shape(&surface, convert, shape, frame, point, window, flags, remap, 0, 0, 1000);
        } else if (strcmp(cmd, "copy") == 0) {
            int sx, sy, w, h, dx, dy, trans;
            if (sscanf(line, "%*s %d %d %d %d %d %d %d", &sx, &sy, &w, &h, &dx, &dy, &trans) != 7)
                continue;
            surface.Copy_From(Make_Rect(dx, dy, w, h), surface, Make_Rect(sx, sy, w, h), trans != 0);
        } else if (strcmp(cmd, "save") == 0) {
            Save(surface, argv[2], scene);
            printf("SAVED %s\n", scene);
        }
    }
    return status;
}
