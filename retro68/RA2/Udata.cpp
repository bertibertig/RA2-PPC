// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// UnitTypeClass of game.exe 1.006 (Udata.cpp; see Type.h).

#include "Type.h"

#include <stdio.h>
#include <string.h>

#include "Ccini.h"
#include "Externs.h"
#include "Persist.h"  // Phase 7

TypeList<UnitTypeClass *> UnitTypeClass::Array;  // 0x00A35D4C

// game.exe 0x0070A600
UnitTypeClass::UnitTypeClass(char const *name) :
    TechnoTypeClass(name),
    MovementRestrictedTo(-1),
    Passive(false),
    CrateGoodie(false),
    Harvester(false),
    Weeder(false),
    DeployToFire(false),
    IsSimpleDeployer(false),
    IsTilter(true),
    UseTurretShadow(false),
    TooBigToFitUnderBridge(false),
    CanBeach(false),
    SmallVisceroid(false),
    LargeVisceroid(false),
    CarriesCrate(false),
    NonVehicle(false),
    StandingFrames(0),
    DeathFrames(0),
    DeathFrameRate(1),
    StartStandFrame(-1),
    StartWalkFrame(-1),
    StartFiringFrame(-1),
    StartDeathFrame(-1),
    MaxDeathCounter(-1),
    Facings(8),
    AltImage(0),
    WalkFrames(12),
    FiringFrames(0)
{
    AltImageFile[0] = 0;
    for (int i = 0; i < 2; i++)
        FiringSyncFrame[i] = -1;
    for (int i = 0; i < 4; i++)
        BurstDelay[i] = -1;
    RotCount = 32;
    Parasiteable = true;
    SpeedType = -1;  // the constructor argument of 0x006D9B40
    ArrayIndex = Array.Count();
    Array.Add(this);
}

// game.exe 0x0070B600
UnitTypeClass::~UnitTypeClass(void)
{
    Array.Remove(this);
}

// ---- Phase 7: save games (Persist.h) ----
// The load constructor: an empty type for a save's record the port has
// no type for (read, then deleted); it is in no list.
UnitTypeClass::UnitTypeClass(NoInitClass const &x) :
    TechnoTypeClass(x)
{
}

// A save's type is matched by its ID in the port's list (the port
// re-creates every type from the INI files).
PERSIST_TYPE_FACTORY(UnitTypeClass, RTTI_UNITTYPE, UnitTypeClass::Array);
// (Load 0x0070B480 / Save 0x0070B520: no vectors of its own.)
// ---- end Phase 7 ----

// game.exe 0x0070AB40. Everything but HalfDamageSmokeLocation and the IFV
// turret table of FV (Is_Named("FV"), 0x006DF690: the turret index per
// passenger kind), which belong to the game logic.
bool UnitTypeClass::Read_INI(CCINIClass &ini)
{
    if (!TechnoTypeClass::Read_INI(ini))
        return false;

    CrateGoodie = ini.Get_Bool(ID, "CrateGoodie", CrateGoodie);
    DeployToFire = ini.Get_Bool(ID, "DeployToFire", DeployToFire);
    IsSimpleDeployer = ini.Get_Bool(ID, "IsSimpleDeployer", IsSimpleDeployer);
    Harvester = ini.Get_Bool(ID, "Harvester", Harvester);
    Weeder = ini.Get_Bool(ID, "Weeder", Weeder);
    // No SpeedType yet: Track for crushers, Wheel otherwise.
    if (SpeedType == -1)
        SpeedType = Crusher ? 1 : 2;
    SpeedType = ini.Get_SpeedType(ID, "SpeedType", SpeedType);
    IsTilter = ini.Get_Bool(ID, "IsTilter", IsTilter);
    CarriesCrate = ini.Get_Bool(ID, "CarriesCrate", CarriesCrate);
    TooBigToFitUnderBridge = ini.Get_Bool(ID, "TooBigToFitUnderBridge", TooBigToFitUnderBridge);

    CCINIClass &art = *ArtINI;
    UseTurretShadow = art.Get_Bool(ImageFile, "UseTurretShadow", UseTurretShadow);
    WalkFrames = (signed char)art.Get_Int(ImageFile, "WalkFrames", WalkFrames);
    FiringFrames = (signed char)art.Get_Int(ImageFile, "FiringFrames", FiringFrames);
    Passive = ini.Get_Bool(ID, "Passive", Passive);
    MovementRestrictedTo = ini.Get_LandType(ID, "MovementRestrictedTo", MovementRestrictedTo);
    CanBeach = ini.Get_Bool(ID, "CanBeach", CanBeach);
    SmallVisceroid = ini.Get_Bool(ID, "SmallVisceroid", SmallVisceroid);
    LargeVisceroid = ini.Get_Bool(ID, "LargeVisceroid", LargeVisceroid);
    NonVehicle = ini.Get_Bool(ID, "NonVehicle", NonVehicle);
    if (FiringFrames > 0)
        StandingFrames = 1;
    StandingFrames = art.Get_Int(ImageFile, "StandingFrames", StandingFrames);
    DeathFrames = art.Get_Int(ImageFile, "DeathFrames", DeathFrames);
    DeathFrameRate = art.Get_Int(ImageFile, "DeathFrameRate", DeathFrameRate);
    if (DeathFrameRate < 1)
        DeathFrameRate = 1;
    if (FiringFrames == 0 && !Turret)
        Facings = 1;
    Facings = art.Get_Int(ImageFile, "Facings", Facings);

    // 0x0070AD..: the frame layout of an SHP unit (walk, fire, stand,
    // death blocks of Facings frames each) unless art.ini gives it.
    if (StartWalkFrame == -1)
        StartWalkFrame = 0;
    if (StartStandFrame == -1)
        StartStandFrame = StandingFrames == 0 ? StartWalkFrame : WalkFrames * Facings;
    if (StartFiringFrame == -1)
        StartFiringFrame = FiringFrames == 0 ? StartStandFrame : (WalkFrames + StandingFrames) * Facings;
    if (StartDeathFrame == -1) {
        StartDeathFrame = DeathFrames == 0 ? -1 : (FiringFrames + 1 + WalkFrames) * Facings;
        MaxDeathCounter = DeathFrames + StartDeathFrame;
    }
    StartStandFrame = art.Get_Int(ImageFile, "StartStandFrame", StartStandFrame);
    StartWalkFrame = art.Get_Int(ImageFile, "StartWalkFrame", StartWalkFrame);
    StartFiringFrame = art.Get_Int(ImageFile, "StartFiringFrame", StartFiringFrame);
    StartDeathFrame = art.Get_Int(ImageFile, "StartDeathFrame", StartDeathFrame);
    MaxDeathCounter = art.Get_Int(ImageFile, "MaxDeathCounter", MaxDeathCounter);
    for (int i = 0; i < 2; i++) {
        char entry[0x20];
        sprintf(entry, "FiringSyncFrame%d", i);
        FiringSyncFrame[i] = art.Get_Int(ImageFile, entry, FiringSyncFrame[i]);
    }
    for (int i = 0; i < 4; i++) {
        char entry[0x20];
        sprintf(entry, "BurstDelay%d", i);
        BurstDelay[i] = ini.Get_Int(ID, entry, BurstDelay[i]);
    }
    char buffer[0x19];
    Copy_Type_Name(buffer, AltImageFile, sizeof(buffer));
    ini.Get_String(ID, "AltImage", buffer, AltImageFile, sizeof(AltImageFile));
    AltImage = Retrieve_Shape(AltImageFile);
    return true;
}
