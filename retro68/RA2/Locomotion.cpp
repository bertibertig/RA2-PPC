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

// ---------------------------------------------------------------------
// Phase 7 (m7.2): save games. The locomotors are COM objects saved by
// their foot through OleSaveToStream (FootClass::Save 0x004C9FE0): the
// CLSID, then CLSIDs::Save (0x0053D360: u32 address + Size_Of bytes,
// vtable +0x24 of the persist interface), then for the IPiggyback ones
// (Drive 0x0049F900, Ship 0x006758C0, Walk 0x0071F9C0, DropPod
// 0x004A6240, Teleport 0x006E1810) a byte flag and the carried
// locomotor the same way. Load: CLSIDs::Load 0x0053D3C0 (announces the
// address, keeps the reference count +0x14, fix-ups for +0x08/+0x0C)
// and the classes' Load (Drive 0x0049F880, ...).

#include "Persist.h"

#include <stdlib.h>

// Persist.cpp's table lookup by RTTI class name (defined there with
// external linkage, not declared in Persist.h).

namespace {

// Per kind: the exe class (Persist.cpp's table), Size_Of and whether
// the class is IPiggyback.
struct LocoSaveInfo {
    char const *Name;
    int Size;
    bool Piggyback;
};

LocoSaveInfo const LocoSave[LOCO_KIND_COUNT] = {
    {0, 0, false},                              // LOCO_BASE (no class)
    {"DriveLocomotionClass", 0x70, true},       // 0x004A4CA0
    {"HoverLocomotionClass", 0x78, false},      // 0x004FEEC0
    {"TunnelLocomotionClass", 0x3C, false},     // 0x006F13A0
    {"WalkLocomotionClass", 0x3C, true},        // 0x0071FE30
    {"DropPodLocomotionClass", 0x30, true},     // 0x004A6660
    {"FlyLocomotionClass", 0x60, false},        // 0x004BFAF0
    {"TeleportLocomotionClass", 0x4C, true},    // 0x006E1BE0
    {"MechLocomotionClass", 0x34, false},       // 0x00593300
    {"ShipLocomotionClass", 0x70, true},        // 0x0067AB80
#if RA2_YURI
    {"JumpjetLocomotionClass", 0x98, false},    // gamemd.exe 0x0054DF90 (m9.4)
    {"RocketLocomotionClass", 0x60, false},     // gamemd.exe 0x006635B0
#else
    {"JumpjetLocomotionClass", 0x90, false},    // 0x00531320
    {"RocketLocomotionClass", 0x58, false},     // 0x0063ED30
#endif
};

LocomotorKind Loco_Kind_Of(PersistCLSID const &clsid)
{
    PersistClassEntry const *entry = Persist_Class_By_CLSID(clsid);
    if (entry == 0)
        return LOCO_NONE;
    for (int k = 1; k < LOCO_KIND_COUNT; k++)
        if (strcmp(LocoSave[k].Name, entry->Name) == 0)
            return (LocomotorKind)k;
    return LOCO_NONE;
}

} // namespace

// CLSIDs::Save/Load's part: +0x08 the owner (ILocomotion's LinkedTo
// +0x0C is the same object), +0x10 the power. +0x11 (dirty) and +0x14
// (the reference count) are COM state.
void LocomotionClass::Persist(PersistImage &image)
{
    image.Ptr(0x08, Owner);
    if (!image.Loading) {
        image.Put32(0x0C, Swizzle_Id(Owner));
        image.Put32(0x14, 1);
    }
    image.Bool(0x10, Powered);
}

bool Locomotor_Persist(PersistStream &stream, LocomotionClass *&loco)
{
    PersistCLSID clsid;
    memset(clsid.Bytes, 0, sizeof(clsid.Bytes));
    if (!stream.Loading) {
        if (loco == 0)
            return stream.CLSID(clsid);  // OleSaveToStream(NULL): CLSID_NULL
        LocomotorKind kind = loco->Kind();
        PersistClassEntry const *entry =
            kind > 0 && kind < LOCO_KIND_COUNT ? Persist_Class_By_Name(LocoSave[kind].Name) : 0;
        if (entry == 0) {
            Persist_Log("locomotor kind %d has no CLSID", (int)kind);
            stream.Failed = true;
            return false;
        }
        clsid = entry->CLSID;
        unsigned id = Swizzle_Id(loco);
        stream.CLSID(clsid);
        stream.U32(id);
        int size = LocoSave[kind].Size;
        unsigned char *data = (unsigned char *)calloc(1, (size_t)size);
        if (data == 0) {
            stream.Failed = true;
            return false;
        }
        PersistImage image(data, size, false);
        image.Class = LocoSave[kind].Name;
        image.Layout = Persist_Layout(LocoSave[kind].Name);
        loco->Persist(image);
        stream.Write(data, (unsigned)size);
        free(data);
        if (LocoSave[kind].Piggyback) {
            LocomotionClass **slot = loco->Piggyback_Slot();
            LocomotionClass *carried = slot != 0 ? *slot : 0;
            unsigned char flag = carried != 0 ? 1 : 0;
            stream.U8(flag);
            if (flag && !Locomotor_Persist(stream, carried))
                return false;
        }
        return !stream.Failed;
    }

    loco = 0;
    unsigned start = stream.Position;
    if (!stream.CLSID(clsid))
        return false;
    bool null = true;
    for (int i = 0; i < 16; i++)
        if (clsid.Bytes[i] != 0)
            null = false;
    if (null)
        return true;
    LocomotorKind kind = Loco_Kind_Of(clsid);
    if (kind == LOCO_NONE) {
        Persist_Log("unknown locomotor CLSID at %u", start);
        stream.Failed = true;
        return false;
    }
    unsigned id = 0;
    stream.U32(id);
    int size = LocoSave[kind].Size;
    unsigned char *data = (unsigned char *)malloc((size_t)size);
    if (data == 0 || !stream.Read(data, (unsigned)size)) {
        free(data);
        stream.Failed = true;
        return false;
    }
    loco = Create_Locomotor(kind);
    if (loco == 0) {
        free(data);
        stream.Failed = true;
        return false;
    }
    Swizzle_Here_I_Am(id, loco);
    PersistImage image(data, size, true);
    image.Class = LocoSave[kind].Name;
    image.Layout = Persist_Layout(LocoSave[kind].Name);
    loco->Persist(image);
    free(data);
    if (LocoSave[kind].Piggyback) {
        unsigned char flag = 0;
        if (!stream.U8(flag))
            return false;
        if (flag) {
            LocomotionClass *carried = 0;
            if (!Locomotor_Persist(stream, carried))
                return false;
            LocomotionClass **slot = loco->Piggyback_Slot();
            if (slot != 0) {
                delete *slot;
                *slot = carried;
            } else {
                Persist_Log("%s: carried locomotor dropped (not ported)", LocoSave[kind].Name);
                delete carried;
            }
        }
    }
    return !stream.Failed;
}
// ---- end Phase 7 ----
