// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// WeaponTypeClass of game.exe 1.006 (Weapon.cpp; see Type.h). Partial:
// what the type references and the basic numbers; the laser/bolt colours,
// the disguise and the rad keys follow with combat.

#include "Type.h"

#include <string.h>

#include "Ccini.h"
#include "Vocclass.h"

TypeList<WeaponTypeClass *> WeaponTypeClass::Array;  // 0x00839B94

// game.exe 0x00732EA0
WeaponTypeClass::WeaponTypeClass(char const *name) :
    AbstractTypeClass(name),
    AmbientDamage(0),
    Burst(1),
    Projectile(0),
    Damage(0),
    Speed(0),
    Warhead(0),
    ROF(0),
    Range(0),
    MinimumRange(0),
    AssaultAnim(0),
    IsLaser(false),
    IsSonic(false),
    IsRailgun(false),
    IsElectricBolt(false),
    IsRadBeam(false),
    UseFireParticles(false),
    UseSparkParticles(false),
    OmniFire(false),
    Lobber(false),
    Bright(false),
    Spawner(false),
    AttachedParticleSystem(0),
    IsHouseColor(false),  // m5.3 finishing
    LaserDuration(0)
{
    memset(LaserInnerColor, 0, sizeof(LaserInnerColor));  // m5.3 finishing
    memset(LaserOuterColor, 0, sizeof(LaserOuterColor));
    memset(LaserOuterSpread, 0, sizeof(LaserOuterSpread));
    ArrayIndex = Array.Count();
    Array.Add(this);
}

// game.exe 0x00733FF0
WeaponTypeClass::~WeaponTypeClass(void)
{
    Array.Remove(this);
}

// game.exe 0x00733220 (partial; see the file comment). The order of the
// type references matters for the heaps: Anim, AssaultAnim,
// AttachedParticleSystem, Warhead, Projectile.
bool WeaponTypeClass::Read_INI(CCINIClass &ini)
{
    if (!AbstractTypeClass::Read_INI(ini))
        return false;

    char buffer[0x200];
    AmbientDamage = ini.Get_Int(ID, "AmbientDamage", AmbientDamage);
    IsSonic = ini.Get_Bool(ID, "IsSonic", IsSonic);
    Spawner = ini.Get_Bool(ID, "Spawner", Spawner);
    Burst = ini.Get_Int(ID, "Burst", Burst);
    Damage = ini.Get_Int(ID, "Damage", Damage);
    // 0x00469CD0: Speed= 0..100 as 0..255.
    int speed = ini.Get_Int(ID, "Speed", -1);
    if (speed != -1) {
        if (speed > 99)
            speed = 100;
        if (speed < 1)
            speed = 0;
        speed = (speed << 8) / 100;
        Speed = speed > 0xFE ? 0xFF : speed;
    }
    ROF = ini.Get_Int(ID, "ROF", ROF);
    Range = ini.Get_Lepton(ID, "Range", Range);
    MinimumRange = ini.Get_Lepton(ID, "MinimumRange", MinimumRange);
    // 0x0050B0E0: Report= as a list of sound indices.
    if (ini.Get_String(ID, "Report", "", buffer, sizeof(buffer)) != 0) {
        Report.Clear();
        for (char *name = strtok(buffer, ","); name != 0; name = strtok(0, ",")) {
            int index = VocClass::Find_Index(name);
            if (index != -1)
                Report.Add(index);
        }
    }
    Read_Type_List(ini, ID, "Anim", Anim);
    if (ini.Get_String(ID, "AssaultAnim", "", buffer, sizeof(buffer)) != 0)
        AssaultAnim = AnimTypeClass::Find_Or_Make(buffer);
    IsLaser = ini.Get_Bool(ID, "IsLaser", IsLaser);
    // m5.3 finishing: the laser keys (0x0073364A..0x007337BB).
    IsHouseColor = ini.Get_Bool(ID, "IsHouseColor", IsHouseColor);
    ini.Get_RGB(ID, "LaserInnerColor", LaserInnerColor, LaserInnerColor);
    ini.Get_RGB(ID, "LaserOuterColor", LaserOuterColor, LaserOuterColor);
    ini.Get_RGB(ID, "LaserOuterSpread", LaserOuterSpread, LaserOuterSpread);
    LaserDuration = ini.Get_Int(ID, "LaserDuration", LaserDuration);
    UseFireParticles = ini.Get_Bool(ID, "UseFireParticles", UseFireParticles);
    UseSparkParticles = ini.Get_Bool(ID, "UseSparkParticles", UseSparkParticles);
    OmniFire = ini.Get_Bool(ID, "OmniFire", OmniFire);
    IsRailgun = ini.Get_Bool(ID, "IsRailgun", IsRailgun);
    Lobber = ini.Get_Bool(ID, "Lobber", Lobber);
    Bright = ini.Get_Bool(ID, "Bright", Bright);
    IsElectricBolt = ini.Get_Bool(ID, "IsElectricBolt", IsElectricBolt);
    IsRadBeam = ini.Get_Bool(ID, "IsRadBeam", IsRadBeam);
    if (ini.Get_String(ID, "AttachedParticleSystem", "", buffer, sizeof(buffer)) != 0)
        AttachedParticleSystem = ParticleSystemTypeClass::Find_Or_Make(buffer);
    if (ini.Get_String(ID, "Warhead", "", buffer, sizeof(buffer)) != 0)
        Warhead = WarheadTypeClass::Find_Or_Make(buffer);
    if (ini.Get_String(ID, "Projectile", "", buffer, sizeof(buffer)) != 0)
        Projectile = BulletTypeClass::Find_Or_Make(buffer);
    return true;
}
