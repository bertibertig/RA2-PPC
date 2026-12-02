// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// AnimTypeClass of game.exe 1.006 (Adata.cpp; see Type.h). RulesClass
// hands the anims ART.INI: their sections are there.

#include "Type.h"

#include <stdio.h>
#include <string.h>

#include <windows.h>

#include "Ccini.h"
#include "Externs.h"
#include "Mixfile.h"
#include "Shape.h"
#include "Persist.h"  // Phase 7

TypeList<AnimTypeClass *> AnimTypeClass::Array;  // 0x008661E4

namespace {

AnimTypeClass *Read_Anim(CCINIClass &ini, char const *section, char const *entry, AnimTypeClass *defvalue)
{
    char buffer[0x80];
    if (ini.Get_String(section, entry, "", buffer, sizeof(buffer)) == 0)
        return defvalue;
    return AnimTypeClass::Find_Or_Make(buffer);
}

// 900 / rate, 0 below 1 (the anims' Rate= and RandomRate=).
int Frame_Rate(int rate)
{
    return rate < 1 ? 0 : 900 / rate;
}

} // namespace

// game.exe 0x00424E30
AnimTypeClass::AnimTypeClass(char const *name) :
    ObjectTypeClass(name),
    Biggest(0),
    Damage(0.0),
    Rate(1),
    Start(0),
    LoopStart(0),
    LoopEnd(0),
    End(0),
    LoopCount(0),
    Next(0),
    DetailLevel(0),
    TranslucencyDetailLevel(0),
    Translucency(0),
    Spawns(0),
    SpawnCount(0),
    StartSound(-1),
    StopSound(-1),
    BounceAnim(0),
    ExpireAnim(0),
    TrailerAnim(0),
    TrailerSeperation(0),
    Elasticity(0.8),
    MinZVel(3.5),
    MaxXYVel(15.0),
    Warhead(0),
    DamageRadius(0),
    TiberiumSpawnType(0),
    TiberiumSpreadRadius(0),
    YSortAdjust(0),
    YDrawOffset(0),
    ZAdjust(0),
    RunningFrames(0),
    Layer(3),
    IsFlamingGuy(false),
    IsVeins(false),
    IsMeteor(false),
    TiberiumChainReaction(false),
    IsTiberium(false),
    HideIfNoOre(false),
    Bouncer(false),
    Tiled(false),
    ShouldUseCellDrawer(true),
    UseNormalLight(false),
    DemandLoad(false),
    FreeAfterPlaying(false),
    IsAnimatedTiberium(false),
    AltPalette(false),
    Normalized(false),
    Flat(false),
    Translucent(false),
    Scorch(false),
    Flamer(false),
    Crater(false),
    ForceBigCraters(false),
    Sticky(false),
    PingPong(false),
    Reverse(false),
    Shadow(false),
    PsiWarning(false),
    ShouldFogRemove(true)
{
    RandomLoopDelay[0] = RandomLoopDelay[1] = 0;
    RandomRate[0] = RandomRate[1] = 0;
    // 0x00424F..: anims are logic-only, radar-invisible, insignificant
    // and immune.
    IsLogic = true;
    RadarInvisible = true;
    Insignificant = true;
    Immune = true;
    ArrayIndex = Array.Count();
    Array.Add(this);
}

// game.exe 0x004267C0
AnimTypeClass::~AnimTypeClass(void)
{
    Array.Remove(this);
}

// ---- Phase 7: save games (Persist.h) ----
// The load constructor: an empty type for a save's record the port has
// no type for (read, then deleted); it is in no list.
AnimTypeClass::AnimTypeClass(NoInitClass const &x) :
    ObjectTypeClass(x)
{
}

// A save's type is matched by its ID in the port's list (the port
// re-creates every type from the INI files).
PERSIST_TYPE_FACTORY(AnimTypeClass, RTTI_ANIMTYPE, AnimTypeClass::Array);
// (Load 0x00426140 / Save 0x004262A0: nothing after the image.)
// ---- end Phase 7 ----

// game.exe 0x00425690 (`ini` is ART.INI). Everything the anim's drawing
// and timing need; Report=/StartSound= as sound indices.
bool AnimTypeClass::Read_INI(CCINIClass &ini)
{
    if (!ObjectTypeClass::Read_INI(ini))
        return false;

    // Shadow= halves (or doubles back) the frame count already known.
    bool shadow = ini.Get_Bool(ID, "Shadow", Shadow);
    if (shadow != Shadow) {
        Shadow = shadow;
        End = shadow ? End / 2 : End << 1;
        if (End < LoopEnd)
            LoopEnd = End;
    }
    if (ImageFile[0] != 0) {
        if (Image == 0) {
            Theater = ini.Get_Bool(ID, "Theater", Theater);
            NewTheater = ini.Get_Bool(ID, "NewTheater", NewTheater);
        }
        Load_Image(THEATER_NONE);
    }
    Layer = ini.Get_Layer(ID, "Layer", Layer);
    AltPalette = ini.Get_Bool(ID, "AltPalette", AltPalette);
    Flat = ini.Get_Bool(ID, "Flat", Flat);
    Flamer = ini.Get_Bool(ID, "Flamer", Flamer);
    Normalized = ini.Get_Bool(ID, "Normalized", Normalized);
    Translucent = ini.Get_Bool(ID, "Translucent", Translucent);
    Scorch = ini.Get_Bool(ID, "Scorch", Scorch);
    Crater = ini.Get_Bool(ID, "Crater", Crater);
    ForceBigCraters = ini.Get_Bool(ID, "ForceBigCraters", ForceBigCraters);
    Sticky = ini.Get_Bool(ID, "Sticky", Sticky);
    PingPong = ini.Get_Bool(ID, "PingPong", PingPong);
    Reverse = ini.Get_Bool(ID, "Reverse", Reverse);
    PsiWarning = ini.Get_Bool(ID, "PsiWarning", PsiWarning);
    TiberiumChainReaction = ini.Get_Bool(ID, "TiberiumChainReaction", TiberiumChainReaction);
    int rate = ini.Get_Int(ID, "Rate", -1);
    if (rate != -1)
        Rate = Frame_Rate(rate);
    Damage = ini.Get_Double(ID, "Damage", Damage);
    Start = ini.Get_Int(ID, "Start", Start);
    End = ini.Get_Int(ID, "End", End);
    LoopStart = ini.Get_Int(ID, "LoopStart", LoopStart);
    LoopEnd = ini.Get_Int(ID, "LoopEnd", LoopEnd);
    LoopCount = ini.Get_Int(ID, "LoopCount", LoopCount);
    Next = Read_Anim(ini, ID, "Next", Next);
    DetailLevel = ini.Get_Int(ID, "DetailLevel", DetailLevel);
    TranslucencyDetailLevel = ini.Get_Int(ID, "TranslucencyDetailLevel", TranslucencyDetailLevel);
    ini.Get_Point2D(ID, "RandomLoopDelay", RandomLoopDelay, RandomLoopDelay);
    Translucency = ini.Get_Int(ID, "Translucency", Translucency);
    IsTiberium = ini.Get_Bool(ID, "IsTiberium", IsTiberium);
    HideIfNoOre = ini.Get_Bool(ID, "HideIfNoOre", HideIfNoOre);
    YSortAdjust = ini.Get_Int(ID, "YSortAdjust", YSortAdjust);
    DemandLoad = ini.Get_Bool(ID, "DemandLoad", DemandLoad);
    FreeAfterPlaying = ini.Get_Bool(ID, "FreeAfterPlaying", FreeAfterPlaying);
    Elasticity = ini.Get_Double(ID, "Elasticity", Elasticity);
    MaxXYVel = ini.Get_Double(ID, "MaxXYVel", MaxXYVel);
    MinZVel = ini.Get_Double(ID, "MinZVel", MinZVel);
    Spawns = Read_Anim(ini, ID, "Spawns", Spawns);
    SpawnCount = ini.Get_Int(ID, "SpawnCount", SpawnCount);
    IsMeteor = ini.Get_Bool(ID, "IsMeteor", IsMeteor);
    IsVeins = ini.Get_Bool(ID, "IsVeins", IsVeins);
    TiberiumSpreadRadius = ini.Get_Int(ID, "TiberiumSpreadRadius", TiberiumSpreadRadius);
    char buffer[0x80];
    if (ini.Get_String(ID, "TiberiumSpawnType", "", buffer, sizeof(buffer)) != 0)
        TiberiumSpawnType = OverlayTypeClass::Find_Or_Make(buffer);
    IsAnimatedTiberium = ini.Get_Bool(ID, "IsAnimatedTiberium", IsAnimatedTiberium);
    ShouldFogRemove = ini.Get_Bool(ID, "ShouldFogRemove", ShouldFogRemove);
    IsFlamingGuy = ini.Get_Bool(ID, "IsFlamingGuy", IsFlamingGuy);
    RunningFrames = ini.Get_Int(ID, "RunningFrames", RunningFrames);
    YDrawOffset = ini.Get_Int(ID, "YDrawOffset", YDrawOffset);
    ZAdjust = ini.Get_Int(ID, "ZAdjust", ZAdjust);
    // StartSound=, else Report=.
    int sound = Read_Sound(ini, ID, "StartSound", -1);
    StartSound = sound != -1 ? sound : Read_Sound(ini, ID, "Report", StartSound);
    StopSound = Read_Sound(ini, ID, "StopSound", StopSound);
    BounceAnim = Read_Anim(ini, ID, "BounceAnim", BounceAnim);
    ExpireAnim = Read_Anim(ini, ID, "ExpireAnim", ExpireAnim);
    TrailerAnim = Read_Anim(ini, ID, "TrailerAnim", TrailerAnim);
    TrailerSeperation = ini.Get_Int(ID, "TrailerSeperation", TrailerSeperation);
    DamageRadius = ini.Get_Int(ID, "DamageRadius", DamageRadius);
    if (ini.Get_String(ID, "Warhead", "", buffer, sizeof(buffer)) != 0)
        Warhead = WarheadTypeClass::Find_Or_Make(buffer);
    Bouncer = ini.Get_Bool(ID, "Bouncer", Bouncer);
    Tiled = ini.Get_Bool(ID, "Tiled", Tiled);
    ShouldUseCellDrawer = ini.Get_Bool(ID, "ShouldUseCellDrawer", ShouldUseCellDrawer);
    UseNormalLight = ini.Get_Bool(ID, "UseNormalLight", UseNormalLight);
    // RandomRate= "min,max" as frame delays (900 / rate), min <= max.
    int random[2] = {-1, -1};
    int const none[2] = {-1, -1};
    ini.Get_Point2D(ID, "RandomRate", random, none);
    if (random[0] != -1)
        RandomRate[0] = Frame_Rate(random[0]);
    if (random[1] != -1)
        RandomRate[1] = Frame_Rate(random[1]);
    if (RandomRate[1] < 0)
        RandomRate[1] = 0;
    if (RandomRate[1] < RandomRate[0])
        RandomRate[0] = RandomRate[1];
    return true;
}

// game.exe 0x00425490 (vtable +0xA0)
void AnimTypeClass::Load_Image(TheaterType theater)
{
    if (!DemandLoad) {
        if (!Theater) {
            if (Image != 0 && ImageAllocated)
                delete[] (char *)Image;
            ImageAllocated = false;
            Image = 0;
            char name[0x104];
            snprintf(name, sizeof(name), "%s.SHP", ImageFile[0] != 0 ? ImageFile : ID);
            Theater_Name(name, theater);
            Image = (SHPStruct const *)MixFileClass::Retrieve(name);
            if (Image == 0) {
                Generic_Name(name);
                Image = (SHPStruct const *)MixFileClass::Retrieve(name);
            }
        } else {
            ObjectTypeClass::Load_Image();
        }
    }
    if (Image == 0)
        return;
    int frames = SHP_Get_Frame_Count(Image);
    if (End == 0)
        End = Shadow ? frames / 2 : frames;
    if (LoopEnd == 0)
        LoopEnd = End;
    // The frame with the largest area.
    int biggest = 0;
    int area = 0;
    for (int i = 0; i < frames; i++) {
        unsigned char const *header = SHP_Frame_Header(Image, i);
        if (header == 0)
            continue;
        int size = (short)(header[4] | header[5] << 8) * (short)(header[6] | header[7] << 8);
        if (area < size) {
            area = size;
            biggest = i;
        }
    }
    Biggest = biggest;
}

// game.exe 0x00425230: on a theater change (or the first scenario) every
// shape: Theater=yes anims from ID.TEM etc. (else ID.SHP), NewTheater ones
// through Load_Image; DemandLoad ones are dropped. In the same theater
// only the NewTheater anims without a shape are loaded.
void AnimTypeClass::Init(TheaterType theater)
{
    if (!ScenarioInit && theater == LastTheater) {
        for (int i = 0; i < Array.Count(); i++)
            if (Array[i]->NewTheater && Array[i]->Image == 0)
                Array[i]->Load_Image(theater);
        return;
    }
    for (int i = 0; i < Array.Count(); i++) {
        AnimTypeClass *type = Array[i];
        if (!type->DemandLoad) {
            if (!type->Theater) {
                if (type->NewTheater)
                    type->Load_Image(theater);
                continue;
            }
            if (type->Image != 0 && type->ImageAllocated)
                delete[] (char *)type->Image;
            type->ImageAllocated = false;
            type->Image = 0;
            if (theater != THEATER_NONE)
                type->Image = Retrieve_Shape(type->ID, Theaters[theater].Suffix);
            if (type->Image == 0)
                type->Image = Retrieve_Shape(type->ID);
        } else if (type->Theater || type->NewTheater) {
            if (type->Image != 0 && type->ImageAllocated)
                delete[] (char *)type->Image;
            type->ImageAllocated = false;
            type->Image = 0;
        }
    }
}
