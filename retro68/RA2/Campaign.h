// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// Campaign.cpp of game.exe 1.006 (assert path D:\Ra2\Campaign.cpp): the
// campaigns BATTLE*.INI lists ([Battles]), one CampaignClass each (an
// AbstractTypeClass, 0x3A0 bytes, vtable 0x0079D6A0). The port keeps the
// fields the front end needs; the class hierarchy (AbstractTypeClass,
// the COM interfaces, saving) follows with the game logic.

#ifndef RA2_CAMPAIGN_H
#define RA2_CAMPAIGN_H

class CCINIClass;

class CampaignClass
{
public:
    // game.exe 0x00465450 (YRpp CampaignClass::CampaignClass)
    explicit CampaignClass(char const *name);

    // game.exe 0x004655C0 (vtable +0x64, Read_INI)
    bool Read_INI(CCINIClass &ini);

    // game.exe 0x00465580 (__fastcall name): the index of the campaign
    // `name` (case-insensitive), -1 when there is none.
    static int Find_Index(char const *name);

    // game.exe 0x004656F0 (inferred name Read_Campaigns, __fastcall ini):
    // every campaign of the file's [Battles] list made (once per name)
    // and read from its section.
    static void Read_Campaigns(CCINIClass &ini);

    static int Count(void);                  // 0x00A35D70
    static CampaignClass *Get(int index);    // 0x00A35D64[index]

    char ID[0x18];               // +0x24 (AbstractClass ID)
    char Name[0x31];             // +0x64 Name=
    char UIName[0x20];           // +0x3D UIName= (the exe overlaps it with ID's tail)
    int CD;                      // +0x98 CD= (-1)
    char Scenario[0x200];        // +0x9C Scenario= (upper case)
    char FinalMovie[0x20];       // +0x29C FinalMovie= (the exe keeps the movie index, -1)
    wchar_t Description[0x80];   // +0x2A0 Description= (a CSF label, loaded)
};

#endif
