// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// LocomotionClass of game.exe 1.006 (Locomotion.cpp; see Locomotion.h)
// and the locomotor factory.

#include "Locomotion.h"

#include <string.h>
#include <strings.h>

#include "DriveLocomotion.h"
#include "Foot.h"
#include "ShipLocomotion.h"   // m5.7-ship
#include "JumpjetLocomotion.h"  // m5.7-jumpjet
#include "FlyLocomotion.h"      // m5.7
#include "RocketLocomotion.h"  // m5.7-rocket
#include "HoverLocomotion.h"     // m5.7-hover
#include "TeleportLocomotion.h"  // m5.7-teleport
#include "Tactical.h"
#include "WalkLocomotion.h"
#include "ra2_platform.h"

// Frame (0x00A40D2C) is defined in Conquer.cpp (Ftimer.h).

namespace {

// The CLSID texts of 0x007A1F60.. in LocomotorKind order.
char const *const LocomotorCLSIDs[LOCO_KIND_COUNT] = {
    "{4A582740-9839-11D1-B709-00A024DDAFD1}",
    "{4A582741-9839-11D1-B709-00A024DDAFD1}",
    "{4A582742-9839-11D1-B709-00A024DDAFD1}",
    "{4A582743-9839-11D1-B709-00A024DDAFD1}",
    "{4A582744-9839-11D1-B709-00A024DDAFD1}",
    "{4A582745-9839-11D1-B709-00A024DDAFD1}",
    "{4A582746-9839-11D1-B709-00A024DDAFD1}",
    "{4A582747-9839-11D1-B709-00A024DDAFD1}",
    "{55D141B8-DB94-11D1-AC98-006008055BB5}",
    "{2BEA74E1-7CCA-11D3-BE14-00104B62A16C}",
    "{92612C46-F71F-11D1-AC9F-006008055BB5}",
    "{B7B49766-E576-11D3-9BD9-00104B972FE8}",
};

char const *const LocomotorNames[LOCO_KIND_COUNT] = {"Base", "Drive", "Hover", "Tunnel", "Walk",
                                                     "DropPod", "Fly", "Teleport", "Mech", "Ship",
                                                     "Jumpjet", "Rocket"};

bool StubLogged[LOCO_KIND_COUNT];

} // namespace

LocomotorKind Locomotor_Kind(char const *clsid)
{
    if (clsid == 0 || clsid[0] == '\0')
        return LOCO_NONE;
    for (int i = 0; i < LOCO_KIND_COUNT; i++) {
        if (strcasecmp(clsid, LocomotorCLSIDs[i]) == 0)
            return (LocomotorKind)i;
    }
    return LOCO_NONE;
}

// game.exe 0x0053CFC0
LocomotionClass::LocomotionClass(void) :
    Owner(0),
    Powered(true)
{
}

// game.exe 0x0053CFF0
LocomotionClass::~LocomotionClass(void)
{
    Owner = 0;
}

// game.exe 0x0053D010
void LocomotionClass::Link_To_Object(FootClass *object)
{
    Owner = object;
}

CoordStruct LocomotionClass::Destination(void)
{
    return Make_Coord(0, 0, 0);
}

CoordStruct LocomotionClass::Head_To_Coord(void)
{
    return Owner != 0 ? Owner->Center_Coord() : Make_Coord(0, 0, 0);
}

// game.exe 0x0053D030
Matrix3D LocomotionClass::Draw_Matrix(int *key)
{
    int f32 = 0;
    if (Owner != 0)
        f32 = (((unsigned short)Owner->PrimaryFacing.Current() >> 10) + 1) >> 1 & 0x1F;
    Matrix3D m;
    m.Make_Identity();
    // [0x0079D090] -pi/16 (float) times (f32 - 8), as a float.
    m.Rotate_Z((float)(f32 - 8) * -0.19634954f);
    if (key != 0 && *key != -1)
        *key = *key << 5 | f32;
    return m;
}

// game.exe 0x0053D0D0 (the ramp matrix of the cell is applied by the
// voxel drawer, Objdraw.cpp, which owns the slope matrices).
Matrix3D LocomotionClass::Shadow_Matrix(int *key)
{
    return Draw_Matrix(key);
}

// game.exe 0x0053D4D0
Point2D LocomotionClass::Draw_Point(void)
{
    Point2D p = {0, 0};
    return p;
}

// game.exe 0x0053D1C0
Point2D LocomotionClass::Shadow_Point(void)
{
    Point2D p = {0, 0};
    if (Owner != 0)
        p.Y = TacticalClass::Adjust_For_Z(Owner->Height());
    return p;
}

// game.exe 0x0053D1F0
bool LocomotionClass::Power_On(void)
{
    Powered = true;
    return true;
}

// game.exe 0x0053D210
bool LocomotionClass::Power_Off(void)
{
    Powered = false;
    return true;
}

// game.exe 0x0053D610
int LocomotionClass::Apparent_Speed(void)
{
    return Owner != 0 ? Owner->Current_Speed() : 0;
}

// game.exe 0x0041B650
LocomotionClass *Create_Locomotor(LocomotorKind kind)
{
    switch (kind) {
    case LOCO_DRIVE:
        return new DriveLocomotionClass;
    case LOCO_WALK:
        return new WalkLocomotionClass;
    case LOCO_SHIP:     // m5.7-ship
        return new ShipLocomotionClass;
    case LOCO_JUMPJET:  // m5.7-jumpjet
        return new JumpjetLocomotionClass;
    case LOCO_FLY:      // m5.7
        return new FlyLocomotionClass;
    case LOCO_ROCKET:  // m5.7-rocket
        return new RocketLocomotionClass;
    // ---- m5.7-hover/teleport ----
    case LOCO_HOVER:
        return new HoverLocomotionClass;
    case LOCO_TELEPORT:
        return new TeleportLocomotionClass;
    // ---- end ----
    default:
        break;
    }
    if (kind < 0 || kind >= LOCO_KIND_COUNT)
        return 0;
    if (!StubLogged[kind]) {
        StubLogged[kind] = true;
        RA2Log("unported: %sLocomotionClass (m5.2: a stub that does not move)", LocomotorNames[kind]);
    }
    return new StubLocomotionClass(kind);
}

// ---- m5.7 ----
bool Loco_Trace(void)
{
    static int trace = -1;
    if (trace == -1) {
        char const *v = RA2GetEnv("RA2_LOCO_TRACE");
        trace = v != 0 && v[0] != 0 && v[0] != '0' ? 1 : 0;
    }
    return trace != 0;
}

bool Loco_Trace_Once(bool &once)
{
    if (Loco_Trace())
        return true;
    if (once)
        return false;
    once = true;
    return true;
}
// ---- end m5.7 ----
