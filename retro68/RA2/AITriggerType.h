// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// AITriggerTypeClass of game.exe 1.006 (AITriggerType.cpp, What_Am_I 59):
// the computer houses' team choices ([AITriggerTypes] of AI.INI and of a
// map: "name,team1,house,techlevel,condition,object,comparator,weight,
// minweight,maxweight,skirmish,unused,side,basedefense,team2,easy,normal,
// hard"). Only read here (m5.6); the house AI that weighs and fires them
// follows with the base building. Hand-written from the analysis of the
// exe (0x0041D7E0).

#ifndef RA2_AITRIGGERTYPE_H
#define RA2_AITRIGGERTYPE_H

#include "Abstract.h"
#include "Typelist.h"

class CCINIClass;
class TeamTypeClass;
class TechnoTypeClass;

class AITriggerTypeClass : public AbstractTypeClass
{
public:
    explicit AITriggerTypeClass(char const *name);
    virtual ~AITriggerTypeClass(void);

    virtual RTTIType What_Am_I(void) const { return RTTI_AITRIGGERTYPE; }
    virtual int Size_Of(void) const { return 0x110; }

    // ---- Phase 7: save games (AITriggerType.cpp; Load 0x0041C7B0, Save 0x0041C830, no extras; the
    // running game changes the enable flag and the weight).
    // Re-created from the INI files and matched by ID (+0x24); the load
    // constructor only builds a scratch object for an unmatched record.
    explicit AITriggerTypeClass(NoInitClass const &x);
    virtual void Persist(PersistImage &image);
    // ---- end Phase 7 ----

    // game.exe 0x0041D7E0 (vtable +0x64): the [AITriggerTypes] line of the
    // ID; false when it is missing or short.
    virtual bool Read_INI(CCINIClass &ini);

    // game.exe 0x0041D540 (__fastcall ini, global): every [AITriggerTypes]
    // key, found or made (by ID), read.
    static void Read_All(CCINIClass &ini, bool global);
    static void Clear_All(void);

    int ConditionType;           // +0x98 the fifth field
    bool IsGlobal;               // +0x9C (AI.INI's)
    int HouseKind;               // +0xA0 0 none, 1 the country HouseType, 2 <all>
    bool IsEnabled;              // +0xA4 (AI.INI's; a map's [AITriggerTypesEnable])
    int HouseType;               // +0xA8 the country's index (-1)
    int Side;                    // +0xAC the 13th field
    int TechLevel;               // +0xB0 (the fourth field is skipped: the teams' task forces' highest)
    double Weight;               // +0xB8
    double MinWeight;            // +0xC0
    double MaxWeight;            // +0xC8
    bool IsForSkirmish;          // +0xD0
    bool IsBaseDefense;          // +0xD1 (the 13th field)
    bool Easy;                   // +0xD2
    bool Normal;                 // +0xD3
    bool Hard;                   // +0xD4
    TechnoTypeClass *ConditionObject;  // +0xD8
    TeamTypeClass *Team1;        // +0xDC
    TeamTypeClass *Team2;        // +0xE0
    unsigned char Comparator[0x20];  // +0xE4 the hex bytes of the seventh field
};

extern TypeList<AITriggerTypeClass *> AITriggerTypes;  // 0x00A3D264

#endif
