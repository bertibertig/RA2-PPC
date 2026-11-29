// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// ParticleSystemTypeClass of game.exe 1.006 (file name inferred; see
// Type.h). So far the ObjectTypeClass part and HoldsWhat= (its particle
// type); the system behaviour keys follow with the particle system.

#include "Type.h"

#include "Ccini.h"

TypeList<ParticleSystemTypeClass *> ParticleSystemTypeClass::Array;  // 0x00A35DD4

// game.exe 0x00620600
ParticleSystemTypeClass::ParticleSystemTypeClass(char const *name) :
    ObjectTypeClass(name),
    HoldsWhat(0)
{
    ArrayIndex = Array.Count();
    Array.Add(this);
}

// game.exe 0x00620EC0
ParticleSystemTypeClass::~ParticleSystemTypeClass(void)
{
    Array.Remove(this);
}

// Part of game.exe 0x00620830 (HoldsWhat= through ParticleTypeClass::
// Find_Or_Make, 0x00621960).
bool ParticleSystemTypeClass::Read_INI(CCINIClass &ini)
{
    if (!ObjectTypeClass::Read_INI(ini))
        return false;
    char buffer[0x80];
    if (ini.Get_String(ID, "HoldsWhat", "", buffer, sizeof(buffer)) != 0)
        HoldsWhat = ParticleTypeClass::Find_Or_Make(buffer);
    return true;
}
