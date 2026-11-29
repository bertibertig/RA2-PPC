// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// DisplayClass of game.exe 1.006 (vtable 0x0079E91C), Display.CPP: the layers, the tactical view, cursor/placement, Read_INI (Display.cpp).
// Skeleton of the display chain (Phase 4): the class exists so that the
// layers can be filled in independently; members follow with their
// reconstruction.

#ifndef RA2_DISPLAY_H
#define RA2_DISPLAY_H

#include "Map.h"

class DisplayClass : public MapClass
{
public:
    DisplayClass(void) {}

    // vtable +0x14 (game.exe 0x00498B70, One_Time; partial): the tactical
    // view's rect (0x006F1F30: the screen minus the 168-pixel sidebar and
    // the 32-pixel bottom strip; the sidebar on the left moves it right).
    virtual void One_Time(void);
    // vtable +0xA4 (game.exe 0x00499B60, inferred name Scroll_Map): move
    // the view `distance` pixels in direction `dir`; without `really` only
    // whether it can move (a zero distance only scrolls when really).
    virtual bool Scroll_Map(int dir, int &distance, bool really);
    // vtable +0xA8 (game.exe 0x00498C80, Set_View_Dimensions): the
    // tactical rect, the tactical view and new Z and alpha buffers.
    virtual void Set_View_Dimensions(Rect const &rect);
    // game.exe 0x0049C670 (inferred name Center_Map, after Red Alert's
    // DisplayClass::Center_Map): the view on the average position of the
    // player's technos on the map (Z 0), or on the player's StartCoord
    // without any; the scenario's view cells and AltHomeCell follow.
    // Multiplayer_Start calls it after the start units.
    void Center_Map(void);
};

// game.exe 0x006F1F30 (inferred name): the tactical rect for the screen.
Rect Tactical_Rect_For_Screen(void);

#endif
