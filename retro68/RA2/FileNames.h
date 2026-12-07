// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// The file names that differ between Red Alert 2 (game.exe 1.006) and
// Yuri's Revenge (gamemd.exe 1.001, the RA2_YURI build, Phase 9): one
// place, so the game code keeps one call site for both programs. Where
// Yuri's Revenge loads a second archive or file beside Red Alert 2's
// (LANGMD.MIX before LANGUAGE.MIX, NTRLMD.MIX before NEUTRAL.MIX, ...),
// the code says so at its call site under #if RA2_YURI.
//
// The gamemd.exe addresses are the instructions that push the name.
#ifndef RA2_FILENAMES_H
#define RA2_FILENAMES_H

#if RA2_YURI
#define RA2_INI_NAME        "RA2MD.INI"      // gamemd.exe 0x006BC0A7 and nine more
#define STRING_TABLE_NAME   "ra2md.str"      // 0x006BD84E (-> RA2MD.CSF in LANGMD.MIX)
#define RULES_PATTERN       "RULEMD*.INI"    // 0x0052CD97
#define RULES_INI_NAME      "RULESMD.INI"    // 0x0052CE23
#define ART_INI_NAME        "ARTMD.INI"      // 0x0052D033
#define AI_INI_NAME         "AIMD.INI"       // 0x0052D357
#define SOUND_INI_NAME      "SOUNDMD.INI"    // 0x0052C6DF
#define EVA_INI_NAME        "EVAMD.INI"      // 0x0052C7AF
#define THEME_INI_NAME      "THEMEMD.INI"    // 0x0052C8B9
#define BATTLE_PATTERN      "BATTLEMD*.INI"  // 0x0052CBA0
#define BATTLE_INI_NAME     "BATTLEMD.INI"   // 0x0052CC4E
#define UI_INI_NAME         "UIMD.INI"       // 0x005352F8
#define MAPSEL_INI_NAME     "MAPSELMD.INI"   // 0x005CEF62
#define MISSION_INI_NAME    "MISSIONMD.INI"  // 0x00686D46
#define MPMODES_INI_NAME    "MPModesMD.ini"  // 0x005D759E
#else
#define RA2_INI_NAME        "RA2.INI"
#define STRING_TABLE_NAME   "ra2.str"
#define RULES_PATTERN       "RULE*.INI"
#define RULES_INI_NAME      "RULES.INI"
#define ART_INI_NAME        "ART.INI"
#define AI_INI_NAME         "AI.INI"
#define SOUND_INI_NAME      "SOUND.INI"
#define EVA_INI_NAME        "EVA.INI"
#define THEME_INI_NAME      "THEME.INI"
#define BATTLE_PATTERN      "BATTLE*.INI"
#define BATTLE_INI_NAME     "BATTLE.INI"
#define UI_INI_NAME         "UI.INI"
#define MAPSEL_INI_NAME     "MAPSEL.INI"
#define MISSION_INI_NAME    "MISSION.INI"
#define MPMODES_INI_NAME    "MPModes.ini"
#endif

#endif
