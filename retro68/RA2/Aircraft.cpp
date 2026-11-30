// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// AircraftClass of game.exe 1.006 (Aircraft.cpp; see Aircraft.h).

#include "Aircraft.h"

#include <windows.h>

#include "Ccini.h"
#include "House.h"
#include "Map.h"
#include "Mouse.h"
#include "Objectini.h"
#include "Scenario.h"
#include "Session.h"
#include "Type.h"
#include "ra2_platform.h"
#include "Tag.h"  // m5.6
#include "Locomotion.h"  // m5.7-rocket

TypeList<AircraftClass *> Aircraft;

// game.exe 0x00413A40
AircraftClass::AircraftClass(AircraftTypeClass *type, HouseClass *house) :
    FootClass(house),
    Type(type),
    IsKamikaze(false)  // m5.7-rocket
{
    if (type != 0) {
        Strength = type->Strength;
        PrimaryFacing.Set_ROT(type->ROT);
        // ---- m5.7-rocket ----
        // The locomotor of the type's CLSID (as the unit's): only the
        // rockets' here (V3ROCKET, DMISL); the Fly locomotor of the other
        // aircraft is the aircraft milestone's.
        if (Locomotor_Kind(type->Locomotor) == LOCO_ROCKET) {
            Locomotor = Create_Locomotor(LOCO_ROCKET);
            if (Locomotor != 0)
                Locomotor->Link_To_Object(this);
        }
        // ---- end ----
    }
    Aircraft.Add(this);
    if (house != 0)
        house->Add_Tracking(this);  // m5.6 (0x004EA970)
}

AircraftClass::~AircraftClass(void)
{
    if (IsDown)
        Mark(MARK_UP);
    Aircraft.Remove(this);
    if (House != 0)
        House->Remove_Tracking(this);  // m5.6 (0x004EA800)
    Leave_Teams();  // m5.6
}

TechnoTypeClass const *AircraftClass::Techno_Type_Class(void) const
{
    return Type;
}

// AircraftTypeClass keeps ObjectTypeClass's fix-up (the coordinate as
// given); the port puts a landed aircraft on the floor.
CoordStruct AircraftClass::Fixup_Coord(CoordStruct const &coord) const
{
    CoordStruct c = coord;
    int floor = Map.Get_Cell_Floor_Height(c);
    if (c.Z < floor)
        c.Z = floor;
    return c;
}

void AircraftClass::Mark_Occupation_Bits(CoordStruct const &coord)
{
}

void AircraftClass::Clear_Occupation_Bits(CoordStruct const &coord)
{
}

// game.exe 0x0041A840
void AircraftClass::Read_INI(CCINIClass &ini)
{
    static char const section[] = "Aircraft";
    int count = ini.Entry_Count(section);
    int made = 0;
    for (int index = 0; index < count; index++) {
        char const *entry = ini.Get_Entry(section, index);
        char text[0x80];
        ini.Get_String(section, entry, "", text, sizeof(text));
        ObjectINITokens tokens(text);
        int house = HouseClass::Find_Index_By_Name(tokens.Next());
        if (house == -1)
            continue;
        int type = AircraftTypeClass::Find_Index(tokens.Next());
        if (type == -1)
            continue;
        AircraftClass *aircraft = new AircraftClass(AircraftTypeClass::Array[type], Houses[house]);
        tokens.Next();  // the strength (read and dropped by the exe)
        CellStruct cell = tokens.Next_Cell();
        int dir = tokens.Next_Int();
        MissionType mission = Mission_From_Name(tokens.Next());
        Attach_Tag_Token(aircraft, tokens.Next());  // m5.6: the tag
        char const *token = tokens.Next();
        if (token != 0)
            aircraft->Veterancy = atoi(token);
        token = tokens.Next();
        if (token != 0)
            aircraft->Group = atoi(token);
        token = tokens.Next();
        if (token != 0)
            aircraft->AutocreateNo = atoi(token) != 0;
        token = tokens.Next();
        if (token != 0)
            aircraft->AutocreateYes = atoi(token) != 0;
        if (!aircraft->Unlimbo(Cell_Coord(cell, 0), dir)) {
            delete aircraft;
            continue;
        }
        if (SessionType == 0 || aircraft->House->Is_Human()) {
            aircraft->Queue_Mission(mission, false);  // m5.1: and Commence
            if (aircraft->Ready_To_Commence())
                aircraft->Commence();
        } else
            aircraft->Enter_Idle_Mode(false);
        made++;
    }
    RA2Log("[Aircraft]: %d of %d entries placed", made, count);
}
