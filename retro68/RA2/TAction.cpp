// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// TActionClass of game.exe 1.006 (TAction.CPP; see TAction.h). The
// actions whose subsystem the port does not have yet log once per kind
// and name it; Execute's result then is the exe's (1 for most).

#include "TAction.h"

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
        // vtable +0x378 (Set_Owner, partial: the trackers and the owner).
        from->Remove_Tracking(techno);
        techno->House = to;
        to->Add_Tracking(techno);
        changed++;
    }
    return changed;
}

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
}

TActionClass::~TActionClass(void)
{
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
        // 0x00716640: the index in the speech names (EVA.INI's list, not
        // ported); the port keeps the name for the log.
        Value = -1;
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
        // VoxClass::PlayIndex (EVA, not ported)
        RA2Log("Trigger action 21: speech \"%s\" (unported: VoxClass)", Text);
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
        memset(TriggerScen.MissionTimerText, 0, sizeof(TriggerScen.MissionTimerText));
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
        RA2Log("Trigger action 36: %d objects of %s to %s (owner and counts only: TechnoClass::Set_Owner)", changed,
               house->IniName, to->IniName);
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
        Log_Unported(Kind, "the movie: 0x005A07F0, Bink");
        return true;
    case TACTION_ALL_TO_HUNT:
        Log_Unported(Kind, "all to hunt: HouseClass vtable +0x38");
        return true;
    case TACTION_FIRE_SALE:
        Log_Unported(Kind, "fire sale: HouseClass +0x198");
        return true;
    case TACTION_DESTROY_ATTACHED_OBJECT:
    case TACTION_CHANGE_HOUSE:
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
