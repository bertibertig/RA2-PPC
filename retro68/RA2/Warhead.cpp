// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// WarheadTypeClass of game.exe 1.006 (Warhead.cpp; see Type.h). Partial:
// the references, the spread and the Verses table; delay kill, lighting,
// deform, shake and prone damage follow with combat.

#include "Type.h"

#include <stdlib.h>
#include <string.h>

#include "Ccini.h"
#include "Persist.h"  // Phase 7
#include "PersistList.h"

TypeList<WarheadTypeClass *> WarheadTypeClass::Array;  // 0x00839B04

// game.exe 0x00720100
WarheadTypeClass::WarheadTypeClass(char const *name) :
    AbstractTypeClass(name),
    CellSpread(0.0),
    PercentAtMax(1.0),
    InfDeath(0),
    Wall(false),
    WallAbsoluteDestroyer(false),
    Wood(false),
    Tiberium(false),
    Sparky(false),
    Rocker(false),
    Fire(false),
    Conventional(false),
    Bright(false),
    Radiation(false),
    PsychicDamage(false),
    Bullets(false),
    MindControl(false),
    Temporal(false),
    Parasite(false),
    IvanBomb(false),
    EMEffect(false),
    InfantryOnly(false),
    Particle(0),
    ProneDamage(1.0),  // m5.3
    NukeMaker(false),  // m5.9
    MakesDisguise(false)  // Phase 7 m7.4
{
    for (int i = 0; i < ARMOR_COUNT; i++)
        Verses[i] = 1.0;
#if RA2_YURI
    IsLocomotor = false;  // m9.3
    Locomotor[0] = 0;
#endif
    ArrayIndex = Array.Count();
    Array.Add(this);
}

// game.exe 0x00721090
WarheadTypeClass::~WarheadTypeClass(void)
{
    Array.Remove(this);
}

// ---- Phase 7: save games (Persist.h) ----
// The load constructor: an empty type for a save's record the port has
// no type for (read, then deleted); it is in no list.
WarheadTypeClass::WarheadTypeClass(NoInitClass const &x) :
    AbstractTypeClass(x)
{
}

// A save's type is matched by its ID in the port's list (the port
// re-creates every type from the INI files).
PERSIST_TYPE_FACTORY(WarheadTypeClass, RTTI_WARHEADTYPE, WarheadTypeClass::Array);

// Load 0x00720DB0 / Save 0x00720EC0: AnimList (+0x104, anim types).
// Rules data: dropped on load.
bool WarheadTypeClass::Persist_Extra(PersistStream &stream)
{
#if RA2_YURI
    // gamemd.exe 0x0075E2C0: AnimList (+0x108), then two more lists
    // (+0x190, +0x1AC; not kept by the port).
    Persist_Type_Ptr_List(stream, AnimList);
    Persist_Unkept_List(stream, 4);
    return Persist_Unkept_List(stream, 4);
#else
    return Persist_Type_Ptr_List(stream, AnimList);
#endif
}
// ---- end Phase 7 ----

// game.exe 0x007204E0 (partial; see the file comment)
bool WarheadTypeClass::Read_INI(CCINIClass &ini)
{
    if (!AbstractTypeClass::Read_INI(ini))
        return false;

    char buffer[0x80];
    CellSpread = ini.Get_Double(ID, "CellSpread", CellSpread);
    PercentAtMax = ini.Get_Double(ID, "PercentAtMax", PercentAtMax);
    if (ini.Get_String(ID, "Particle", "", buffer, sizeof(buffer)) != 0)
        Particle = ParticleSystemTypeClass::Find_Or_Make(buffer);
    Conventional = ini.Get_Bool(ID, "Conventional", Conventional);
    Wall = ini.Get_Bool(ID, "Wall", Wall);
    WallAbsoluteDestroyer = ini.Get_Bool(ID, "WallAbsoluteDestroyer", WallAbsoluteDestroyer);
    Wood = ini.Get_Bool(ID, "Wood", Wood);
    Tiberium = ini.Get_Bool(ID, "Tiberium", Tiberium);
    Sparky = ini.Get_Bool(ID, "Sparky", Sparky);
    Rocker = ini.Get_Bool(ID, "Rocker", Rocker);
    Fire = ini.Get_Bool(ID, "Fire", Fire);
    Bright = ini.Get_Bool(ID, "Bright", Bright);
    Read_Type_List(ini, ID, "AnimList", AnimList);
    InfDeath = ini.Get_Int(ID, "InfDeath", InfDeath);
    ProneDamage = ini.Get_Double(ID, "ProneDamage", ProneDamage);  // m5.3 (read order unverified)
    EMEffect = ini.Get_Bool(ID, "EMEffect", EMEffect);
    MindControl = ini.Get_Bool(ID, "MindControl", MindControl);
    IvanBomb = ini.Get_Bool(ID, "IvanBomb", IvanBomb);
    Parasite = ini.Get_Bool(ID, "Parasite", Parasite);
    Temporal = ini.Get_Bool(ID, "Temporal", Temporal);
    Radiation = ini.Get_Bool(ID, "Radiation", Radiation);
    PsychicDamage = ini.Get_Bool(ID, "PsychicDamage", PsychicDamage);
    Bullets = ini.Get_Bool(ID, "Bullets", Bullets);
    // Verses= eleven values, "50%" (times 0.01) or a plain number.
    if (ini.Get_String(ID, "Verses", "100%,100%,100%,100%,100%,100%,100%,100%,100%,100%,100%", buffer,
                       sizeof(buffer)) != 0) {
        char *value = strtok(buffer, ",");
        for (int i = 0; i < ARMOR_COUNT && value != 0; i++) {
            if (strchr(value, '%') == 0)
                Verses[i] = atof(value);
            else
                Verses[i] = atoi(value) * 0.01;
            value = strtok(0, ",");
        }
    }
    // +0x148: no damage to medium and wood armour (inferred meaning: an
    // anti-infantry warhead).
    InfantryOnly = Verses[4] == 0.0 && Verses[6] == 0.0;
    NukeMaker = ini.Get_Bool(ID, "NukeMaker", NukeMaker);  // m5.9
    MakesDisguise = ini.Get_Bool(ID, "MakesDisguise", MakesDisguise);  // Phase 7 m7.4 (0x007204E0)
#if RA2_YURI
    Read_YR_INI(ini);  // m9.3 (TechnoYR.cpp)
#endif
    return true;
}
