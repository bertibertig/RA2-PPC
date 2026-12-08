// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// BaseClass of game.exe 1.006 (Base.cpp; HouseClass +0x55F0) and the
// computer house's base building (Phase 5 m5.5): the base plan made when
// the AI's MCV deploys, the next building of the plan, its placement,
// the AI's factories in its factory buildings and the MCV's deploy. The
// plan's nodes live in HouseClass::AIData (House.h "m5.5"). Hand-written
// from the analysis of the exe (docs/findings.md "Skirmish AI (m5.5)").

#include <limits.h>
#include <math.h>  // AI base pass (sqrt)
#include <stdlib.h>
#include <string.h>  // finishing pass (skirmish-ai)

#include <windows.h>

#include "Building.h"
#include "Aircraft.h"
#include "Infantry.h"
#include "Cell.h"
#include "Combat.h"
#include "Factory.h"
#include "Hdata.h"
#include "House.h"
#include "HouseAI.h"
#include "Map.h"
#include "Mouse.h"
#include "Production.h"
#include "Rules.h"
#include "Scenario.h"
#include "Session.h"
#include "Type.h"
#include "Unit.h"
#include "ra2_platform.h"

namespace {

typedef HouseClass::BaseNodeStruct BaseNode;

unsigned Owner_Bit(HouseClass const *house)
{
    return house->Type != 0 ? 1u << (house->Type->ArrayIndex & 0x1F) : 0;
}

int Diff(HouseClass const *house)
{
    int d = house->IQ;
    return d < 0 ? 0 : (d > 2 ? 2 : d);
}

bool Is_Human_Inline(HouseClass const *house)
{
    if (SessionType != 0)
        return house->IsHuman;
    return house->IsHuman || house->IsPlayerControl;
}

BuildingTypeClass *Building_Type(int index)
{
    if (index < 0 || index >= BuildingTypeClass::Array.Count())
        return 0;
    return BuildingTypeClass::Array[index];
}

// The house's country may own the building type: Owner=, RequiredHouses=,
// ForbiddenHouses=, AIBasePlanningSide= (the tests of 0x004EF600 and the
// planner); the superweapon gate (0x00A3D2C3) is not ported.
bool House_May_Own(HouseClass const *house, BuildingTypeClass const *type)
{
    if (type == 0 || house->Type == 0)
        return false;
    unsigned bit = Owner_Bit(house);
    if ((type->Owner & bit) == 0)
        return false;
    if (type->RequiredHouses != 0xFFFFFFFFu && (type->RequiredHouses & bit) == 0)
        return false;
    if (type->ForbiddenHouses != 0xFFFFFFFFu && (type->ForbiddenHouses & bit) != 0)
        return false;
    return type->AIBasePlanningSide == -1 || type->AIBasePlanningSide == house->Type->Side;
}

// game.exe 0x004EF600: the first type of an [AI] list the house may own.
BuildingTypeClass *First_Owned(HouseClass const *house, TypeList<BuildingTypeClass *> const &list)
{
    for (int i = 0; i < list.Count(); i++)
        if (House_May_Own(house, list[i]))
            return list[i];
    return 0;
}

// game.exe 0x004EF740: every prerequisite of `type` (a building, or one
// of the [AI] groups -1 power .. -6 refinery) is among the first `count`
// types of `plan`.
bool Prerequisites_In(BuildingTypeClass const *type, TypeList<BuildingTypeClass *> const &plan, int count)
{
    for (int p = 0; p < type->Prerequisite.Count(); p++) {
        int id = type->Prerequisite[p];
        bool found = false;
        if (id < 0) {
            static int const groups[6] = {
                RulesClass::AI_BUILD_POWER, RulesClass::AI_BUILD_WEAPONS, RulesClass::AI_BUILD_BARRACKS,
                RulesClass::AI_BUILD_RADAR, RulesClass::AI_BUILD_TECH, RulesClass::AI_BUILD_REFINERY};
            if (id < -6)
                return false;
            TypeList<BuildingTypeClass *> const &group = Rule.AIBuildings[groups[-id - 1]];
            for (int g = 0; g < group.Count() && !found; g++)
                for (int i = 0; i < count && !found; i++)
                    found = plan[i] == group[g];
        } else {
            BuildingTypeClass const *need = Building_Type(id);
            for (int i = 0; i < count && !found; i++)
                found = plan[i] == need;
        }
        if (!found)
            return false;
    }
    return true;
}

bool In_List(TypeList<BuildingTypeClass *> const &list, BuildingTypeClass const *type)
{
    for (int i = 0; i < list.Count(); i++)
        if (list[i] == type)
            return true;
    return false;
}

// The building on a cell (0x0047C5A0, CellClass::GetBuilding: the
// occupiers' first building).
BuildingClass *Building_At(CellStruct const &cell)
{
    CellClass *c = Map.Cell_Ptr(cell.X, cell.Y);
    if (c == 0)
        return 0;
    for (ObjectClass *o = c->OccupierPtr; o != 0; o = o->Next)
        if (o->What_Am_I() == RTTI_BUILDING)
            return (BuildingClass *)o;
    return 0;
}

int Construction_Yards(HouseClass const *house)
{
    int count = 0;
    for (int i = 0; i < Buildings.Count(); i++) {
        BuildingClass const *b = Buildings[i];
        if (b->House == house && !b->IsInLimbo && b->Type != 0 && b->Type->ConstructionYard)
            count++;
    }
    return count;
}

BaseNode Make_Node(int type)
{
    BaseNode node;
    node.Type = type;
    node.Cell.X = 0;
    node.Cell.Y = 0;
    node.Rebuild = false;
    node.Attempts = 0;
    return node;
}

}  // namespace

// game.exe 0x0042C0A0 (the upgrade nodes are not ported)
BuildingClass *HouseClass::Node_Building(int index) const
{
    BaseNode const &node = AIData.Nodes[index];
    if ((node.Cell.X == 0 && node.Cell.Y == 0) || node.Type < 0)
        return 0;
    BuildingClass *b = Building_At(node.Cell);
    if (b == 0 || b->House != this)
        return 0;
    CellStruct at = b->Get_Cell();
    if (at.X != node.Cell.X || at.Y != node.Cell.Y)
        return 0;
    return b->Type == Building_Type(node.Type) ? b : 0;
}

// game.exe 0x0042C000 (a wall node counts as built with any building on
// its cell; the wall overlay test is not ported)
bool HouseClass::Node_Is_Built(int index) const
{
    if (Node_Building(index) != 0)
        return true;
    BaseNode const &node = AIData.Nodes[index];
    BuildingTypeClass const *type = Building_Type(node.Type);
    if (type != 0 && type->Wall && Building_At(node.Cell) != 0)
        return true;
    return false;
}

namespace {

// game.exe 0x004F64C0 (the multiplayer rebuild gate of a node built
// before; walls: any neighbour of the house's counts, not ported: true).
bool Rebuild_Allowed(HouseClass const *house, BaseNode const &node)
{
    BuildingTypeClass const *type = Building_Type(node.Type);
    if (node.Type < 0)
        return true;
    if (type == 0)
        return false;
    if (type->Weapons[0].WeaponType != 0)
        return true;
    if (type->Wall)
        return true;
    if (type->Power > 0)
        return true;
    return house->AIData.LastAttackFrame + AIRule.AIRestrictReplaceTime <= Frame;
}

}  // namespace

// game.exe 0x0042C3D0
int HouseClass::Next_Buildable(int type)
{
    TypeList<BaseNode> &nodes = AIData.Nodes;
    for (int i = 0; i < nodes.Count(); i++) {
        if (type == -1) {
            if (Node_Is_Built(i))
                continue;
            if (SessionType == 0 || !nodes[i].Rebuild)
                return i;
            if (Rebuild_Allowed(this, nodes[i])) {
                nodes[i].Cell.X = 0;
                nodes[i].Cell.Y = 0;
                return i;
            }
        } else if (nodes[i].Type == type && !Node_Is_Built(i)) {
            return i;
        }
    }
    return -1;
}

// game.exe 0x004EF890 (see House.h)
void HouseClass::Plan_Base(void)
{
    // The candidates: the types the house may own with AIBuildThis= and
    // its tech level, in heap order; `used` marks the ones in the plan.
    static TypeList<BuildingTypeClass *> candidates;
    static TypeList<bool> used;
    static TypeList<BuildingTypeClass *> plan;
    static TypeList<int> final_plan;
    candidates.Clear();
    used.Clear();
    plan.Clear();
    final_plan.Clear();
    AIData.Nodes.Clear();
    for (int i = 0; i < BuildingTypeClass::Array.Count(); i++) {
        BuildingTypeClass *type = BuildingTypeClass::Array[i];
        if (!House_May_Own(this, type) || !type->AIBuildThis || type->TechLevel > TechLevel)
            continue;
        candidates.Add(type);
        used.Add(false);
    }
    int remaining = candidates.Count();
    // The construction yard first (marked), then the power plant (not
    // marked: it comes again with its prerequisites).
    BuildingTypeClass *yard = First_Owned(this, Rule.AIBuildings[RulesClass::AI_BUILD_CONST]);
    for (int i = 0; i < candidates.Count(); i++) {
        if (candidates[i] == yard) {
            used[i] = true;
            plan.Add(yard);
            break;
        }
    }
    plan.Add(First_Owned(this, Rule.AIBuildings[RulesClass::AI_BUILD_POWER]));
    // The barracks to candidate 0, the war factory to candidate 1.
    BuildingTypeClass *barracks = First_Owned(this, Rule.AIBuildings[RulesClass::AI_BUILD_BARRACKS]);
    for (int i = 0; i < candidates.Count(); i++) {
        if (candidates[i] == barracks) {
            BuildingTypeClass *t = candidates[0];
            candidates[0] = barracks;
            used[i] = used[0];
            used[0] = false;
            candidates[i] = t;
            break;
        }
    }
    BuildingTypeClass *weapons = First_Owned(this, Rule.AIBuildings[RulesClass::AI_BUILD_WEAPONS]);
    for (int i = 0; i < candidates.Count(); i++) {
        if (candidates[i] == weapons) {
            BuildingTypeClass *t = candidates[1];
            candidates[1] = weapons;
            used[i] = used[1];
            used[1] = false;
            candidates[i] = t;
            break;
        }
    }
    // Passes: every unused candidate whose prerequisites the plan (as it
    // stood at the pass's start) has; GAPLUG only when nothing else fits.
    remaining--;
    while (remaining > 0 && candidates.Count() > 0) {
        int plug = -1;
        bool found = false;
        int start = plan.Count();
        for (int i = 0; i < candidates.Count(); i++) {
            if (used[i])
                continue;
            if (_stricmp(candidates[i]->ID, "GAPLUG") == 0) {
                plug = i;
            } else if (Prerequisites_In(candidates[i], plan, start)) {
                used[i] = true;
                plan.Add(candidates[i]);
                found = true;
                remaining--;
            }
        }
        if (!found) {
            if (plug == -1)
                break;
            used[plug] = true;
            plan.Add(candidates[plug]);
            remaining--;
        }
    }
    // (2 - difficulty) more refineries after the first, at random places.
    int extra = 2 - IQ;
    BuildingTypeClass *refinery = First_Owned(this, Rule.AIBuildings[RulesClass::AI_BUILD_REFINERY]);
    for (int i = 0; i < plan.Count() - 1; i++) {
        if (plan[i] == refinery) {
            for (; extra > 0; extra--) {
                int at = Scen.Random.Random_Ranged(i, plan.Count() - 1);
                plan.Insert(at + 1, refinery);
            }
            break;
        }
    }
    for (int i = 0; i < plan.Count(); i++)
        final_plan.Add(plan[i] != 0 ? Techno_Type_Index(plan[i]) : -2);
    // The defense slots (-1) at random places after the first three.
    int d = Diff(this);
    int defenses = Side == 1 ? AIRule.SovietBaseDefenseCounts[d] : AIRule.AlliedBaseDefenseCounts[d];
    for (; defenses > 0; defenses--) {
        int at = Scen.Random.Random_Ranged(3, final_plan.Count() - 1);
        final_plan.Insert(at + 1, -1);
    }
    for (int i = 0; i < final_plan.Count(); i++) {
        int e = final_plan[i];
        if (e < 0 && e > -5)
            AIData.Nodes.Add(Make_Node(e));
        else if (e >= 0)
            AIData.Nodes.Add(Make_Node(e));
    }
    RA2Log("m5.5: %s plans its base: %d nodes (frame %d)", IniName, AIData.Nodes.Count(), Frame);
}

namespace {

// The AI placement search (game.exe 0x004F03C0, the land branch; docs/
// findings.md "AI base area"). Its candidates are the house's base cell
// list (HouseClass +0x5614, kept by Base_Area_Mark/Unmark below): the
// edge cells of the area every building of the house marks around its
// foundation. From each it steps away from the marked neighbours by the
// foundation and the spacing and tries three cells along the edge.
struct SpotCandidate {
    int Score;
    CellStruct Cell;
};

// game.exe 0x004F8CF0 (the qsort comparator): ascending scores.
int Spot_Compare(void const *a, void const *b)
{
    int sa = ((SpotCandidate const *)a)->Score;
    int sb = ((SpotCandidate const *)b)->Score;
    return sa < sb ? -1 : (sa > sb ? 1 : 0);
}

// The order callback of 0x004F03C0: the base cell's score from its index
// in the list (the tie-break) and the cell.
typedef int (*Spot_Score_Func)(HouseClass const *house, CellStruct const &cell, int index, void const *data);

// game.exe 0x004F0290 (the order for a building): Chebyshev distance to
// the base centre.
int Spot_Score_Center(HouseClass const *house, CellStruct const &cell, int index, void const *)
{
    int dx = abs(cell.X - house->AIData.BaseCenter.X);
    int dy = abs(cell.Y - house->AIData.BaseCenter.Y);
    return index + (dx < dy ? dy : dx) * 1000;
}

// 0x004F03C0's two direction tables: the first step from the base cell
// (0x00A40F60) and the step along the edge (0x00A40F80), by direction 0
// (-Y) .. 7 clockwise; and the eight neighbours (0x00851A70, AStar.cpp's
// Adjacent).
struct BaseStep {
    short X;
    short Y;
};
BaseStep const BaseFirstStep[8] = {{-1, 0}, {-1, -1}, {0, -1}, {1, -1}, {1, 0}, {1, 1}, {0, 1}, {-1, 1}};
BaseStep const BaseEdgeStep[8] = {{1, 0}, {1, 1}, {0, 1}, {-1, 1}, {-1, 0}, {-1, -1}, {0, -1}, {1, -1}};
BaseStep const BaseAdjacent[8] = {{0, -1}, {1, -1}, {1, 0}, {1, 1}, {0, 1}, {-1, 1}, {-1, 0}, {-1, -1}};

bool Cell_Has_Terrain(CellClass const *cell)
{
    for (ObjectClass *o = cell->OccupierPtr; o != 0; o = o->Next)
        if (o->What_Am_I() == RTTI_TERRAIN)
            return true;
    return false;
}

// game.exe 0x005686B0 (MapClass, inferred name Is_Area_Free): every cell
// of the rectangle without a terrain object, outside the house's base
// area, without overlay (ore, walls), passable (+0x4C), flat and without
// a building; then MapClass::InLocalRadar(rect, 1) (port: every cell in
// the usable area).
bool Base_Rect_Free(int x, int y, int width, int height, int house_index)
{
    unsigned bit = 1u << (house_index & 31);
    for (int cx = x; cx < x + width; cx++) {
        for (int cy = y; cy < y + height; cy++) {
            CellClass *c = Map.Cell_Ptr(cx, cy);
            if (c == 0)
                return false;
            if (Cell_Has_Terrain(c) || (c->BaseOwners & bit) != 0 || c->OverlayTypeIndex != -1 ||
                c->Passability != 0 || c->SlopeIndex != 0 || Building_At(c->MapCoords) != 0)
                return false;
            if (!Map.Is_Within_Usable_Area(c->MapCoords, true))
                return false;
        }
    }
    return true;
}

// finishing pass (skirmish-ai): the ground under the foundation
// (0x004F03C0's height test against the base centre, below 3 levels, and
// the building placement test 0x004F5320: every foundation cell in the
// usable area, of buildable land, flat, without overlay, on one level).
// Without it the AI put a refinery across a cliff, half on the low ground
// its harvesters could not reach.
bool AI_Ground_Fits(HouseClass const *house, BuildingTypeClass const *type, CellStruct const &top)
{
    int width;
    int height;
    Foundation_Size(type->Foundation, width, height);
    CellClass const *first = Map.Cell_Ptr(top.X, top.Y);
    if (first == 0)
        return false;
    if (house->AIData.HasBaseCenter) {
        CellClass const *center = Map.Cell_Ptr(house->AIData.BaseCenter.X, house->AIData.BaseCenter.Y);
        if (center != 0 && abs(center->Level - first->Level) >= 3)
            return false;
    }
    for (int y = 0; y < height; y++) {
        for (int x = 0; x < width; x++) {
            CellClass const *c = Map.Cell_Ptr(top.X + x, top.Y + y);
            if (c == 0 || !Map.Is_Within_Usable_Area(c->MapCoords, true))
                return false;
            if (c->LandType < 0 || c->LandType >= RulesClass::LAND_TYPES || !Rule.LandBuildable[c->LandType])
                return false;
            if (c->SlopeIndex != 0 || c->Level != first->Level)
                return false;
            if (c->OverlayTypeIndex != -1 && !type->Wall)
                return false;
        }
    }
    return true;
}

// game.exe 0x004F03C0 (the land branch after the base centre test).
bool Base_Spot_Search(HouseClass *house, BuildingTypeClass const *type, CellStruct &result,
                      Spot_Score_Func score, void const *data)
{
    TypeList<CellStruct> const &cells = house->AIData.BaseCells;
    int count = cells.Count();
    if (count <= 0)
        return false;
    static SpotCandidate *list = 0;
    static int capacity = 0;
    if (count > capacity) {
        delete[] list;
        capacity = count + 64;
        list = new SpotCandidate[capacity];
    }
    for (int i = 0; i < count; i++) {
        CellStruct c = cells[i];
        int s;
        if (type->CloakGenerator) {
            // A gap generator: the 3D distance from the cell's centre to the
            // house's start coordinate (+0x53BC).
            double dx = (double)(house->StartCoord.X - (c.X * 256 + 128));
            double dy = (double)(house->StartCoord.Y - (c.Y * 256 + 128));
            double dz = (double)house->StartCoord.Z;
            s = i + Ftol_Int(sqrt(dx * dx + dy * dy + dz * dz)) * 1000;
        } else {
            s = score(house, c, i, data);
        }
        list[i].Score = s;
        list[i].Cell = c;
    }
    qsort(list, (size_t)count, sizeof list[0], Spot_Compare);
    int width;
    int height;
    Foundation_Size(type->Foundation, width, height);
    unsigned bit = 1u << (house->ArrayIndex & 31);
    CellClass const *center = Map.Cell_Ptr(house->AIData.BaseCenter.X, house->AIData.BaseCenter.Y);
    int base_level = center != 0 ? center->Level : 0;
    // The exe runs the whole loop twice with the same inputs (the second
    // pass cannot find what the first did not).
    for (int k = 0; k < count; k++) {
        CellStruct c = list[k].Cell;
        // The direction away from the base area: the sum of the offsets to
        // the marked neighbours, reversed.
        int vx = 0;
        int vy = 0;
        for (int d = 0; d < 8; d++) {
            CellClass const *n = Map.Cell_Ptr(c.X + BaseAdjacent[d].X, c.Y + BaseAdjacent[d].Y);
            if (n != 0 && (n->BaseOwners & bit) != 0) {
                vx += BaseAdjacent[d].X;
                vy += BaseAdjacent[d].Y;
            }
        }
        if (vx == 0 && vy == 0)
            continue;
        unsigned dir = (unsigned short)Dir_From_Rad(Fast_Atan2((double)vy, (double)-vx));
        int d8 = (int)(((dir >> 12) + 1) >> 1) & 7;
        int spacing = AIRule.AIBaseSpacing + ((type->ProtectWithWall || type->WantsExtraSpace) ? 1 : 0);
        int ox = 0;
        int oy = 0;
        if (d8 >= 1 && d8 <= 3)
            ox = spacing;
        else if (d8 >= 5)
            ox = 1 - width - spacing;
        if (d8 >= 3 && d8 <= 5)
            oy = spacing + 1;
        else if (d8 >= 7 || d8 < 2)
            oy = 1 - height - spacing;
        int margin = spacing;
        for (int attempt = 0; attempt < 2; attempt++) {
            CellStruct p = Make_Cell(c.X + ox + BaseFirstStep[d8].X, c.Y + oy + BaseFirstStep[d8].Y);
            if (attempt == 1) {
                int back = (d8 - 4) & 7;
                p.X += BaseAdjacent[back].X;
                p.Y += BaseAdjacent[back].Y;
                margin -= AIRule.AIBaseSpacing;
            }
            for (int t = 0; t < 3; t++) {
                CellClass const *pc = Map.Cell_Ptr(p.X, p.Y);
                if (pc != 0 &&
                    Base_Rect_Free(p.X - margin, p.Y - margin, width + margin * 2, height + margin * 2,
                                   house->ArrayIndex) &&
                    Building_Type_Fits(type, p) && abs(base_level - pc->Level) < 3 && AI_Ground_Fits(house, type, p)) {
                    result = p;
                    return true;
                }
                p.X += BaseEdgeStep[d8].X;
                p.Y += BaseEdgeStep[d8].Y;
            }
        }
    }
    return false;
}

bool Find_Building_Spot(HouseClass *house, BuildingTypeClass const *type, CellStruct &result)
{
    if (!house->AIData.HasBaseCenter) {
        result = Coord_Cell(house->StartCoord);
        return true;
    }
    int width;
    int height;
    Foundation_Size(type->Foundation, width, height);
    // finishing pass (skirmish-ai): 0x004F03C0's naval branch (type
    // +0xADA): NearByLocation for a Float (speed 5) block two cells
    // larger than the foundation near the base, refused when it is far
    // from the base (Rules +0xC00 cells; port: 20). The port used the
    // land search and put the naval yard on dry land.
    if (type->Naval) {
        CellStruct near = Map_Nearby_Location(house->AIData.BaseCenter, 5, -1, -1, false, width + 2, height + 2,
                                              false, false, false, true, Make_Cell(0, 0), false);
        if (near.X == 0 && near.Y == 0)
            return false;
        int dx = near.X - house->AIData.BaseCenter.X;
        int dy = near.Y - house->AIData.BaseCenter.Y;
        if (dx * dx + dy * dy > 20 * 20)
            return false;
        result = Make_Cell(near.X + 1, near.Y + 1);
        return true;
    }
    return Base_Spot_Search(house, type, result, Spot_Score_Center, 0);
}

// ---- finishing pass (skirmish-ai): the defense chooser ----

// game.exe 0x0045EAA0 (run for every IsBaseDefense type when the rules are
// read; port: on demand): the primary weapon's Damage / (ROF * 0.025)
// times its warhead's Verses, capped at [AI] MaximumBaseDefenseValue:
// [0] anti-air (an AA projectile, against light armor), [1] anti-armor
// and [2] anti-infantry (an AG projectile, against medium and none).
// 0x00451710/60/B0 ask the building's type (its upgrades' values are not
// ported).
void Defense_Values(BuildingTypeClass const *type, int v[3])
{
    v[0] = v[1] = v[2] = 0;
    if (type == 0 || !type->IsBaseDefense)
        return;
    WeaponTypeClass const *w = type->Weapons[0].WeaponType;
    if (w == 0 || w->Warhead == 0 || w->Projectile == 0 || w->ROF == 0)
        return;
    int dps = Ftol_Int((double)w->Damage / ((double)w->ROF * 0.025));
    double cap = (double)AIRule.MaximumBaseDefenseValue;
    double const *verses = w->Warhead->Verses;
    if (w->Projectile->AA) {
        double x = (double)dps * verses[3];
        v[0] = Ftol_Int(cap < x ? cap : x);
    }
    if (w->Projectile->AG) {
        double x = (double)dps * verses[4];
        v[1] = Ftol_Int(cap < x ? cap : x);
        x = (double)dps * verses[0];
        v[2] = Ftol_Int(cap < x ? cap : x);
    }
}

// The 8-bit facing from the base centre to `cell` (0x004BA600, then the
// 16-bit direction's top byte rounded).
int Base_Facing8(HouseClass const *house, CellStruct const &cell)
{
    int dx = cell.X - house->AIData.BaseCenter.X;
    int dy = cell.Y - house->AIData.BaseCenter.Y;
    unsigned dir = (unsigned short)Dir_From_Rad(Fast_Atan2((double)-dy, (double)dx));
    return (int)(((dir >> 7) + 1) >> 1) & 0xFF;
}

// The defense coverage of category `cat` at `cell`: the values of the
// house's defenses within 6 cells (0x004F0FF0's map, summed here).
int Defense_Coverage(HouseClass const *house, int cat, CellStruct const &cell)
{
    int sum = 0;
    for (int i = 0; i < Buildings.Count(); i++) {
        BuildingClass const *b = Buildings[i];
        if (b->House != house || b->IsInLimbo || b->Type == 0 || !b->Type->IsBaseDefense)
            continue;
        CellStruct c = b->Get_Cell();
        int dx = c.X - cell.X;
        int dy = c.Y - cell.Y;
        if (dx * dx + dy * dy >= 36)
            continue;
        int v[3];
        Defense_Values(b->Type, v);
        sum += v[cat];
    }
    return sum;
}

struct DefenseScoreData {
    int Category;
    int Facing;
};

// game.exe 0x004F02E0 (the order for a defense): the base cell's index +
// (coverage * 0x80 + the angle between the chosen side and the cell's
// facing from the base centre) * 1000. The exe reads the coverage from
// its map over the base's bounding box (+0x15F44); the port sums it
// (Defense_Coverage).
int Spot_Score_Defense(HouseClass const *house, CellStruct const &cell, int index, void const *data)
{
    DefenseScoreData const *d = (DefenseScoreData const *)data;
    int diff = 0;
    if (d->Facing != -1) {
        diff = abs(d->Facing - Base_Facing8(house, cell));
        if (diff > 0x7F)
            diff = 0xFF - diff;
    }
    return index + (Defense_Coverage(house, d->Category, cell) * 0x80 + diff) * 1000;
}

// game.exe 0x004F03C0 with 0x004F02E0's order for a defense.
bool Find_Defense_Spot(HouseClass *house, BuildingTypeClass const *type, int cat, int facing, CellStruct &result)
{
    if (!house->AIData.HasBaseCenter)
        return false;
    DefenseScoreData data;
    data.Category = cat;
    data.Facing = facing;
    return Base_Spot_Search(house, type, result, Spot_Score_Defense, &data);
}

// game.exe 0x004F1190 (the defense for a -1 node; port without the wall
// cell list of its third argument): the side of the base (one of four
// from the base centre) whose defenses add up to the least; the category
// (anti-air, anti-armor, anti-infantry) furthest below a third of that
// side's total (all equal without defenses: anti-infantry); the
// candidates (0x004F1E50/1FF0/2190): the IsBaseDefense types the house's
// country may build with a value in that category, its tech level and
// their prerequisites among the house's buildings (another category when
// none); one drawn with Random_Ranged(1, total) weighted by value +
// 10000 / cost; its place from Find_Defense_Spot.
BuildingTypeClass *Choose_Defense(HouseClass *house, CellStruct &spot)
{
    int sums[4][3];
    memset(sums, 0, sizeof sums);
    static TypeList<BuildingTypeClass *> owned;
    owned.Clear();
    for (int i = 0; i < Buildings.Count(); i++) {
        BuildingClass const *b = Buildings[i];
        if (b->House != house || b->Type == 0)
            continue;
        if (!b->Type->IsBaseDefense)
            owned.Add(b->Type);
        CellStruct c = b->Get_Cell();
        if (c.X == house->AIData.BaseCenter.X && c.Y == house->AIData.BaseCenter.Y)
            continue;
        int v[3];
        Defense_Values(b->Type, v);
        if (v[0] + v[1] + v[2] <= 0)
            continue;
        int quadrant = ((Base_Facing8(house, c) >> 5) + 1) >> 1 & 3;
        for (int k = 0; k < 3; k++)
            sums[quadrant][k] += v[k];
    }
    int side = 0;
    int least = 999999;
    for (int q = 0; q < 4; q++) {
        int total = sums[q][0] + sums[q][1] + sums[q][2];
        if (total < least) {
            least = total;
            side = q;
        }
    }
    float need[3];
    for (int k = 0; k < 3; k++)
        need[k] = 0.33f - (least != 0 ? (float)sums[side][k] / (float)least : 0.0f);
    static TypeList<BuildingTypeClass *> lists[3];
    for (int k = 0; k < 3; k++)
        lists[k].Clear();
    for (int i = 0; i < BuildingTypeClass::Array.Count(); i++) {
        BuildingTypeClass *t = BuildingTypeClass::Array[i];
        if (!t->IsBaseDefense || !House_May_Own(house, t) || t->TechLevel > house->TechLevel
            || !Prerequisites_In(t, owned, owned.Count()))
            continue;
        int v[3];
        Defense_Values(t, v);
        for (int k = 0; k < 3; k++)
            if (v[k] > 0)
                lists[k].Add(t);
    }
    int cat;
    if (need[0] > need[1] && need[0] > need[2])
        cat = 0;
    else
        cat = need[1] > need[2] ? 1 : 2;
    if (lists[cat].Count() == 0) {
        if (lists[1].Count() > 0)
            cat = 1;
        else if (lists[2].Count() > 0)
            cat = 2;
        else if (lists[0].Count() > 0)
            cat = 0;
        else
            return 0;
    }
    BuildingTypeClass *pick = lists[cat][0];
    if (lists[cat].Count() > 1) {
        int total = 0;
        for (int i = 0; i < lists[cat].Count(); i++) {
            int v[3];
            Defense_Values(lists[cat][i], v);
            int cost = lists[cat][i]->Cost > 0 ? lists[cat][i]->Cost : 1;
            total += v[cat] + 10000 / cost;
        }
        pick = 0;
        if (total > 0) {
            int r = Scen.Random.Random_Ranged(1, total);
            int run = 0;
            for (int i = 0; i < lists[cat].Count() && pick == 0; i++) {
                int v[3];
                Defense_Values(lists[cat][i], v);
                int cost = lists[cat][i]->Cost > 0 ? lists[cat][i]->Cost : 1;
                run += v[cat] + 10000 / cost;
                if (r <= run)
                    pick = lists[cat][i];
            }
        }
        if (pick == 0)
            return 0;
    }
    if (!Find_Defense_Spot(house, pick, cat, side * 0x40, spot))
        return 0;
    if (AI_Verbose())
        RA2LogAlways("AIDEF frame %d house %d side %d category %d (%d candidates) %s at %d,%d", Frame,
                     house->ArrayIndex, side, cat, lists[cat].Count(), pick->ID, spot.X, spot.Y);
    return pick;
}
// ---- end ----

}  // namespace

// ---- AI base pass: the base area (docs/findings.md "AI base area") ----

namespace {

// game.exe 0x0047BFA0 (CellClass, inferred name Base_Neighbours): -1 when
// the cell is outside the house's base area, else a bit per direction
// whose neighbour is inside (0xFF: an inner cell).
int Cell_Base_Neighbours(CellClass const *cell, int house_index)
{
    unsigned bit = 1u << (house_index & 31);
    if ((cell->BaseOwners & bit) == 0)
        return -1;
    int mask = 0;
    for (int d = 0; d < 8; d++) {
        CellClass const *n = Map.Cell_Ptr(cell->MapCoords.X + BaseAdjacent[d].X, cell->MapCoords.Y + BaseAdjacent[d].Y);
        if (n != 0 && (n->BaseOwners & bit) != 0)
            mask |= 1 << d;
    }
    return mask;
}

// The edge cell list update of 0x004510D0 (`clear` false) and 0x004513B0
// (`clear` true) for one cell: an inner cell leaves the list, an edge
// cell joins it at the end; on unmarking a cell without marked
// neighbours leaves the area.
void Base_Cell_Update(HouseClass *house, int x, int y, bool clear)
{
    CellClass *cell = Map.Cell_Ptr(x, y);
    if (cell == 0)
        return;
    TypeList<CellStruct> &cells = house->AIData.BaseCells;
    CellStruct c = Make_Cell(x, y);
    int n = Cell_Base_Neighbours(cell, house->ArrayIndex);
    if (n == 0xFF) {
        cells.Remove(c);
    } else if (clear && n < 1) {
        cells.Remove(c);
        cell->BaseOwners &= ~(1u << (house->ArrayIndex & 31));
    } else if (n > 0) {
        if (cells.Index_Of(c) == -1)
            cells.Add(c);
    }
}

void Base_Area_Rect(BuildingClass const *building, int &x0, int &y0, int &x1, int &y1)
{
    int s = AIRule.AIBaseSpacing;
    int w;
    int h;
    Foundation_Size(building->Type->Foundation, w, h);
    CellStruct at = building->Get_Cell();
    x0 = at.X - s;
    y0 = at.Y - s;
    x1 = x0 + w + s * 2;
    y1 = y0 + h + s * 2;
}

}  // namespace

// game.exe 0x004527E0 (BuildingClass vtable +0x7C, inferred name
// Is_Undeployable): a building that undeploys into a unit and is not a
// construction yard stays out of the base area.
bool Base_Area_Excluded(BuildingClass const *building)
{
    return building->Type != 0 && building->Type->UndeploysInto != 0 && !building->Type->ConstructionYard;
}

// game.exe 0x004510D0 (BuildingClass, inferred name Mark_Base_Area): the
// foundation grown by AIBaseSpacing joins the house's base area (the
// house bit in CellClass +0xDC); then (`norecalc` false) the cells around
// it update the edge list. The bounding box (+0x5644) the exe keeps for
// the defense coverage map is not ported.
void Base_Area_Mark(BuildingClass *building, bool norecalc)
{
    HouseClass *house = building->House;
    if (house == 0 || building->Type == 0)
        return;
    int x0;
    int y0;
    int x1;
    int y1;
    Base_Area_Rect(building, x0, y0, x1, y1);
    unsigned bit = 1u << (house->ArrayIndex & 31);
    for (int x = x0; x < x1; x++) {
        for (int y = y0; y < y1; y++) {
            CellClass *cell = Map.Cell_Ptr(x, y);
            if (cell != 0)
                cell->BaseOwners |= bit;
        }
    }
    if (norecalc)
        return;
    for (int x = x0 - 1; x < x1 + 2; x++)
        for (int y = y0 - 1; y < y1 + 2; y++)
            Base_Cell_Update(house, x, y, false);
}

// game.exe 0x004513B0 (BuildingClass, inferred name Unmark_Base_Area):
// the building's area leaves the base area, the buildings nearby mark
// theirs again (without the list update), then the cells around update
// the edge list.
void Base_Area_Unmark(BuildingClass *building)
{
    HouseClass *house = building->House;
    if (house == 0 || building->Type == 0)
        return;
    int x0;
    int y0;
    int x1;
    int y1;
    Base_Area_Rect(building, x0, y0, x1, y1);
    unsigned bit = 1u << (house->ArrayIndex & 31);
    for (int x = x0; x < x1; x++) {
        for (int y = y0; y < y1; y++) {
            CellClass *cell = Map.Cell_Ptr(x, y);
            if (cell != 0)
                cell->BaseOwners &= ~bit;
        }
    }
    int s = AIRule.AIBaseSpacing;
    for (int x = x0 - s; x < x1 + s; x++) {
        for (int y = y0 - s; y < y1 + s; y++) {
            BuildingClass *other = Building_At(Make_Cell(x, y));
            if (other != 0 && other != building)
                Base_Area_Mark(other, true);
        }
    }
    for (int x = x0 - 1; x < x1 + 2; x++)
        for (int y = y0 - 1; y < y1 + 2; y++)
            Base_Cell_Update(house, x, y, true);
}

// game.exe 0x004E9660 (see House.h)
void HouseClass::AI_Building(void)
{
    if (AIData.BuildStructure != -1 || Construction_Yards(this) == 0)
        return;
    int index = Next_Buildable(-1);
    if (index < 0)
        return;
    TypeList<BaseNode> &nodes = AIData.Nodes;
    BuildingTypeClass *type = Building_Type(nodes[index].Type);
    // finishing pass (skirmish-ai): a naval node without water near the
    // base is dropped as well (port: the exe's naval placement fails and
    // the node would be bought again and again).
    CellStruct water;
    if (type != 0 && type->Naval && (!AIData.NodeLogic || !Find_Building_Spot(this, type, water))) {
        nodes.Delete(index);
        index = Next_Buildable(-1);
        if (index < 0)
            return;
    }
    if (nodes[index].Type == -3) {
        // 0x004F2350 (the AI's naval yard spot): not ported.
        nodes.Delete(index);
        return;
    }
    type = Building_Type(nodes[index].Type);
    bool tower = type != 0 && type == Rule.WallTower && nodes[index].Cell.X == 0 && nodes[index].Cell.Y == 0;
    if (nodes[index].Type == -1 || tower) {
        int r = Scen.Random.Random_Ranged(0, 99);
        // 0x004F5D30 (a wall tower in the base's wall): not ported, the
        // slot takes a defense.
        (void)r;
        // 0x004F1190 (finishing pass: Choose_Defense above).
        CellStruct spot;
        BuildingTypeClass *defense = Choose_Defense(this, spot);
        if (defense == 0) {
            nodes.Delete(index);
            if (tower && index < nodes.Count())
                nodes.Delete(index);
            return;
        }
        nodes[index].Type = Techno_Type_Index(defense);
        nodes[index].Cell = spot;
        type = defense;
    }
    if (nodes[index].Type == -2 || type == 0)
        return;
    // Short of power: a power plant first (not for the yard itself).
    if (Production.PowerOutput < Production.PowerDrain + type->Drain
        && !In_List(Rule.AIBuildings[RulesClass::AI_BUILD_CONST], type) && type->Drain > 0) {
        BuildingTypeClass *plant;
        if (Side == 0) {
            plant = Rule.GDIPowerPlant;
#if RA2_YURI
        } else if (Side == 2) {
            // Phase 9 m9.3: gamemd.exe 0x004FE3E0 (0x004FE7A0): Yuri's
            // house (HouseClass +0x1E8 side 2) takes ThirdPowerPlant=.
            plant = Rule.ThirdPowerPlant;
#endif
        } else {
            // The exe fills its list from the house's building
            // objects (house +0x68/+0x6C, count +0x78) and hands it to
            // 0x004EF740, which compares the entries with building
            // types: no entry ever matches, so the advanced plant is
            // only chosen when it has no prerequisites at all (the
            // reference builds NAPOWR after NATECH, seed 0x017E9022).
            static TypeList<BuildingTypeClass *> owned;
            owned.Clear();
            plant = Rule.NodAdvancedPower != 0 && Prerequisites_In(Rule.NodAdvancedPower, owned, 0)
                        ? Rule.NodAdvancedPower
                        : Rule.NodRegularPower;
        }
        if (plant != 0) {
            nodes.Insert(index, Make_Node(Techno_Type_Index(plant)));
            return;
        }
    }
    // The upgrade nodes (PowersUpToLevel, 0x004E9B88): not ported.
    AIData.BuildStructure = nodes[index].Type;
}

// ---- finishing pass (skirmish-ai): the AI's urgencies ----

// IHouse vtable +0x34 (Fire_Sale, RA1 HouseClass::Fire_Sale): every
// building of the house that stands is sold; the house's mode becomes 4
// (Expert_AI then repeats Fire_Sale and All_To_Hunt).
void AI_Fire_Sale(HouseClass *house)
{
    if (house->CurrentBuildingCount <= 0)
        return;
    int sold = 0;
    for (int i = Buildings.Count() - 1; i >= 0; i--) {
        BuildingClass *b = Buildings[i];
        if (b->House != house || !b->IsActive || b->IsInLimbo || b->Strength <= 0 || b->Mission == MISSION_SELLING)
            continue;
        b->Sell_Back(1);
        sold++;
    }
    house->AIData.AIMode = 4;
    static bool logged = false;
    if (sold > 0 && (AI_Verbose() || !logged)) {
        logged = true;
        RA2Log("m5.5: %s sells its base (fire sale, %d buildings, frame %d)", house->IniName, sold, Frame);
    }
}

// IHouse vtable +0x38 (All_To_Hunt): every unit, infantry and aircraft of
// the house hunts.
void AI_All_To_Hunt(HouseClass *house)
{
    for (int i = 0; i < Units.Count(); i++) {
        UnitClass *u = Units[i];
        if (u->House == house && !u->IsInLimbo && u->IsActive && u->Mission != MISSION_HUNT)
            u->Assign_Mission(MISSION_HUNT);
    }
    for (int i = 0; i < Infantry.Count(); i++) {
        InfantryClass *n = Infantry[i];
        if (n->House == house && !n->IsInLimbo && n->IsActive && n->Mission != MISSION_HUNT)
            n->Assign_Mission(MISSION_HUNT);
    }
    for (int i = 0; i < Aircraft.Count(); i++) {
        AircraftClass *a = Aircraft[i];
        if (a->House == house && !a->IsInLimbo && a->IsActive && a->Mission != MISSION_HUNT)
            a->Assign_Mission(MISSION_HUNT);
    }
}

// game.exe 0x004E90F0 (inferred name Raise_Money): the house cannot pay
// the refinery it needs (or, with a refinery, the `harvester`; that one
// becomes the chosen unit). From the last node to the first, the built node
// buildings are sold until the money and the refunds pay the refinery;
// then the chosen types are cleared and a refinery node goes in at the
// next buildable place, and AI_Building runs. No node left to build: all
// to hunt. (Port: the factories' running production is not abandoned;
// upgrades are not ported.)
void AI_Raise_Money(HouseClass *house, UnitTypeClass *harvester)
{
    BuildingTypeClass *refinery = First_Owned(house, Rule.AIBuildings[RulesClass::AI_BUILD_REFINERY]);
    if (refinery == 0 && harvester == 0) {
        AI_All_To_Hunt(house);
        return;
    }
    // With a refinery the harvester is what the money is for (0x004E9198).
    int cost = harvester != 0 ? Type_Cost_Of(harvester, house) : Type_Cost_Of(refinery, house);
    int pending = 0;
    TypeList<BaseNode> &nodes = house->AIData.Nodes;
    int sold = 0;
    for (int i = nodes.Count() - 1; i >= 0; i--) {
        if (house->Available_Money() + pending > cost)
            break;
        BuildingClass *b = house->Node_Building(i);
        if (b == 0 || b->Type == refinery || b->Mission == MISSION_SELLING)
            continue;
        pending += b->Refund_Amount();
        b->Sell_Back(1);
        sold++;
    }
    house->AIData.BuildStructure = -1;
    house->AIData.BuildUnit = -1;
    house->AIData.BuildInfantry = -1;
    house->AIData.BuildAircraft = -1;
    if (harvester != 0) {
        house->AIData.BuildUnit = Techno_Type_Index(harvester);
        return;
    }
    int index = house->Next_Buildable(-1);
    if (index == -1) {
        AI_All_To_Hunt(house);
        return;
    }
    if (nodes[index].Type != Techno_Type_Index(refinery))
        nodes.Insert(index, Make_Node(Techno_Type_Index(refinery)));
    static bool logged = false;
    if (AI_Verbose() || !logged) {
        logged = true;
        RA2Log("m5.5: %s raises money for a refinery (%d buildings sold, frame %d)", house->IniName, sold, Frame);
    }
    house->AI_Building();
}
// ---- end ----

// --- the AI's factories (game.exe 0x0044B480) ---

namespace {

struct AIFactoryStruct {
    BuildingClass *Building;
    FactoryClass *Factory;
    int RetryStart;
    int RetryLength;
};
TypeList<AIFactoryStruct> AIFactories;

int Find_AI_Factory(BuildingClass const *building)
{
    for (int i = 0; i < AIFactories.Count(); i++)
        if (AIFactories[i].Building == building)
            return i;
    return -1;
}

int Retry_Left(AIFactoryStruct const &f)
{
    if (f.RetryStart == -1)
        return f.RetryLength;
    int elapsed = Frame - f.RetryStart;
    return elapsed < f.RetryLength ? f.RetryLength - elapsed : 0;
}

// The house's choice of the kind cleared (0x004B97C0's AI part, the
// object leaving the factory 0x00440520).
void Clear_Choice(HouseClass *house, TechnoTypeClass const *type)
{
    switch (type->What_Am_I()) {
    case RTTI_INFANTRYTYPE:
        house->AIData.BuildInfantry = -1;
        break;
    case RTTI_UNITTYPE:
        house->AIData.BuildUnit = -1;
        break;
    case RTTI_AIRCRAFTTYPE:
        house->AIData.BuildAircraft = -1;
        break;
    case RTTI_BUILDINGTYPE:
        house->AIData.BuildStructure = -1;
        break;
    default:
        break;
    }
}

TechnoTypeClass *Type_Of_Choice(int rtti, int index)
{
    if (index < 0)
        return 0;
    switch (rtti) {
    case RTTI_UNITTYPE:
        return index < UnitTypeClass::Array.Count() ? UnitTypeClass::Array[index] : 0;
    case RTTI_INFANTRYTYPE:
        return index < InfantryTypeClass::Array.Count() ? InfantryTypeClass::Array[index] : 0;
    case RTTI_AIRCRAFTTYPE:
        return index < AircraftTypeClass::Array.Count() ? AircraftTypeClass::Array[index] : 0;
    case RTTI_BUILDINGTYPE:
        return index < BuildingTypeClass::Array.Count() ? BuildingTypeClass::Array[index] : 0;
    default:
        return 0;
    }
}

// Exit_Object's AI building case (0x00440520 case 6): the node's cell, or
// a spot found (0x004F03C0); 0 no place, 2 placed.
// game.exe 0x00458B10 (BuildingTypeClass, inferred name Can_Place_AI):
// the foundation cells at `cell`: 0 free, 1 only the house's (or its
// allies') units and infantry stand there (they are scattered, the
// placement is retried), 2 blocked (an overlay, terrain, another
// building, an enemy). The overlay exception for one Rules type (+0x78C)
// and the building upgrade case (CanUpgradeBuilding) are not ported.
int AI_Place_Check(HouseClass *house, BuildingTypeClass const *type, CellStruct const &cell)
{
    int width;
    int height;
    Foundation_Size(type->Foundation, width, height);
    bool scatter = false;
    for (int y = 0; y < height; y++) {
        for (int x = 0; x < width; x++) {
            CellClass *ptr = Map[Make_Cell(cell.X + x, cell.Y + y)];
            if (ptr == 0)
                continue;
            if (ptr->OverlayTypeIndex != -1)
                return 2;
            ObjectClass *o = ptr->OccupierPtr;
            if (o == 0)
                continue;
            RTTIType rtti = o->What_Am_I();
            if (rtti == RTTI_TERRAIN || rtti == RTTI_BUILDING) {
                if (AI_Verbose())
                    RA2Log("m5.5: node %d,%d: %s in the way", cell.X, cell.Y, o->Name());
                return 2;
            }
            if (rtti != RTTI_UNIT && rtti != RTTI_INFANTRY)
                continue;
            TechnoClass *t = (TechnoClass *)o;
            if (t->House == 0 || !t->House->Is_Ally(house)) {
                if (AI_Verbose())
                    RA2Log("m5.5: node %d,%d: %s of %s in the way", cell.X, cell.Y, o->Name(),
                        t->House != 0 ? t->House->IniName : "-");
                return 2;
            }
            scatter = true;
            // CellClass::ScatterContent (the cell's units move off).
            for (ObjectClass *n = o; n != 0; n = n->Next) {
                RTTIType r = n->What_Am_I();
                if (r == RTTI_UNIT || r == RTTI_INFANTRY)
                    static_cast<FootClass *>(n)->Scatter(true);
            }
        }
    }
    return scatter ? 1 : 0;
}

int Place_AI_Building(BuildingClass *factory_building, BuildingClass *object)
{
    HouseClass *house = factory_building->House;
    BuildingTypeClass *type = object->Type;
    house->AIData.BuildStructure = -1;
    int index = house->Next_Buildable(Techno_Type_Index(type));
    CellStruct cell;
    bool have = false;
    // game.exe 0x004417B2: in the campaign (Session.Type 0) 0x004F5320
    // accepts a base node's cell as it is; 0x00458B10 then says whether
    // the spot is free (0), taken by the house's own units for now
    // (1: they scatter, the factory retries after PlacementDelay) or
    // blocked (2: no placement). SOV03: Other3's beacon at the sold
    // battle lab's node.
    if (SessionType == 0 && index >= 0) {
        BaseNode &node = house->AIData.Nodes[index];
        if (node.Cell.X != 0 || node.Cell.Y != 0) {
            int check = AI_Place_Check(house, type, node.Cell);
            if (check == 1) {
                // 0x0042CB70: the node's attempts count up (a node is
                // dropped after Rules +0xC3C attempts in multiplayer
                // only, Session.Type != 0).
                node.Attempts++;
                return 1;
            }
            if (check == 2) {
                // 0x00441CCA: a wall or gate node is removed; any other
                // node at this cell (every node of the house with the
                // same cell) goes back to 0,0, so the next one is put
                // wherever 0x004F03C0 finds room. The factory gives up.
                CellStruct blocked = node.Cell;
                if (AI_Verbose())
                    RA2Log("m5.5: %s's %s node %d,%d blocked", house->IniName, object->Name(), blocked.X, blocked.Y);
                BuildingTypeClass const *ntype = (node.Type >= 0 && node.Type < BuildingTypeClass::Array.Count())
                    ? BuildingTypeClass::Array[node.Type] : 0;
                if (ntype != 0 && (ntype->Wall || ntype->Gate)) {
                    house->AIData.Nodes.Delete(index);
                } else {
                    for (int i = 0; i < house->AIData.Nodes.Count(); i++) {
                        BaseNode &n = house->AIData.Nodes[i];
                        if (n.Cell.X == blocked.X && n.Cell.Y == blocked.Y) {
                            n.Cell.X = 0;
                            n.Cell.Y = 0;
                        }
                    }
                }
                return 0;
            }
            cell = node.Cell;
            have = true;
        }
    }
    if (have) {
    } else if (index >= 0) {
        BaseNode &node = house->AIData.Nodes[index];
        if (node.Cell.X != 0 || node.Cell.Y != 0) {
            cell = node.Cell;
            have = Building_Type_Fits(type, cell);
        }
        if (!have) {
            have = Find_Building_Spot(house, type, cell);
            if (have)
                node.Cell = cell;
        }
    } else {
        have = Find_Building_Spot(house, type, cell);
    }
    if (!have)
        return 0;
    if (!object->Unlimbo(Cell_Coord(cell), 0)) {
        if (AI_Verbose())
            RA2Log("m5.5: %s's %s cannot be placed at %d,%d", house->IniName, object->Name(), cell.X, cell.Y);
        return 0;
    }
    house->LastBuiltBuilding = Techno_Type_Index(type);
    // The house's first placement always (phase5-ai waits for it), the
    // rest with RA2_AI_LOG.
    static unsigned char placed[32];
    int h = house->ArrayIndex & 31;
    if (AI_Verbose() || placed[h] == 0)
        RA2Log("m5.5: AI %s places %s at %d,%d (frame %d)", house->IniName, object->Name(), cell.X, cell.Y, Frame);
    placed[h] = 1;
    return 2;
}

}  // namespace

// game.exe 0x0044B480 (see HouseAI.h)
void AI_Building_Factory_AI(BuildingClass *building)
{
    HouseClass *house = building->House;
    if (house == 0 || building->Type == 0 || building->IsInLimbo)
        return;
    int slot = Find_AI_Factory(building);
    if (slot >= 0) {
        AIFactoryStruct &f = AIFactories[slot];
        if (f.Factory->Is_Done() && Retry_Left(f) == 0) {
            TechnoClass *object = f.Factory->Object;
            TechnoTypeClass const *type = object->Techno_Type_Class();
            int result;
            if (type->What_Am_I() == RTTI_BUILDINGTYPE)
                result = Place_AI_Building(building, (BuildingClass *)object);
            else
                result = building->Exit_Object(object) != 0 ? 2 : 0;
            if (result == 0) {
                Clear_Choice(house, type);
                f.Factory->Abandon();
                delete f.Factory;
                AIFactories.Delete(slot);
                return;
            }
            if (result == 1) {
                f.RetryStart = Frame;
                f.RetryLength = Ftol_Int(AIRule.PlacementDelay * 900.0);
            } else {
                // 0x004E6F10 (Just_Built) for the counts; the factory gone.
                Clear_Choice(house, type);
                switch (type->What_Am_I()) {
                case RTTI_UNITTYPE:
                    house->LastBuiltUnit = Techno_Type_Index(type);
                    break;
                case RTTI_INFANTRYTYPE:
                    house->LastBuiltInfantry = Techno_Type_Index(type);
                    break;
                case RTTI_AIRCRAFTTYPE:
                    house->LastBuiltAircraft = Techno_Type_Index(type);
                    break;
                default:
                    break;
                }
                f.Factory->Completed();
                delete f.Factory;
                AIFactories.Delete(slot);
                return;
            }
        }
    }
    if (!house->ProductionStarted || Is_Human_Inline(house))
        return;
    if (building->Mission == MISSION_CONSTRUCTION || building->Mission == MISSION_SELLING)
        return;
    int kind = building->Type->FactoryType;
    if (kind == 0)
        return;
    slot = Find_AI_Factory(building);
    if (slot < 0) {
        if (house->Available_Money() < 11)
            return;
        TechnoTypeClass *type = Type_Of_Choice(kind, house->Suggest_New_Object(kind));
        if (type == 0)
            return;
        if (kind == RTTI_UNITTYPE && building->Type->Naval != type->Naval)
            return;
        // Not a building another of the house's factories already makes.
        for (int i = 0; i < AIFactories.Count(); i++)
            if (AIFactories[i].Factory->House == house && AIFactories[i].Factory->Object != 0
                && AIFactories[i].Factory->Object->Techno_Type_Class() == type
                && kind == RTTI_BUILDINGTYPE)
                return;
        FactoryClass *factory = new FactoryClass();
        if (!factory->Demand_Production(type, house, false)) {
            delete factory;
            return;
        }
        AIFactoryStruct f;
        f.Building = building;
        f.Factory = factory;
        f.RetryStart = -1;
        f.RetryLength = 0;
        AIFactories.Add(f);
        factory->Start();
        if (AI_Verbose())
            RA2Log("AINEW frame %d %s house %d (%s)", Frame, type->ID, house->ArrayIndex, building->Type->ID);
        return;
    }
    AIFactoryStruct &f = AIFactories[slot];
    if (Retry_Left(f) != 0)
        return;
    if (f.Factory->Rate != 0 && !f.Factory->IsSuspended)
        return;
    if (f.Factory->Is_Done())
        return;
    // Halted (short of money long enough, or suspended): given up.
    if (f.Factory->Object != 0)
        Clear_Choice(house, f.Factory->Object->Techno_Type_Class());
    f.Factory->Abandon();
    delete f.Factory;
    AIFactories.Delete(slot);
}

void AI_Building_Factory_Removed(BuildingClass *building)
{
    int slot = Find_AI_Factory(building);
    if (slot < 0)
        return;
    AIFactoryStruct &f = AIFactories[slot];
    if (f.Factory->Object != 0 && f.Factory->House != 0)
        Clear_Choice(f.Factory->House, f.Factory->Object->Techno_Type_Class());
    f.Factory->Abandon();
    delete f.Factory;
    AIFactories.Delete(slot);
}

// Phase 7 m7.4 (port): the scenario clear drops the AI's factories before
// the objects go (a factory's limbo object is in Units/Infantry/...; once
// deleted there, the factory removal on the building's delete reached the
// dangling object: ALL04 -> ALL05, the campaign AI building its base
// nodes). Abandon deletes the limbo object while it is still valid.
void AI_Factories_Clear(void)
{
    while (AIFactories.Count() > 0) {
        int slot = AIFactories.Count() - 1;
        FactoryClass *factory = AIFactories[slot].Factory;
        AIFactories.Delete(slot);
        if (factory != 0) {
            factory->Abandon();
            delete factory;
        }
    }
}

// --- the AI's MCV ---

// game.exe 0x006FB100 / 0x00704440's house test (see HouseAI.h)
bool AI_House_Deploys_Base(HouseClass const *house, bool hunt)
{
    if (house == 0 || !house->AIData.AutoBaseBuilding)
        return false;
    if (hunt)
        return Construction_Yards(house) == 0;
    return !house->Is_Human();
}

namespace {

// 0x00AD04E8: the 36 cells the MCV tries when it cannot deploy where it
// stands (x, y).
signed char const DeployOffsets[36][2] = {
    {0, -1}, {0, -2}, {1, -2}, {-1, -2}, {0, -3}, {1, -3}, {-1, -3}, {2, -3}, {-2, -3},
    {0, -4}, {1, -4}, {-1, -4}, {2, -4}, {-2, -4}, {0, 1}, {0, 2}, {1, 2}, {-1, 2},
    {0, 3}, {1, 3}, {-1, 3}, {2, 3}, {-2, 3}, {0, 4}, {1, 4}, {-1, 4}, {2, 4},
    {-2, 4}, {-1, 0}, {-2, 0}, {-3, 0}, {-4, 0}, {1, 0}, {2, 0}, {3, 0}, {4, 0}};

// game.exe 0x006FD930 (inferred name Deploy_Spot_Check): true when the
// DeploysInto building fits at the unit's cell (-1, -1); otherwise the
// unit moves to the first of the 36 cells where it fits. The yard's
// base search (house +0x139) and the scatter when nothing fits are not
// ported.
bool Deploy_Spot_Check(UnitClass *unit)
{
    BuildingTypeClass const *type = unit->Type->DeploysInto;
    if (type == 0)
        return true;
    unit->Mark(MARK_UP);
    if (unit->Destination == 0) {
        CellStruct here = unit->Get_Cell();
        if (Building_Type_Fits(type, Make_Cell(here.X - 1, here.Y - 1))) {
            unit->Mark(MARK_DOWN);
            return true;
        }
        for (int i = 0; i < 36; i++) {
            CellStruct c = Make_Cell(here.X + DeployOffsets[i][0], here.Y + DeployOffsets[i][1]);
            if (Building_Type_Fits(type, Make_Cell(c.X - 1, c.Y - 1))) {
                unit->Assign_Destination_Cell(c, true);
                break;
            }
        }
    }
    unit->Mark(MARK_DOWN);
    return false;
}

}  // namespace

// game.exe 0x00702F60 (the DeploysInto part; see HouseAI.h)
int AI_MCV_Mission_Hunt(UnitClass *unit)
{
    BuildingTypeClass const *deploys = unit->Type != 0 ? unit->Type->DeploysInto : 0;
    if (deploys == 0)
        return -1;
    if (!In_List(Rule.AIBuildings[RulesClass::AI_BUILD_CONST], deploys)
        && (unit->House == 0 || !unit->House->Is_Human()))
        return -1;
    if (unit->Status == 0) {
        if (Deploy_Spot_Check(unit) && unit->Try_To_Deploy())
            unit->Status = 1;
    } else if (unit->Status == 1 && !unit->IsDeploying) {
        unit->Status = 0;
    }
    int delay = unit->Control().Normal_Delay();
    return Scen.Random.Random_Ranged(0, 2) + delay;
}

// MapClass::NearByLocation (0x0056DC20 / 0x005502E0), simplified (see
// HouseAI.h): the nearest cell (rings around `start`) whose 4x4 area
// exists and holds no object, then (+1, +1).
bool AI_Near_Free_Cell(CellStruct const &start, int speed, CellStruct &found)
{
    bool have = false;
    for (int ring = 0; ring <= 16 && !have; ring++) {
        for (int dy = -ring; dy <= ring && !have; dy++) {
            for (int dx = -ring; dx <= ring && !have; dx++) {
                if (abs(dx) != ring && abs(dy) != ring)
                    continue;
                bool ok = true;
                for (int y = 0; y < 4 && ok; y++) {
                    for (int x = 0; x < 4 && ok; x++) {
                        CellClass *c = Map.Cell_Ptr(start.X + dx + x, start.Y + dy + y);
                        ok = c != 0 && c->OccupierPtr == 0
                             && (speed < 0 || Rule.Land_Speed(c->LandType, speed) > 0.0f);
                    }
                }
                if (ok) {
                    found = Make_Cell(start.X + dx + 1, start.Y + dy + 1);
                    have = true;
                }
            }
        }
    }
    return have;
}

namespace {

// game.exe 0x004F6310 (inferred name Gather_Units): the house's units and
// infantry (not its MCVs) move next to the base (AI_Near_Free_Cell from
// the start cell).
void Gather_Units(HouseClass *house)
{
    CellStruct found;
    bool have = AI_Near_Free_Cell(Coord_Cell(house->StartCoord), -1, found);
    RA2Log("m5.5: %s gathers its units at %d,%d (%s)", house->IniName, have ? found.X : -1, have ? found.Y : -1,
           have ? "found" : "no spot");
    if (!have)
        return;
    for (int i = 0; i < Units.Count(); i++) {
        UnitClass *u = Units[i];
        if (u->House != house || u->IsInLimbo || u->Type == 0)
            continue;
        if (u->Type->DeploysInto != 0 && u->Type->DeploysInto->ConstructionYard)
            continue;
        u->Assign_Destination_Cell(found, true);
        u->Set_Archive_Target(0);
        u->Queue_Mission(MISSION_MOVE, false);
        u->Commence();  // finishing pass: the exe's unit commences it this frame (its locomotor does not move yet)
    }
    for (int i = 0; i < Infantry.Count(); i++) {
        InfantryClass *n = Infantry[i];
        if (n->House != house || n->IsInLimbo)
            continue;
        n->Assign_Destination_Cell(found, true);
        n->Set_Archive_Target(0);
        n->Queue_Mission(MISSION_MOVE, false);
        n->Commence();  // finishing pass: as above
    }
}

}  // namespace

// game.exe 0x006FDFC0's computer house part and 0x004EF5A0 (see
// HouseAI.h)
void AI_Base_Deployed(HouseClass *house, BuildingClass *yard)
{
    if (house == 0 || yard == 0 || Is_Human_Inline(house) || yard->Type == 0 || !yard->Type->ConstructionYard
        || SessionType == 0)
        return;
    CellStruct cell = yard->Get_Cell();
    house->StartCoord = Make_Coord(cell.X * 256 + 128, cell.Y * 256 + 128, 0);
    // 0x004EC5E0 (the AIs' alliance option): not ported.
    if (house->AIData.Nodes.Count() == 0) {
        int saved = ScenarioLoading;
        ScenarioLoading = 0;
        house->Plan_Base();
        ScenarioLoading = saved;
    }
    if (house->AIData.Nodes.Count() > 0)
        house->AIData.Nodes[0].Cell = cell;
    house->AIData.BaseCenter = cell;
    house->AIData.HasBaseCenter = true;
    house->ProductionStarted = true;
    house->AITriggersActive = true;
    house->AIData.AutoBaseBuilding = true;
    Gather_Units(house);
}
