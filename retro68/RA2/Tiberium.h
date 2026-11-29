// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// TiberiumClass of game.exe 1.006 (Tiberium.cpp; an AbstractTypeClass,
// 0x128 bytes, the list 0x00AC0B30: items 0x00AC0B34, count 0x00AC0B40).
// So far only what the overlay drawing needs: the [Tiberiums] list and
// each one's overlay images (Image=). Spread, growth, value, power,
// colour and debris (0x006E8D30) follow with the economy.

#ifndef RA2_TIBERIUM_H
#define RA2_TIBERIUM_H

#include "Typelist.h"

class CCINIClass;
class OverlayTypeClass;

class TiberiumClass
{
public:
    // game.exe 0x006E89A0 (the constructor, the rest of its fields left
    // out): no images.
    explicit TiberiumClass(char const *name);
    // game.exe 0x006E8D30 (vf19, Read_INI; only Image=): Image= picks the
    // first overlay type of the images (OverlayTypes index 102 for 0/1
    // and unknown values, 27 for 2, 127 for 3, 147 for 4) and the counts:
    // 12 flat images, then 8 ramp images (none for Image=2). Image=-1
    // (the default) leaves no images.
    bool Read_INI(CCINIClass &ini);
    // game.exe 0x006E8FF0 (inferred name Read_All): the [Tiberiums]
    // entries; a key number past the list's end makes a new one, in
    // order.
    static void Read_All(CCINIClass &ini);
    // The list's index of the tiberium whose images hold the overlay type
    // index `overlay` (OverlayClass::GetTiberiumType 0x005DC0B0: -1 for no
    // overlay or one that is not tiberium, 0 for a tiberium overlay of no
    // tiberium).
    static int From_Overlay(int overlay);

    char ID[0x18];             // +0x24 (AbstractTypeClass)
    int ArrayIndex;            // +0x98
    OverlayTypeClass *Image;   // +0xE0 the first overlay type of the images
    int ImageCount;            // +0xE4 (12; inferred name, not read by the drawing)
    int FlatCount;             // +0xE8 the flat images (12)
    int SlopeCount;            // +0xEC the ramp images (8: 2 per ramp direction)

    static TypeList<TiberiumClass *> Array;  // 0x00AC0B30
};

#endif
