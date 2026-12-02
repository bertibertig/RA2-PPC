// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// ObjectClass of game.exe 1.006 (Object.cpp; RTTI ObjectClass, the base
// of every object on the map). The port keeps the fields and virtual
// slots an object at rest needs: its coordinate, strength, limbo state,
// layer and the Unlimbo/Mark/Put chain. The exe's virtual slot offsets are
// in the comments (vtable +0x..); the port's vtable has its own layout.
//
// Object.cpp holds ObjectTypeClass (Type.h) as well, as in the exe.

#ifndef RA2_OBJECT_H
#define RA2_OBJECT_H

#include "Abstract.h"
#include "Cell.h"
#include "Coord.h"

struct Point2D;
struct Rect;
class ObjectTypeClass;
class TechnoTypeClass;
class HouseClass;
class CellClass;
class WarheadTypeClass;   // m5.3
class TechnoClass;        // m5.3

// The display layers (0x007D38C8 names "Underground" .. "Top"), in the
// order DisplayClass draws them (Layer.h).
enum LayerType {
    LAYER_NONE = -1,
    LAYER_UNDERGROUND = 0,
    LAYER_SURFACE = 1,
    LAYER_GROUND = 2,
    LAYER_AIR = 3,
    LAYER_TOP = 4,
    LAYER_COUNT = 5
};

// Mark (vtable +0x11C) kinds.
enum MarkType {
    MARK_UP = 0,
    MARK_DOWN = 1,
    MARK_CHANGE = 2
};

// The missions (0x007CD774: the 30 names Mission_From_Name compares).
enum MissionType {
    MISSION_NONE = -1,
    MISSION_SLEEP = 0,
    MISSION_ATTACK,
    MISSION_MOVE,
    MISSION_QMOVE,
    MISSION_RETREAT,
    MISSION_GUARD,           // 5
    MISSION_STICKY,
    MISSION_ENTER,
    MISSION_CAPTURE,
    MISSION_EATEN,
    MISSION_HARVEST,
    MISSION_AREA_GUARD,      // 11 "Area Guard"
    MISSION_RETURN,
    MISSION_STOP,
    MISSION_AMBUSH,
    MISSION_HUNT,
    MISSION_UNLOAD,
    MISSION_SABOTAGE,
    MISSION_CONSTRUCTION,
    MISSION_SELLING,
    MISSION_REPAIR,
    MISSION_RESCUE,
    MISSION_MISSILE,
    MISSION_HARMLESS,
    MISSION_OPEN,
    MISSION_PATROL,
    MISSION_PARADROP_APPROACH,
    MISSION_PARADROP_OVERFLY,
    MISSION_WAIT,
    MISSION_ATTACK_MOVE,
    MISSION_COUNT
};

// game.exe 0x00594FE0 (inferred name): the mission of a name (ignoring
// case), MISSION_NONE for an unknown one or a null pointer.
MissionType Mission_From_Name(char const *name);
char const *Mission_Name(int mission);

// Can_Enter_Cell (vtable +0x194) answers, in the exe's order (the
// callers take the worst of several with max; m5.2, from the switch of
// WalkLocomotionClass 0x0071E220); 0 is the only one that lets an object in.
enum MoveType {
    MOVE_OK = 0,
    MOVE_CLOAK = 1,                 // a cloaked object stands there
    MOVE_MOVING_BLOCK = 2,          // a moving object of the own side
    MOVE_CLOSED_GATE = 3,           // an own gate, closed
    MOVE_FRIENDLY_DESTROYABLE = 4,  // a friendly object that may be destroyed
    MOVE_DESTROYABLE = 5,           // an enemy object (or wall) to destroy
    MOVE_TEMP = 6,                  // a standing object of the own side (may scatter)
    MOVE_NO = 7
};

class ObjectClass : public AbstractClass
{
public:
    ObjectClass(void);
    virtual ~ObjectClass(void);

    // ---- Phase 7 (m7.2): save games (Persist.h, TechnoPersist.h) ----
    explicit ObjectClass(NoInitClass const &);
    virtual void Persist(PersistImage &image);
    // ---- end Phase 7 ----

    virtual ObjectTypeClass const *Class_Of(void) const = 0;          // vtable +0x84
    virtual TechnoTypeClass const *Techno_Type_Class(void) const { return 0; }  // +0x80
    virtual HouseClass *Owner(void) const { return 0; }
    virtual bool Is_Techno(void) const { return false; }

    // vtable +0x48 Center_Coord: the coordinate.
    virtual CoordStruct Center_Coord(void) const { return Coord; }
    // vtable +0x1A0 Get_Cell.
    CellStruct Get_Cell(void) const { return Coord_Cell(Coord); }
    // vtable +0x19C Set_Coord.
    virtual void Set_Coord(CoordStruct const &coord) { Coord = coord; }
    // vtable +0x1B0: the height above the floor (0 at rest).
    int Height(void) const;

    // vtable +0x74 In_Which_Layer: ground, or air/top by the height
    // above the floor (flying objects later).
    virtual LayerType In_Which_Layer(void) const;
    // vtable +0xA8 Render_Coord: where the object is drawn from (the
    // coordinate; bridges and jumpjets later).
    virtual CoordStruct Render_Coord(void) const { return Coord; }
    // vtable +0xB4 Sort_Y (game.exe 0x005D5450): Render_Coord X + Y, the
    // ground layer's order.
    virtual int Sort_Y(void) const;

    // vtable +0xD4 Unlimbo (game.exe 0x005D3890): out of limbo onto the
    // map at `coord`, facing `dir` (0..255). Fails when the object is not
    // in limbo, the cell is off the map, or (outside the map load,
    // ScenarioLoading 0) Can_Enter_Cell refuses the cell. Sets the
    // coordinate, Mark(MARK_DOWN), submits the object to its layer and
    // the logic list.
    virtual bool Unlimbo(CoordStruct const &coord, int dir);
    // m5.7: vtable +0xD0 (Limbo; ObjectClass 0x005D4B60.., FootClass
    // 0x004C9BD0, partial): off the map and out of the layers and the
    // logic, IsInLimbo set; false when already in limbo.
    virtual bool Limbo(void);
    // The type's vtable +0x6C (the coordinate fix-up Unlimbo applies):
    // as given (0x0041C2E0); units, infantry and aircraft at least on the
    // floor (0x0070B320, 0x0050A9B0), buildings on it (0x0045D830).
    virtual CoordStruct Fixup_Coord(CoordStruct const &coord) const;
    // vtable +0x11C Mark (game.exe 0x0054AB70 through the occupy list):
    // MARK_DOWN puts the object into the cells it occupies.
    virtual bool Mark(MarkType mark);
    // vtable +0x100 (YRpp GetFoundationData): the cells the object covers,
    // relative to its cell; the list ends with 0x7FFF,0x7FFF. One cell by
    // default.
    virtual CellStruct const *Occupy_List(void) const;
    // vtable +0xE8: the cell's occupation bits for this object (units
    // 0x20, buildings 0x40, infantry the spot).
    virtual void Mark_Occupation_Bits(CoordStruct const &coord) {}
    virtual void Clear_Occupation_Bits(CoordStruct const &coord) {}
    // m5.2: whether Occupy_Down/Up set the bits (the exe: not for
    // infantry, whose spots the walk locomotor marks, and for feet only
    // while +0x5A0 (vtable +0xBC 0x0041B470) is set).
    virtual bool Occupation_Marking(void) const { return true; }
    // vtable +0x194 Can_Enter_Cell (m5.2: the exe's arguments): the cell,
    // the FacingType 0..7 from `from` to it (-1 none, 8 a tube), the
    // mover's height level (-1 unknown), the cell it comes from, and
    // whether the locomotor is asked (Foot). MOVE_OK when the object can
    // enter.
    virtual MoveType Can_Enter_Cell(CellClass *cell, int facing = -1, int level = -1,
                                    CellClass *from = 0, bool flag = true)
    {
        return MOVE_OK;
    }
    // m5.2: vtable +0x1B4 Set_Height (game.exe 0x005D4860): Z = the
    // floor (+ the bridge deck when OnBridge) + height.
    virtual void Set_Height(int height);
    // vtable +0x1D8 Assign_Mission (MissionClass).
    virtual void Assign_Mission(MissionType mission) {}

    // vtable +0x10C Draw_It (Point2D const &, Rect const &; ret 8): draws
    // the object with its Render_Coord at the screen point, clipped to
    // the rect. The renderer (Phase 4 m4.4 part 2) fills these in; the
    // port's objects log their first call so far.
    virtual void Draw_It(Point2D const &point, Rect const &clip);

    // Port: the object's name for the logs (its type's ID).
    char const *Name(void) const;

    // ---- Phase 5 m5.1: the logic, selection and click interface ----
    // vtable +0x5C AI (game.exe 0x005D27F0): the ambient sounds and the
    // falling of a dropped object (parachutes, crashes; neither ported):
    // at rest it changes no state.
    virtual void AI(void);
    // vtable +0x28 (game.exe 0x005D3BD0): the tag and the occupier link
    // (with `all`).
    virtual void Detach(AbstractClass *target, bool all);
    // vtable +0x130 (game.exe 0x005D54B0, Is_Selectable): the type's
    // +0x200 flag (Selectable=; the techno override adds the owner).
    virtual bool Is_Selectable(void) const;
    // vtable +0x140 (game.exe 0x005D2E70, Select): into CurrentObjects.
    virtual bool Select(void);
    // vtable +0x144 (game.exe 0x005D2DF0, Unselect): out of CurrentObjects.
    virtual void Unselect(void);
    // vtable +0x6C (game.exe 0x005D2BB0, What_Action on a cell): the
    // action the selected object takes on a click there (ACTION_NONE).
    virtual int What_Action(CellStruct const &cell);
    // vtable +0x70 (game.exe 0x005D2BA0, What_Action on an object).
    virtual int What_Action(ObjectClass *object);
    // vtable +0x134 (game.exe 0x005D2CB0, Active_Click_With on a cell):
    // the object's response to a click there (none by default).
    virtual bool Active_Click_With(int action, CellStruct const &cell) { return false; }
    // vtable +0x138 (game.exe 0x005D2CA0, Active_Click_With on an object).
    virtual bool Active_Click_With(int action, ObjectClass *object) { return false; }
    // vtable +0x16C Get_Mission (MissionClass 0x00594770; none here).
    virtual MissionType Get_Mission(void) const { return MISSION_NONE; }

    bool IsSelected;            // +0x77
    // ---- end m5.1 ----
    // m5.6: the object's tag (the readers' tag token, TagClass::Spring).
    // game.exe 0x005D4430 (AttachTrigger): the old tag's InstanceCount
    // down, the new one's up; false for none.
    bool Attach_Tag(class TagClass *tag);
    class TagClass *AttachedTag;  // +0x34
    // m5.6 end
    // --- m5.3 combat (Combat.h; docs/findings.md "Combat ... (m5.3)") ---
    // vtable +0x158 ReceiveDamage (game.exe 0x005D3D20; Techno 0x006CDC40,
    // Foot 0x004C6000, Unit 0x006FCA30, Infantry 0x004FFB70, Building
    // 0x0043EE70): `damage` in, the damage done out; `distance` from the
    // explosion; `forced` ignores the armor (IgnoreDefenses); `no_escape`
    // keeps the crew in. Returns a ResultType (Combat.h).
    virtual int Take_Damage(int &damage, int distance, WarheadTypeClass *warhead,
                            TechnoClass *source, bool forced, bool no_escape);
    // vtable +0xA0 (Target_Coord): where shots at this object aim (the
    // centre for most objects).
    virtual CoordStruct Target_Coord(void) const { return Center_Coord(); }
    // vtable +0xDC (Record_The_Kill, TechnoClass 0x006CED90): the killer's
    // bookkeeping (veterancy, the house kill counts: not ported).
    virtual void Record_The_Kill(TechnoClass *source) {}
    // The pointer part of vtable +0x28 (PointerExpired): the m5.1 block's
    // Detach(target, all).
    // game.exe 0x005D4540 (Health_Ratio): Strength / the type's Strength.
    double Health_Ratio(void) const;
    // --- end m5.3 ---

    ObjectClass *Next;          // +0x30 the next object in the cell's occupier list
    int Strength;               // +0x6C
    bool IsDown;                // +0x74 on the map
    bool IsInLimbo;             // +0x76 (true until Unlimbo)
    bool OnBridge;              // +0x79 [Units] OnBridge
    bool IsActive;              // +0x7D (YRpp IsOnMap; Techno Unlimbo looks then)
    LayerType InLayer;          // +0x80 the layer the object is in (LAYER_NONE)
    CoordStruct Coord;          // +0x88
    // --- m5.7 falling and parachutes (ObjectClass::AI 0x005D27F0) ---
    int FallRate;               // +0x2C the fall speed (leptons a frame, negative down)
    bool HasParachute;          // +0x78 (AnimClass::Set_Owner_Object sets it)
    bool IsFallingDown;         // +0x7A
    bool DamageOnLanding;       // +0x7C (inferred name: Take_Damage(Strength) on landing)
    // vtable +0xE0 (game.exe 0x005D4240, Spawn_Parachuted, inferred name):
    // put down at `coord` (in the air) falling under a parachute anim
    // (Rules BombParachute for bullets, else Parachute); false outside
    // the usable area or when the cell is taken.
    virtual bool Spawn_Parachuted(CoordStruct const &coord);
    // --- m5.7 end ---

    // Port: the draw index of the Scen.Random value the techno
    // constructor took (the check mode compares it with the reference).
    int RandomDraw;
};

// The objects on the logic list (the exe's LogicClass, a LayerClass;
// LogicClass::AddObject in Unlimbo): the AI runs over them every frame.
class LogicClass;
extern LogicClass Logic;

// ---- Phase 5 m5.1: actions and the selection ----
// The click actions (DecideAction 0x00669960, What_Action; the numbering
// of the exe, the names after YRpp's Action enum, the same numbers).
enum ActionType {
    ACTION_NONE = 0,
    ACTION_MOVE = 1,
    ACTION_NOMOVE = 2,
    ACTION_ENTER = 3,
    ACTION_SELF = 4,
    ACTION_ATTACK = 5,
    ACTION_HARVEST = 6,
    ACTION_SELECT = 7,
    ACTION_TOGGLE_SELECT = 8,
    ACTION_CAPTURE = 9,
    ACTION_REPAIR = 10,
    ACTION_SELL = 12,
    ACTION_SELL_UNIT = 13,
    ACTION_NO_SELL = 14,
    ACTION_NO_REPAIR = 15,
    ACTION_SABOTAGE = 16,
    ACTION_NODEPLOY = 30
};

// 0x00A40C60 (DynamicVectorClass<ObjectClass *>: data 0x00A40C64, count
// 0x00A40C70): the selected objects, in selection order.
template<class T> class TypeList;
extern TypeList<ObjectClass *> CurrentObjects;
// game.exe 0x00482BC0 (MapClass::UnselectAll): every selected object's
// Unselect.
void Unselect_All(void);
// ---- end m5.1 ----

#endif
