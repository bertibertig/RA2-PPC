// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// Globals of game.exe 1.006 that the reconstructed start-up uses. Each
// carries its original address; the names follow the Westwood code base
// (EA's Red Alert source) where the same variable exists there, else they
// are inferred and marked so.

#ifndef RA2_EXTERNS_H
#define RA2_EXTERNS_H

class PKey;
class MixFileClass;
class CCINIClass;

// The fast public key that decrypts encrypted MIX headers (0x00839010,
// 0x81 dwords in the exe).
extern PKey FastKey;

// The archives the start-up mounts (Init.cpp). In the exe the expansion
// archives also go into DynamicVectorClass<MixFileClass*> vectors; the
// port keeps them in MixFileClass's own list (MixFileClass::Mix_List) only.
extern MixFileClass *RA2Mix;       // 0x008374B8 RA2.MIX
extern MixFileClass *LanguageMix;  // 0x008374BC LANGUAGE.MIX
#if RA2_YURI
extern MixFileClass *LangMDMix;    // gamemd.exe 0x00884E04 LANGMD.MIX
#endif
extern MixFileClass *ConquerMix;   // 0x008374E0 CONQUER.MIX
extern MixFileClass *CameoMix;     // 0x008374E4 CAMEO.MIX
extern MixFileClass *CacheMix;     // 0x008374E8 CACHE.MIX
extern MixFileClass *LocalMix;     // 0x008374EC LOCAL.MIX
extern MixFileClass *MapsMix;      // 0x008374F4 MAPS%02d.MIX (inferred name)
extern MixFileClass *MultiMix;     // 0x00837498 MULTI.MIX (inferred name)
extern MixFileClass *ThemeMix;     // 0x00831448 THEME.MIX (inferred name)
extern MixFileClass *SideMix;      // 0x00837500 SIDEC%02d.MIX (inferred name)
extern MixFileClass *SideNCMix;    // 0x00837504 SIDENC%02d.MIX (inferred name)
extern MixFileClass *MoviesMix;    // 0x008374D4 MOVIES%02d.MIX (inferred name)

// The rules database (0x008396D0 points at it in the exe; Init_Rules loads
// RULES.INI into it).
extern CCINIClass *RuleINI;
// ---- campaign pass 2: the rules caches ----
// Counts RulesClass::Initialize calls; the "once per rules file" caches
// (Combat, Production, Objdraw, UnitHarvest, Super) re-read when it
// changes, since a second scenario re-initializes the types the same
// RuleINI describes (the old AnimTypeClass pointers are freed).
extern int RulesGeneration;
// ---- end ----
extern CCINIClass *ArtINI;  // ART.INI (inferred name)
extern CCINIClass *AIINI;   // AI.INI (inferred name)
// RA2.INI, loaded by WinMain and kept (Startup.cpp).
extern CCINIClass RA2INI;   // 0x00839740 (inferred name)
extern bool AllowModeToggle;  // 0x00A40D0B (RA2.INI [Video])

// The display (Winstub.cpp, Init.cpp). The surfaces are DSurfaces; the
// exe keeps them as Surface pointers.
#include <windows.h>
#include "Surface.h"
class DSurface;
extern HWND MainWindow;                 // 0x00B263D8
extern bool GameInFocus;                // 0x00A40D28
extern bool Windowed;                   // 0x00851CB0
extern Rect ScreenRect;                 // 0x00839640 {0, 0, width, height}
extern Rect TacticalRect;               // 0x00839630 the tactical view
extern int SidebarWidth;                // 0x007ADD80 (168)
extern DSurface *PrimarySurface;        // 0x00839950
extern DSurface *HiddenSurface;         // 0x00839954
extern DSurface *AlternateSurface;      // 0x00839958
extern DSurface *TempSurface;           // 0x0083995C
extern DSurface *CompositeSurface;      // 0x00839964
extern DSurface *TileSurface;           // 0x00839944
extern DSurface *SidebarSurface;        // 0x00839948
void Create_Main_Window(HINSTANCE instance, int command_show, int width, int height);  // 0x00737BD0
void Process_Windows_Messages(void);                                                   // 0x005B5EE0
void Add_Modeless_Dialog(HWND dialog);                                                 // 0x005B6000
void Remove_Modeless_Dialog(HWND dialog);                                              // 0x005B6060
extern bool FocusChanged;               // 0x008523DC
extern HINSTANCE ProgramInstance;       // 0x00B26180
bool Allocate_Surfaces(Rect const &hidden, Rect const &composite, Rect const &tile,
                       Rect const &sidebar, bool keephidden);                          // 0x00519500

// The mouse (Init.cpp; WWMouseClass in Wwmous.h).
class ConvertClass;
struct SHPStruct;
extern ConvertClass *MouseDrawer;   // 0x008323C8 MOUSEPAL.PAL (inferred name)
extern SHPStruct *MouseShape;       // 0x00ABD488 MOUSE.SHP (inferred name)

// Start-up steps (Init.cpp, Conquer.cpp).
bool Parse_Command_Line(int argc, char *argv[]);  // game.exe 0x00515110
int Init_Game(void);                               // game.exe 0x005116A0, 0 = ok
bool Init_Bootstrap_Mixfiles(void);                // game.exe 0x00515C90
bool Init_Expansion_Mixfiles(void);                // game.exe 0x00515AF0
bool Init_Secondary_Mixfiles(void);                // game.exe 0x00515E70
bool Init_Rules(void);                             // game.exe 0x005129C0
void Init_Campaigns(void);                         // game.exe 0x005127F0 (inferred name)
void Main_Game(void);                              // game.exe 0x00481BF0
void Call_Back(void);                              // game.exe 0x00481FB0 (Game::CallBack, partial)
int Main_Menu(void);                               // game.exe 0x00516F00 (inferred name)
void Shell_Focus_Redraw(bool force);               // game.exe 0x00517370 (inferred name)
void Options_Dialog(void);                         // game.exe 0x00542460 (inferred name, MainOpt.cpp)
int Select_Game(void);                             // game.exe 0x005135F0 (inferred name), 0 = quit
void Start_Menu_TV(HWND dialog);                   // game.exe 0x005115F0 (inferred name)
// 0x00A40380 (inferred name): a scenario runs (Start_Scenario and
// Load_Game set it; the end of the game loop, the restart and Load clear
// it; Play_Movie by index holds it clear). MainLoop's music check reads it.
extern bool GameActive;
extern bool FrontEndMenus;                         // 0x00A40958 (inferred name; Mschoice.cpp)

// The title screen Init_Game shows while it loads (Init.cpp).
void Load_Title_Screen(void);                      // game.exe 0x00516560 (inferred name)
bool Init_Side_Art(int side);  // game.exe 0x0051A330 (inferred name)
void *Load_Whole_File_Ex(char const *name, bool *allocated);  // game.exe 0x00495270
void Draw_Shell_Background(Surface *surface, bool blit);    // game.exe 0x005159B0 (inferred name)
long long Audio_Get_Time(void);                              // game.exe 0x004092D0 (inferred name; Audio.cpp)
extern long long TitleScreenEndTime;                         // 0x00A41668

extern bool AudioAllowed; // 0x007F4CC8

// ---- Phase 5 m5.1 ----
extern int Frame;  // 0x00A40D2C the logic frame counter (Conquer.cpp)
// ---- end m5.1 ----

#endif
