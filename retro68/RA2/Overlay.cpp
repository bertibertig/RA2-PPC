// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// OverlayClass of game.exe 1.006 (Overlay.cpp): the map reader.

#include "Overlay.h"

#include <string.h>

#include "Ccini.h"
#include "Lcwstraw.h"
#include "Map.h"
#include "MapBridge.h"  // campaign pass (bridges)
#include "Mouse.h"
#include "Scenario.h"
#include "Xstraw.h"
#include "ra2_platform.h"

namespace {

// The exe unpacks into a 640 x 400 16-bit XSurface's buffer (0x7D000).
enum { PACK_BUFFER = 0x7D000 };

} // namespace

// game.exe 0x005DB670
int OverlayClass::Read_INI(CCINIClass &ini)
{
    int overlays = 0;
    if (NewINIFormat > 1) {
        unsigned char *packed = new unsigned char[PACK_BUFFER];
        int length = ini.Get_UUBlock("OverlayPack", packed, PACK_BUFFER);
        if (length > 0) {
            RA2Log("unported: OverlayClass::Read_INI: the OverlayTypeClass checks (image or +0x26C, "
                   "+0x27A in multiplayer) and the OverlayClass objects; raw indices kept");
            BufferStraw source(packed, length);
            LCWStraw lcw(LCWStraw::DECOMPRESS, 0x2000);
            lcw.Get_From(source);
            // The exe reads one byte per cell (into the low byte of -1); the
            // port reads a row at a time, rows the pack lacks stay 0xFF.
            unsigned char row[MAP_CELL_W];
            for (int y = 0; y < MAP_CELL_W; y++) {
                memset(row, 0xFF, sizeof(row));
                lcw.Get(row, sizeof(row));
                for (int x = 0; x < MAP_CELL_W; x++) {
                    unsigned char value = row[x];
                    if (value == 0xFF)
                        continue;
                    CellStruct where;
                    where.X = (short)x;
                    where.Y = (short)y;
                    if (!Map.Coordinates_Legal(where))
                        continue;
                    CellClass *cell = Map[where];
                    // The OverlayClass constructor sets the cell's overlay;
                    // the walls (0x18, 0x19, 0xED, 0xEE) keep the cell's
                    // OverlayData across it.
                    cell->OverlayTypeIndex = value;
                    overlays++;
                    // ---- campaign pass: OverlayClass's Unlimbo (vtable
                    // +0x11C, 0x005DA970) for the bridges: not on a slope
                    // steeper than 4; 0x18/0xED direction 0, 0x19/0xEE
                    // direction 6 (0x004732D0 / 0x00473700). The cell's
                    // OverlayData is kept across it, as the walls'.
                    if ((value == 0x18 || value == 0x19 || value == 0xED || value == 0xEE) && cell->SlopeIndex <= 4) {
                        unsigned char data = cell->OverlayData;
                        Cell_Place_Bridge(cell, value == 0x18 || value == 0xED ? 0 : 6, true);
                        cell->OverlayData = data;
                    }
                    // ---- end ----
                }
            }
        }
        length = ini.Get_UUBlock("OverlayDataPack", packed, PACK_BUFFER);
        if (length > 0) {
            BufferStraw source(packed, length);
            LCWStraw lcw(LCWStraw::DECOMPRESS, 0x2000);
            lcw.Get_From(source);
            unsigned char row[MAP_CELL_W];
            for (int y = 0; y < MAP_CELL_W; y++) {
                memset(row, 0, sizeof(row));
                lcw.Get(row, sizeof(row));
                for (int x = 0; x < MAP_CELL_W; x++) {
                    CellStruct where;
                    where.X = (short)x;
                    where.Y = (short)y;
                    if (Map.Coordinates_Legal(where))
                        Map[where]->OverlayData = row[x];
                }
            }
        }
        delete[] packed;
    }
    RA2Log("unported: 0x006ECF10 after the overlay read");
    return overlays;
}
