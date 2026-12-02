// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// SmudgeTypeClass of game.exe 1.006 (Sdata.cpp; see Type.h).

#include "Type.h"

#include "Ccini.h"
#include "Dsurface.h"
#include "Externs.h"
#include "LightConvert.h"
#include "Map.h"
#include "Mouse.h"
#include "Shape.h"
#include "Tactical.h"
#include "Persist.h"  // Phase 7

TypeList<SmudgeTypeClass *> SmudgeTypeClass::Array;  // 0x00A40BCC

// game.exe 0x00687DA0
SmudgeTypeClass::SmudgeTypeClass(char const *name) :
    ObjectTypeClass(name),
    Width(1),
    Height(1),
    Crater(false),
    Burn(false)
{
    RadarInvisible = true;
    Insignificant = true;
    Immune = true;
    ArrayIndex = Array.Count();
    Array.Add(this);
}

// game.exe 0x00688C20
SmudgeTypeClass::~SmudgeTypeClass(void)
{
    Array.Remove(this);
}

// ---- Phase 7: save games (Persist.h) ----
// The load constructor: an empty type for a save's record the port has
// no type for (read, then deleted); it is in no list.
SmudgeTypeClass::SmudgeTypeClass(NoInitClass const &x) :
    ObjectTypeClass(x)
{
}

// A save's type is matched by its ID in the port's list (the port
// re-creates every type from the INI files).
PERSIST_TYPE_FACTORY(SmudgeTypeClass, RTTI_SMUDGETYPE, SmudgeTypeClass::Array);
// (Load 0x00688310 / Save 0x00688370: nothing after the image.)
// ---- end Phase 7 ----

// game.exe 0x006881B0 (all of it)
bool SmudgeTypeClass::Read_INI(CCINIClass &ini)
{
    if (!ObjectTypeClass::Read_INI(ini))
        return false;

    Crater = ini.Get_Bool(ID, "Crater", Crater);
    Burn = ini.Get_Bool(ID, "Burn", Burn);
    Width = ini.Get_Int(ID, "Width", Width);
    Height = ini.Get_Int(ID, "Height", Height);
    if (Theater && Scenario_Theater() != THEATER_NONE)
        Image = Retrieve_Shape(ImageFile, Theaters[Scenario_Theater()].Suffix);
    else
        Image = Retrieve_Shape(ImageFile);
    return true;
}

// game.exe 0x00687FB0: Theater=yes smudges from ID.TEM etc.
void SmudgeTypeClass::Init(TheaterType theater)
{
    if (theater == THEATER_NONE || (!ScenarioInit && theater == LastTheater))
        return;
    for (int i = 0; i < Array.Count(); i++) {
        SmudgeTypeClass *type = Array[i];
        if (type->Theater)
            type->Image = Retrieve_Shape(type->ID, Theaters[theater].Suffix);
    }
}

// game.exe 0x006880D0
void SmudgeTypeClass::Draw_It(Point2D const &point, Rect const &clip, int data, int height,
                              CellStruct const &cell) const
{
    SHPStruct const *image = Get_Image();
    if (image == 0)
        return;
    Point2D at = point;
    if (data != 0) {
        int column = data % Width;
        int row = data / Width;
        at.Y += (row + column) * -15;
        at.X += (row - column) * 60 / 2;
    }
    CellClass *ptr = Map[cell];
    int brightness = ptr->IntensityTerrain;
    CC_Draw_Shape(TempSurface, ptr->LightConvert, image, 0, at, clip,
                  SHAPE_CENTER | SHAPE_0x400 | SHAPE_ALPHA, 0,
                  -1 - TacticalClass::Adjust_For_Z(height), 0, brightness);
}
