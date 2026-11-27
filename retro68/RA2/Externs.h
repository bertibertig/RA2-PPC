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
extern MixFileClass *ConquerMix;   // 0x008374E0 CONQUER.MIX
extern MixFileClass *CameoMix;     // 0x008374E4 CAMEO.MIX
extern MixFileClass *CacheMix;     // 0x008374E8 CACHE.MIX
extern MixFileClass *LocalMix;     // 0x008374EC LOCAL.MIX
extern MixFileClass *MapsMix;      // 0x008374F4 MAPS%02d.MIX (inferred name)
extern MixFileClass *MultiMix;     // 0x00837498 MULTI.MIX (inferred name)
extern MixFileClass *ThemeMix;     // 0x00831448 THEME.MIX (inferred name)
extern MixFileClass *MoviesMix;    // 0x008374D4 MOVIES%02d.MIX (inferred name)

// The rules database (0x008396D0 points at it in the exe; Init_Rules loads
// RULES.INI into it).
extern CCINIClass *RuleINI;
extern CCINIClass *ArtINI;  // ART.INI (inferred name)
extern CCINIClass *AIINI;   // AI.INI (inferred name)

// Start-up steps (Init.cpp, Conquer.cpp).
bool Parse_Command_Line(int argc, char *argv[]);  // game.exe 0x00515110
int Init_Game(void);                               // game.exe 0x005116A0, 0 = ok
bool Init_Bootstrap_Mixfiles(void);                // game.exe 0x00515C90
bool Init_Expansion_Mixfiles(void);                // game.exe 0x00515AF0
bool Init_Secondary_Mixfiles(void);                // game.exe 0x00515E70
bool Init_Rules(void);                             // game.exe 0x005129C0
void Main_Game(void);                              // game.exe 0x00481BF0

// Phase 1: the screen Main_Game shows instead of the menu (Phase1Screen.cpp).
void Phase1_Show_Test_Frame(void);

#endif
