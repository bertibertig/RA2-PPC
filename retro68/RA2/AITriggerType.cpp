// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// AITriggerTypeClass of game.exe 1.006 (AITrigs.cpp; see AITriggerType.h):
// read only. The house AI that picks teams by them is not m5.6's.

#include "AITriggerType.h"
#include "Persist.h"  // Phase 7

#include <ctype.h>
#include <stdlib.h>
#include <string.h>

#include <windows.h>

#include "Ccini.h"
#include "Hdata.h"
#include "Session.h"
#include "Team.h"
#include "Trigger.h"
#include "Type.h"
#include "ra2_platform.h"

TypeList<AITriggerTypeClass *> AITriggerTypes;

// game.exe 0x0041D400 (the constructor 0x0041D540 calls)
AITriggerTypeClass::AITriggerTypeClass(char const *name) :
    AbstractTypeClass(name),
    ConditionType(0),
    IsGlobal(false),
    HouseKind(0),
    IsEnabled(false),
    HouseType(-1),
    Side(0),
    TechLevel(0),
    Weight(0.0),
    MinWeight(0.0),
    MaxWeight(0.0),
    IsForSkirmish(false),
    IsBaseDefense(false),
    Easy(false),
    Normal(false),
    Hard(false),
    ConditionObject(0),
    Team1(0),
    Team2(0)
{
    memset(Comparator, 0, sizeof(Comparator));
    AITriggerTypes.Add(this);
}

AITriggerTypeClass::~AITriggerTypeClass(void)
{
    AITriggerTypes.Remove(this);
}

namespace {

// The names of the [AITriggerTypes] fields are trimmed (strtrim) and cut
// at 23 characters.
void Copy_Field(char *to, char const *from)
{
    while (*from != 0 && isspace((unsigned char)*from))
        from++;
    strncpy(to, from, 0x17);
    to[0x17] = 0;
    int n = (int)strlen(to);
    while (n > 0 && isspace((unsigned char)to[n - 1]))
        to[--n] = 0;
}

// 0x0050A070, 0x0070A890, 0x0041BE60, 0x004583D0: infantry, vehicles,
// aircraft, buildings in that order.
TechnoTypeClass *Techno_Type_Named(char const *name)
{
    int index = InfantryTypeClass::Find_Index(name);
    if (index != -1)
        return InfantryTypeClass::Array[index];
    index = UnitTypeClass::Find_Index(name);
    if (index != -1)
        return UnitTypeClass::Array[index];
    index = AircraftTypeClass::Find_Index(name);
    if (index != -1)
        return AircraftTypeClass::Array[index];
    index = BuildingTypeClass::Find_Index(name);
    if (index != -1)
        return BuildingTypeClass::Array[index];
    return 0;
}

}  // namespace

// game.exe 0x0041D7E0: "name,team1,house,techlevel(skipped),condition,
// object,comparator,weight,min,max,skirmish,(skipped),side,basedefense,
// team2,easy,normal,hard".
bool AITriggerTypeClass::Read_INI(CCINIClass &ini)
{
    char line[0x200];
    if (ini.Get_String("AITriggerTypes", ID, "", line, sizeof(line)) == 0)
        return false;
    TriggerTokens tokens(line);
    char const *token = tokens.Next();
    if (token == 0)
        return false;
    char name[0x31];
    strncpy(name, token, 0x30);
    name[0x30] = 0;
    memcpy(Name, name, sizeof(Name));
    char field[0x18];
    if ((token = tokens.Next()) == 0)
        return false;
    Copy_Field(field, token);
    Team1 = _stricmp(field, "<none>") != 0 ? TeamTypeClass::Find(field) : 0;  // 0x006BF260
    if ((token = tokens.Next()) == 0)
        return false;
    Copy_Field(field, token);
    HouseKind = 0;
    HouseType = -1;
    if (_stricmp(field, "<all>") == 0) {
        HouseKind = 2;
    } else if (_stricmp(field, "<none>") != 0) {
        HouseType = HouseTypeClass::Find_Index(field);
        if (HouseType != -1)
            HouseKind = 1;
    }
    if (tokens.Next() == 0)
        return false;
    TechLevel = 0;
    if ((token = tokens.Next()) == 0)
        return false;
    ConditionType = atoi(token);
    if ((token = tokens.Next()) == 0)
        return false;
    Copy_Field(field, token);
    ConditionObject = Techno_Type_Named(field);
    if ((token = tokens.Next()) == 0)
        return false;
    // The comparator: hex digit pairs (strtoul base 16), at most 32 bytes.
    unsigned count = 0;
    char const *p = token;
    while (*p != 0) {
        while (isspace((unsigned char)*p))
            p++;
        char pair[3];
        pair[0] = *p;
        pair[1] = 0;
        pair[2] = 0;
        if (*p == 0)
            break;
        if (p[1] != 0) {
            pair[1] = p[1];
            p += 2;
        } else {
            p += 1;
        }
        if (count > 0x1F)
            break;
        Comparator[count++] = (unsigned char)strtoul(pair, 0, 16);
    }
    // The weights: atof, truncated to an integer (__ftol), kept as doubles.
    if ((token = tokens.Next()) != 0)
        Weight = (double)(int)atof(token);
    if ((token = tokens.Next()) != 0)
        MinWeight = (double)(int)atof(token);
    if ((token = tokens.Next()) != 0)
        MaxWeight = (double)(int)atof(token);
    if ((token = tokens.Next()) != 0)
        IsForSkirmish = atoi(token) != 0;
    tokens.Next();
    if ((token = tokens.Next()) != 0)
        Side = atoi(token);
    if ((token = tokens.Next()) != 0)
        IsBaseDefense = atoi(token) != 0;
    if ((token = tokens.Next()) != 0) {
        Copy_Field(field, token);
        Team2 = _stricmp(field, "<none>") != 0 ? TeamTypeClass::Find(field) : 0;
    }
    if ((token = tokens.Next()) != 0)
        Easy = atoi(token) != 0;
    if ((token = tokens.Next()) != 0)
        Normal = atoi(token) != 0;
    if ((token = tokens.Next()) != 0)
        Hard = atoi(token) != 0;
    // The tech level: the highest of the teams' task forces' (0x006B7140).
    if (Team1 != 0 && Team1->TaskForce != 0) {
        int level = Team1->TaskForce->Max_Tech_Level();
        if (TechLevel <= level)
            TechLevel = level;
    }
    if (Team2 != 0 && Team2->TaskForce != 0) {
        int level = Team2->TaskForce->Max_Tech_Level();
        if (TechLevel <= level)
            TechLevel = level;
    }
    return true;
}

// game.exe 0x0041D540
void AITriggerTypeClass::Read_All(CCINIClass &ini, bool global)
{
    static char const section[] = "AITriggerTypes";
    int count = ini.Entry_Count(section);
    for (int i = 0; i < count; i++) {
        char const *key = ini.Get_Entry(section, i);
        if (_stricmp(key, "<none>") == 0 || _stricmp(key, "none") == 0)
            continue;
        AITriggerTypeClass *type = 0;
        for (int j = 0; j < AITriggerTypes.Count() && type == 0; j++)
            if (_stricmp(AITriggerTypes[j]->ID, key) == 0)
                type = AITriggerTypes[j];
        if (type == 0)
            type = new AITriggerTypeClass(key);
        type->Read_INI(ini);
        type->IsGlobal = global;
        if (global)
            type->IsEnabled = true;
    }
    // A map's [AITriggerTypesEnable] switches AI.INI's on or off (on in
    // a multiplayer session regardless).
    if (!global) {
        static char const enable[] = "AITriggerTypesEnable";
        int n = ini.Entry_Count(enable);
        for (int i = 0; i < n; i++) {
            char const *key = ini.Get_Entry(enable, i);
            for (int j = 0; j < AITriggerTypes.Count(); j++) {
                if (_stricmp(AITriggerTypes[j]->ID, key) != 0)
                    continue;
                AITriggerTypes[j]->IsEnabled = ini.Get_Bool(enable, key, false) || SessionType != 0;
                break;
            }
        }
    }
}

void AITriggerTypeClass::Clear_All(void)
{
    while (AITriggerTypes.Count() > 0)
        delete AITriggerTypes[AITriggerTypes.Count() - 1];
}

// ---------------------------------------------------------------------------
// Phase 7: save games (docs/findings.md "Save games: houses and scenario
// logic").

AITriggerTypeClass::AITriggerTypeClass(NoInitClass const &x) :
    AbstractTypeClass(x),
    IsEnabled(false),
    Weight(0.0),
    ConditionObject(0),
    Team1(0),
    Team2(0)
{
}

// game.exe 0x0041C7B0 / 0x0041C830: the running game changes the enable
// flag (+0xA4, map actions) and the weight (+0xB8, the AI's success
// and failure); the rest is static.
void AITriggerTypeClass::Persist(PersistImage &image)
{
    AbstractTypeClass::Persist(image);
    image.Bool(0xA4, IsEnabled);
    image.Double(0xB8, Weight);
}

PERSIST_TYPE_FACTORY(AITriggerTypeClass, RTTI_AITRIGGERTYPE, AITriggerTypes);
