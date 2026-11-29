// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// Port only: the sidebar's host test (m4.3). With RA2_SIDEBAR_TEST set
// to a screen size ("800x600", "640x480"; anything else keeps
// ScreenRect), the skirmish start in Select_Game calls Sidebar_Host_Test
// after the map load. It sets up the game screen the way the exe's
// Set_Display_Mode (0x005434E0) does for that size (the surfaces, the
// tactical rectangle), loads the side's art again for it (Init_Side_Art),
// runs the display chain's start-up (One_Time, Init_Clear, Init_IO,
// Activate(1), Reposition_Buttons), counts the credits up frame by frame
// (TabDataClass::AI) and draws once (TabClass::Draw_It). The composite
// (tactical view and command bar) and the sidebar surface are written
// side by side as a 24-bit BMP to RA2_SIDEBAR_OUT (default
// sidebar-<w>x<h>.bmp in the current directory); the program then ends.
// tools/compare_screens.py compares it with ra2ref's screenshot (the
// tactical view masked).

#include "Tab.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "Dsurface.h"
#include "Externs.h"
#include "Mouse.h"
#include "Scenario.h"
#include "ra2_platform.h"

namespace {

void Put16(unsigned char *p, unsigned v)
{
    p[0] = (unsigned char)v;
    p[1] = (unsigned char)(v >> 8);
}

void Put32(unsigned char *p, unsigned long v)
{
    Put16(p, (unsigned)(v & 0xFFFF));
    Put16(p + 2, (unsigned)(v >> 16));
}

// One pixel of a 16-bit surface as 8-bit R, G, B (the primary's format).
void Pixel_RGB(unsigned pixel, unsigned char *rgb)
{
    unsigned r = (pixel >> DSurface_RedLeft) & (0xFFu >> DSurface_RedRight);
    unsigned g = (pixel >> DSurface_GreenLeft) & (0xFFu >> DSurface_GreenRight);
    unsigned b = (pixel >> DSurface_BlueLeft) & (0xFFu >> DSurface_BlueRight);
    rgb[0] = (unsigned char)(r << DSurface_RedRight);
    rgb[1] = (unsigned char)(g << DSurface_GreenRight);
    rgb[2] = (unsigned char)(b << DSurface_BlueRight);
}

// `surface` into the RGB image `image` (width `imagew`) at x `left`.
void Copy_Surface(DSurface *surface, unsigned char *image, int imagew, int imageh, int left)
{
    if (surface == 0)
        return;
    int w = surface->Get_Width();
    int h = surface->Get_Height();
    unsigned char const *bits = (unsigned char const *)surface->Lock(0, 0);
    if (bits == 0)
        return;
    int pitch = surface->Get_Pitch();
    for (int y = 0; y < h && y < imageh; y++) {
        unsigned char const *row = bits + y * pitch;
        for (int x = 0; x < w && left + x < imagew; x++) {
            unsigned pixel = row[x * 2] | (row[x * 2 + 1] << 8);
            if (surface->Get_Bytes_Per_Pixel() == 2)
                pixel = *(unsigned short const *)(row + x * 2);
            Pixel_RGB(pixel, image + (y * imagew + left + x) * 3);
        }
    }
    surface->Unlock();
}

bool Write_BMP(char const *path, unsigned char const *image, int w, int h)
{
    FILE *f = fopen(path, "wb");
    if (f == 0)
        return false;
    int stride = (w * 3 + 3) & ~3;
    unsigned char header[54];
    memset(header, 0, sizeof(header));
    header[0] = 'B';
    header[1] = 'M';
    Put32(header + 2, 54 + stride * h);
    Put32(header + 10, 54);
    Put32(header + 14, 40);
    Put32(header + 18, w);
    Put32(header + 22, h);
    Put16(header + 26, 1);
    Put16(header + 28, 24);
    Put32(header + 34, stride * h);
    fwrite(header, 1, sizeof(header), f);
    unsigned char *line = new unsigned char[stride];
    for (int y = h - 1; y >= 0; y--) {
        memset(line, 0, stride);
        for (int x = 0; x < w; x++) {
            unsigned char const *rgb = image + (y * w + x) * 3;
            line[x * 3] = rgb[2];
            line[x * 3 + 1] = rgb[1];
            line[x * 3 + 2] = rgb[0];
        }
        fwrite(line, 1, stride, f);
    }
    delete[] line;
    fclose(f);
    return true;
}

} // namespace

void Sidebar_Host_Test(void)
{
    int w = ScreenRect.Width;
    int h = ScreenRect.Height;
    char const *size = getenv("RA2_SIDEBAR_TEST");
    int sw = 0, sh = 0;
    if (size != 0 && sscanf(size, "%dx%d", &sw, &sh) == 2 && sw > SidebarWidth && sh > 32) {
        w = sw;
        h = sh;
    }
    RA2LogAlways("Sidebar_Host_Test: %dx%d, side %d", w, h, Scen.IsAllied ? 0 : 1);
    ScreenRect = Make_Rect(0, 0, w, h);

    // Set_Display_Mode (0x005434E0): the surfaces and the tactical view
    // (0x006F1F30: the sidebar on the right, the command bar below).
    Rect hidden = ScreenRect;
    Rect composite = Make_Rect(0, 0, w - SidebarWidth, h);
    Rect tile = Make_Rect(0, 0, w - SidebarWidth, h);
    Rect sidebar = Make_Rect(0, 0, SidebarWidth, h);
    Allocate_Surfaces(hidden, composite, tile, sidebar, false);
    TacticalRect = Make_Rect(0, 0, w - SidebarWidth, h - 32);

    // The display chain's start-up in the exe's order: One_Time at
    // program start (it places the radar, which the side's art reads),
    // the side's art during the map load (after the mode switch), then
    // the screen set-up of Set_Display_Mode.
    Map.One_Time();
    Init_Side_Art(Scen.IsAllied ? 0 : 1);
    Map.Init_Clear();
    Map.Init_IO();
    Map.Activate(1);
    Map.Reposition_Buttons();
    Map.Flag_To_Redraw(true);

    // The credits count up from 0 to the house's money.
    int frames = 0;
    Map.CreditDisplay.AI(false);
    while (Map.CreditDisplay.Current != Map.CreditDisplay.Credits && frames < 1000) {
        Map.CreditDisplay.AI(false);
        frames++;
    }
    RA2LogAlways("Sidebar_Host_Test: credits %d after %d frames", Map.CreditDisplay.Current, frames);

    CompositeSurface->Fill(0);
    SidebarSurface->Fill(0);
    DSurface *oldtemp = TempSurface;
    TempSurface = CompositeSurface;
    Map.Draw_It(true);
    TempSurface = oldtemp;

    unsigned char *image = new unsigned char[w * h * 3];
    memset(image, 0, w * h * 3);
    Copy_Surface(CompositeSurface, image, w, h, 0);
    Copy_Surface(SidebarSurface, image, w, h, w - SidebarWidth);
    char path[512];
    char const *out = getenv("RA2_SIDEBAR_OUT");
    if (out != 0 && out[0] != 0)
        snprintf(path, sizeof(path), "%s", out);
    else
        snprintf(path, sizeof(path), "sidebar-%dx%d.bmp", w, h);
    bool ok = Write_BMP(path, image, w, h);
    delete[] image;
    RA2LogAlways("Sidebar_Host_Test: %s %s", ok ? "wrote" : "could not write", path);
}
