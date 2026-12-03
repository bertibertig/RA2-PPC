// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// AnimClass of game.exe 1.006 (Anim.cpp; see Anim.h). m5.3.
//
// Not ported (named in docs/findings.md "Combat ... (m5.3)"): the
// Bouncer/IsMeteor physics (BounceClass 0x00436DC0: the debris anims
// Unlimbo plainly and play their frames), the flaming guys, veins and
// animated tiberium, the tiberium chain reaction of Start, the scorch and
// crater smudges of Middle, the looping sound's position, the tiled
// anims, the detail-level frame-rate test, the fog test. The
// translucency blends are Object_Blit's (m5.3 finishing).

#include "Anim.h"

#include <stdlib.h>
#include <string.h>

#include "Combat.h"
#include "Convert.h"
#include "Dsurface.h"
#include "Externs.h"
#include "Layer.h"
#include "Map.h"
#include "Mixfile.h"
#include "Mouse.h"
#include "Rules.h"
#include "Objdraw.h"
#include "Options.h"
#include "Persist.h"  // Phase 7
#include "Scenario.h"
#include "Shape.h"
#include "Tactical.h"
#include "Theater.h"
#include "Type.h"
#include "Vocclass.h"
#include "ra2_platform.h"

TypeList<AnimClass *> AnimClass::Array;

/*
 * The block pool.
 */

namespace {

struct FreeBlock {
    FreeBlock *Next;
};
FreeBlock *AnimFree = 0;

}  // namespace

// 0x008323C0 (AnimDrawer): ANIM.PAL over the theater palette, 53 shades
// (Init_Game 0x005116A0; the port makes it on first use, as Terrain.cpp's
// ore mine convert).
ConvertClass *Anim_Convert(void)
{
    static ConvertClass *convert = 0;
    if (convert == 0) {
        unsigned char palette[768];
        unsigned char const *data = (unsigned char const *)MixFileClass::Retrieve("ANIM.PAL");
        for (int i = 0; i < 768; i++)
            palette[i] = data != 0 ? (unsigned char)(data[i] << 2) : 0;
        convert = new ConvertClass(palette, TheaterPalette, PrimarySurface, 0x35, false);
    }
    return convert;
}

namespace {

// game.exe 0x005D9760 (OptionsClass::Normalize_Delay, inferred name):
// a Normalized= anim's rate for the game speed.
int Normalize_Rate(int rate)
{
    static unsigned char const table[4][8] = {
        {2, 2, 1, 1, 1, 1, 1, 1}, {3, 3, 3, 2, 2, 2, 1, 1},
        {5, 4, 4, 3, 3, 2, 2, 1}, {7, 6, 5, 4, 4, 4, 3, 2}};
    int speed = Options.GameSpeed;
    if (speed < 0)
        speed = 0;
    if (speed > 7)
        speed = 7;
    if (rate == 0)
        return 0;
    if (rate < 5 && rate > 0)
        return table[rate - 1][speed];
    return (rate * 8) / (speed + 1);
}

}  // namespace

void *AnimClass::operator new(size_t size)
{
    if (AnimFree != 0 && size <= sizeof(AnimClass)) {
        FreeBlock *block = AnimFree;
        AnimFree = block->Next;
        return block;
    }
    return ::operator new(sizeof(AnimClass) > size ? sizeof(AnimClass) : size);
}

void AnimClass::operator delete(void *pointer)
{
    if (pointer == 0)
        return;
    FreeBlock *block = (FreeBlock *)pointer;
    block->Next = AnimFree;
    AnimFree = block;
}

/*
 * The class.
 */

// The End/LoopEnd of an explicit -1 (the ctor's, the AI's and Next's
// block).
void AnimClass::Resolve_Ends(void)
{
    AnimTypeClass *t = Type;
    if (t == 0)
        return;
    if (t->End == -1) {
        SHPStruct const *shape = t->Get_Image();
        t->End = shape != 0 ? SHP_Get_Frame_Count(shape) : 0;
        if (t->Shadow)
            t->End /= 2;
    }
    if (t->LoopEnd == -1)
        t->LoopEnd = t->End;
}

// The type's rate: RandomRate (one Scen.Random_Ranged), Normalized.
int AnimClass::Type_Rate(void)
{
    AnimTypeClass *t = Type;
    int rate = t->Rate;
    if ((t->RandomRate[0] != 0 || t->RandomRate[1] != 0) && t->RandomRate[0] <= t->RandomRate[1])
        rate = Scen.Random.Random_Ranged(t->RandomRate[0], t->RandomRate[1]);
    if (t->Normalized)
        rate = Normalize_Rate(rate);
    return rate;
}

// game.exe 0x00420110
AnimClass::AnimClass(AnimTypeClass *type, CoordStruct const &coord, int delay, int loops,
                     unsigned flags, int zadjust) :
    StageValue(0),
    StageTimerStart(Combat_Frame()),
    StageTimerLeft(0),
    StageRate(0),
    StageStep(1),
    Type(type),
    OwnerObject(0),
    Brightness(1000),
    ZAdjust(0),
    YSortAdjust(0),
    LoopDelay(delay),
    Accum(1.0),
    AnimFlags(flags),
    RemainingIterations(1),
    IsInert(false),
    UnableToContinue(false),
    SkipProcessOnce(true),
    Invisible(false),
    TimeToDie(false)
{
    Array.Add(this);
    IsActive = true;
    if (Type == 0) {
        UnableToContinue = true;
        return;
    }
    YSortAdjust = Type->YSortAdjust;
    Resolve_Ends();
    ZAdjust = zadjust != 0 ? zadjust : Type->ZAdjust;
    int rate = Type_Rate();
    StageTimerStart = Combat_Frame();
    StageTimerLeft = rate;
    StageRate = rate;
    StageValue = 0;
    if (Type->Reverse) {
        StageValue = Type->LoopEnd;
        StageStep = -1;
    }
    // Bouncer/IsMeteor: BounceClass (not ported, see the file comment).
    Unlimbo(coord, 0);
    if (loops < 2)
        loops = 1;
    RemainingIterations = (unsigned char)((unsigned char)Type->LoopCount * (unsigned char)loops);
    if (RemainingIterations <= 1)
        RemainingIterations = 1;
    if (LoopDelay == 0)
        Start();
}

// game.exe 0x00420A90
AnimClass::~AnimClass(void)
{
    if (OwnerObject != 0) {
        OwnerObject->HasParachute = false;  // m5.7 (0x00420B0B)
        OwnerObject = 0;
    }
    Array.Remove(this);
    // m6.3 (0x00420BCC): looping sounds end; the others play on (the
    // controllers' destructors leave them alone).
    StartSoundController.End_Looping();
    StopSoundController.End_Looping();
}

// ---------------------------------------------------------------------
// Phase 7 (m7.2): save games. The load constructor (0x00422C30's
// NoInitClass part) adds nothing to the anim vector (Get_All lists the
// loaded anims) and starts no sound.
AnimClass::AnimClass(NoInitClass const &x) :
    ObjectClass(x),
    StageValue(0),
    StageTimerStart(-1),
    StageTimerLeft(0),
    StageRate(0),
    StageStep(1),
    Type(0),
    OwnerObject(0),
    Brightness(1000),
    ZAdjust(0),
    YSortAdjust(0),
    LoopDelay(0),
    Accum(1.0),
    AnimFlags(0x600),
    RemainingIterations(1),
    IsInert(false),
    UnableToContinue(false),
    SkipProcessOnce(false),
    Invisible(false),
    TimeToDie(false)
{
}

// The image (0x1A8 bytes): ObjectClass's part, StageClass +0x98 (the
// stage, the timer's start +0x9C and time left +0xA4, the rate +0xA8,
// the step +0xAC), the type +0xB0, the owner object +0xB4, the drawing
// values +0xE4..+0xEC, the flags and counters +0x159..+0x17D. Verified on
// the 35/44/48/71 anims of the four sample saves (types announced
// AnimTypes, brightness 1000 or a light value, step 1, accumulator 1.0,
// draw flags 0x600/0x1600, RemainingIterations 0xFF for the looping
// ones). Not kept: the palette +0xBC/+0xC0 (the port's anims draw
// through Anim_Convert), the bullet +0x15C (the port's bullets have no
// anim to wait for), the two sound controllers +0x180/+0x194 (the exe's
// load constructor resets them: a looping sound does not resume).
void AnimClass::Persist(PersistImage &image)
{
    ObjectClass::Persist(image);
    image.I32(0x98, StageValue);
    image.I32(0x9C, StageTimerStart);
    image.I32(0xA4, StageTimerLeft);
    image.I32(0xA8, StageRate);
    image.I32(0xAC, StageStep);
    image.Ptr(0xB0, Type);
    image.Ptr(0xB4, OwnerObject);
    if (!image.Loading)
        image.Put32(0xC0, 0xFFFFFFFFu);  // 0x00422D50: no palette index
    image.I32(0xE4, Brightness);
    image.I32(0xE8, ZAdjust);
    image.I32(0xEC, YSortAdjust);
    image.Bool(0x159, TimeToDie);
    image.I32(0x164, LoopDelay);
    image.Double(0x168, Accum);
    image.U32(0x170, AnimFlags);
    image.U8(0x175, RemainingIterations);
    image.Bool(0x178, IsInert);
    image.Bool(0x17B, UnableToContinue);
    image.Bool(0x17C, SkipProcessOnce);
    image.Bool(0x17D, Invisible);
}

PERSIST_FACTORY(AnimClass, RTTI_ANIM);

ObjectTypeClass const *AnimClass::Class_Of(void) const
{
    return Type;
}

CoordStruct AnimClass::Center_Coord(void) const
{
    if (OwnerObject == 0)
        return Coord;
    CoordStruct c = OwnerObject->Center_Coord();
    return Make_Coord(Coord.X + c.X, Coord.Y + c.Y, Coord.Z + c.Z);
}

int AnimClass::Sort_Y(void) const
{
    return ObjectClass::Sort_Y() + YSortAdjust;
}

LayerType AnimClass::In_Which_Layer(void) const
{
    if (OwnerObject != 0)
        return LAYER_GROUND;
    if (Type == 0)
        return LAYER_AIR;
    return (LayerType)Type->Layer;
}

bool AnimClass::Mark(MarkType mark)
{
    if (mark == MARK_DOWN) {
        if (IsDown)
            return false;
        IsDown = true;
        return true;
    }
    if (mark == MARK_UP) {
        if (!IsDown)
            return false;
        IsDown = false;
        return true;
    }
    return IsDown;
}

void AnimClass::Detach(AbstractClass *target, bool all)
{
    ObjectClass::Detach(target, all);  // m5.1: the object part (vtable +0x28 chain)
    if (target == OwnerObject && target != 0) {
        Remove_From_Layer(this);
        OwnerObject = 0;
        UnableToContinue = true;
    }
}

// game.exe 0x004226D0
void AnimClass::Start(void)
{
    if (Type == 0)
        return;
    // m6.3: the start sound at the anim with its controller, else the
    // controller's sound stops (0x00405D50).
    if (!IsInert && Type->StartSound != -1)
        VocClass::Play_At(Type->StartSound, Center_Coord(), &StartSoundController);
    else
        StartSoundController.Stop();
    if (Type->Biggest == 0)
        Middle();
}

// game.exe 0x004228F0: only below 30 leptons: Scorch= (with Crater= one
// Scen.Random_Ranged(0, 0x7FFFFFFE) picks one of the two) or Crater=.
void AnimClass::Middle(void)
{
    if (Type == 0 || Height() >= 30)
        return;
    if (Type->Scorch && Type->Crater)
        (void)Scen.Random.Random_Ranged(0, 0x7FFFFFFE);
    // The smudges (0x00688460 Scorch, 0x00688750 Crater) are not ported.
}

// game.exe 0x00423070
void AnimClass::UnInit(void)
{
    Set_Owner_Object(0);
    // m6.3: a looping start sound ends (0x00406070), the stop sound plays
    // at the anim.
    StartSoundController.End_Looping();
    if (!IsInert && Type != 0 && Type->StopSound != -1)
        VocClass::Play_At(Type->StopSound, Center_Coord(), &StopSoundController);
    Combat_Remove(this);
}

// game.exe 0x00422540
void AnimClass::Set_Owner_Object(ObjectClass *object)
{
    if (OwnerObject != 0) {
        OwnerObject->HasParachute = false;  // m5.7 (0x004225A6)
        CoordStruct c = Center_Coord();
        bool down = InLayer != LAYER_NONE;
        if (down)
            Remove_From_Layer(this);
        OwnerObject = 0;
        Coord = c;
        if (down)
            Submit_To_Layer(this);
    }
    if (object != 0) {
        CoordStruct c = Center_Coord();
        Remove_From_Layer(this);
        OwnerObject = object;
        object->HasParachute = true;  // m5.7 (owner +0x78)
        CoordStruct o = object->Center_Coord();
        Coord = Make_Coord(c.X - o.X, c.Y - o.Y, c.Z - o.Z);
        if (IsActive && !IsInLimbo)
            Submit_To_Layer(this);
    }
}

// game.exe 0x00421710
void AnimClass::AI(void)
{
    AnimTypeClass *t = Type;
    if (t == 0) {
        UnInit();
        return;
    }
    // m6.3 (0x00421722): the start sound follows the anim.
    if (!IsInert && t->StartSound != -1)
        VocClass::Update_At(Center_Coord(), &StartSoundController);
    // TrailerAnim=
    if (IsActive && !UnableToContinue && t->TrailerAnim != 0 &&
        (t->TrailerSeperation == 1 ||
         (t->TrailerSeperation > 0 && Combat_Frame() % t->TrailerSeperation == 0)))
        new AnimClass(t->TrailerAnim, Center_Coord(), 1, 1, 0x600, 0);
    if (UnableToContinue) {
        UnInit();
        return;
    }
    if (SkipProcessOnce) {
        SkipProcessOnce = false;
        return;
    }
    if (LoopDelay != 0) {
        if (--LoopDelay == 0)
            Start();
        return;
    }
    if (!IsActive)
        return;

    // The frame step (StageClass with its CDTimer).
    Resolve_Ends();
    int left = StageTimerLeft;
    if (StageTimerStart != -1) {
        int e = Combat_Frame() - StageTimerStart;
        left = e >= left ? 0 : left - e;
    }
    if (left != 0)
        return;
    if (StageRate == 0)
        return;
    StageValue += StageStep;
    StageTimerStart = Combat_Frame();
    StageTimerLeft = StageRate;
    int v = StageValue;

    // The damage of the type (FlameDamage2, or C4Warhead for INVISO).
    if (t->Damage > 0.0) {
        Accum += (OwnerObject != 0 && OwnerObject->What_Am_I() == RTTI_TERRAIN) ? t->Damage * 5.0
                                                                                 : t->Damage;
        if (Accum >= 1.0 && !IsInert) {
            int d = Ftol_Int(Accum);
            Accum -= (double)d;
            WarheadTypeClass *wh = strcmp(t->ID, "INVISO") == 0 ? Rule.C4Warhead : Rule.FlameDamage2;
            Explosion_Damage(Center_Coord(), d, 0, wh, true);
            if (!IsActive)
                return;
        }
    }
    if (t->Biggest != 0 && t->Start + v == t->Biggest)
        Middle();

    unsigned r = RemainingIterations;
    if (t->PingPong) {
        if (r <= 1) {
            if (v >= t->End || v == 0) {
                StageStep = -StageStep;
                return;
            }
        } else if (v >= t->LoopEnd - t->Start || v == t->Start) {
            StageStep = -StageStep;
            return;
        }
    }
    bool end = r <= 1 ? v >= t->End : v >= t->LoopEnd - t->Start;
    if (!end && t->Shadow && v >= t->LoopEnd - t->Start)
        end = true;
    if (!end && t->Reverse && v <= t->Start)
        end = true;
    if (!end)
        return;
    if (r != 0 && r != 0xFF)
        RemainingIterations--;
    if (RemainingIterations != 0) {
        StageValue = t->Reverse ? t->LoopEnd : t->LoopStart - t->Start;
        if (t->RandomLoopDelay[0] != 0 || t->RandomLoopDelay[1] != 0)
            LoopDelay = Scen.Random.Random_Ranged(t->RandomLoopDelay[0], t->RandomLoopDelay[1]);
        return;
    }
    if (t->Next != 0) {
        Type = t = t->Next;
        Resolve_Ends();
        UnableToContinue = false;
        Accum = 0.0;
        RemainingIterations = (unsigned char)t->LoopCount;
        int rate = t->Rate;
        if (t->RandomRate[0] != 0 || t->RandomRate[1] != 0)
            rate = Scen.Random.Random_Ranged(t->RandomRate[0], t->RandomRate[1]);
        if (t->Normalized)
            rate = Normalize_Rate(rate);
        StageTimerStart = Combat_Frame();
        StageTimerLeft = rate;
        StageRate = rate;
        StageValue = t->Start;
        Start();
        return;
    }
    TimeToDie = true;
    UnInit();
}

// game.exe 0x00420E50
void AnimClass::Draw_It(Point2D const &point, Rect const &clip)
{
    if (Type == 0 || Invisible || LoopDelay != 0)
        return;
    AnimTypeClass *t = Type;
    if (t->DetailLevel > Options.DetailLevel)
        return;
    SHPStruct const *shape = t->Get_Image();
    if (shape == 0 || TempSurface == 0)
        return;
    int frame = t->Start + StageValue;
    unsigned flags = AnimFlags;
    if (t->TranslucencyDetailLevel <= Options.DetailLevel) {
        if (t->Translucent) {
            double e = (double)t->End;
            if (StageValue > e * 0.6)
                flags |= 6;
            else if (StageValue > e * 0.4)
                flags |= 4;
            else if (StageValue > e * 0.2)
                flags |= 2;
        } else if (t->Translucency > 0) {
            flags |= t->Translucency >= 75 ? 6 : t->Translucency >= 50 ? 4 : 2;
        }
    }
    if ((flags & 1) == 0)
        flags |= SHAPE_ALPHA;
    // Convert and brightness: the default is the anim drawer (ANIM.PAL;
    // AltPalette: ColorScheme 0's convert, not ported) and the cell's
    // IntensityNormal unless UseNormalLight.
    ConvertClass *convert = Anim_Convert();
    int bright = 1000;
    CellClass *cell = Map[Coord_Cell(Render_Coord())];
    if (t->ShouldUseCellDrawer && false) {
        // UseCellLightConvert (+0x176) is set by the callers that ask for
        // it (none in ground combat).
    }
    if (!t->UseNormalLight && cell != 0)
        bright = cell->IntensityNormal;
    int z = Center_Coord().Z;
    Point2D pt = {point.X, point.Y + t->YDrawOffset};
    // The translucency bits (2/4/6): Object_Blit's blends (m5.3
    // finishing).
    unsigned draw = flags | 0x2000;
    if (t->Flat) {
        Object_Draw_Shape(*TempSurface, convert, shape, frame, pt, clip, draw,
                          t->YDrawOffset + ZAdjust - TacticalClass::Adjust_For_Z(z) - 3, 0, bright);
        return;
    }
    Object_Draw_Shape(*TempSurface, convert, shape, frame, pt, clip, draw,
                      t->YDrawOffset + ZAdjust - TacticalClass::Adjust_For_Z(z) - 2, 2, bright);
    if (t->Shadow)
        Object_Draw_Shape(*TempSurface, convert, shape, frame + SHP_Get_Frame_Count(shape) / 2, point,
                          clip, (flags & ~6u) | 0x601, -2 - TacticalClass::Adjust_For_Z(z), 0, 1000);
}

// --- m5.4: Normalize_Rate (0x005D9760) for the buildings' anim controls
// (Production.h). ---
int Anim_Normalize_Rate(int rate)
{
    return Normalize_Rate(rate);
}
// --- end m5.4 ---
