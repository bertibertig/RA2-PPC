// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// ParticleSystemTypeClass of game.exe 1.006 (file name inferred; see
// Type.h): the ObjectTypeClass part, HoldsWhat= (its particle type) and
// the behaviour keys ParticleSystemClass (Particle.cpp) uses (m5.3
// finishing). The railgun, laser and spiral keys are not read (the
// Railgun behaviour is not ported; no RA2 weapon in play uses it).

#include "Type.h"

#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include "Ccini.h"
#include "Persist.h"  // Phase 7

TypeList<ParticleSystemTypeClass *> ParticleSystemTypeClass::Array;  // 0x00A35DD4

// game.exe 0x00620600
ParticleSystemTypeClass::ParticleSystemTypeClass(char const *name) :
    ObjectTypeClass(name),
    HoldsWhat(0),
    Spawns(false),
    SpawnFrames(1),
    Slowdown(0.0f),
    ParticleCap(50),
    SpawnRadius(0),
    SpawnCutoff(0.0f),
    SpawnTranslucencyCutoff(0.0f),
    BehavesLike(-1),
    Lifetime(-1),
    SpawnSparkPercentage(0.0),
    SparkSpawnFrames(0),
    LightSize(0),
    OneFrameLight(false)
{
    SpawnDirection[0] = SpawnDirection[1] = SpawnDirection[2] = 0.0f;
    // The systems run in the logic list (their AI 0x0060CB70).
    IsLogic = true;
    ArrayIndex = Array.Count();
    Array.Add(this);
}

// game.exe 0x00620EC0
ParticleSystemTypeClass::~ParticleSystemTypeClass(void)
{
    Array.Remove(this);
}

// ---- Phase 7: save games (Persist.h) ----
// The load constructor: an empty type for a save's record the port has
// no type for (read, then deleted); it is in no list.
ParticleSystemTypeClass::ParticleSystemTypeClass(NoInitClass const &x) :
    ObjectTypeClass(x)
{
}

// A save's type is matched by its ID in the port's list (the port
// re-creates every type from the INI files).
PERSIST_TYPE_FACTORY(ParticleSystemTypeClass, RTTI_PARTICLESYSTEMTYPE, ParticleSystemTypeClass::Array);
// (Load 0x00620D40 / Save 0x00620D90: nothing after the image.)
// ---- end Phase 7 ----

// game.exe 0x00620830 (HoldsWhat= through ParticleTypeClass::
// Find_Or_Make, 0x00621960), the keys in the exe's order.
bool ParticleSystemTypeClass::Read_INI(CCINIClass &ini)
{
    if (!ObjectTypeClass::Read_INI(ini))
        return false;
    char buffer[0x80];
    if (ini.Get_String(ID, "HoldsWhat", "", buffer, sizeof(buffer)) != 0)
        HoldsWhat = ParticleTypeClass::Find_Or_Make(buffer);
    Spawns = ini.Get_Bool(ID, "Spawns", Spawns);
    SpawnFrames = ini.Get_Int(ID, "SpawnFrames", SpawnFrames);
    ParticleCap = ini.Get_Int(ID, "ParticleCap", ParticleCap);
    SpawnRadius = ini.Get_Int(ID, "SpawnRadius", SpawnRadius);
    Slowdown = (float)ini.Get_Double(ID, "Slowdown", Slowdown);
    SpawnCutoff = (float)ini.Get_Double(ID, "SpawnCutoff", SpawnCutoff);
    SpawnTranslucencyCutoff = (float)ini.Get_Double(ID, "SpawnTranslucencyCutoff", SpawnTranslucencyCutoff);
    Lifetime = ini.Get_Int(ID, "Lifetime", Lifetime);
    if (ini.Get_String(ID, "BehavesLike", "", buffer, sizeof(buffer)) != 0) {
        static char const *const names[] = {"Smoke", "Gas", "Fire", "Spark", "Railgun"};
        for (int i = 0; i < 5; i++)
            if (strcasecmp(buffer, names[i]) == 0)
                BehavesLike = i;
    }
    if (ini.Get_String(ID, "SpawnDirection", "", buffer, sizeof(buffer)) != 0) {
        char *p = buffer;
        for (int i = 0; i < 3 && p != 0; i++) {
            SpawnDirection[i] = (float)atof(p);
            p = strchr(p, ',');
            if (p != 0)
                p++;
        }
    }
    SparkSpawnFrames = ini.Get_Int(ID, "SparkSpawnFrames", SparkSpawnFrames);
    LightSize = ini.Get_Int(ID, "LightSize", LightSize);
    OneFrameLight = ini.Get_Bool(ID, "OneFrameLight", OneFrameLight);
    SpawnSparkPercentage = ini.Get_Double(ID, "SpawnSparkPercentage", SpawnSparkPercentage);
    return true;
}
