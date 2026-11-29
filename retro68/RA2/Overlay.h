// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// OverlayClass of game.exe 1.006 (Overlay.cpp): so far only the map
// reader. The overlay objects and OverlayTypeClass (OverlayTypes
// 0x00A35DEC) belong to the object and type classes and follow there; the
// cells keep the raw OverlayPack values meanwhile.

#ifndef RA2_OVERLAY_H
#define RA2_OVERLAY_H

class CCINIClass;

class OverlayClass
{
public:
    // game.exe 0x005DB670 (OverlayClass::Read_INI, partial): [OverlayPack]
    // (one byte per cell of the 512 x 512 array, 0xFF none) into the
    // legal cells' OverlayTypeIndex, [OverlayDataPack] into OverlayData
    // (both LCW). Only for [Basic] NewINIFormat > 1. Returns the number of
    // cells with an overlay (port).
    static int Read_INI(CCINIClass &ini);
};

#endif
