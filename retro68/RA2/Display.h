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

// ---- Phase 5 m5.1: the player's mouse in the tactical view ----
class ObjectClass;
// game.exe 0x006AA990 (TacticalClass, inferred name Object_At): the
// selectable object nearest to the tactical client point (squared
// distance below 200 pixels to the point it was drawn at), else the
// occupier of the cell there.
ObjectClass *Object_At(Point2D const &client);
// game.exe 0x006A6BD0 (TacticalClass::CoordsToCell, simplified): the cell
// under a tactical client point (the highest level whose cell lies under
// the point).
CellStruct Click_Cell(Point2D const &client);
// game.exe 0x00669960 (DisplayClass DecideAction, partial): the action of
// a click on `object` or `cell` for the current selection.
int Decide_Action(CellStruct const &cell, ObjectClass *object, bool shift);
// The mouse keys of MainLoop's input (0x0066A400 with Left_Press /
// Left_Release 0x0049BB20 and the right button): select, the band box,
// orders to the selection, the right click's unselect. `key` is the
// keyboard queue element (VK_LBUTTON/VK_RBUTTON with WWKEY_RLS_BIT),
// `x`/`y` its screen point.
void Display_Mouse_Key(unsigned key, int x, int y);

// game.exe 0x0049B0F0 (DisplayClass vtable +0xB8, Mouse_Left_Up; the
// pointer part): the pointer shape for `action` over `object`/the cell
// (Set_Default_Mouse). `shrouded`: the cell under the pointer is shrouded
// (a move then shows the move pointer for attacks too). The planning
// mode's actions and the colour set-up at its start are not ported.
void Mouse_Left_Up(CellStruct const &cell, bool shrouded, ObjectClass *object, int action, bool small);
// game.exe 0x0066A290's pointer part: with no button held and the
// pointer (screen coordinates) over the tactical view, DecideAction on
// the cell and object under it and Mouse_Left_Up; elsewhere (sidebar,
// tab bar) and while a building waits for its place the normal pointer.
void Display_Mouse_Over(Point2D const &mouse);
// Port test aid (RA2_LIST_SELECTABLE=1): the player's selectable objects'
// screen points in the log.
void Log_Selectable_Points(void);
// ---- end m5.1 ----

#endif
