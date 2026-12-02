// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// VocClass of game.exe 1.006 (see Vocclass.h). File name inferred.

#include "Vocclass.h"

#include <stdlib.h>
#include <string.h>

#include <windows.h>

#include "Audio.h"
#include "Ccini.h"
#include "Cell.h"
#include "CoordTypes.h"
#include "Map.h"
#include "Mouse.h"
#include "Radar.h"
#include "Tactical.h"
#include "ra2_platform.h"

namespace {

const int MaxVocs = 1024;
VocClass *Vocs[MaxVocs];  // 0x00AD081C
int VocCount = 0;         // 0x00AD0828

// [Defaults] of SOUND.INI, read into the exe's defaults (0x007F9A6C..).
int DefaultPriority = 2;        // 0x007F9A6C NORMAL
float DefaultVolume = 80.0f;    // 0x007F9A70 percent
float DefaultMinVolume = 20.0f; // 0x007F9A74 percent
unsigned DefaultType = 0x20;    // 0x007F9A78 SCREEN
int DefaultRange = 10;          // 0x007F9A7C
int DefaultLimit = 5;           // 0x007F9A80
unsigned DefaultControl = 0;    // 0x00AD0850

char const Separators[] = " \t\n";  // 0x007F9B38

// percent * 0.01 clamped to 0..1 (the x87 compares of 0x007138D0)
float Unit_Volume(double percent)
{
    float value = (float)(percent * 0.01f);
    if (value > 1.0f)
        return 1.0f;
    if (value > 0.0f)
        return value;
    return 0.0f;
}

// The "low high" pairs of 0x007138D0 (strtok + atoi; one number gives
// both, none gives 0 0).
void Read_Pair(CCINIClass &ini, char const *section, char const *key, int &low, int &high)
{
    char buffer[2048];
    ini.Get_String(section, key, "", buffer, sizeof(buffer));
    low = high = 0;
    char *token = strtok(buffer, Separators);
    if (token == 0)
        return;
    low = high = atoi(token);
    token = strtok(0, Separators);
    if (token != 0)
        high = atoi(token);
}

char const *Voc_Name(VocClass const *voc)
{
    if (voc->Type == 0)
        return "Invalid Voc";
    return Audio_Event_Type_Name(voc->Type);
}

} // namespace

// game.exe 0x00713810: appended to the vector (when it has room), then
// the event type of that name.
VocClass::VocClass(char const *name)
    : Type(0)
{
    if (VocCount < MaxVocs)
        Vocs[VocCount++] = this;
    Type = Audio_Event_Type(name);
}

// game.exe 0x007138D0: one SOUND.INI section, in the exe's order
// (Attack and Decay before Control, which keeps them only with its ATTACK
// and DECAY tokens). Delay= and FShift= are "low high" (one number: both).
bool VocClass::Read_INI(CCINIClass &ini)
{
    if (Type == 0)
        return false;
    char const *name = Voc_Name(this);
    if (ini.Find_Section(name) == 0)
        return false;

    char buffer[2048];
    ini.Get_String(name, "Sounds", "", buffer, sizeof(buffer));
    for (char *token = strtok(buffer, Separators); token != 0; token = strtok(0, Separators))
        Audio_Event_Type_Add_Sample(Type, token);

    float volume = Unit_Volume(ini.Get_Double(name, "Volume", DefaultVolume));
    Audio_Event_Type_Set_Volume(Type, (int)(volume * 16384.0f));
    Audio_Event_Type_Set_Volume_Shift(Type, ini.Get_Int(name, "VShift", 0));
    Audio_Event_Type_Set_Min_Volume(Type, Unit_Volume(ini.Get_Double(name, "MinVolume", DefaultMinVolume)));

    ini.Get_String(name, "Priority", "NORMAL", buffer, sizeof(buffer));
    int priority = DefaultPriority;
    Audio_Parse_Priority(buffer, &priority);
    Audio_Event_Type_Set_Priority(Type, priority);

    Audio_Event_Type_Set_Attack(Type, ini.Get_Int(name, "Attack", 0));
    Audio_Event_Type_Set_Decay(Type, ini.Get_Int(name, "Decay", 0));

    ini.Get_String(name, "Control", "", buffer, sizeof(buffer));
    unsigned control = DefaultControl;
    char *token = strtok(buffer, Separators);
    if (token != 0) {
        control = 0;
        for (; token != 0; token = strtok(0, Separators))
            Audio_Parse_Control(token, &control);
    }
    Audio_Event_Type_Set_Control(Type, control);

    ini.Get_String(name, "Type", "", buffer, sizeof(buffer));
    unsigned flags = DefaultType;
    token = strtok(buffer, Separators);
    if (token != 0) {
        flags = 0x20;
        for (; token != 0; token = strtok(0, Separators))
            Audio_Parse_Type(token, &flags);
    }
    Audio_Event_Type_Set_Type(Type, flags);

    Audio_Event_Type_Set_Limit(Type, ini.Get_Int(name, "Limit", DefaultLimit));
    Audio_Event_Type_Set_Loop(Type, ini.Get_Int(name, "Loop", 0));
    Audio_Event_Type_Set_Range(Type, ini.Get_Int(name, "Range", DefaultRange));

    int low = 0, high = 0;
    Read_Pair(ini, name, "Delay", low, high);
    Audio_Event_Type_Set_Delay(Type, low, high);
    Read_Pair(ini, name, "FShift", low, high);
    Audio_Event_Type_Set_Frequency_Shift(Type, low, high);
    return true;
}

// game.exe 0x00714540: [Defaults], then each [SoundList] name: the
// VocClass of that name (a new one unless it exists) reads its section.
// The kept sounds (0x00AD07D0, Play_At_Pos) stay; Clear_Positional ends
// them at a scenario's end.
void VocClass::Init(CCINIClass &ini)
{
    if (ini.Find_Section("Defaults") != 0) {
        DefaultVolume = (float)ini.Get_Double("Defaults", "Volume", DefaultVolume);
        DefaultMinVolume = (float)ini.Get_Double("Defaults", "MinVolume", DefaultMinVolume);
        char buffer[2048];
        ini.Get_String("Defaults", "Priority", "NORMAL", buffer, sizeof(buffer));
        Audio_Parse_Priority(buffer, &DefaultPriority);
        ini.Get_String("Defaults", "Control", "", buffer, sizeof(buffer));
        char *token = strtok(buffer, Separators);
        if (token != 0) {
            DefaultControl = 0;
            for (; token != 0; token = strtok(0, Separators))
                Audio_Parse_Control(token, &DefaultControl);
        }
        ini.Get_String("Defaults", "Type", "", buffer, sizeof(buffer));
        token = strtok(buffer, Separators);
        if (token != 0) {
            DefaultType = 0x20;
            for (; token != 0; token = strtok(0, Separators))
                Audio_Parse_Type(token, &DefaultType);
        }
        DefaultLimit = ini.Get_Int("Defaults", "Limit", DefaultLimit);
        DefaultRange = ini.Get_Int("Defaults", "Range", DefaultRange);
    }

    if (ini.Find_Section("SoundList") != 0) {
        int count = ini.Entry_Count("SoundList");
        for (int i = 0; i < count; i++) {
            char name[32];
            if (ini.Get_String("SoundList", ini.Get_Entry("SoundList", i), "", name, sizeof(name)) == 0)
                continue;
            VocClass *voc = 0;
            int index = Find_Index(name);
            if (index != -1)
                voc = Vocs[index];
            else
                voc = new VocClass(name);
            voc->Read_INI(ini);
        }
    }
    RA2Log("VocClass: %d sounds", VocCount);
}

// game.exe 0x00714860: the VocClass objects (their event types stay
// with the event system).
void VocClass::Clear(void)
{
    while (VocCount > 0) {
        VocClass *voc = Vocs[0];
        VocCount--;
        for (int i = 0; i < VocCount; i++)
            Vocs[i] = Vocs[i + 1];
        delete voc;
    }
}

// game.exe 0x00714940
int VocClass::Find_Index(char const *name)
{
    if (name == 0)
        return -1;
    for (int i = 0; i < VocCount; i++)
        if (_stricmp(name, Voc_Name(Vocs[i])) == 0)
            return i;
    return -1;
}

// Port only (perf, Phase 5): Audio_Event_Type_Preload of the sound.
void VocClass::Preload(int index)
{
    if (index >= 0 && index < VocCount && Vocs[index] != 0)
        Audio_Event_Type_Preload(Vocs[index]->Type);
}

namespace {

AudioEventTypeClass *Voc_Type(int index)
{
    if (index >= 0 && index < VocCount && Vocs[index] != 0)
        return Vocs[index]->Type;
    return 0;
}

// The event a controller holds, unless it is of another sound: that one
// stops (the start of 0x00713DB0, 0x00713E60).
AudioEventClass *Controller_Event(AudioController *controller, AudioEventTypeClass *type)
{
    if (controller == 0)
        return 0;
    AudioEventClass *event = controller->Get_Event();
    if (event != 0 && Audio_Event_Get_Type(event) != type) {
        Audio_Event_Stop(event);
        event = 0;
    }
    return event;
}

// 0x77F110 (_ftol) of volume * 16384, at most 0x4000 (unsigned compare).
int Volume_Level(float volume)
{
    unsigned level = (unsigned)(int)(volume * 16384.0f);
    if (level >= 0x4000)
        level = 0x4000;
    return (int)level;
}

unsigned PlayAtCount = 0;  // port: the debug log's count of positional plays

} // namespace

// game.exe 0x00713DB0
AudioEventClass *VocClass::Play_Global(int index, int pan, float volume, AudioController *controller)
{
    AudioEventTypeClass *type = Voc_Type(index);
    AudioEventClass *event = Controller_Event(controller, type);
    if (type != 0) {
        int level = Volume_Level(volume);
        if (event != 0 || (event = Audio_Event_Create(type)) != 0) {
            Audio_Event_Set_Volume(event, level);
            Audio_Event_Set_Pan(event, pan);
        }
    }
    if (controller != 0)
        controller->Set_Event(event, type);
    return event;
}

// game.exe 0x00713F30. The view's half size W/2, H/2; the sound's range
// R = Range * 60 pixels; the coordinate's client point (x, y). SCREEN
// sounds (not LOCAL) count the distance from the view's edge, LOCAL ones
// from its centre: dx = |x - W/2| (- W/2, at least 0), dy = twice
// |y - H/2| (- H/2 first, at least 0). The volume is (R - max(dx, dy)) /
// R inside the range, else 0; a GLOBAL sound keeps at least MinVolume;
// below 0.05 the sound is not heard. Pan = (x - W/2) * 8192 / W + 8192,
// the offset clamped to +-W (0x2000 at the centre, 0x1000/0x3000 at the
// view's edges). SHROUD sounds need a revealed cell (+0x12C & 0x18) and
// are never heard at cell 0,0 (0x00AD07C0, a cell that is always 0,0).
// Float steps as the exe's x87 code (single-precision stores).
float VocClass::Tactical_Volume(CoordStruct const &coord, int &pan, AudioEventTypeClass *type)
{
    pan = 0;
    float volume = 0.0f;
    float half_w = (float)TacticalRect.Width * 0.5f;
    float half_h = (float)TacticalRect.Height * 0.5f;
    float width = half_w + half_w;
    float range = (float)(Audio_Event_Type_Range(type) * 60);
    unsigned flags = Audio_Event_Type_Flags(type);
    if (flags & 0x800) {
        CellStruct cell;
        cell.X = (short)(coord.X / 256);
        cell.Y = (short)(coord.Y / 256);
        if (cell.X == 0 && cell.Y == 0)
            return 0.0f;
        if ((Map[cell]->SightFlags & 0x18) == 0)
            return 0.0f;
    }
    Point2D point;
    point.X = point.Y = 0;
    if (TacticalMap != 0)
        TacticalMap->Coords_To_Client(coord, point);
    float offset = (float)point.X - half_w;
    int ax = (int)offset;
    float dx = (float)(ax < 0 ? -ax : ax);
    int ay = (int)((float)point.Y - half_h);
    float dy = (float)(ay < 0 ? -ay : ay);
    if (!(flags & 0x40)) {
        dx = dx - half_w;
        dy = dy - half_h;
        if (dx < 0.0f)
            dx = 0.0f;
        if (dy < 0.0f)
            dy = 0.0f;
    }
    dy = dy + dy;
    if (dx < range && dy < range && range > 0.0f)
        volume = (range - (dx > dy ? dx : dy)) / range;
    if ((flags & 0x10) && volume < Audio_Event_Type_Min_Volume(type))
        volume = Audio_Event_Type_Min_Volume(type);
    if ((double)volume < 0.05)
        return 0.0f;
    if (offset < -width)
        offset = -width;
    else if (offset > width)
        offset = width;
    pan = (int)(offset * 8192.0f / width + 8192.0f);
    return volume;
}

// game.exe 0x00713E60
AudioEventClass *VocClass::Play_At(int index, CoordStruct const &coord, AudioController *controller)
{
    AudioEventTypeClass *type = Voc_Type(index);
    AudioEventClass *event = Controller_Event(controller, type);
    if (type != 0) {
        int pan = 0;
        float volume = Tactical_Volume(coord, pan, type);
        if (volume > 0.0f) {
            int level = Volume_Level(volume);
            if (event != 0 || (event = Audio_Event_Create(type)) != 0) {
                Audio_Event_Set_Volume(event, level);
                Audio_Event_Set_Pan(event, pan);
            }
            PlayAtCount++;
            if (Audio_Log_Enabled())
                RA2Log("sound at %d,%d: %s volume %d pan %d (%u)", coord.X / 256, coord.Y / 256,
                   Audio_Event_Type_Name(type), level, pan, PlayAtCount);
        } else if (event != 0) {
            Audio_Event_Stop(event);
            event = 0;
        }
    }
    if (controller != 0)
        controller->Set_Event(event, type);
    return event;
}

// game.exe 0x007141B0
AudioEventClass *VocClass::Update_At(CoordStruct const &coord, AudioController *controller)
{
    if (controller == 0)
        return 0;
    AudioEventClass *event = controller->Get_Event();
    AudioEventTypeClass *type = controller->Get_Event_Type();
    if (type != 0) {
        int pan = 0;
        float volume = Tactical_Volume(coord, pan, type);
        if (volume > 0.0f) {
            if (event == 0 && Audio_Event_Type_Is_Looping(type)) {
                event = Audio_Event_Create(type);
                if (event != 0)
                    Audio_Event_Skip_Attack(event);
            }
            if (event != 0) {
                Audio_Event_Set_Volume(event, Volume_Level(volume));
                Audio_Event_Set_Pan(event, pan);
            }
        } else if (event != 0) {
            Audio_Event_Stop(event);
            event = 0;
        }
    }
    controller->Set_Event(event, type);
    return event;
}

namespace {

// The kept sounds (0x00AD07D0; nodes of 0x34 bytes from the pool
// 0x00AD0844 of 100): +0x0C the controller, +0x20 the coordinate, +0x2C
// the caller's flags, +0x30 the pause count.
struct PositionalSound {
    AudioController Controller;
    CoordStruct Coord;
    unsigned Flags;
    int PauseCount;
    bool Used;
};
const int MaxPositional = 100;
PositionalSound Positional[MaxPositional];
int PositionalCount = 0;  // 0x00AD0848
int PositionalPeak = 0;   // 0x00AD084C

} // namespace

// game.exe 0x00714290
AudioEventClass *VocClass::Play_At_Pos(int index, CoordStruct const &coord, unsigned flags)
{
    if (index < 0)
        return 0;
    PositionalSound *node = 0;
    for (int i = 0; i < MaxPositional && node == 0; i++)
        if (!Positional[i].Used)
            node = &Positional[i];
    if (node == 0)
        return 0;
    node->Used = true;
    node->Controller.Init();
    node->PauseCount = 0;
    node->Coord = coord;
    node->Flags = flags;
    AudioEventClass *event = Play_At(index, node->Coord, &node->Controller);
    if (++PositionalCount > PositionalPeak)
        PositionalPeak = PositionalCount;
    return event;
}

// game.exe 0x00714330: each kept sound that is not paused follows the
// view (Update_At); the ones without an event that do not loop for ever
// are dropped.
void VocClass::Service(void)
{
    for (int i = 0; i < MaxPositional; i++) {
        PositionalSound &node = Positional[i];
        if (!node.Used)
            continue;
        if (node.PauseCount == 0)
            Update_At(node.Coord, &node.Controller);
        if (node.Controller.Get_Event() == 0 &&
            !Audio_Event_Type_Is_Looping(node.Controller.Get_Event_Type())) {
            node.Used = false;
            PositionalCount--;
        }
    }
}

// game.exe 0x007143B0
void VocClass::Stop_At(CoordStruct const &coord, unsigned flags)
{
    for (int i = 0; i < MaxPositional; i++) {
        PositionalSound &node = Positional[i];
        if (node.Used && (node.Flags & flags) && node.Coord.X == coord.X && node.Coord.Y == coord.Y &&
            node.Coord.Z == coord.Z)
            node.Controller.End();
    }
}

// game.exe 0x00714410
void VocClass::Clear_Positional(void)
{
    for (int i = 0; i < MaxPositional; i++) {
        PositionalSound &node = Positional[i];
        if (!node.Used)
            continue;
        node.Controller.Stop();
        node.Used = false;
        PositionalCount--;
    }
}

// game.exe 0x007144B0: every kept sound pauses (counted), and its event's
// wait with it.
void VocClass::Pause_All(void)
{
    for (int i = 0; i < MaxPositional; i++) {
        PositionalSound &node = Positional[i];
        if (!node.Used)
            continue;
        node.PauseCount++;
        AudioEventClass *event = node.Controller.Get_Event();
        if (event != 0)
            Audio_Event_Pause(event);
    }
}

// game.exe 0x007144F0
void VocClass::Resume_All(void)
{
    for (int i = 0; i < MaxPositional; i++) {
        PositionalSound &node = Positional[i];
        if (!node.Used || node.PauseCount == 0)
            continue;
        if (--node.PauseCount < 0)
            node.PauseCount = 0;
        AudioEventClass *event = node.Controller.Get_Event();
        if (event != 0)
            Audio_Event_Resume(event);
    }
}

bool AllowVoice = true;  // 0x007D88D6

namespace {

struct RulesSound {
    int Offset;
    char const *Section;
    char const *Key;
    int Index;
};

// The sound keys of Rules::Process in the order it reads them
// ([AudioVisual] 0x00643E10, [CrateRules] 0x006469B0), by their offset in
// the Rules object 0x00839848. Every field defaults to -1 (0x00640DBC);
// an empty or unknown name keeps the value.
RulesSound RulesSounds[] = {
    {0x16C, "AudioVisual", "DigSound", -1},
    {0x180, "AudioVisual", "GUIMainButtonSound", -1},
    {0x184, "AudioVisual", "GUIBuildSound", -1},
    {0x188, "AudioVisual", "GUITabSound", -1},
    {0x18C, "AudioVisual", "GUIOpenSound", -1},
    {0x190, "AudioVisual", "GUICloseSound", -1},
    {0x194, "AudioVisual", "GUIMoveOutSound", -1},
    {0x198, "AudioVisual", "GUIMoveInSound", -1},
    {0x19C, "AudioVisual", "GUIComboOpenSound", -1},
    {0x1A0, "AudioVisual", "GUIComboCloseSound", -1},
    {0x1A4, "AudioVisual", "GUICheckboxSound", -1},
    {0x1A8, "AudioVisual", "ScoreAnimSound", -1},
    {0x1C0, "AudioVisual", "CheerSound", -1},  // campaign pass 2: trigger action 113 (0x004F62B0)
    {0x1C8, "AudioVisual", "DefaultChronoSound", -1},
    {0x1DC, "AudioVisual", "CrateMoneySound", -1},
    {0x1E0, "AudioVisual", "CrateRevealSound", -1},
    {0x1E4, "AudioVisual", "CrateFireSound", -1},
    {0x1E8, "AudioVisual", "CrateArmourSound", -1},
    {0x1EC, "AudioVisual", "CrateSpeedSound", -1},
    {0x1F0, "AudioVisual", "CrateUnitSound", -1},
    {0x1F4, "AudioVisual", "CratePromoteSound", -1},
    {0x1F8, "AudioVisual", "ImpactWaterSound", -1},
    {0x1FC, "AudioVisual", "ImpactLandSound", -1},
    {0x200, "AudioVisual", "SinkingSound", -1},
    {0x210, "AudioVisual", "ChronoInSound", -1},
    {0x214, "AudioVisual", "ChronoOutSound", -1},
    {0x204, "AudioVisual", "BombTickingSound", -1},
    {0x208, "AudioVisual", "BombAttachSound", -1},
    {0x20C, "AudioVisual", "YuriMindControlSound", -1},
    {0x1B4, "AudioVisual", "BuildingGarrisonedSound", -1},
    {0x1B8, "AudioVisual", "BuildingAbandonedSound", -1},
    {0x1BC, "AudioVisual", "BuildingRepairedSound", -1},
    {0x17C, "AudioVisual", "BaseUnderAttackSound", -1},
    {0x220, "AudioVisual", "UpgradeVeteranSound", -1},
    {0x224, "AudioVisual", "UpgradeEliteSound", -1},
    {0x170, "AudioVisual", "CreateUnitSound", -1},
    {0x174, "AudioVisual", "CreateInfantrySound", -1},
    {0x178, "AudioVisual", "CreateAircraftSound", -1},
    {0x1AC, "AudioVisual", "IFVTransformSound", -1},
    {0x1B0, "AudioVisual", "PsychicSensorDetectSound", -1},
    {0x218, "AudioVisual", "SpySatActivationSound", -1},
    {0x21C, "AudioVisual", "SpySatDeactivationSound", -1},
    {0x360, "AudioVisual", "GateUp", -1},
    {0x364, "AudioVisual", "GateDown", -1},
    {0x5C0, "AudioVisual", "CloakSound", -1},
    {0x5C4, "AudioVisual", "SellSound", -1},
    {0x5E4, "AudioVisual", "MessageCharTyped", -1},
    {0x5E8, "AudioVisual", "Construction", -1},
    {0x608, "AudioVisual", "BuildingDieSound", -1},
    {0x60C, "AudioVisual", "BuildingSlam", -1},
    {0x610, "AudioVisual", "RadarOn", -1},
    {0x614, "AudioVisual", "RadarOff", -1},
    {0x620, "AudioVisual", "ScoldSound", -1},
    {0x624, "AudioVisual", "TeslaCharge", -1},
    {0x628, "AudioVisual", "TeslaZap", -1},
    {0x634, "AudioVisual", "BuildingDamageSound", -1},
    {0x63C, "AudioVisual", "ChuteSound", -1},
    {0x62C, "AudioVisual", "GenericClick", -1},
    {0x630, "AudioVisual", "GenericBeep", -1},
    {0x6E8, "AudioVisual", "BuildingDrop", -1},
    {0x640, "AudioVisual", "StopSound", -1},
    {0x644, "AudioVisual", "GuardSound", -1},
    {0x648, "AudioVisual", "ScatterSound", -1},
    {0x670, "AudioVisual", "ShellButtonSlideSound", -1},
    {0x638, "CrateRules", "HealCrateSound", -1},
};
const int RulesSoundCount = sizeof(RulesSounds) / sizeof(RulesSounds[0]);

RulesSound *Find_Rules_Sound(int rules_offset)
{
    for (int i = 0; i < RulesSoundCount; i++)
        if (RulesSounds[i].Offset == rules_offset)
            return &RulesSounds[i];
    RA2Log("Rules_Sound: unknown Rules offset 0x%X", rules_offset);
    return 0;
}

} // namespace

// Part of Rules::Process, see Vocclass.h: each key's value looked up with
// VocClass::FindIndex; an empty or unknown name keeps the value.
void Rules_Read_Audio_Visual(CCINIClass &ini)
{
    for (int i = 0; i < RulesSoundCount; i++) {
        char name[128];
        name[0] = '\0';
        if (ini.Get_String(RulesSounds[i].Section, RulesSounds[i].Key, "", name, sizeof(name)) > 0) {
            int index = VocClass::Find_Index(name);
            if (index != -1)
                RulesSounds[i].Index = index;
        }
        RA2Log("Rules [%s] %s = %s (%d)", RulesSounds[i].Section, RulesSounds[i].Key, name, RulesSounds[i].Index);
    }
}

int Rules_Sound(int rules_offset)
{
    RulesSound const *sound = Find_Rules_Sound(rules_offset);
    return sound != 0 ? sound->Index : -1;
}

void Play_Rules_Sound(int rules_offset, int pan, float volume)
{
    RulesSound const *sound = Find_Rules_Sound(rules_offset);
    if (sound != 0 && VocClass::Play_Global(sound->Index, pan, volume) != 0)
        RA2Log("sound: %s", sound->Key);
}

AudioEventClass *Play_Rules_Sound_At(int rules_offset, CoordStruct const &coord, AudioController *controller)
{
    return VocClass::Play_At(Rules_Sound(rules_offset), coord, controller);
}
