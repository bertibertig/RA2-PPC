// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// Runs the reconstructed ConvertClass shade tables and span blitters on
// the cases oracle_compare.py writes (and runs on the original x86 code):
//
//   shape_vectors CASES RESULTS
//
// Records: u32 kind, u32 payload length, payload (little-endian).
//   1 shade table: u32 format (0 RGB565, 1 RGB555), u32 shadecount,
//     768 palette bytes -> shadecount * 512 bytes of FullColorData.
//   2 blit: u32 blitter (0 BlitPlainXlat, 1 BlitTransXlat, 2
//     BlitTransDarken, 3 RLEBlitTransXlat, 4 RLEBlitTransDarken), u32
//     length, u32 leadskip, u32 offset (pixels into the window), u32 mask,
//     512 table bytes, u32 window pixels, window (u16 each), u32 source
//     length, source -> the window afterwards.

#include "Blitter.h"
#include "Convert.h"
#include "Surface.h"
#include "Wwendian.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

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

static void Put32(FILE *f, unsigned v)
{
    unsigned char b[4];
    WW_Put_LE32(b, v);
    fwrite(b, 1, 4, f);
}

int main(int argc, char **argv)
{
    if (argc < 3)
        return 2;
    FILE *in = fopen(argv[1], "rb");
    FILE *out = fopen(argv[2], "wb");
    if (in == 0 || out == 0)
        return 1;
    unsigned char head[8];
    while (fread(head, 1, 8, in) == 8) {
        unsigned kind = WW_Get_LE32(head);
        unsigned len = WW_Get_LE32(head + 4);
        unsigned char *p = (unsigned char *)malloc(len + 1);
        if (fread(p, 1, len, in) != len)
            return 1;
        if (kind == 1) {
            if (WW_Get_LE32(p) == 0) {
                DSurface_RedLeft = 11; DSurface_RedRight = 3;
                DSurface_GreenLeft = 5; DSurface_GreenRight = 2;
            } else {
                DSurface_RedLeft = 10; DSurface_RedRight = 3;
                DSurface_GreenLeft = 5; DSurface_GreenRight = 3;
            }
            DSurface_BlueLeft = 0;
            DSurface_BlueRight = 3;
            int shades = (int)WW_Get_LE32(p + 4);
            BSurface surface(1, 1, 2);
            ConvertClass convert(p + 8, p + 8, &surface, shades, false);
            unsigned short const *full = (unsigned short const *)convert.Get_Full_Color_Data();
            int count = convert.Get_Shade_Count() * 256;
            Put32(out, (unsigned)count * 2);
            for (int i = 0; i < count; i++) {
                unsigned char b[2];
                WW_Put_LE16(b, full[i]);
                fwrite(b, 1, 2, out);
            }
        } else if (kind == 2) {
            unsigned which = WW_Get_LE32(p);
            int length = (int)WW_Get_LE32(p + 4);
            int leadskip = (int)WW_Get_LE32(p + 8);
            unsigned offset = WW_Get_LE32(p + 12);
            unsigned short mask = (unsigned short)WW_Get_LE32(p + 16);
            unsigned short table[256];
            for (int i = 0; i < 256; i++)
                table[i] = WW_Get_LE16(p + 20 + 2 * i);
            unsigned char *q = p + 20 + 512;
            unsigned pixels = WW_Get_LE32(q);
            q += 4;
            unsigned short *window = new unsigned short[pixels];
            for (unsigned i = 0; i < pixels; i++)
                window[i] = WW_Get_LE16(q + 2 * i);
            q += 2 * pixels;
            unsigned srclen = WW_Get_LE32(q);
            unsigned char const *src = q + 4;
            (void)srclen;
            unsigned short *dest = window + offset;
            switch (which) {
            case 0: { BlitPlainXlat<unsigned short> b(table); b.Blit_Copy(dest, src, length, 0, 0, 0, 1000, 0); break; }
            case 1: { BlitTransXlat<unsigned short> b(table); b.Blit_Copy(dest, src, length, 0, 0, 0, 1000, 0); break; }
            case 2: { BlitTransDarken<unsigned short> b(mask); b.Blit_Copy(dest, src, length, 0, 0, 0, 1000, 0); break; }
            case 3: { RLEBlitTransXlat<unsigned short> b(table); b.Blit_Copy(dest, src, length, leadskip, 0, 0, 0, 1000, 0, 0); break; }
            case 4: { RLEBlitTransDarken<unsigned short> b(mask); b.Blit_Copy(dest, src, length, leadskip, 0, 0, 0, 1000, 0, 0); break; }
            }
            Put32(out, pixels * 2);
            for (unsigned i = 0; i < pixels; i++) {
                unsigned char b[2];
                WW_Put_LE16(b, window[i]);
                fwrite(b, 1, 2, out);
            }
            delete[] window;
        }
        free(p);
    }
    fclose(out);
    fclose(in);
    return 0;
}
