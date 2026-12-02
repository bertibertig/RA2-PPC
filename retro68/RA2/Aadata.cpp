// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// AircraftTypeClass of game.exe 1.006 (Aadata.cpp; see Type.h).

#include "Type.h"

#include "Ccini.h"
#include "Externs.h"
#include "Persist.h"  // Phase 7

TypeList<AircraftTypeClass *> AircraftTypeClass::Array;  // 0x00A3D27C

// game.exe 0x0041BC90
AircraftTypeClass::AircraftTypeClass(char const *name) :
    TechnoTypeClass(name),
    SpawnDelay(3),
    Rotors(false),
    CustomRotor(false),
    Landable(false),
    AirportBound(false),
    Fighter(false),
    Carryall(false),
    Trailer(0)
{
    SpeedType = 4;  // Winged, the constructor argument of 0x006D9B40
    RotCount = 32;
    Parasiteable = true;
    ConsideredAircraft = true;
    ArrayIndex = Array.Count();
    Array.Add(this);
}

// game.exe 0x0041C340
AircraftTypeClass::~AircraftTypeClass(void)
{
    Array.Remove(this);
}

// ---- Phase 7: save games (Persist.h) ----
// The load constructor: an empty type for a save's record the port has
// no type for (read, then deleted); it is in no list.
AircraftTypeClass::AircraftTypeClass(NoInitClass const &x) :
    TechnoTypeClass(x)
{
}

// A save's type is matched by its ID in the port's list (the port
// re-creates every type from the INI files).
PERSIST_TYPE_FACTORY(AircraftTypeClass, RTTI_AIRCRAFTTYPE, AircraftTypeClass::Array);
// (Load 0x0041C180 / Save 0x0041C1F0: no vectors of its own.)
// ---- end Phase 7 ----

// game.exe 0x0041BFD0 (all of it)
bool AircraftTypeClass::Read_INI(CCINIClass &ini)
{
    if (!TechnoTypeClass::Read_INI(ini))
        return false;

    Landable = ini.Get_Bool(ID, "Landable", Landable);
    AirportBound = ini.Get_Bool(ID, "AirportBound", AirportBound);
    Fighter = ini.Get_Bool(ID, "Fighter", Fighter);
    Carryall = ini.Get_Bool(ID, "Carryall", Carryall);

    CCINIClass &art = *ArtINI;
    Rotors = art.Get_Bool(ImageFile, "Rotors", Rotors);
    CustomRotor = art.Get_Bool(ImageFile, "CustomRotor", CustomRotor);
    char buffer[0x80];
    if (art.Get_String(ImageFile, "Trailer", "", buffer, sizeof(buffer)) != 0)
        Trailer = AnimTypeClass::Find_Or_Make(buffer);
    SpawnDelay = art.Get_Int(ImageFile, "SpawnDelay", SpawnDelay);
    return true;
}
