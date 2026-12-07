// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// TEST HARNESS (port only, not game.exe code; Phase 5 campaign pass). A
// scripted player for the campaign playthroughs: the player's orders go
// into the event queue as from the mouse and the sidebar (MEGAMISSION
// through Player_Assign_Mission, DEPLOY, PRODUCE, PLACE), between frames,
// so they run through the real logic path. Off unless RA2_PLAY names a
// play file (a path the C library opens; the host script's `env`).
//
// One command per line ('#' comments), run in order; a waiting command
// holds the rest:
//   at F                     wait for game frame F
//   after N                  wait N frames
//   wait_trigger NAME [N]    wait until trigger NAME (its Name= text, up
//                            to the end of the line or the frame limit N
//                            given as "| N") has fired
//   wait_gone SEL            wait until no object matches SEL
//   wait_fewer SEL N         wait until fewer than N objects match SEL
//   wait_near SEL X Y R      wait until an object of SEL is within R
//                            cells of X,Y
//   select SEL               the selection: the player's objects matching
//                            ("count=N": the first N of them)
//   move X Y                 the selection moves to cell X,Y
//   attack X Y               the selection attacks the object at X,Y (or the
//                            wall overlay there)
//   destroy SEL              blow up every match (a test shortcut)
//   attack_all SEL           each selected object attacks the nearest
//                            object matching SEL (enemies included)
//   fight SEL [| N]          attack_all, repeated every 30 frames for the
//                            selected objects without a target, until no
//                            object matches SEL (or N frames passed: logged,
//                            the play goes on)
//   capture X Y / enter X Y  the selection enters the building at X,Y
//   sabotage X Y             the selection plants C4 on the building at X,Y
//   guard X Y                area guard at X,Y
//   deploy                   DEPLOY event per selected object
//   produce TYPE             PRODUCE event for the player
//   place X Y                the finished building at the first free cell
//                            spiralling out from X,Y
//   dump [SEL]               log the objects (house, type, cell, mission,
//                            strength)
//   log TEXT
// SEL: "TYPE[,TYPE..]|*" optionally followed by "@X,Y,R" (within R cells)
// and "house=N" (HouseClass ArrayIndex) or "country=N" (the house of
// country N, as the trigger events count) (default: the player's (and the
// PlayerControl houses'; "house=player" names them for the waits) for the
// selection, any house for waits and attack_all).
// Log lines: "Campaign play: ...".

#include "FileNames.h"
#include "CampaignPlay.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "Aircraft.h"
#include "Building.h"
#include "Ccfile.h"
#include "Ccini.h"
#include "Cell.h"
#include "Event.h"
#include "Externs.h"
#include "Factory.h"
#include "Foot.h"
#include "House.h"
#include "Infantry.h"
#include "Map.h"
#include "Mouse.h"
#include "Production.h"
#include "Rules.h"
#include "Scenario.h"
#include "Script.h"
#include "Team.h"
#include "Trigger.h"
#include "Type.h"
#include "Unit.h"
#include "ra2_platform.h"

namespace {

enum { MAX_SELECTED = 64, MAX_FIRED = 256 };

FILE *Play = 0;
bool Opened = false;
bool Finished = false;
int WaitUntil = -1;        // "at" / "after"
char WaitTrigger[64];      // "wait_trigger"
int WaitLimit = -1;
char WaitSel[160];         // "wait_gone" / "wait_near"
int WaitKind = 0;          // 1 gone, 2 near
int WaitX = 0, WaitY = 0, WaitR = 0;
TechnoClass *Selected[MAX_SELECTED];
int SelectedCount = 0;
char Fired[MAX_FIRED][48];
int FiredCount = 0;

struct Selector {
    char Types[8][24];
    int TypeCount;
    bool Any;
    bool Near;
    int X, Y, R;
    int House;  // -1 any, -2 the player
};

void Parse_Selector(char const *text, Selector &sel, int house_default)
{
    memset(&sel, 0, sizeof sel);
    sel.House = house_default;
    // The first word: the type list (up to an '@'), or "*".
    char word[160];
    word[0] = 0;
    sscanf(text, "%159s", word);
    char *at = strchr(word, '@');
    if (at != 0)
        *at = 0;
    if (word[0] == 0 || strcmp(word, "*") == 0 || strncmp(word, "house=", 6) == 0
        || strncmp(word, "country=", 8) == 0) {
        sel.Any = true;
    } else {
        char *p = word;
        while (*p != 0 && sel.TypeCount < 8) {
            char *comma = strchr(p, ',');
            if (comma != 0)
                *comma = 0;
            strncpy(sel.Types[sel.TypeCount++], p, 23);
            if (comma == 0)
                break;
            p = comma + 1;
        }
    }
    char const *house = strstr(text, "house=");
    if (house != 0)
        sel.House = strncmp(house + 6, "player", 6) == 0 ? -2 : atoi(house + 6);  // Phase 7: house=player
    // Phase 7: country=N, the house of country N as the trigger events name
    // it (House_By_Country); none: matches nothing.
    char const *country = strstr(text, "country=");
    if (country != 0) {
        HouseClass *h = House_By_Country(atoi(country + 8));
        sel.House = h != 0 ? h->ArrayIndex : 9999;
    }
    char const *near = strchr(text, '@');
    if (near != 0 && sscanf(near + 1, "%d,%d,%d", &sel.X, &sel.Y, &sel.R) == 3)
        sel.Near = true;
}

int Distance_Cells(CellStruct const &a, int x, int y)
{
    int dx = abs(a.X - x), dy = abs(a.Y - y);
    return dx > dy ? dx : dy;
}

bool Matches(TechnoClass *techno, Selector const &sel)
{
    if (techno == 0 || !techno->IsActive || techno->IsInLimbo || techno->Strength <= 0)
        return false;
    // The player's objects: also those of a house the player controls
    // (PlayerControl=yes; ALL05's Tanya House and Spies House).
    if (sel.House == -2 && techno->House != PlayerPtr && (techno->House == 0 || !techno->House->IsPlayerControl))
        return false;
    if (sel.House >= 0 && (techno->House == 0 || techno->House->ArrayIndex != sel.House))
        return false;
    if (!sel.Any) {
        TechnoTypeClass const *type = techno->Techno_Type_Class();
        bool found = false;
        for (int i = 0; i < sel.TypeCount && !found; i++)
            found = type != 0 && strcmp(type->ID, sel.Types[i]) == 0;
        if (!found)
            return false;
    }
    if (sel.Near && Distance_Cells(techno->Get_Cell(), sel.X, sel.Y) > sel.R)
        return false;
    return true;
}

// Every techno: buildings, units, infantry, aircraft.
template <class T>
int Collect(TypeList<T *> &list, Selector const &sel, TechnoClass **out, int count, int max)
{
    for (int i = 0; i < list.Count() && count < max; i++)
        if (Matches(list[i], sel))
            out[count++] = list[i];
    return count;
}

int Find(Selector const &sel, TechnoClass **out, int max)
{
    int count = 0;
    count = Collect(Infantry, sel, out, count, max);
    count = Collect(Units, sel, out, count, max);
    count = Collect(Aircraft, sel, out, count, max);
    count = Collect(Buildings, sel, out, count, max);
    return count;
}

void Dump_One(TechnoClass *t)
{
    TechnoTypeClass const *type = t->Techno_Type_Class();
    CellStruct cell = t->Get_Cell();
    // The target (Phase 7 m7.4): its RTTI and unique ID, 0 none.
    long tar = 0;
    int tar_rtti = 0;
    if (t->TarCom != 0) {
        tar_rtti = (int)t->TarCom->What_Am_I();
        if (Is_Object_RTTI(t->TarCom->What_Am_I()))
            tar = static_cast<ObjectClass *>(t->TarCom)->UniqueID;
    }
    RA2LogAlways("Campaign play: frame %d obj %s id %ld house %d (%s) at %d,%d mission %d strength %d target %d/%ld%s",
                 Frame, type != 0 ? type->ID : "?", t->UniqueID, t->House != 0 ? t->House->ArrayIndex : -1,
                 t->House != 0 ? t->House->IniName : "?", cell.X, cell.Y, (int)t->Get_Mission(), t->Strength,
                 tar_rtti, tar, t->IsInLimbo ? " limbo" : "");
}

ObjectClass *Object_At(int x, int y)
{
    CellClass *cell = Map[Make_Cell(x, y)];
    if (cell == 0)
        return 0;
    for (ObjectClass *o = cell->OccupierPtr; o != 0; o = o->Next)
        if (o->Is_Techno() && o->Strength > 0)
            return o;
    return 0;
}

BuildingClass *Pending(void)
{
    if (PlayerPtr == 0)
        return 0;
    FactoryClass *factories[2] = {PlayerPtr->Production.BuildingFactory, PlayerPtr->Production.DefenseFactory};
    for (int i = 0; i < 2; i++)
        if (factories[i] != 0 && factories[i]->Is_Done() && factories[i]->Object != 0
            && factories[i]->Object->What_Am_I() == RTTI_BUILDING)
            return (BuildingClass *)factories[i]->Object;
    return 0;
}

TechnoTypeClass *Type_By_Name(char const *name, int &rtti)
{
    static int const kinds[4] = {RTTI_BUILDINGTYPE, RTTI_INFANTRYTYPE, RTTI_UNITTYPE, RTTI_AIRCRAFTTYPE};
    for (int k = 0; k < 4; k++) {
        int count = kinds[k] == RTTI_BUILDINGTYPE ? BuildingTypeClass::Array.Count()
                  : kinds[k] == RTTI_INFANTRYTYPE ? InfantryTypeClass::Array.Count()
                  : kinds[k] == RTTI_UNITTYPE     ? UnitTypeClass::Array.Count()
                                                  : AircraftTypeClass::Array.Count();
        for (int id = 0; id < count; id++) {
            TechnoTypeClass *type = Techno_Type_Of(kinds[k], id);
            if (type != 0 && strcmp(type->ID, name) == 0) {
                rtti = kinds[k];
                return type;
            }
        }
    }
    return 0;
}

void Order(MissionType mission, AbstractClass *target, AbstractClass *destination, char const *what)
{
    int given = 0;
    for (int i = 0; i < SelectedCount; i++) {
        TechnoClass *t = Selected[i];
        if (t == 0 || !t->IsActive || t->IsInLimbo || t->Strength <= 0)
            continue;
        t->Player_Assign_Mission(mission, target, destination, 0);
        given++;
    }
    RA2LogAlways("Campaign play: frame %d %s, %d objects", Frame, what, given);
}

BuildingClass *Pending(void);

// attack_all / fight: each selected object (fight: only those without a
// target) attacks the nearest of `targets`.
int Attack_Nearest(TechnoClass **targets, int count, bool idle_only)
{
    int given = 0;
    for (int i = 0; i < SelectedCount && count > 0; i++) {
        TechnoClass *t = Selected[i];
        if (t == 0 || !t->IsActive || t->IsInLimbo || t->Strength <= 0)
            continue;
        if (idle_only && t->TarCom != 0)
            continue;
        CellStruct at = t->Get_Cell();
        TechnoClass *best = 0;
        int best_d = 0x7FFFFFFF;
        for (int k = 0; k < count; k++) {
            int d = Distance_Cells(targets[k]->Get_Cell(), at.X, at.Y);
            if (d < best_d) {
                best_d = d;
                best = targets[k];
            }
        }
        t->Player_Assign_Mission(MISSION_ATTACK, best, 0, 0);
        given++;
    }
    return given;
}

bool Waiting(void)
{
    if (WaitUntil >= 0) {
        if (Frame < WaitUntil)
            return true;
        WaitUntil = -1;
    }
    if (WaitTrigger[0] != 0) {
        for (int i = 0; i < FiredCount; i++)
            if (strcmp(Fired[i], WaitTrigger) == 0) {
                RA2LogAlways("Campaign play: frame %d trigger \"%s\" fired", Frame, WaitTrigger);
                WaitTrigger[0] = 0;
                return false;
            }
        if (WaitLimit >= 0 && Frame >= WaitLimit) {
            RA2LogAlways("Campaign play: FAIL frame %d: trigger \"%s\" did not fire", Frame, WaitTrigger);
            WaitTrigger[0] = 0;
            Finished = true;  // a failed wait ends the play (no later milestone logs)
            return false;
        }
        return true;
    }
    if (WaitKind != 0) {
        Selector sel;
        Parse_Selector(WaitSel, sel, -1);
        static TechnoClass *found[512];
        int n = WaitKind == 4 ? 0 : Find(sel, found, 512);
        bool done = false;
        if (WaitKind == 5) {
            // fight: the selection's survivors without a target get the
            // nearest match every 30 frames.
            done = n == 0;
            if (!done && Frame % 30 == 0)
                Attack_Nearest(found, n, true);
            if (!done && WaitLimit >= 0 && Frame >= WaitLimit) {
                RA2LogAlways("Campaign play: frame %d fight: %s (%d left, frame limit)", Frame, WaitSel, n);
                WaitKind = 0;
                return false;
            }
        } else if (WaitKind == 1)
            done = n == 0;
        else if (WaitKind == 3)
            done = n >= WaitR;
        else if (WaitKind == 6)
            done = n < WaitR;
        else if (WaitKind == 4)
            done = Pending() != 0;
        else
            for (int i = 0; i < n && !done; i++)
                done = Distance_Cells(found[i]->Get_Cell(), WaitX, WaitY) <= WaitR;
        if (!done && (WaitLimit < 0 || Frame < WaitLimit))
            return true;
        static char const *const names[7] = {"", "gone:", "near:", "count:", "ready:", "fight:", "fewer:"};
        RA2LogAlways("Campaign play: frame %d %s %s (%d)%s", Frame, names[WaitKind], WaitSel, n,
                     done ? "" : " (FAIL: frame limit)");
        WaitKind = 0;
        if (!done)
            Finished = true;
    }
    return false;
}

void Run_Line(char *line)
{
    char command[24] = "", rest[400] = "";
    if (sscanf(line, "%23s %399[^\r\n]", command, rest) < 1 || command[0] == '#')
        return;
    int x = 0, y = 0, n = 0;
    if (strcmp(command, "at") == 0) {
        WaitUntil = atoi(rest);
    } else if (strcmp(command, "after") == 0) {
        WaitUntil = Frame + atoi(rest);
    } else if (strcmp(command, "wait_trigger") == 0) {
        char *bar = strchr(rest, '|');
        WaitLimit = -1;
        if (bar != 0) {
            WaitLimit = Frame + atoi(bar + 1);
            *bar = 0;
        }
        int len = (int)strlen(rest);
        while (len > 0 && (rest[len - 1] == ' ' || rest[len - 1] == '\t'))
            rest[--len] = 0;
        strncpy(WaitTrigger, rest, sizeof WaitTrigger - 1);
    } else if (strcmp(command, "wait_gone") == 0 || strcmp(command, "wait_near") == 0
               || strcmp(command, "wait_count") == 0 || strcmp(command, "wait_ready") == 0
               || strcmp(command, "fight") == 0 || strcmp(command, "wait_fewer") == 0) {
        WaitKind = command[0] == 'f' ? 5 : command[5] == 'g' ? 1 : command[5] == 'n' ? 2 : command[5] == 'c' ? 3
                 : command[5] == 'f' ? 6 : 4;
        WaitLimit = -1;
        char *bar = strchr(rest, '|');
        if (bar != 0) {
            WaitLimit = Frame + atoi(bar + 1);
            *bar = 0;
        }
        if (WaitKind == 3 || WaitKind == 6) {
            // "SEL N": the last number.
            char *p = rest + strlen(rest);
            while (p > rest && p[-1] == ' ')
                *--p = 0;
            while (p > rest && p[-1] != ' ')
                p--;
            WaitR = atoi(p);
            *p = 0;
        }
        if (WaitKind == 2) {
            // "SEL X Y R": the last three numbers.
            char *p = rest + strlen(rest);
            for (int k = 0; k < 3 && p > rest; k++) {
                while (p > rest && p[-1] == ' ')
                    *--p = 0;
                while (p > rest && p[-1] != ' ')
                    p--;
                int v = atoi(p);
                if (k == 0) WaitR = v; else if (k == 1) WaitY = v; else WaitX = v;
                *p = 0;
            }
        }
        strncpy(WaitSel, rest, sizeof WaitSel - 1);
    } else if (strcmp(command, "select") == 0) {
        Selector sel;
        Parse_Selector(rest, sel, -2);
        SelectedCount = Find(sel, Selected, MAX_SELECTED);
        // "count=N": the first N matches only (one of ALL05's spies).
        char const *count = strstr(rest, "count=");
        if (count != 0 && atoi(count + 6) >= 0 && atoi(count + 6) < SelectedCount)
            SelectedCount = atoi(count + 6);
        RA2LogAlways("Campaign play: frame %d selected %d (%s)", Frame, SelectedCount, rest);
    } else if (strcmp(command, "move") == 0 && sscanf(rest, "%d %d", &x, &y) == 2) {
        Order(MISSION_MOVE, 0, Map[Make_Cell(x, y)], "move");
    } else if (strcmp(command, "guard") == 0 && sscanf(rest, "%d %d", &x, &y) == 2) {
        Order(MISSION_AREA_GUARD, 0, Map[Make_Cell(x, y)], "guard");
    } else if ((strcmp(command, "attack") == 0 || strcmp(command, "capture") == 0
                || strcmp(command, "enter") == 0 || strcmp(command, "sabotage") == 0)
               && sscanf(rest, "%d %d", &x, &y) == 2) {
        ObjectClass *target = Object_At(x, y);
        if (target == 0 && command[0] == 'a' && command[1] == 't') {
            // Phase 7 m7.4: a wall overlay cell is a target as well (the
            // player's force-fire on a wall; ALL05's prison fence).
            CellClass *cell = Map[Make_Cell(x, y)];
            if (cell != 0 && cell->OverlayTypeIndex != -1
                && cell->OverlayTypeIndex < OverlayTypeClass::Array.Count()
                && OverlayTypeClass::Array[cell->OverlayTypeIndex]->Wall) {
                Order(MISSION_ATTACK, cell, 0, "attack (wall)");
                return;
            }
        }
        if (target == 0) {
            RA2LogAlways("Campaign play: frame %d %s: nothing at %d,%d", Frame, command, x, y);
            return;
        }
        if (command[0] == 'a')
            Order(MISSION_ATTACK, target, 0, "attack");
        else if (command[0] == 's')
            Order(MISSION_SABOTAGE, 0, target, command);  // ACTION_SABOTAGE: C4 (Tanya)
        else
            Order(command[0] == 'c' ? MISSION_CAPTURE : MISSION_ENTER, 0, target, command);
    } else if (strcmp(command, "attack_all") == 0) {
        Selector sel;
        Parse_Selector(rest, sel, -1);
        static TechnoClass *targets[512];
        int count = Find(sel, targets, 512);
        int given = Attack_Nearest(targets, count, false);
        RA2LogAlways("Campaign play: frame %d attack_all %s: %d orders, %d targets", Frame, rest, given, count);
    } else if (strcmp(command, "destroy") == 0) {
        // "destroy SEL": every match blown up as HouseClass::Blowup_All
        // does (full strength, C4 warhead, no source) -- a test shortcut
        // for what the port cannot do yet, logged as such.
        Selector sel;
        Parse_Selector(rest, sel, -1);
        static TechnoClass *victims[512];
        int count = Find(sel, victims, 512);
        for (int i = 0; i < count; i++) {
            int damage = victims[i]->Strength;
            victims[i]->Take_Damage(damage, 0, Rule.C4Warhead, 0, true, true);
        }
        RA2LogAlways("Campaign play: frame %d destroy %s: %d objects (harness shortcut)", Frame, rest, count);
    } else if (strcmp(command, "deploy") == 0) {
        for (int i = 0; i < SelectedCount; i++)
            if (Selected[i] != 0 && Selected[i]->IsActive)
                Selected[i]->Queue_Event(EVENT_DEPLOY);
        RA2LogAlways("Campaign play: frame %d deploy, %d objects", Frame, SelectedCount);
    } else if (strcmp(command, "produce") == 0) {
        int rtti = 0;
        char name[32] = "";
        sscanf(rest, "%31s", name);
        TechnoTypeClass *type = Type_By_Name(name, rtti);
        if (type == 0 || PlayerPtr == 0) {
            RA2LogAlways("Campaign play: FAIL produce: no type %s", rest);
            return;
        }
        int can_build = PlayerPtr->Can_Build(type, false, true);
        RA2LogAlways("Campaign play: frame %d produce %s (can build %d, money %d)", Frame, rest,
                     can_build, PlayerPtr->Balance);
        // The sidebar offers only what the house can build; a play that
        // orders more is wrong (the tech-tree check would abandon it later).
        if (can_build == 0) {
            RA2LogAlways("Campaign play: FAIL produce: %s cannot be built", name);
            return;
        }
        int count = 1;
        char const *space = strchr(rest, ' ');
        if (space != 0 && atoi(space + 1) > 0)
            count = atoi(space + 1);
        for (int k = 0; k < count; k++)
            Event_Produce(PlayerPtr, rtti, Techno_Type_Index(type), type->Naval);
    } else if (strcmp(command, "place") == 0 && sscanf(rest, "%d %d", &x, &y) == 2) {
        BuildingClass *building = Pending();
        if (building == 0) {
            RA2LogAlways("Campaign play: frame %d place: no finished building", Frame);
            return;
        }
        for (int ring = 0; ring < 16; ring++)
            for (int dy = -ring; dy <= ring; dy++)
                for (int dx = -ring; dx <= ring; dx++) {
                    if (dx != -ring && dx != ring && dy != -ring && dy != ring)
                        continue;
                    CellStruct c = Make_Cell(x + dx, y + dy);
                    if (Building_Can_Place(building, c)) {
                        RA2LogAlways("Campaign play: frame %d place %s at %d,%d", Frame, building->Name(), c.X, c.Y);
                        Event_Place(PlayerPtr, RTTI_BUILDING, c, false);
                        return;
                    }
                }
        RA2LogAlways("Campaign play: frame %d place: no cell for %s near %d,%d", Frame, building->Name(), x, y);
    } else if (strcmp(command, "reach") == 0) {
        // Phase 7: the first selected foot's zone reachability (Is_
        // Destination_Reachable) over the map, every 4th cell: '#' yes.
        FootClass *foot = 0;
        for (int i = 0; i < SelectedCount && foot == 0; i++)
            if (Selected[i] != 0 && Selected[i]->What_Am_I() != RTTI_BUILDING)
                foot = static_cast<FootClass *>(Selected[i]);
        if (foot != 0) {
            char row[160];
            for (int y = 0; y < 256; y += 4) {
                int len = 0;
                for (int x = 0; x < 256 && len < 150; x += 4)
                    row[len++] = foot->Is_Destination_Reachable(Make_Coord(x * 256 + 128, y * 256 + 128, 0)) ? '#' : '.';
                row[len] = 0;
                RA2LogAlways("Campaign play: reach y=%3d %s", y, row);
            }
        }
    } else if (strcmp(command, "dump") == 0) {
        Selector sel;
        Parse_Selector(rest, sel, -1);
        static TechnoClass *all[1024];
        n = Find(sel, all, 1024);
        for (int i = 0; i < n; i++)
            Dump_One(all[i]);
        RA2LogAlways("Campaign play: frame %d dump: %d objects, money %d", Frame, n,
                     PlayerPtr != 0 ? PlayerPtr->Balance : 0);
    } else if (strcmp(command, "teams") == 0) {
        for (int i = 0; i < Teams.Count(); i++) {
            TeamClass *t = Teams[i];
            RA2LogAlways("Campaign play: frame %d team %s (%s) members %d total %d moving %d full %d under %d "
                         "forced %d removed %d line %d", Frame, t->Type != 0 ? t->Type->ID : "?",
                         t->Type != 0 ? t->Type->Name : "?", t->Members.Count(), t->TotalObjects, t->IsMoving,
                         t->IsFullStrength, t->IsUnderStrength, t->IsForcedActive, t->Removed,
                         t->Script != 0 ? t->Script->CurrentMission : -9);
        }
    } else if (strcmp(command, "map") == 0) {
        // "map X0 Y0 X1 Y1": one row per Y, one letter per cell (land
        // type: . clear, = road, ~ water, # rock, W wall, $ ore, b beach,
        // r rough, i ice, + rail, t tunnel, w weeds; B building, h a cell under a
        // bridge (Flags 0x80), H a bridge deck (0x100)), then the level.
        int x0 = 0, y0 = 0, x1 = 0, y1 = 0;
        if (sscanf(rest, "%d %d %d %d", &x0, &y0, &x1, &y1) == 4 && x1 >= x0 && x1 - x0 < 200)
            for (int yy = y0; yy <= y1; yy++) {
                char row[208];
                int k = 0;
                for (int xx = x0; xx <= x1; xx++) {
                    CellClass *cell = Map[Make_Cell(xx, yy)];
                    char c = ' ';
                    if (cell != 0) {
                        static char const letters[] = ".=~#W$bri+tw";
                        c = cell->LandType >= 0 && cell->LandType < 12 ? letters[cell->LandType] : '?';
                        if ((cell->OccupationFlags & OCCUPY_BUILDING) != 0)
                            c = 'B';
                        if ((cell->Flags & 0x80) != 0)
                            c = 'h';
                        if ((cell->Flags & 0x100) != 0)
                            c = 'H';
                    }
                    row[k++] = c;
                }
                row[k] = 0;
                RA2LogAlways("Campaign play: map %3d %s", yy, row);
            }
    } else if (strcmp(command, "cells") == 0) {
        // "cells X0 Y0 X1 Y1": every cell with an overlay (index, frame),
        // its land type, level and flags.
        int x0 = 0, y0 = 0, x1 = 0, y1 = 0;
        if (sscanf(rest, "%d %d %d %d", &x0, &y0, &x1, &y1) == 4)
            for (int yy = y0; yy <= y1; yy++)
                for (int xx = x0; xx <= x1; xx++) {
                    CellClass *cell = Map[Make_Cell(xx, yy)];
                    if (cell != 0 && cell->OverlayTypeIndex != -1)
                        RA2LogAlways("Campaign play: cell %d,%d overlay %d/%d land %d level %d flags %X", xx, yy,
                                     cell->OverlayTypeIndex, cell->OverlayData, cell->LandType, cell->Level,
                                     cell->Flags);
                }
    } else if (strcmp(command, "log") == 0) {
        RA2LogAlways("Campaign play: frame %d %s", Frame, rest);
    } else {
        RA2LogAlways("Campaign play: unknown command '%s'", command);
    }
}

}  // namespace

void Campaign_Play_Trigger_Fired(char const *name)
{
    if (name == 0)
        return;
    for (int i = 0; i < FiredCount; i++)
        if (strcmp(Fired[i], name) == 0)
            return;
    if (FiredCount < MAX_FIRED) {
        strncpy(Fired[FiredCount], name, sizeof Fired[0] - 1);
        Fired[FiredCount][sizeof Fired[0] - 1] = 0;
        FiredCount++;
    }
}

void Campaign_Play_Frame(void)
{
    if (!Opened) {
        Opened = true;
        FiredCount = 0;
        char const *path = RA2GetEnv("RA2_PLAY");
        if (path != 0 && *path != 0) {
            // A relative name is read next to the host script (the host
            // script's "env" values are short).
            static char full[512];
            char const *script = RA2GetEnv("RA2_HOST_SCRIPT");
            char const *slash = script != 0 ? strrchr(script, '/') : 0;
            if (path[0] != '/' && slash != 0 && (size_t)(slash - script) + strlen(path) + 2 < sizeof full) {
                memcpy(full, script, (size_t)(slash - script) + 1);
                strcpy(full + (slash - script) + 1, path);
                path = full;
            }
            Play = fopen(path, "r");
            RA2LogAlways("Campaign play: %s %s", path, Play != 0 ? "opened" : "not found");
        }
    }
    if (Play == 0 || Finished)
        return;
    char line[512];
    while (!Waiting()) {
        if (Finished) {
            RA2LogAlways("Campaign play: frame %d stopped after a failed wait", Frame);
            fclose(Play);
            Play = 0;
            return;
        }
        if (fgets(line, sizeof line, Play) == 0) {
            RA2LogAlways("Campaign play: frame %d end of the play file", Frame);
            Finished = true;
            fclose(Play);
            Play = 0;
            return;
        }
        Run_Line(line);
    }
}

// Port-only test switch (Phase 7 m7.4): RA2_START_MISSION names a
// MAPSEL.INI stage (ALL01..ALL12 in [GDI], Sov01..Sov12 in [Nod]); the
// campaign start (Init.cpp, Select_Game choice 8) starts its Scenario=
// through the same Start_Scenario call instead of the campaign's first
// map. The faction chosen in the menu must match the stage's side
// (Do_Win's MapSel looks the won map up in the player's side). The
// mission number (Scen +0x834, THEME.INI Scenario= locks) becomes the
// stage's number, as after winning the missions before it.
char const *Campaign_Play_Start_Mission(void)
{
    char const *name = RA2GetEnv("RA2_START_MISSION");
    if (name == 0 || *name == 0)
        return 0;
    static char scenario[0x104];
    scenario[0] = 0;
    CCFileClass file(MAPSEL_INI_NAME);
    CCINIClass ini;
    if (!file.Is_Available() || ini.Load(file, false, false) == 0) {
        RA2LogAlways("RA2_START_MISSION: no MAPSEL.INI");
        return 0;
    }
    ini.Get_String(name, "Scenario", "", scenario, sizeof(scenario));
    if (scenario[0] == 0) {
        // The section names are case-sensitive here: MAPSEL.INI spells
        // the Allied stages ALL01.. and the Soviet ones Sov01.. .
        static char mixed[32];
        int i = 0;
        for (; name[i] != 0 && i < (int)sizeof(mixed) - 1; i++)
            mixed[i] = i == 0 ? toupper((unsigned char)name[i]) : tolower((unsigned char)name[i]);
        mixed[i] = 0;
        ini.Get_String(mixed, "Scenario", "", scenario, sizeof(scenario));
        if (scenario[0] != 0)
            name = mixed;
    }
    if (scenario[0] == 0) {
        RA2LogAlways("RA2_START_MISSION: no stage %s in MAPSEL.INI", name);
        return 0;
    }
    int number = 0;
    for (char const *p = name; *p != 0; p++)
        if (*p >= '0' && *p <= '9')
            number = number * 10 + (*p - '0');
    if (number > 0)
        Scen.MissionNumber = number;
    RA2LogAlways("RA2_START_MISSION: %s starts %s (mission number %d)", name, scenario, (int)Scen.MissionNumber);
    return scenario;
}
