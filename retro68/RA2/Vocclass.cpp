// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// VocClass of game.exe 1.006 (see Vocclass.h). File name inferred.

#include "Vocclass.h"

#include <stdlib.h>
#include <string.h>

#include <windows.h>

#include "Audio.h"
#include "Ccini.h"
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

// game.exe 0x007138D0: one SOUND.INI section. Not ported (no effect in
// the front end): VShift (0x00406630), Attack (0x00406530), Decay
// (0x00406540), Loop (0x00406650), Delay (0x00406610), FShift
// (0x00406620); the keys are not read.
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
    Audio_Event_Type_Set_Min_Volume(Type, Unit_Volume(ini.Get_Double(name, "MinVolume", DefaultMinVolume)));

    ini.Get_String(name, "Priority", "NORMAL", buffer, sizeof(buffer));
    int priority = DefaultPriority;
    Audio_Parse_Priority(buffer, &priority);
    Audio_Event_Type_Set_Priority(Type, priority);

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
    Audio_Event_Type_Set_Range(Type, ini.Get_Int(name, "Range", DefaultRange));
    return true;
}

// game.exe 0x00714540: [Defaults], then each [SoundList] name: the
// VocClass of that name (a new one unless it exists) reads its section.
// Partial: the controller list 0x00AD07D0 and its pool (0x00AD0844, 100
// blocks of 0x3C bytes) are not ported.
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

// game.exe 0x00713DB0 (without the AudioController argument)
AudioEventClass *VocClass::Play_Global(int index, int pan, float volume)
{
    AudioEventTypeClass *type = 0;
    if (index >= 0 && index < VocCount)
        type = Vocs[index]->Type;
    if (type == 0)
        return 0;
    unsigned level = (unsigned)(int)(volume * 16384.0f);
    if (level >= 0x4000)
        level = 0x4000;
    AudioEventClass *event = Audio_Event_Create(type);
    if (event == 0)
        return 0;
    Audio_Event_Set_Volume(event, (int)level);
    Audio_Event_Set_Pan(event, pan);
    return event;
}

// game.exe 0x00714330: the controllers (positional and looping sounds)
// update and the finished ones are freed. None exist in the front end
// (the controller list is not ported).
void VocClass::Service(void)
{
}

// game.exe 0x007144B0: every controller's event paused (counted).
void VocClass::Pause_All(void)
{
}

// game.exe 0x007144F0
void VocClass::Resume_All(void)
{
}

namespace {

struct RulesSound {
    int Offset;
    char const *Key;
    int Index;
};

// The [AudioVisual] keys in the order Rules::Process reads them.
RulesSound RulesSounds[] = {
    {0x180, "GUIMainButtonSound", -1},
    {0x18C, "GUIOpenSound", -1},
    {0x190, "GUICloseSound", -1},
    {0x194, "GUIMoveOutSound", -1},
    {0x198, "GUIMoveInSound", -1},
    {0x19C, "GUIComboOpenSound", -1},
    {0x1A0, "GUIComboCloseSound", -1},
    {0x1A4, "GUICheckboxSound", -1},
    {0x1C0, "CheerSound", -1},  // campaign pass 2: trigger action 113 (0x004F62B0)
    {0x5E4, "MessageCharTyped", -1},
    {0x62C, "GenericClick", -1},
    {0x630, "GenericBeep", -1},
    {0x670, "ShellButtonSlideSound", -1},
};
const int RulesSoundCount = sizeof(RulesSounds) / sizeof(RulesSounds[0]);

} // namespace

// Part of Rules::Process (0x00647E60), see Vocclass.h: each key's value
// looked up with VocClass::FindIndex; an empty or unknown name keeps -1.
void Rules_Read_Audio_Visual(CCINIClass &ini)
{
    for (int i = 0; i < RulesSoundCount; i++) {
        char name[128];
        if (ini.Get_String("AudioVisual", RulesSounds[i].Key, "", name, sizeof(name)) > 0)
            RulesSounds[i].Index = VocClass::Find_Index(name);
        RA2Log("Rules [AudioVisual] %s = %s (%d)", RulesSounds[i].Key, name, RulesSounds[i].Index);
    }
}

void Play_Rules_Sound(int rules_offset, int pan, float volume)
{
    for (int i = 0; i < RulesSoundCount; i++) {
        if (RulesSounds[i].Offset == rules_offset) {
            if (VocClass::Play_Global(RulesSounds[i].Index, pan, volume) != 0)
                RA2Log("sound: %s", RulesSounds[i].Key);
            return;
        }
    }
    RA2Log("Play_Rules_Sound: unknown Rules offset 0x%X", rules_offset);
}
