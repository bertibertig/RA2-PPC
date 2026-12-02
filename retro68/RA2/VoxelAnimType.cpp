// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// VoxelAnimTypeClass of game.exe 1.006 (file name inferred; see Type.h):
// debris and other voxel anims. So far the ObjectTypeClass part and the
// types it refers to, in the exe's order; the physics keys and the voxel
// load follow with the anims.

#include "Type.h"

#include "Ccini.h"
#include "Persist.h"  // Phase 7

TypeList<VoxelAnimTypeClass *> VoxelAnimTypeClass::Array;  // 0x00A40AE4

// game.exe 0x0070E1A0
VoxelAnimTypeClass::VoxelAnimTypeClass(char const *name) :
    ObjectTypeClass(name),
    Spawns(0),
    BounceAnim(0),
    ExpireAnim(0),
    TrailerAnim(0),
    Warhead(0),
    AttachedSystem(0)
{
    ArrayIndex = Array.Count();
    Array.Add(this);
}

// game.exe 0x0070EE50
VoxelAnimTypeClass::~VoxelAnimTypeClass(void)
{
    Array.Remove(this);
}

// ---- Phase 7: save games (Persist.h) ----
// The load constructor: an empty type for a save's record the port has
// no type for (read, then deleted); it is in no list.
VoxelAnimTypeClass::VoxelAnimTypeClass(NoInitClass const &x) :
    ObjectTypeClass(x)
{
}

// A save's type is matched by its ID in the port's list (the port
// re-creates every type from the INI files).
PERSIST_TYPE_FACTORY(VoxelAnimTypeClass, RTTI_VOXELANIMTYPE, VoxelAnimTypeClass::Array);
// (Load 0x0070EC30 / Save 0x0070ECF0: nothing after the image.)
// ---- end Phase 7 ----

// Part of game.exe 0x0070E470: Spawns= (0x0070EF40), BounceAnim=,
// ExpireAnim=, TrailerAnim= (anims), Warhead=, AttachedSystem= (0x00620DF0).
bool VoxelAnimTypeClass::Read_INI(CCINIClass &ini)
{
    if (!ObjectTypeClass::Read_INI(ini))
        return false;
    char buffer[0x80];
    if (ini.Get_String(ID, "Spawns", "", buffer, sizeof(buffer)) != 0)
        Spawns = Find_Or_Make(buffer);
    if (ini.Get_String(ID, "BounceAnim", "", buffer, sizeof(buffer)) != 0)
        BounceAnim = AnimTypeClass::Find_Or_Make(buffer);
    if (ini.Get_String(ID, "ExpireAnim", "", buffer, sizeof(buffer)) != 0)
        ExpireAnim = AnimTypeClass::Find_Or_Make(buffer);
    if (ini.Get_String(ID, "TrailerAnim", "", buffer, sizeof(buffer)) != 0)
        TrailerAnim = AnimTypeClass::Find_Or_Make(buffer);
    if (ini.Get_String(ID, "Warhead", "", buffer, sizeof(buffer)) != 0)
        Warhead = WarheadTypeClass::Find_Or_Make(buffer);
    if (ini.Get_String(ID, "AttachedSystem", "", buffer, sizeof(buffer)) != 0)
        AttachedSystem = ParticleSystemTypeClass::Find_Or_Make(buffer);
    return true;
}
