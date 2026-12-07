// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// TActionClass of game.exe 1.006 (TAction.CPP; see TAction.h). The
// actions whose subsystem the port does not have yet log once per kind
// and name it; Execute's result then is the exe's (1 for most).

#include "TAction.h"
#include "Persist.h"  // Phase 7

#include <stdlib.h>
#include <string.h>

#include <windows.h>

#include "Aircraft.h"
#include "Building.h"
#include "Hdata.h"
#include "House.h"
#include "Infantry.h"
#include "Map.h"
#include "Mouse.h"
#include "Movie.h"  // m6.1
#include "Object.h"
#include "Scenario.h"
#include "Stringtable.h"
#include "Tactical.h"
#include "TEvent.h"
#include "Tag.h"
#include "Team.h"
#include "Techno.h"
#include "Theme.h"
#include "Trigger.h"
#include "Unit.h"
#include "Vocclass.h"
#include "ra2_platform.h"
#include "Super.h"  // m5.9
#include "Combat.h"     // campaign pass 2
#include "MapBridge.h"  // campaign pass 2
#include "Rules.h"      // campaign pass 2
#include "Anim.h"       // campaign pass 2
#include "Crate.h"      // campaign pass 2
#include "Sidebar.h"    // campaign pass 2
#include "Type.h"       // campaign pass 2
#include "Particle.h"   // campaign pass 2
#include "Vox.h"        // m6.2
#include "MapZones.h"   // Phase 7 m7.4: action 40

namespace {

// One line per action kind that is not ported (Execute runs every frame
// for some).
void Log_Unported(int kind, char const *what)
{
    static unsigned char logged[TACTION_COUNT];
    if (kind < 0 || kind >= TACTION_COUNT || logged[kind] != 0)
        return;
    logged[kind] = 1;
    RA2Log("unported: trigger action %d (%s)", kind, what);
}

CellStruct Waypoint_Cell(int waypoint)
{
    if (waypoint < 0 || waypoint >= WAYPOINT_COUNT)
        return No_Cell();
    return Scen.Get_Waypoint(waypoint);  // ScenarioClass::GetWaypointCoords
}

// The cell's centre at its floor; on a bridge (+0x140 bits 8, 10) the
// deck's height on top (0x00ABFDF8, 4 levels assumed as in the [Units]
// reader).
CoordStruct Waypoint_Coord(int waypoint)
{
    CellStruct cell = Waypoint_Cell(waypoint);
    CoordStruct coord = Cell_Coord(cell, 0);  // 0x0061EA80
    coord.Z = Map.Get_Cell_Floor_Height(coord);
    CellClass *c = Map.Cell_Ptr(cell.X, cell.Y);
    if (c != 0 && (c->Flags & 0x500) != 0)
        coord.Z += 4 * CELL_HEIGHT;
    return coord;
}

// game.exe 0x006B0670: around the waypoint, shifted by the cell's level
// (a bridge counts 4 more), RevealTriggerRadius for the player; the exe
// calls 0x0054A110 twice (the second time with the incremental flag),
// the port's Map.Sight_From is that function's look.
bool Reveal_Around_Waypoint(int waypoint)
{
    if (PlayerPtr == 0 || PlayerPtr->IsMapRevealed)
        return true;
    CellStruct cell = Waypoint_Cell(waypoint);
    CellClass *c = Map.Cell_Ptr(cell.X, cell.Y);
    int level = 0;
    if (c != 0) {
        level = c->Level;
        if ((c->Flags & 0x500) != 0)
            level += 4;
    }
    short shift = (short)(level / 2);
    CoordStruct coord = Make_Coord((short)(cell.X - shift) * 0x100 + 0x80, (short)(cell.Y - shift) * 0x100 + 0x80,
                                   CELL_HEIGHT * level);
    int revealed = Map.Sight_From(coord, TriggerRules.RevealTriggerRadius, PlayerPtr);
    RA2Log("Trigger action 17: reveal around waypoint %d (%d,%d), radius %d, %d cells", waypoint, cell.X, cell.Y,
           TriggerRules.RevealTriggerRadius, revealed);
    return true;
}

// The technos (0x00A40C24): the four lists in the exe's vector order is
// not kept; the actions that walk it act on every member alike.
template <class T>
int Change_Owner(TypeList<T *> &list, HouseClass *from, HouseClass *to)
{
    int changed = 0;
    for (int i = 0; i < list.Count(); i++) {
        T *techno = list[i];
        if (techno->House != from)
            continue;
        // vtable +0x378 (Set_Owner(to, false); campaign pass 2: the
        // partial TechnoClass / BuildingClass version).
        techno->Set_Owner(to, false);
        changed++;
    }
    return changed;
}

// ---- campaign pass 2: action 14's object test (0x006AE24D..0x006AE28F) ----
template <class T>
int Change_Tagged(TypeList<T *> &list, TriggerClass *trigger, HouseClass *to)
{
    int changed = 0;
    for (int i = 0; i < list.Count(); i++) {
        T *techno = list[i];
        if (!techno->IsActive || !techno->IsDown || techno->IsInLimbo || techno->AttachedTag == 0)
            continue;
        if (!techno->AttachedTag->Contains_Trigger(trigger))
            continue;
        techno->Set_Owner(to, false);
        changed++;
    }
    return changed;
}
// ---- end ----

}  // namespace

// game.exe 0x006AD370
TActionClass::TActionClass(void) :
    ArrayIndex(-1),
    Next(0),
    Kind(TACTION_NONE),
    TeamType(0),
    Waypoint(0),
    Value2(0),
    TagType(0),
    TriggerType(0),
    Value(0)
{
    for (int i = 0; i < 4; i++)
        Data[i] = 0;
    memset(Text, 0, sizeof(Text));
    ArrayIndex = TActions.Add(this);  // Phase 7: 0x006AD370 lists it
}

TActionClass::~TActionClass(void)
{
    TActions.Remove(this);
}

// game.exe 0x006AD860
void TActionClass::Read_INI(TriggerTokens &tokens)
{
    Value = 0;
    Kind = (TActionType)tokens.Next_Int();
    int param = tokens.Next_Int();
    char const *token = tokens.Next();
    int number = token != 0 ? atoi(token) : 0;
    // A name of fewer than three characters is an index into the list.
    bool index = token == 0 || strlen(token) < 3;
    switch (param) {
    case 0:
    case 9:
        Value = number;
        break;
    case 1:
    case 5:
        if (number == -1)
            TeamType = 0;
        else if (index)
            TeamType = number >= 0 && number < TeamTypes.Count() ? TeamTypes[number] : 0;
        else
            TeamType = TeamTypeClass::Find_Or_Make(token);
        break;
    case 2:
        if (number == -1)
            TriggerType = 0;
        else if (index)
            TriggerType = number >= 0 && number < TriggerTypes.Count() ? TriggerTypes[number] : 0;
        else
            TriggerType = TriggerTypeClass::Find_Or_Make(token);
        break;
    case 3:
        if (number == -1)
            TagType = 0;
        else if (index)
            TagType = number >= 0 && number < TagTypes.Count() ? TagTypes[number] : 0;
        else
            TagType = TagTypeClass::Find_Or_Make(token);
        break;
    case 4:
        // The label, blanks trimmed at both ends, 31 characters.
        Text[0] = 0;
        if (number != -1 && token != 0) {
            while (*token != 0 && (unsigned char)*token < 0x21)
                token++;
            if (*token != 0) {
                strncpy(Text, token, 0x1F);
                Text[0x1F] = 0;
                int n = (int)strlen(Text);
                while (n > 0 && (unsigned char)Text[n - 1] < 0x21)
                    Text[--n] = 0;
            }
        }
        break;
    case 6:
        // 0x00716640: the index in EVA.INI's [DialogList]; the port keeps
        // the name for the log.
        Value = VoxClass::Index_Of(token);
        if (token != 0) {
            strncpy(Text, token, 0x1F);
            Text[0x1F] = 0;
        }
        break;
    case 7:
        Value = token != 0 ? VocClass::Find_Index(token) : -1;
        break;
    case 8:
        Value = token != 0 ? Theme.Find_Index(token) : -1;
        break;
    default:
        break;
    }
    for (int i = 0; i < 4; i++)
        Data[i] = tokens.Next_Int();
    token = tokens.Next();
    if (token != 0) {
        if (param == 5)
            Value = atoi(token);
        else if (param == 9)
            Value2 = atoi(token);
        else
            Waypoint = Waypoint_From_Name(token);  // 0x00724A70
    }
}

// game.exe 0x006B2DF0
unsigned TActionClass::Attaches(int kind)
{
    switch (kind) {
    case 0xE: case 0x20: case 0x3C: case 0x3D: case 0x3E: case 0x5B: case 0x6F:
        return ATTACH_OBJECT;
    default:
        return 0;
    }
}

// game.exe 0x006ADAE0
bool TActionClass::Execute(HouseClass *house, ObjectClass *object, TriggerClass *trigger, CellStruct const &cell)
{
    // An object off the map does not count.
    if (object != 0 && !object->IsActive)
        object = 0;
    (void)cell;
    switch ((int)Kind) {
    // ---- campaign pass 2 ----
    case TACTION_CHANGE_HOUSE: {
        // game.exe 0x006AE239: every techno on the map (IsActive, IsDown,
        // not in limbo) whose tag holds this trigger goes to the house of
        // the country Value (Set_Owner(house, false)). The exe walks its
        // Technos vector (creation order); the port the buildings, units,
        // infantry and aircraft in turn.
        HouseClass *to = House_By_Country(Value);
        int changed = Change_Tagged(Buildings, trigger, to) + Change_Tagged(Units, trigger, to)
            + Change_Tagged(Infantry, trigger, to) + Change_Tagged(Aircraft, trigger, to);
        RA2Log("Trigger action 14: %d tagged objects to %s", changed, to != 0 ? to->IniName : "-");
        return changed != 0;
    }
    case TACTION_SELL_BUILDING: {
        // game.exe 0x006AE0F2: every building on the map (IsActive,
        // IsDown, not in limbo) whose tag holds this trigger is sold
        // (vtable +0x188, Sell_Back(1)). SOV03 "Sell Lab": the captured
        // battle lab goes and frees Other3's beacon node.
        bool sold = false;
        for (int i = 0; i < Buildings.Count(); i++) {
            BuildingClass *b = Buildings[i];
            if (!b->IsActive || !b->IsDown || b->IsInLimbo || b->AttachedTag == 0)
                continue;
            if (!b->AttachedTag->Contains_Trigger(trigger))
                continue;
            b->Sell_Back(1);
            sold = true;
        }
        return sold;
    }
    case TACTION_PLAY_ANIM_AT: {
        // game.exe 0x006B1710: AnimTypes[Value] at the waypoint (its floor,
        // a bridge's deck), flags 0x600, made inert (+0x178).
        if (Value < 0 || Value >= AnimTypeClass::Array.Count())
            return true;
        AnimClass *anim = new AnimClass(AnimTypeClass::Array[Value], Waypoint_Coord(Waypoint), 0, 1, 0x600, 0);
        if (anim != 0)
            anim->IsInert = true;
        return true;
    }
    case 88: {
        // game.exe 0x006AFA00: a ParticleSystemClass (0x0060AA70) of
        // ParticleSystemTypes[Value] at the waypoint's cell centre on its
        // floor (no bridge deck), no target, no owner.
        if (Value < 0 || Value >= ParticleSystemTypeClass::Array.Count())
            return true;
        CoordStruct at = Cell_Coord(Waypoint_Cell(Waypoint), 0);
        at.Z = Map.Get_Cell_Floor_Height(at);
        CoordStruct const none = {0, 0, 0};  // 0x00ABFDD0
        new ParticleSystemClass(ParticleSystemTypeClass::Array[Value], at, 0, 0, none);
        return true;
    }
    case 40: {
        // ---- Phase 7 m7.4 (ALL05 "Resize Player View"): game.exe
        // 0x006B1650. The map's LocalSize (0x008325D8, Map +0xF8) becomes
        // the four numbers (+0x34..+0x40: X, Y, width, height); every cell's
        // RecalcAttributes(-1), MapClass::Update_Pathfinding_1 (0x0054EBD0)
        // and the subzones (0x00563D40): the port's Map_Init_Zones, whose
        // passability puts the cells outside LocalSize outside the zones.
        // Not ported: the radar's rebuild (0x00631D40, 0x00634030), every
        // building's radar blip (vtable +0x42C, TechnoClass 0x006D8120)
        // and the EVA line (VoxClass::Play).
        Map.LocalSize.X = Data[0];
        Map.LocalSize.Y = Data[1];
        Map.LocalSize.Width = Data[2];
        Map.LocalSize.Height = Data[3];
        Map.Iterator_Reset();
        for (CellClass *c = Map.Iterator_Next(); c != 0; c = Map.Iterator_Next())
            c->Recalc_Attributes(-1);
        Map_Init_Zones();
        RA2Log("Trigger action 40: LocalSize %d,%d,%d,%d, zones rebuilt", Data[0], Data[1], Data[2], Data[3]);
        Log_Unported(Kind, "the radar's rebuild and blips, the EVA line (0x006B1650)");
        return true;
    }
    case 42: {
        // ---- Phase 7 (m7.4): game.exe 0x006B1810, the weapon Value
        // explodes at the waypoint (the skirmish map EB2's "Make
        // Radiation"): the warhead's explosion anim (Combat_Anim by the
        // weapon's Damage on the cell's land, z 0x0047FCC0 = -15), then
        // Explosion_Damage without a source, affecting Tiberium. The
        // Bright= flash 0x0047F600 is not ported. The exe does not check
        // the index.
        if (Value < 0 || Value >= WeaponTypeClass::Array.Count())
            return true;
        WeaponTypeClass *weapon = WeaponTypeClass::Array[Value];
        CoordStruct at = Waypoint_Coord(Waypoint);
        CellClass *cell = Map.Cell_Ptr(Waypoint_Cell(Waypoint).X, Waypoint_Cell(Waypoint).Y);
        int land = cell != 0 ? cell->LandType : LAND_CLEAR;
        AnimTypeClass *anim = Combat_Anim(weapon->Damage, weapon->Warhead, land, at);
        if (anim != 0)
            new AnimClass(anim, at, 0, 1, 0x2600, -15);
        Explosion_Damage(at, weapon->Damage, 0, weapon->Warhead, true);
        RA2Log("Trigger action 42: %s explodes at waypoint %d", weapon->ID, Waypoint);
        return true;
        // ---- end ----
    }
    case 99:
    case 116: {
        // game.exe 0x006AEA1D / 0x006B0F90 (m6.3): the ambient sound Value
        // at the waypoint started / stopped. On a free cell it is a kept
        // sound with flag 1 (0x00714290 / Stop_At 0x007143B0); a building
        // or terrain object there (0x006B0E40) would take it as its own
        // ambient sound (0x005D5520, ObjectClass +0x64 / +0x50: not
        // ported, logged).
        CoordStruct at = Waypoint_Coord(Waypoint);
        CellClass *cell = Map.Cell_Ptr(Waypoint_Cell(Waypoint).X, Waypoint_Cell(Waypoint).Y);
        bool object = false;
        for (ObjectClass *o = cell != 0 ? cell->OccupierPtr : 0; o != 0 && !object; o = o->Next)
            object = o->What_Am_I() == RTTI_BUILDING || o->What_Am_I() == RTTI_TERRAIN;
        if (object) {
            Log_Unported(Kind, "the ambient sound of the waypoint's building or terrain (0x005D5520)");
        } else if (Kind == 99) {
            VocClass::Play_At_Pos(Value, at, 1);
            RA2Log("Trigger action 99: ambient sound %d at waypoint %d", Value, Waypoint);
        } else {
            VocClass::Stop_At(at, 1);
            RA2Log("Trigger action 116: ambient sound stopped at waypoint %d", Waypoint);
        }
        return true;
    }
    case 103:
        // game.exe 0x006AE87F: the mission timer's caption, the CSF string
        // of the action's label (none: the empty string); the tab's redraw
        // (0x006A17B0) is not ported.
        if (Text[0] != 0) {
            TriggerScen.MissionTimerText = StringTable::LoadString(Text);
            strncpy(TriggerScen.MissionTimerLabel, Text, sizeof(TriggerScen.MissionTimerLabel) - 1);
            TriggerScen.MissionTimerLabel[sizeof(TriggerScen.MissionTimerLabel) - 1] = 0;
        } else {
            TriggerScen.MissionTimerText = L"";
            memset(TriggerScen.MissionTimerLabel, 0, sizeof(TriggerScen.MissionTimerLabel));
        }
        RA2Log("Trigger action 103: mission timer caption \"%s\"", TriggerScen.MissionTimerLabel);
        return true;
    case 100:
    case 117:
        // m6.1, game.exe 0x006AF501 / 0x006AF73B: the radar's movie Value
        // (0x005A0920; flag false for 100, true for 117).
        Play_Radar_Movie(Value, Kind == 117);
        return true;
    case 108: {
        // game.exe 0x006B2830: a crate holding goodie Value near the
        // waypoint (MapClass 0x0054E580).
        CellStruct at = Waypoint_Cell(Waypoint);
        bool placed = Map_Place_Crate(at, Value);
        RA2Log("Trigger action 108: crate %d at %d,%d%s", Value, at.X, at.Y, placed ? "" : " (no room)");
        return true;
    }
    case 113: {
        // game.exe 0x006B22D0 / HouseClass 0x004F62B0: the country's
        // infantry cheers (vtable +0x334), then CheerSound.
        if (Value != -1) {
            HouseClass *cheering = House_By_Country(Value);
            int count = Infantry.Count();
            for (int i = 0; i < count; i++) {
                InfantryClass *inf = Infantry[i];
                if (inf != 0 && inf->House == cheering)
                    inf->Cheer();
            }
            Play_Rules_Sound(0x1C0, 0x2000, 1.0f);
            RA2Log("Trigger action 113: %s cheers", cheering != 0 ? cheering->IniName : "-");
        }
        return true;
    }
    case 114:
        // game.exe 0x006B3010: sidebar tab Value (0..3) when its strip
        // holds cameos.
        if (Value < 0 || Value >= SidebarClass::STRIP_COUNT || Map.Column[Value].BuildableCount <= 0)
            return false;
        Map.Set_Tab(Value);
        return true;
    case 115:
        // game.exe 0x006B3060: TechnoTypes[Value]'s cameo (0x00A40AB8,
        // creation order) flashes for Value2 frames.
        if (Value < 0 || Value >= TechnoTypeClass::All().Count())
            return false;
        Map.Flash_Cameo(TechnoTypeClass::All()[Value], Value2);
        RA2Log("Trigger action 115: %s flashes for %d frames", TechnoTypeClass::All()[Value]->ID, Value2);
        return true;
    case 0x3F: {
        // game.exe 0x006AFD80 (destroy the bridge at the waypoint): 100
        // damage with Rule's C4Warhead (bridges affected) at the
        // waypoint and 0x55 leptons diagonally around it, then up to four
        // hits on the bridge until it falls (0x00569090); the dirty area
        // (TacticalClass) is the port's full redraw.
        CoordStruct at = Waypoint_Coord(Value);
        static short const dx[5] = {0, 0x55, -0x55, 0x55, -0x55};
        static short const dy[5] = {0, 0x55, 0x55, -0x55, -0x55};
        for (int i = 0; i < 5; i++)
            Explosion_Damage(Make_Coord(at.X + dx[i], at.Y + dy[i], at.Z), 100, 0, Rule.C4Warhead, true);
        if (Scen.Is_Waypoint_Valid(Value)) {
            CellStruct where = Waypoint_Cell(Value);
            bool fell = Map_Destroy_Bridge_At(where);
            for (int tries = 3; !fell && tries > 0; tries--)
                fell = Map_Destroy_Bridge_At(where);
            RA2Log("Trigger action 63: bridge at waypoint %d (%d,%d) %s", Value, where.X, where.Y,
                   fell ? "destroyed" : "not destroyed");
        }
        return true;
    }
    // ---- end ----
    case TACTION_WIN:
    case TACTION_LOSE: {
        // m5.9: Flag_To_Win / Flag_To_Lose (0x004E7EE0 / 0x004E80D0) on
        // the player.
        if (PlayerPtr == 0)
            return true;
        bool player_side = PlayerPtr->Type != 0 && Value == PlayerPtr->Type->ArrayIndex;
        bool win = Kind == TACTION_WIN ? player_side : !player_side;
        RA2Log("Trigger action %d: the player %s", Kind, win ? "wins" : "loses");
        if (win)
            PlayerPtr->Flag_To_Win(false);
        else
            PlayerPtr->Flag_To_Lose(false);
        return true;
    }
    // ---- m5.9: the superweapon and storm actions, the quiet win/lose ----
    case TACTION_ADD_ONE_TIME_SUPER_WEAPON:
    case TACTION_ADD_REPEATING_SUPER_WEAPON: {
        if (house == 0 || Value < 0 || Value >= house->SuperList.Count())
            return true;
        SuperClass *super = house->SuperList[Value];
        if (Kind == TACTION_ADD_ONE_TIME_SUPER_WEAPON) {
            super->Grant(true, false, false);
        } else {
            super->Grant(false, false, false);
            super->CanHold = false;
        }
        if (house == PlayerPtr) {
            Map.Add_Special(Value);
            Map.Column[1].IsToRedraw = true;
        }
        return true;
    }
    case TACTION_ION_STORM_START:
        if (Ion_Storm_Pending())
            return false;
        Read_Super_Rules();
        Ion_Storm_Start(Value, SuperRules.LightningDeferment, Make_Cell(0, 0), 0);
        return true;
    case TACTION_ION_STORM_STOP:
        Ion_Storm_Stop();
        return true;
    case 0x43:  // quiet win
        if (PlayerPtr != 0)
            PlayerPtr->Flag_To_Win(true);
        return true;
    case 0x44:  // quiet lose
        if (PlayerPtr != 0)
            PlayerPtr->Flag_To_Lose(true);
        return true;
    case 0x45:  // win at the end of the time
        if (PlayerPtr != 0)
            PlayerPtr->Flag_To_Win_Or_Time();
        return true;
    case 0x66:  // a lightning storm at the waypoint
        if (Ion_Storm_Pending())
            return false;
        Read_Super_Rules();
        Ion_Storm_Start(SuperRules.LightningStormDuration, SuperRules.LightningDeferment,
                        Waypoint_Cell(Waypoint), house);
        return true;
    // ---- end m5.9 ----
    case TACTION_PRODUCTION_BEGINS:
        if (Value != -1) {
            HouseClass *h = House_By_Country(Value);
            if (h != 0)
                h->ProductionStarted = true;  // +0x136
            return true;
        }
        return true;
    case TACTION_CREATE_TEAM:
        ScenarioLoading++;
        if (TeamType != 0)
            TeamType->Create_One_Of(0);
        ScenarioLoading--;
        return true;
    case TACTION_DESTROY_TEAM:
        if (TeamType != 0)
            TeamType->Destroy_All_Instances();
        return true;
    case TACTION_REINFORCEMENT:
        if (TeamType == 0)
            return false;
        return Do_Reinforcements(TeamType, -1);
    case 0x50:
        // Reinforcement at the waypoint.
        if (TeamType == 0 || Waypoint == -1)
            return false;
        return Do_Reinforcements(TeamType, Waypoint);
    case TACTION_TEXT_TRIGGER:
        // MessageListClass::AddMessage with the CSF text (the message list
        // is not ported): the label and the text's length for the log.
        if (Text[0] != 0) {
            wchar_t const *text = StringTable::LoadString(Text, 0, "D:\\Ra2\\TAction.CPP", 0x62E);
            int length = 0;
            while (text != 0 && text[length] != 0)
                length++;
            RA2Log("Trigger action 11: text \"%s\" (%d characters; unported: MessageListClass)", Text, length);
            return true;
        }
        return true;
    case TACTION_DESTROY_TRIGGER:
        // The exe deletes them at once (vtable +0x20); the port marks them
        // for the deferred delete, as a firing trigger may be one.
        if (TriggerType != 0)
            for (int i = 0; i < Triggers.Count(); i++)
                if (Triggers[i]->Type == TriggerType)
                    Triggers[i]->Destroy();
        return true;
    case TACTION_AUTOCREATE_BEGINS:
        if (Value != -1) {
            HouseClass *h = House_By_Country(Value);
            if (h != 0)
                h->AutocreateAllowed = true;  // +0x137
        }
        return true;
    case TACTION_REVEAL_ALL_MAP:
        if (PlayerPtr != 0 && !PlayerPtr->IsMapRevealed) {
            PlayerPtr->IsMapRevealed = true;  // +0x188
            Log_Unported(Kind, "the map reveal: RadarClass/MapClass 0x0055A550");
        }
        return true;
    case TACTION_REVEAL_AROUND_WAYPOINT:
        return Reveal_Around_Waypoint(Value);
    case TACTION_PLAY_SOUND_EFFECT:
        // VocClass::PlayGlobal(index, 1.0, 0)
        if (Value >= 0)
            VocClass::Play_Global(Value, 0, 1.0f);
        RA2Log("Trigger action 19: sound %d", Value);
        return true;
    case TACTION_PLAY_MUSIC_THEME:
        Theme.Queue(Value);
        return true;
    case TACTION_PLAY_SPEECH:
        // 0x006AEAD3: VoxClass::Play_Index as an interrupt, the voice's
        // priority.
        RA2Log("Trigger action 21: speech \"%s\" (%d)", Text, Value);
        VoxClass::Play_Index(Value, VoxClass::TYPE_INTERRUPT, -1);
        return true;
    case TACTION_FORCE_TRIGGER:
        if (TriggerType != 0) {
            CellStruct none = No_Cell();
            for (int i = 0; i < Triggers.Count(); i++)
                if (Triggers[i]->Type == TriggerType)
                    Triggers[i]->Fire_Actions(0, none);
        }
        return true;
    case TACTION_TIMER_START:
        if (TriggerScen.MissionTimer.Start == -1) {
            TriggerScen.MissionTimer.Start = Frame;
            Log_Unported(Kind, "the mission timer's display, 0x006A17B0");
            return true;
        }
        return true;
    case TACTION_TIMER_STOP:
        if (TriggerScen.MissionTimer.Start != -1) {
            TriggerScen.MissionTimer.Stop();  // 0x006B32C0
            return true;
        }
        return true;
    case TACTION_TIMER_EXTEND:
        TriggerScen.MissionTimer.Set(TriggerScen.MissionTimer.Remaining() + Value * 15);
        return true;
    case TACTION_TIMER_SHORTEN: {
        int left = TriggerScen.MissionTimer.Remaining();
        TriggerScen.MissionTimer.Set(Value * 15 < left ? left - Value * 15 : 0);
        return true;
    }
    case TACTION_TIMER_SET:
        TriggerScen.MissionTimer.Set(Value * 15);
        TriggerScen.MissionTimerText = L"";  // 0x006AE838: the caption gone
        memset(TriggerScen.MissionTimerLabel, 0, sizeof(TriggerScen.MissionTimerLabel));
        return true;
    case TACTION_GLOBAL_SET:
        Set_Global_Variable(Value, true);
        return true;
    case TACTION_GLOBAL_CLEAR:
        Set_Global_Variable(Value, false);
        return true;
    case TACTION_CHANGE_HOUSE_ALL: {
        HouseClass *to = House_By_Country(Value);
        if (house == 0 || to == 0)
            return false;
        int changed = Change_Owner(Units, house, to) + Change_Owner(Infantry, house, to)
            + Change_Owner(Buildings, house, to) + Change_Owner(Aircraft, house, to);
        RA2Log("Trigger action 36: %d objects of %s to %s", changed, house->IniName, to->IniName);
        return changed != 0;
    }
    case TACTION_MAKE_ALLY:
        if (Value != -1) {
            HouseClass *other = House_By_Country(Value);
            if (other != 0 && house != 0) {
                house->Make_Ally(other);  // 0x004E5660
                other->Make_Ally(house);
            }
        }
        return true;
    case TACTION_LOCK_INPUT:
        // 0x0065C3D0: Scen +0x2306 and 0x00A40D44 (the mouse's hide count
        // and the keyboard buffer are not traced).
        TriggerScen.InputLocked = true;
        return true;
    case TACTION_UNLOCK_INPUT:
        TriggerScen.InputLocked = false;
        return true;
    case TACTION_MOVE_CAMERA_TO_WAYPOINT:
        // TacticalClass::FocusOn(coord, speed Value): the camera's move is
        // not ported (m4 Tactical AI), the view jumps there.
        if (TacticalMap != 0)
            TacticalMap->Set_Tactical_Position(Waypoint_Coord(Waypoint));
        RA2Log("Trigger action 48: camera to waypoint %d (speed %d)", Waypoint, Value);
        return true;
    case TACTION_ENABLE_TRIGGER:
        // 0x006B1F10: the triggers of the type enabled for this difficulty.
        if (TriggerType != 0) {
            int difficulty = Scen.Difficulty;
            for (int i = 0; i < Triggers.Count(); i++) {
                TriggerClass *t = Triggers[i];
                if (t->Type != TriggerType)
                    continue;
                if ((difficulty == 0 && !t->Type->Easy) || (difficulty == 1 && !t->Type->Normal)
                    || (difficulty == 2 && !t->Type->Hard))
                    continue;
                t->Enable();
            }
        }
        return true;
    case TACTION_DISABLE_TRIGGER:
        if (TriggerType != 0)
            for (int i = 0; i < Triggers.Count(); i++)
                if (Triggers[i]->Type == TriggerType)
                    Triggers[i]->Disable();  // 0x006EDB70
        return true;
    case TACTION_CREATE_RADAR_EVENT: {
        CellStruct at = Waypoint_Cell(Waypoint);
        RA2Log("Trigger action 55: radar event at waypoint %d (%d,%d) (unported: RadarEventClass 0x0063B5B0)", Waypoint,
               at.X, at.Y);
        return true;
    }
    case TACTION_LOCAL_SET:
        Set_Local_Variable(Value, true);
        return true;
    case TACTION_LOCAL_CLEAR:
        Set_Local_Variable(Value, false);
        return true;
    case 0x68:
        // 0x006B2F30: TeamTypeClass::FlashAllInstances(Value frames); the
        // flash is drawn by the objects (not ported).
        if (TeamType != 0) {
            int teams = 0;
            for (int i = 0; i < Teams.Count(); i++)
                if (Teams[i]->Type == TeamType)
                    teams++;
            RA2Log("Trigger action 104: flash %d teams of %s for %d frames (unported: the flash)", teams,
                   TeamType->ID, Value);
        }
        return true;
    case 0x27:
    case 0x5C:
    case 0x5D:
        return false;
    case TACTION_PLAY_MOVIE:
        // m6.1, game.exe 0x006AE941: the movie Value full screen.
        Play_Movie(Value, true, true, true);
        return true;
    case TACTION_ALL_TO_HUNT:
        Log_Unported(Kind, "all to hunt: HouseClass vtable +0x38");
        return true;
    case TACTION_FIRE_SALE:
        Log_Unported(Kind, "fire sale: HouseClass +0x198");
        return true;
    case TACTION_DESTROY_ATTACHED_OBJECT:
        Log_Unported(Kind, "the tagged objects: TechnoClass vtable +0x378 / the combat (m5.3)");
        return true;
    case TACTION_MAKE_ENEMY:
        Log_Unported(Kind, "make enemy: HouseClass 0x004E5A70");
        return true;
    case TACTION_ALLOW_WIN:
        Log_Unported(Kind, "allow win: HouseClass +0x1C4 blockers (the scenario end)");
        return true;
    default:
        Log_Unported(Kind, "a subsystem of the trigger actions not ported (TAction.CPP 0x006ADAE0)");
        return true;
    }
}

// ---------------------------------------------------------------------------
// Phase 7: save games (docs/findings.md "Save games: houses and scenario
// logic").

TypeList<TActionClass *> TActions;

TActionClass::TActionClass(NoInitClass const &x) :
    AbstractClass(x),
    ArrayIndex(-1),
    Next(0),
    Kind(TACTION_NONE),
    TeamType(0),
    Waypoint(0),
    Value2(0),
    TagType(0),
    TriggerType(0),
    Value(0)
{
    for (int i = 0; i < 4; i++)
        Data[i] = 0;
    memset(Text, 0, sizeof(Text));
}

// game.exe 0x006B2CC0 / 0x006B2D40. An action is static (its trigger type
// reads it from the scenario); load takes nothing but the unique ID, save
// writes the fields (the match reads ArrayIndex and Kind).
void TActionClass::Persist(PersistImage &image)
{
    AbstractClass::Persist(image);
    if (image.Loading)
        return;
    image.I32(0x24, ArrayIndex);
    image.Ptr(0x28, Next);
    image.Enum32(0x2C, Kind);
    image.Ptr(0x30, TeamType);
    for (int i = 0; i < 4; i++)
        image.I32(0x34 + 4 * i, Data[i]);
    image.I32(0x44, Waypoint);
    image.I32(0x48, Value2);
    image.Ptr(0x4C, TagType);
    image.Ptr(0x50, TriggerType);
    image.Bytes(0x54, Text, 0x20);
    image.I32(0x74, Value);
}

namespace {

AbstractClass *Persist_Match_TAction(PersistImage &image)
{
    int index = (int)image.Get32(0x24);
    int kind = (int)image.Get32(0x2C);
    if (index >= 0 && index < TActions.Count() && TActions[index]->ArrayIndex == index
        && (int)TActions[index]->Kind == kind)
        return TActions[index];
    Persist_Log("TActionClass %d (kind %d) not in the port's actions (%d)", index, kind, TActions.Count());
    return 0;
}

}  // namespace

PERSIST_MATCH_FACTORY(TActionClass, RTTI_ACTION, Persist_Match_TAction);
