// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// ParticleTypeClass of game.exe 1.006 (file name inferred; see Type.h):
// the ObjectTypeClass part, the types it refers to (Warhead, NextParticle)
// and the behaviour keys ParticleClass (Particle.cpp) uses (m5.3
// finishing).

#include "Type.h"

#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include "Ccini.h"
#include "Persist.h"  // Phase 7
#include "PersistList.h"

TypeList<ParticleTypeClass *> ParticleTypeClass::Array;  // 0x00A35E04

// game.exe 0x00621120
ParticleTypeClass::ParticleTypeClass(char const *name) :
    ObjectTypeClass(name),
    Warhead(0),
    NextParticle(0),
    XVelocity(1),
    YVelocity(1),
    MinZVelocity(0),
    ZVelocityRange(1),
    ColorSpeed(0.0),
    ColorCount(0),
    MaxDC(0),
    MaxEC(1),
    Damage(0),
    StartFrame(0),
    NumLoopFrames(1),
    Translucency(0),
    WindEffect(0),
    Velocity(0.0f),
    Deacc(0.0f),
    Radius(0),
    DeleteOnStateLimit(false),
    EndStateAI(0),
    StartStateAI(0),
    StateAIAdvance(4),
    FinalDamageState(0),
    Translucent25State(0xFF),
    Translucent50State(0xFF),
    Normalized(false),
    BehavesLike(BEHAVES_GAS),
    ImageLoaded(false)
{
    NextParticleOffset[0] = NextParticleOffset[1] = NextParticleOffset[2] = 0;
    memset(ColorList, 0, sizeof(ColorList));
    memset(StartColor1, 0, sizeof(StartColor1));
    memset(StartColor2, 0, sizeof(StartColor2));
    ArrayIndex = Array.Count();
    Array.Add(this);
}

// game.exe 0x00621E80
ParticleTypeClass::~ParticleTypeClass(void)
{
    Array.Remove(this);
}

// ---- Phase 7: save games (Persist.h) ----
// The load constructor: an empty type for a save's record the port has
// no type for (read, then deleted); it is in no list.
ParticleTypeClass::ParticleTypeClass(NoInitClass const &x) :
    ObjectTypeClass(x),
    ColorCount(0)
{
}

// A save's type is matched by its ID in the port's list (the port
// re-creates every type from the INI files).
PERSIST_TYPE_FACTORY(ParticleTypeClass, RTTI_PARTICLETYPE, ParticleTypeClass::Array);

// Load 0x00621B90 / Save 0x00621CD0: ColorList (+0x288, 3-byte RGB
// items). Rules data: dropped on load.
bool ParticleTypeClass::Persist_Extra(PersistStream &stream)
{
    if (stream.Loading)
        return Persist_Unkept_List(stream, 3);
    int count = ColorCount;
    stream.I32(count);
    for (int i = 0; i < count; i++)
        stream.Write(ColorList[i], 3);
    return !stream.Failed;
}
// ---- end Phase 7 ----

// game.exe 0x00621490, the keys in the exe's order. ColorList= is a list
// of "(r,g,b)" triples; FinalDamageState='s default is the EndStateAI
// byte (the exe reads its default from +0x2D9).
bool ParticleTypeClass::Read_INI(CCINIClass &ini)
{
    if (!ObjectTypeClass::Read_INI(ini))
        return false;
    char buffer[0x200];
    if (ini.Get_String(ID, "ColorList", "", buffer, sizeof(buffer)) != 0) {
        ColorCount = 0;
        char *p = buffer;
        while (*p != 0 && ColorCount < MAX_COLORS) {
            char *open = strchr(p, '(');
            if (open == 0)
                break;
            int rgb[3] = {atoi(open + 1), 0, 0};
            char *c = strchr(open, ',');
            if (c != 0) {
                rgb[1] = atoi(c + 1);
                c = strchr(c + 1, ',');
                if (c != 0)
                    rgb[2] = atoi(c + 1);
            }
            for (int i = 0; i < 3; i++)
                ColorList[ColorCount][i] = (unsigned char)rgb[i];
            ColorCount++;
            char *close = strchr(open, ')');
            if (close == 0)
                break;
            p = close + 1;
        }
    }
    MaxDC = ini.Get_Int(ID, "MaxDC", MaxDC);
    MaxEC = ini.Get_Int(ID, "MaxEC", MaxEC);
    Damage = ini.Get_Int(ID, "Damage", Damage);
    if (ini.Get_String(ID, "Warhead", "", buffer, 0x80) != 0)
        Warhead = WarheadTypeClass::Find_Or_Make(buffer);
    StartFrame = ini.Get_Int(ID, "StartFrame", StartFrame);
    NumLoopFrames = ini.Get_Int(ID, "NumLoopFrames", NumLoopFrames);
    Translucency = ini.Get_Int(ID, "Translucency", Translucency);
    WindEffect = ini.Get_Int(ID, "WindEffect", WindEffect);
    Velocity = (float)ini.Get_Double(ID, "Velocity", Velocity);
    Deacc = (float)ini.Get_Double(ID, "Deacc", Deacc);
    Radius = ini.Get_Int(ID, "Radius", Radius);
    DeleteOnStateLimit = ini.Get_Bool(ID, "DeleteOnStateLimit", DeleteOnStateLimit);
    EndStateAI = (unsigned char)ini.Get_Int(ID, "EndStateAI", EndStateAI);
    StartStateAI = (unsigned char)ini.Get_Int(ID, "StartStateAI", StartStateAI);
    StateAIAdvance = (unsigned char)ini.Get_Int(ID, "StateAIAdvance", StateAIAdvance);
    Translucent50State = (unsigned char)ini.Get_Int(ID, "Translucent50State", Translucent50State);
    Translucent25State = (unsigned char)ini.Get_Int(ID, "Translucent25State", Translucent25State);
    Normalized = ini.Get_Bool(ID, "Normalized", Normalized);
    ColorSpeed = ini.Get_Double(ID, "ColorSpeed", ColorSpeed);
    XVelocity = ini.Get_Int(ID, "XVelocity", XVelocity);
    YVelocity = ini.Get_Int(ID, "YVelocity", YVelocity);
    MinZVelocity = ini.Get_Int(ID, "MinZVelocity", MinZVelocity);
    ZVelocityRange = ini.Get_Int(ID, "ZVelocityRange", ZVelocityRange);
    if (ini.Get_String(ID, "NextParticleOffset", "", buffer, 0x80) != 0) {
        char *p = buffer;
        for (int i = 0; i < 3 && p != 0; i++) {
            NextParticleOffset[i] = atoi(p);
            p = strchr(p, ',');
            if (p != 0)
                p++;
        }
    }
    ini.Get_RGB(ID, "StartColor1", StartColor1, StartColor1);
    ini.Get_RGB(ID, "StartColor2", StartColor2, StartColor2);
    FinalDamageState = (unsigned char)ini.Get_Int(ID, "FinalDamageState", EndStateAI);
    if (ini.Get_String(ID, "NextParticle", "", buffer, 0x20) != 0)
        NextParticle = Find_Or_Make(buffer);
    if (ini.Get_String(ID, "BehavesLike", "", buffer, 0x80) != 0) {
        static char const *const names[] = {"Gas", "Smoke", "Fire", "Spark", "Railgun"};
        for (int i = 0; i < 5; i++)
            if (strcasecmp(buffer, names[i]) == 0)
                BehavesLike = i;
    }
    return true;
}
