// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// Phase 5 m5.9: the lightning storm of game.exe 1.006 (Ion.cpp, assert
// path D:\Ra2\Ion.cpp; 0x0051F930..0x00520BF0): the Weather Controller's
// superweapon and the ion storm trigger actions. A storm waits its
// deferment, then for its duration puts a cloud over the target every
// LightningHitDelay frames and a cloud at a random cell near it every
// LightningScatterDelay frames; a cloud strikes when its anim is past
// half its frames. The Scen.Random draws are the exe's, in its order.
//
// Not ported: the scenario lighting's change (0x00520B00, Scen +0x22B0..
// +0x22D4, the lighting phases 0x00A5193C), the messages and the sounds
// (their Random() draw is taken), the lighting flash 0x0047F600.

#include "Super.h"

#include "Anim.h"
#include "Cell.h"
#include "Combat.h"
#include "Externs.h"
#include "House.h"
#include "Logic.h"
#include "Map.h"
#include "Mouse.h"
#include "Persist.h"
#include "Rules.h"
#include "Scenario.h"
#include "Shape.h"
#include "Techno.h"
#include "Type.h"
#include "ra2_platform.h"

namespace {

// 0x00A51930: the height of a cell level in leptons.
int const LEVEL_HEIGHT = 104;

// The storm's state (0x00A51878 cell, 0x00A51940 house, 0x00A51934
// active, 0x00A51938 deferment, 0x007DDB10/0x007DDB14 the duration
// timer, 0x00A51944 the end flag).
CellStruct StormCell = {0, 0};
HouseClass *StormHouse = 0;
bool StormActive = false;
int StormDeferment = 0;
int StormStart = 0;
int StormDuration = -1;
bool StormEnding = false;
int StormStrikes = 0;  // port: the strikes of the storm (the log)

// The anim lists (fixed size, no per-frame allocation): 0x00A518CC the
// bolts, 0x00A5190C the clouds still to strike, 0x00A51884 every cloud
// (the separation test). The exe's vectors grow; 64 never fill in a
// storm (a cloud lives about 30 frames, one comes every 5).
enum { LIST_MAX = 64 };
struct AnimList {
    AnimClass *Item[LIST_MAX];
    int Count;
    void Add(AnimClass *a)
    {
        if (Count < LIST_MAX)
            Item[Count++] = a;
    }
    void Delete(int i)
    {
        for (int j = i; j < Count - 1; j++)
            Item[j] = Item[j + 1];
        Count--;
    }
    void Detach(AbstractClass *target)
    {
        for (int i = Count - 1; i >= 0; i--)
            if ((AbstractClass *)Item[i] == target)
                Delete(i);
    }
};
AnimList Bolts = {{0}, 0};
AnimList Strikes = {{0}, 0};
AnimList Clouds = {{0}, 0};
CoordStruct LastCloud = {-1, -1, -1};  // 0x00A518E0: not two clouds at one point

bool HookRegistered = false;

void Storm_Detach(AbstractClass *target, bool all)
{
    // Pointers only: Detach_All runs from destructors (no virtual calls).
    if (target == 0)
        return;
    Bolts.Detach(target);
    Strikes.Detach(target);
    Clouds.Detach(target);
}

void Register(void)
{
    if (!HookRegistered) {
        Register_Detach_Hook(Storm_Detach);
        HookRegistered = true;
    }
}

int Frames_Of(AnimClass const *anim)
{
    SHPStruct const *shape = anim->Type != 0 ? anim->Type->Get_Image() : 0;
    return shape != 0 ? SHP_Get_Frame_Count(shape) : 0;
}

// 0x006A29B0: screen pixels as leptons of height (ftol((p - 0.5) * K),
// K = 0x00ABE520, the inverse of the projection's ZScale).
int Pixels_To_Height(int pixels)
{
    return Ftol_Int(((double)pixels - 0.5) * (1.0 / 0.14350360082660085));
}

// game.exe 0x0051FC90: a cloud over `cell`.
void Make_Cloud(CellStruct const &cell)
{
    TypeList<AnimTypeClass *> &clouds = Rule.AnimLists[RulesClass::AV_WEATHER_CON_CLOUDS];
    TypeList<AnimTypeClass *> &bolts = Rule.AnimLists[RulesClass::AV_WEATHER_CON_BOLTS];
    if (clouds.Count() == 0 || bolts.Count() == 0)
        return;
    CellClass *c = Map[cell];
    SHPStruct const *bolt = bolts[0]->Get_Image();
    int half = bolt != 0 ? SHP_Get_Height(bolt) / 2 : 0;
    CoordStruct at = Cell_Coord(cell, c->Level * LEVEL_HEIGHT + Pixels_To_Height(half));
    if (at.X == LastCloud.X && at.Y == LastCloud.Y && at.Z == LastCloud.Z)
        return;
    AnimTypeClass *type = clouds[(unsigned)Scen.Random.Random() % (unsigned)clouds.Count()];
    AnimClass *anim = new AnimClass(type, at, 0, 1, 0x600, 0);
    Strikes.Add(anim);
    Clouds.Add(anim);
}

}  // namespace

// game.exe 0x0051FE50
void Ion_Strike(CoordStruct const &coord)
{
    Read_Super_Rules();
    Register();
    CellStruct cell = Coord_Cell(coord);
    CellClass *c = Map[cell];
    CoordStruct center = Cell_Coord(cell, c->Level * LEVEL_HEIGHT);
    TypeList<AnimTypeClass *> &bolts = Rule.AnimLists[RulesClass::AV_WEATHER_CON_BOLTS];
    if (bolts.Count() > 0) {
        AnimTypeClass *type = bolts[(unsigned)Scen.Random.Random() % (unsigned)bolts.Count()];
        Bolts.Add(new AnimClass(type, center, 0, 1, 0x600, 0));
    }
    if (center.X == LastCloud.X && center.Y == LastCloud.Y && center.Z == LastCloud.Z)
        return;
    // The strike's sound (0x00713E60): one Random() for its choice.
    if (SuperRules.LightningSounds > 0)
        (void)Scen.Random.Random();
    WarheadTypeClass *warhead = Rule.LightningWarhead;
    AnimTypeClass *anim = Combat_Anim(SuperRules.LightningDamage, warhead, c->LandType, center);
    if (anim != 0)
        new AnimClass(anim, center, 0, 1, 0x2600, -15);
    // Who stood there before the damage.
    ObjectClass *before = c->OccupierPtr;
    bool infantry = before != 0 && before->What_Am_I() == RTTI_INFANTRY;
    int level = c->Level;
    bool debris = false;
    if (before == 0) {
        switch (c->LandType) {
        case 1:
        case 3:
        case 4:
        case 0xB:
            debris = true;
            break;
        default:
            break;
        }
    }
    Explosion_Damage(center, SuperRules.LightningDamage, 0, warhead, true);
    StormStrikes++;
    if (c->OccupierPtr != before || c->Level != level)
        debris = true;
    if (!infantry && debris) {
        TypeList<AnimTypeClass *> &list = Rule.AnimLists[RulesClass::AV_METALLIC_DEBRIS];
        int n = Scen.Random.Random_Ranged(2, 4);
        for (int i = 0; i < n; i++) {
            int k = Scen.Random.Random_Ranged(0, list.Count() - 1);
            if (k >= 0 && k < list.Count())
                new AnimClass(list[k], center, 0, 1, 0x600, 0);
        }
    }
}

// game.exe 0x0051F930
void Ion_Storm_Start(int duration, int deferment, CellStruct cell, HouseClass *house)
{
    Read_Super_Rules();
    Register();
    if (cell.X == 0 && cell.Y == 0) {
        // 0x00A518A8 (the invalid cell): a random legal one, Y drawn first.
        while (!Map.Coordinates_Legal(cell)) {
            int y = Scen.Random.Random_Ranged(0, Map.ArrayHeight);
            int x = Scen.Random.Random_Ranged(0, Map.ArrayWidth);
            cell = Make_Cell(x, y);
        }
    }
    StormCell = cell;
    StormHouse = house;
    if (StormActive)
        return;
    if (deferment != 0) {
        if (StormDeferment == 0 || deferment <= StormDeferment)
            StormDeferment = deferment;
        StormDuration = duration;
        return;
    }
    StormStart = Frame;
    StormActive = true;
    StormDuration = duration;
    StormStrikes = 0;
    // The reveal (0x0063B5B0), the houses' alerts (0x004F5840) and the
    // player's power recheck (+0x5669) are not ported.
    RA2LogAlways("m5.9: lightning storm starts at %d,%d frame %d for %d frames", cell.X, cell.Y, Frame,
                 duration);
}

// game.exe 0x0051FBB0
void Ion_Storm_Stop(void)
{
    if (StormActive)
        StormEnding = true;
    StormDeferment = 0;
}

bool Ion_Storm_Active(void)
{
    return StormActive;
}

bool Ion_Storm_Pending(void)
{
    return StormActive || StormDeferment > 0;
}

void Ion_Storm_Clear(void)
{
    StormActive = false;
    StormEnding = false;
    StormDeferment = 0;
    StormDuration = -1;
    StormHouse = 0;
    Bolts.Count = 0;
    Strikes.Count = 0;
    Clouds.Count = 0;
    LastCloud = Make_Coord(-1, -1, -1);
}

// game.exe 0x00520200
void Ion_Storm_AI(void)
{
    if (!StormActive && StormDeferment == 0 && Bolts.Count == 0 && Strikes.Count == 0 &&
        Clouds.Count == 0 && !StormEnding)
        return;
    Read_Super_Rules();
    for (int i = Bolts.Count - 1; i >= 0; i--)
        if (Frames_Of(Bolts.Item[i]) / 2 <= Bolts.Item[i]->StageValue)
            Bolts.Delete(i);
    for (int i = Strikes.Count - 1; i >= 0; i--) {
        AnimClass *cloud = Strikes.Item[i];
        if (Frames_Of(cloud) / 2 < cloud->StageValue) {
            Ion_Strike(cloud->Center_Coord());
            Strikes.Delete(i);
        }
    }
    if (Clouds.Count < 1) {
        if (StormEnding) {
            if (StormActive) {
                StormActive = false;
                StormHouse = 0;
                StormCell = Make_Cell(0, 0);
                RA2LogAlways("m5.9: lightning storm over at frame %d (%d strikes)", Frame, StormStrikes);
            }
            StormEnding = false;
        }
    } else {
        for (int i = Clouds.Count - 1; i >= 0; i--)
            if (Frames_Of(Clouds.Item[i]) - 1 <= Clouds.Item[i]->StageValue)
                Clouds.Delete(i);
    }
    if (!StormActive || StormEnding) {
        if (StormDeferment > 0) {
            StormDeferment--;
            if (StormDeferment == 0)
                Ion_Storm_Start(StormDuration, 0, StormCell, StormHouse);
        }
        return;
    }
    if (StormDuration != -1 && StormStart + StormDuration < Frame) {
        StormEnding = true;
        return;
    }
    if (Frame % SuperRules.LightningHitDelay == 0)
        Make_Cloud(StormCell);
    if (Frame % SuperRules.LightningScatterDelay == 0) {
        int spread = SuperRules.LightningCellSpread >> 1;
        for (int tries = 3; tries > 0; tries--) {
            CellStruct c = StormCell;
            c.X = (short)(c.X + Scen.Random.Random_Ranged(-spread, spread));
            c.Y = (short)(c.Y + Scen.Random.Random_Ranged(-spread, spread));
            bool near = false;
            for (int i = 0; i < Clouds.Count; i++) {
                CellStruct at = Coord_Cell(Clouds.Item[i]->Center_Coord());
                int dx = c.X - at.X;
                int dy = c.Y - at.Y;
                if ((dx < 0 ? -dx : dx) + (dy < 0 ? -dy : dy) < SuperRules.LightningSeparation) {
                    near = true;
                    break;
                }
            }
            if (Map.Coordinates_Legal(c) && !near) {
                Make_Cloud(c);
                break;
            }
        }
    }
}

// ---------------------------------------------------------------------------
// Phase 7 (save games, called by Saveload.cpp's globals block): the storm's
// part of Put_All, game.exe 0x0051F3F0, and its load mirror, in the exe's
// order: 0x00A51934 active (1 byte), the duration timer 0x007DDB10 /
// 0x007DDB14, 0x00A51938 deferment, 0x00A51944 the end flag (1 byte), a
// second timer 0x007DDB18/0x007DDB1C and 0x00A5193C (not kept by the port:
// written as zero), 0x00A51878 the cell, 0x00A51940 the house, then the
// anim lists 0x00A5190C (strikes), 0x00A51884 (clouds), 0x00A518CC
// (bolts) as u32 count + pointers. The port's lists hold LIST_MAX anims;
// more in a save are dropped (logged).
static bool Persist_Storm_List(PersistStream &stream, AnimList &list)
{
    int count = list.Count;
    if (!stream.I32(count) || count < 0)
        return false;
    if (stream.Loading)
        list.Count = 0;
    for (int i = 0; i < count; i++) {
        unsigned id = stream.Loading ? 0 : Swizzle_Id(list.Item[i]);
        if (!stream.U32(id))
            return false;
        if (!stream.Loading)
            continue;
        if (list.Count < LIST_MAX) {
            list.Item[list.Count] = (AnimClass *)(size_t)id;
            Swizzle_Request((void **)&list.Item[list.Count]);
            list.Count++;
        } else {
            Persist_Log("storm: anim list over %d entries, the rest dropped", (int)LIST_MAX);
        }
    }
    return true;
}

bool Ion_Storm_Persist(PersistStream &stream)
{
    Register();
    int zero = 0;
    stream.Bool(StormActive);
    stream.I32(StormStart);
    stream.I32(StormDuration);
    stream.I32(StormDeferment);
    stream.Bool(StormEnding);
    stream.I32(zero);
    zero = 0;
    stream.I32(zero);
    zero = 0;
    stream.I32(zero);
    stream.I16(StormCell.X);
    stream.I16(StormCell.Y);
    stream.Ptr(StormHouse);
#if RA2_YURI
    // gamemd.exe 0x00539890 writes four more ints here (0x00A9F9CC,
    // 0x00A9FA48, 0x00A9FACC, 0x00A9FAC8; not kept by the port).
    for (int i = 0; i < 4; i++) {
        zero = 0;
        stream.I32(zero);
    }
#endif
    if (!Persist_Storm_List(stream, Strikes) || !Persist_Storm_List(stream, Clouds) ||
        !Persist_Storm_List(stream, Bolts))
        return false;
    return !stream.Failed;
}
