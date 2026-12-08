// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// InfantryTypeClass of game.exe 1.006 (Idata.cpp; see Type.h).

#include "Type.h"

#include <stdio.h>
#include <string.h>

#include <windows.h>

#include "Ccini.h"
#include "Externs.h"
#include "Persist.h"  // Phase 7
#include "PersistList.h"

TypeList<InfantryTypeClass *> InfantryTypeClass::Array;  // 0x00A40354

namespace {

// 0x007DAF60: the sequence names, in DoType order.
char const *const SequenceNames[DO_COUNT] = {
    "Ready", "Guard", "Prone", "Walk", "FireUp", "Down", "Crawl", "Up", "FireProne", "Idle1",
    "Idle2", "Die1", "Die2", "Die3", "Die4", "Die5", "Tread", "Swim", "WetIdle1", "WetIdle2",
    "WetDie1", "WetDie2", "WetAttack", "Hover", "Fly", "Tumble", "FireFly", "Deploy", "Deployed",
    "DeployedFire", "DeployedIdle", "Undeploy", "Cheer", "Paradrop", "AirDeathStart",
    "AirDeathFalling", "AirDeathFinish", "Panic",
};

// The facing names of 0x0050A0E0 (N=0 .. NW=7).
char const *const FacingNames[8] = {"N", "NE", "E", "SE", "S", "SW", "W", "NW"};

} // namespace

// game.exe 0x00509B20
InfantryTypeClass::InfantryTypeClass(char const *name) :
    TechnoTypeClass(name),
    Pip(1),
    Cyborg(false),
    NotHuman(false),
    Fearless(false),
    Fraidycat(false),
    Infiltrate(false),
    Ivan(false),
    Occupier(false),
    Assaulter(false),
    C4(false),
    Civilian(false),
    Engineer(false),
    Agent(false),
    Thief(false),
    VehicleThief(false),
    Doggie(false),
    Deployer(false),
    DetectionDistance(0),
    Crawls(true),
    FireUp(0),
    FireProne(0)
#if RA2_YURI
    ,
    HarvestRate(1)  // Phase 9 m9.3 (gamemd.exe 0x00523778)
#endif
{
    memset(Sequence, 0, sizeof(Sequence));
    // m5.2-W: 0x00509B20 allocates the 0x260 bytes with the direction -1
    // (no facing; the sequence end handler 0x005078B0 sets the body
    // facing only for a given one).
    for (int i = 0; i < DO_COUNT; i++)
        Sequence[i].Facing = -1;
    RotCount = 8;
    Crushable = true;
    Parasiteable = true;
    Organic = true;
    ArrayIndex = Array.Count();
    Array.Add(this);
}

// game.exe 0x0050AF90
InfantryTypeClass::~InfantryTypeClass(void)
{
    Array.Remove(this);
}

// ---- Phase 7: save games (Persist.h) ----
// The load constructor: an empty type for a save's record the port has
// no type for (read, then deleted); it is in no list.
InfantryTypeClass::InfantryTypeClass(NoInitClass const &x) :
    TechnoTypeClass(x)
{
}

// A save's type is matched by its ID in the port's list (the port
// re-creates every type from the INI files).
PERSIST_TYPE_FACTORY(InfantryTypeClass, RTTI_INFANTRYTYPE, InfantryTypeClass::Array);

// Load 0x0050AB40 / Save 0x0050AD80: after TechnoTypeClass's vectors
// VoiceComment (+0xBDC, sound indices; the port does not read it),
// DeadBodies (+0xBA4), DeathAnims (+0xBC0), then the 38 sequences
// (0x260 bytes the pointer +0xB98 holds: start, count, facing multiplier,
// facing; 4 x int each). Art and rules data: dropped on load.
typedef char Persist_Sequence_Size[DO_COUNT * 16 == 0x260 ? 1 : -1];

bool InfantryTypeClass::Persist_Extra(PersistStream &stream)
{
    if (!TechnoTypeClass::Persist_Extra(stream))
        return false;
    Persist_Unkept_List(stream, 4);
    Persist_Type_Ptr_List(stream, DeadBodies);
    Persist_Type_Ptr_List(stream, DeathAnims);
#if RA2_YURI
    // gamemd.exe 0x00524B60: its sequence block (*(+0xE3C)) is 0x5E8
    // bytes; rules data, dropped on load, written as zeros (m9.4).
    return stream.Skip(0x5E8);
#endif
    if (stream.Loading)
        return stream.Skip(0x260);
    for (int i = 0; i < DO_COUNT; i++) {
        stream.I32(Sequence[i].StartFrame);
        stream.I32(Sequence[i].CountFrames);
        stream.I32(Sequence[i].FacingMultiplier);
        stream.I32(Sequence[i].Facing);
    }
    return !stream.Failed;
}
// ---- end Phase 7 ----

// game.exe 0x0050A3C0. Skipped: Pip= (the pip colour), VoiceComment and
// the water sounds.
bool InfantryTypeClass::Read_INI(CCINIClass &ini)
{
    if (!TechnoTypeClass::Read_INI(ini))
        return false;

    // 0x0050B480..: DeadBodies/DeathAnims through AnimTypeClass::
    // Find_Or_Make (0x004264A0).
    Read_Type_List(ini, ID, "DeadBodies", DeadBodies);
    Read_Type_List(ini, ID, "DeathAnims", DeathAnims);
    Cyborg = ini.Get_Bool(ID, "Cyborg", Cyborg);
    NotHuman = ini.Get_Bool(ID, "NotHuman", NotHuman);
    Fearless = ini.Get_Bool(ID, "Fearless", Fearless);
    Fraidycat = ini.Get_Bool(ID, "Fraidycat", Fraidycat);
    Infiltrate = ini.Get_Bool(ID, "Infiltrate", Infiltrate);
    Ivan = ini.Get_Bool(ID, "Ivan", Ivan);
    Occupier = ini.Get_Bool(ID, "Occupier", Occupier);
    Assaulter = ini.Get_Bool(ID, "Assaulter", Assaulter);
    DetectionDistance = ini.Get_Int(ID, "DetectionDistance", DetectionDistance);
    C4 = ini.Get_Bool(ID, "C4", C4);
    Civilian = ini.Get_Bool(ID, "Civilian", Civilian);
    Engineer = ini.Get_Bool(ID, "Engineer", Engineer);
    Agent = ini.Get_Bool(ID, "Agent", Agent);
    Thief = ini.Get_Bool(ID, "Thief", Thief);
    VehicleThief = ini.Get_Bool(ID, "VehicleThief", VehicleThief);
    Doggie = ini.Get_Bool(ID, "Doggie", Doggie);
    Deployer = ini.Get_Bool(ID, "Deployer", Deployer);
#if RA2_YURI
    HarvestRate = ini.Get_Int(ID, "HarvestRate", HarvestRate);  // Phase 9 m9.3: gamemd.exe 0x0052451C
#endif
    // C4, Engineer and Agent infantry infiltrate.
    if (C4 || Engineer || Agent)
        Infiltrate = true;

    CCINIClass &art = *ArtINI;
    Crawls = art.Get_Bool(ImageFile, "Crawls", Crawls);
    FireUp = art.Get_Int(ImageFile, "FireUp", FireUp);
    FireProne = art.Get_Int(ImageFile, "FireProne", FireProne);
    Read_Sequence(art);
    return true;
}

// game.exe 0x0050A0E0: "start,count,facing multiplier,direction" per
// sequence; a sequence that is not given keeps its values, an unknown
// direction keeps the old one.
void InfantryTypeClass::Read_Sequence(CCINIClass &art)
{
    char section[0x20];
    if (art.Get_String(ImageFile, "Sequence", "", section, sizeof(section)) <= 0)
        return;
    for (int i = 0; i < DO_COUNT; i++) {
        char value[0x20];
        if (art.Get_String(section, SequenceNames[i], "", value, sizeof(value)) <= 0)
            continue;
        char facing[0x20];
        facing[0] = 0;
        DoInfoStruct &sequence = Sequence[i];
        sscanf(value, "%d,%d,%d,%s", &sequence.StartFrame, &sequence.CountFrames,
               &sequence.FacingMultiplier, facing);
        for (int k = 0; k < 8; k++)
            if (strcmp(facing, FacingNames[k]) == 0)
                sequence.Facing = k;
    }
}
