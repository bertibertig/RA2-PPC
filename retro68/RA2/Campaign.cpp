// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// Campaign.cpp of game.exe 1.006 (assert path D:\Ra2\Campaign.cpp): the
// campaign list (Campaign.h). Names are YRpp's where it has them, else
// inferred (re/symbols/functions.csv).

#include "Campaign.h"

#include <ctype.h>
#include <string.h>

#include <windows.h>

#include "Ccini.h"
#include "Stringtable.h"
#include "ra2_platform.h"

namespace {

// The DynamicVectorClass<CampaignClass *> at 0x00A35D60 (items 0x00A35D64,
// count 0x00A35D70, growth step 0x00A35D74).
CampaignClass **Campaigns = 0;
int CampaignCount = 0;
int CampaignCapacity = 0;

void Add_Campaign(CampaignClass *campaign)
{
    if (CampaignCount >= CampaignCapacity) {
        int capacity = CampaignCapacity + 10;
        CampaignClass **list = new CampaignClass *[capacity];
        for (int i = 0; i < CampaignCount; i++)
            list[i] = Campaigns[i];
        delete[] Campaigns;
        Campaigns = list;
        CampaignCapacity = capacity;
    }
    Campaigns[CampaignCount++] = campaign;
}

void Copy_Name(char *to, char const *from, int size)
{
    strncpy(to, from, size - 1);
    to[size - 1] = 0;
}

} // namespace

int CampaignClass::Count(void)
{
    return CampaignCount;
}

CampaignClass *CampaignClass::Get(int index)
{
    return index >= 0 && index < CampaignCount ? Campaigns[index] : 0;
}

// game.exe 0x00465450: an AbstractTypeClass named `name` (the inlined
// copy in 0x004656F0 sets CD and FinalMovie to -1, the scenario and the
// description empty) added to the list.
CampaignClass::CampaignClass(char const *name)
{
    memset(ID, 0, sizeof(ID));
    Copy_Name(ID, name, sizeof(ID));
    memset(Name, 0, sizeof(Name));
    Copy_Name(Name, name, sizeof(Name));
    memset(UIName, 0, sizeof(UIName));
    CD = -1;
    Scenario[0] = 0;
    FinalMovie[0] = 0;
    Description[0] = 0;
    Add_Campaign(this);
}

// game.exe 0x00465580
int CampaignClass::Find_Index(char const *name)
{
    for (int i = 0; i < CampaignCount; i++)
        if (_stricmp(Campaigns[i]->ID, name) == 0)
            return i;
    return -1;
}

// game.exe 0x004655C0: AbstractTypeClass::Read_INI (0x004107E0: the
// section must exist; Name=, UIName=), then CD=, FinalMovie=,
// Scenario= (upper case) and Description=, a CSF label (0x0050F010
// loads its text); a DebugOnly=yes campaign gets the label itself with
// " - for debug/testing". Partial: FinalMovie= keeps the name (the exe looks it up in the movie
// list, 0x0046AC10); the UIName's string (AbsType.cpp line 0xCD) is not
// kept.
bool CampaignClass::Read_INI(CCINIClass &ini)
{
    if (ini.Find_Section(ID) == 0)
        return false;
    char buffer[0x400];
    ini.Get_String(ID, "Name", Name, buffer, sizeof(buffer));
    Copy_Name(Name, buffer, sizeof(Name));
    ini.Get_String(ID, "UIName", UIName, buffer, sizeof(buffer));
    Copy_Name(UIName, buffer, sizeof(UIName));

    CD = ini.Get_Int(ID, "CD", CD);
    ini.Get_String(ID, "FinalMovie", FinalMovie, buffer, sizeof(buffer));
    Copy_Name(FinalMovie, buffer, sizeof(FinalMovie));
    ini.Get_String(ID, "Scenario", Scenario, Scenario, sizeof(Scenario));
    for (char *p = Scenario; *p != 0; p++)
        *p = (char)toupper((unsigned char)*p);

    ini.Get_String(ID, "Description", "", buffer, sizeof(buffer));
    int length = 0;
    if (!ini.Get_Bool(ID, "DebugOnly", false)) {
        wchar_t const *text = StringTable::LoadString(buffer, 0, "D:\\Ra2\\Ini.CPP", 0x723);
        for (; text != 0 && text[length] != 0 && length < 0x7F; length++)
            Description[length] = text[length];
    } else {
        // The label itself with the suffix, widened (0x006FA0C0).
        strncat(buffer, " - for debug/testing", sizeof(buffer) - strlen(buffer) - 1);
        for (; buffer[length] != 0 && length < 0x7F; length++)
            Description[length] = (unsigned char)buffer[length];
    }
    Description[length] = 0;
    return true;
}

// game.exe 0x004656F0
void CampaignClass::Read_Campaigns(CCINIClass &ini)
{
    int count = ini.Entry_Count("Battles");
    for (int i = 0; i < count; i++) {
        char name[0x20];
        ini.Get_String("Battles", ini.Get_Entry("Battles", i), "", name, sizeof(name));
        int index = Find_Index(name);
        CampaignClass *campaign = index != -1 ? Campaigns[index] : new CampaignClass(name);
        campaign->Read_INI(ini);
    }
}
