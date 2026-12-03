// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// AnimClass of game.exe 1.006 (Anim.cpp; vtable 0x0079C084, 0x1A8 bytes):
// the explosions, muzzle flashes, smoke and the other SHP animations of
// the map. An anim is an object in a display layer and the logic list; it
// steps through its type's frames (Rate, loops, Next= chaining), deals
// its type's Damage per frame and makes its scorch/crater at the biggest
// frame. Attached to an object (Set_Owner_Object) its coordinate is an
// offset from the object's centre. m5.3; docs/findings.md "Combat ...
// (m5.3)".

#ifndef RA2_ANIM_H
#define RA2_ANIM_H

#include "Audio.h"
#include "Object.h"
#include "Typelist.h"

class AnimTypeClass;
class ConvertClass;

// 0x008323C0 (AnimDrawer): the convert anims (and bullets) are drawn
// through, ANIM.PAL over the theater palette; made on first use.
ConvertClass *Anim_Convert(void);

class AnimClass : public ObjectClass
{
public:
    // game.exe 0x00420110 (type, coord, delay, loops, flags, zadjust):
    // the stage and its rate (RandomRate: one Scen.Random_Ranged), Unlimbo
    // at `coord` (Bouncer/IsMeteor anims are not ported: they Unlimbo
    // plainly), the loops (LoopCount * loops), Start when not delayed.
    AnimClass(AnimTypeClass *type, CoordStruct const &coord, int delay = 0, int loops = 1,
              unsigned flags = 0x600, int zadjust = 0);
    // game.exe 0x00420A90
    virtual ~AnimClass(void);

    // ---- Phase 7 (m7.2): save games (Persist.h) ----
    // Load 0x00422C30 (ObjectClass's; +0xB0, +0xB4 and +0x15C swizzled, the
    // palette +0xBC found again from its index +0xC0), Save 0x00422D50
    // (the palette's index, then AbstractClass's); no extras.
    explicit AnimClass(NoInitClass const &);
    virtual void Persist(PersistImage &image);
    // ---- end Phase 7 ----

    // The exe's anims come from operator new (no pool); the port keeps a
    // free list of the 0x1A8-byte blocks so a fight allocates nothing per
    // frame once it is warm.
    static void *operator new(size_t size);
    static void operator delete(void *pointer);

    virtual RTTIType What_Am_I(void) const { return RTTI_ANIM; }   // 0x00423EC0
    virtual int Size_Of(void) const { return 0x1A8; }              // 0x00423E70
    virtual ObjectTypeClass const *Class_Of(void) const;           // 0x00422EC0
    // 0x00420D90: Coord, or Coord + the owner's centre.
    virtual CoordStruct Center_Coord(void) const;
    virtual CoordStruct Render_Coord(void) const { return Center_Coord(); }
    // 0x00420D70: ObjectClass::Sort_Y + YSortAdjust.
    virtual int Sort_Y(void) const;
    // 0x004226A0: ground when attached, else the type's Layer=.
    virtual LayerType In_Which_Layer(void) const;
    // Anims never enter the cells' occupier lists (vf47 0x00421500).
    virtual bool Mark(MarkType mark);
    // 0x00420E50 (vtable +0x10C)
    virtual void Draw_It(Point2D const &point, Rect const &clip);
    // 0x00422B20's pointer part: the owner object goes away.
    virtual void Detach(AbstractClass *target, bool all);

    // game.exe 0x00421710 (vtable +0x5C): one logic frame.
    void AI(void);
    // game.exe 0x004226D0: the sequence starts (sound, Middle at frame 0).
    void Start(void);
    // game.exe 0x004228F0: the scorch or crater (smudges: not ported).
    void Middle(void);
    // game.exe 0x00423070 (UnInit): the stop sound, then off the map.
    void UnInit(void);
    // game.exe 0x00422540: attach to `object` (0 detaches).
    void Set_Owner_Object(ObjectClass *object);

    // StageClass at +0x98.
    int StageValue;             // +0x98
    int StageTimerStart;        // +0x9C
    int StageTimerLeft;         // +0xA4
    int StageRate;              // +0xA8
    int StageStep;              // +0xAC
    AnimTypeClass *Type;        // +0xB0
    ObjectClass *OwnerObject;   // +0xB4
    int Brightness;             // +0xE4 (1000)
    int ZAdjust;                // +0xE8
    int YSortAdjust;            // +0xEC
    int LoopDelay;              // +0x164
    double Accum;               // +0x168 the damage accumulator (1.0)
    unsigned AnimFlags;         // +0x170 the draw flags (0x600)
    unsigned char RemainingIterations;  // +0x175 (0xFF: for ever)
    bool IsInert;               // +0x178
    // m6.3: the start sound's controller (+0x180; AI follows the anim with
    // it, a looping sound starts again) and the stop sound's (+0x194).
    AudioController StartSoundController;
    AudioController StopSoundController;
    bool UnableToContinue;      // +0x17B
    bool SkipProcessOnce;       // +0x17C (1: the first AI does nothing)
    bool Invisible;             // +0x17D
    bool TimeToDie;             // +0x159

    // 0x00A40960: every anim.
    static TypeList<AnimClass *> Array;

private:
    void Resolve_Ends(void);
    int Type_Rate(void);
};

#endif
