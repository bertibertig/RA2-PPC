// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// The front-end shell art (Shell.cpp, file name inferred).

#ifndef RA2_SHELL_H
#define RA2_SHELL_H

#include "Surface.h"

class ConvertClass;
struct SHPStruct;

void Init_Shell_Art(void);                                  // 0x006F1B60
void Create_Convert_From_File(char const *name, unsigned char **palette,
                              ConvertClass **convert);      // 0x006F1FA0
void Draw_Shell(Surface *surface, Rect const &window, bool no_buttons);  // 0x006F3A20
int Shell_Button_Count(void);                               // 0x00AC102C
void Draw_Shell_Frame(Surface *surface, Rect const &window, bool no_buttons);  // 0x006F3650
void Draw_Shell_Screen(Surface *surface, Rect const &window, ConvertClass *convert,
                       SHPStruct const *small, SHPStruct const *large);       // 0x006F3930
void Draw_Shell_Top_Panel(Surface *surface, Rect const &clip);              // 0x006F3AC0
void Draw_Shell_Map_Button(Surface *surface, Rect const &clip);             // 0x006F3A60
void Draw_Shell_Main_Screen_Anim(Surface *surface, Rect const &clip);       // 0x006F3B20

// ---- campaign pass 3: the campaign score's art ----
void Load_Campaign_Score_Art(bool soviet);     // 0x006F2710
void Free_Campaign_Score_Art(void);            // 0x006F2750
ConvertClass *Campaign_Score_Convert(void);    // 0x006F2830
SHPStruct *Campaign_Score_Background(void);    // 0x00AC110C
SHPStruct *Campaign_Score_Animation(void);     // 0x00AC1108
void Draw_Campaign_Score_Screen(Surface *surface, Rect const &window);  // 0x006F3BF0
// ---- end ----
void Load_Faction_Art(void);                   // 0x006F2C40
void Free_Faction_Art(void);                   // 0x006F2D00
ConvertClass *Faction_Convert(void);           // 0x006F2DE0
SHPStruct *Faction_Shape(int control);         // part of 0x005E1A80
extern SHPStruct *FactionBackground;           // 0x00AC1074 FSBKGDSM/LG.SHP
#if RA2_YURI
ConvertClass *Faction_Allied_Convert(void);       // gamemd.exe 0x0072DAC0 FSALG.PAL
ConvertClass *Faction_Soviet_Convert(void);       // gamemd.exe 0x0072DAD0 FSSLG.PAL
ConvertClass *Faction_Background_Convert(void);   // gamemd.exe 0x0072DAE0 FSBKGDLG.PAL
void Load_Coop_Setup_Art(void);                   // gamemd.exe 0x0072CF40 (skirmish set-up 0x102)
void Free_Coop_Setup_Art(void);                   // gamemd.exe 0x0072CF90
ConvertClass *Coop_Setup_Convert(void);           // gamemd.exe 0x0072D030
SHPStruct *Coop_Setup_Screen(void);               // gamemd.exe 0x00B0FA18
void Load_Customize_Battle_Art(void);             // gamemd.exe 0x0072D120 (map choice 0x6B)
void Free_Customize_Battle_Art(void);             // gamemd.exe 0x0072D170
ConvertClass *Customize_Battle_Convert(void);     // gamemd.exe 0x0072D210
SHPStruct *Customize_Battle_Screen(void);         // gamemd.exe 0x00B0FAB8
#endif

bool Shell_Loaded(void);                       // 0x006F3460
ConvertClass *Shell_Convert(void);             // 0x006F3480
ConvertClass *Shell2_Convert(void);            // 0x006F34A0
ConvertClass *Small_Button_Anim_Convert(void); // 0x006F34C0
ConvertClass *Main_Button_Convert(void);       // 0x006F2250
ConvertClass *Dialog_Convert(void);            // 0x006F2230
#if RA2_YURI
ConvertClass *Dialog_Convert_Yuri(void);       // gamemd.exe 0x0072B010
ConvertClass *Dialog_Convert_Neutral(void);    // gamemd.exe 0x0072B030
#endif

extern SHPStruct *SideButtonAnim;   // 0x00AC10B8 SDBTNANM.SHP
extern SHPStruct *MainButton;       // 0x00AC10C0 MNBTTN.SHP
extern SHPStruct *DialogBackgroundN;  // 0x00AC1218 PUDLGBGN.SHP (front end)
extern SHPStruct *DialogBackgroundA;  // 0x00AC121C PUDLGBGA.SHP (in game, Allied)
extern SHPStruct *DialogBackgroundS;  // 0x00AC1220 PUDLGBGS.SHP (in game, Soviet)
extern SHPStruct *MainScreenSmall;  // 0x00AC1128 MNSCRNS.SHP
extern SHPStruct *MainScreenLarge;  // 0x00AC1010 MNSCRNL.SHP
extern SHPStruct *SideMapButton;    // 0x00AC0FEC SDMPBTN.SHP
extern SHPStruct *SideWarning;      // 0x00AC10B4 SDWRNTMP.SHP
extern SHPStruct *SideTop;          // 0x00AC10E8 SDTP.SHP
extern Rect *ButtonAnimRect;        // 0x00AC11B4
extern Rect *MapButtonRect;         // 0x00AC11B8
extern Rect *WarningRect;           // 0x00AC11BC
extern Rect *MainScreenRect;        // 0x00AC11C0
extern Rect *SideTopRect;           // 0x00AC11C4
extern Rect *ButtonBackRect;        // 0x00AC11C8
extern Rect *SideBottomRect;        // 0x00AC11CC

#endif
