// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// ParticleTypeClass of game.exe 1.006 (file name inferred; see Type.h).
// So far only the type's place in the heaps: the ObjectTypeClass part and
// the types it refers to (Warhead, NextParticle). The particle behaviour
// keys follow with the particle system.

#include "Type.h"

#include "Ccini.h"

TypeList<ParticleTypeClass *> ParticleTypeClass::Array;  // 0x00A35E04

// game.exe 0x00621120
ParticleTypeClass::ParticleTypeClass(char const *name) :
    ObjectTypeClass(name),
    Warhead(0),
    NextParticle(0)
{
    ArrayIndex = Array.Count();
    Array.Add(this);
}

// game.exe 0x00621E80
ParticleTypeClass::~ParticleTypeClass(void)
{
    Array.Remove(this);
}

// Part of game.exe 0x00621490: Warhead= (0x00720F30) and NextParticle=
// in the exe's order.
bool ParticleTypeClass::Read_INI(CCINIClass &ini)
{
    if (!ObjectTypeClass::Read_INI(ini))
        return false;
    char buffer[0x80];
    if (ini.Get_String(ID, "Warhead", "", buffer, sizeof(buffer)) != 0)
        Warhead = WarheadTypeClass::Find_Or_Make(buffer);
    if (ini.Get_String(ID, "NextParticle", "", buffer, 0x20) != 0)
        NextParticle = Find_Or_Make(buffer);
    return true;
}
