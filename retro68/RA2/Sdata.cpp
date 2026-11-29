// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// SmudgeTypeClass of game.exe 1.006 (Sdata.cpp; see Type.h).

#include "Type.h"

#include "Ccini.h"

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

// game.exe 0x006881B0 (all of it)
bool SmudgeTypeClass::Read_INI(CCINIClass &ini)
{
    if (!ObjectTypeClass::Read_INI(ini))
        return false;

    Crater = ini.Get_Bool(ID, "Crater", Crater);
    Burn = ini.Get_Bool(ID, "Burn", Burn);
    Width = ini.Get_Int(ID, "Width", Width);
    Height = ini.Get_Int(ID, "Height", Height);
    if (Theater && ScenarioTheater != THEATER_NONE)
        Image = Retrieve_Shape(ImageFile, Theaters[ScenarioTheater].Extension);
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
            type->Image = Retrieve_Shape(type->ID, Theaters[theater].Extension);
    }
}
