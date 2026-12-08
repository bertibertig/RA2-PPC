// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// Phase 5 m5.9: the end of a game in game.exe 1.006: the house's win,
// lose and blow-up flags with their BorrowedTime (House.CPP 0x004E7EE0,
// 0x004E80D0, 0x004E7E80, 0x004E82C0), the defeat check of HouseClass::AI
// (0x004E4110), Blowup_All (0x004E7DF0) and MPlayer_Defeated
// (0x004E77F0); then the main loop's end (MainLoop.CPP 0x0053F840), Do_Win
// / Do_Lose (Scenario.CPP 0x0065D7F0 / 0x0065DEC0) and the multiplayer
// score screen (MPScore.cpp 0x005AAA40, dialog 0x108, procedure
// 0x005AAE40). docs/findings.md "Superweapons, victory and defeat (m5.9)".
//
// Not ported: the messages on the tactical view (MessageListClass), the
// network variants (allies, statistics packets), the observer mode's
// view (0x00A3D548 is kept). The campaign's next mission, its score
// screen and the lose box are ported (2113cf9, 1d3f83d).

#include "FileNames.h"
#include "Super.h"

#include <stdlib.h>
#include <string.h>
#include <windows.h>

#include "Aircraft.h"
#include "Building.h"
#include "Combat.h"
#include "Economy.h"
#include "Externs.h"
#include "Foot.h"
#include "Hdata.h"
#include "House.h"
#include "Infantry.h"
#include "Mouse.h"
#include "Ownrdraw.h"
#include "Rules.h"
#include "Scenario.h"
#include "Session.h"
#include "Vox.h"  // m6.2
#include "Stringtable.h"
#include "Techno.h"
#include "Theme.h"
#include "Type.h"
#include "Unit.h"
#include "Widestr.h"
#include "Ccfile.h"    // campaign pass 2
#include "Ccini.h"     // campaign pass 2
#include "Mschoice.h"  // campaign pass 2
#include "Side.h"      // campaign pass 2
#include "Wwmous.h"
#include "Convert.h"  // Phase 5 finishing pass (ui): the score screen's picture
#include "Dsurface.h"  // Phase 5 finishing pass (ui)
#include "Shell.h"    // Phase 5 finishing pass (ui)
#include "Video.h"    // Phase 5 finishing pass (ui)
#include "Campaign.h"  // m6.1: the final movie
#include "Egos.h"      // m6.1: the credits
#include "Movie.h"     // m6.1
#include "Audio.h"     // m6.4: the score's sound
#include "Vocclass.h"  // m6.4
#include "ra2_autotest.h"
#include "ra2_platform.h"

bool PlayerWins = false;      // 0x00A35DB1
bool PlayerLoses = false;     // 0x00A40C78
bool PlayerRestarts = false;  // 0x00866250
int PlayerObserving = 0;      // 0x00A3D548 (the player was defeated and watches)

namespace {

int Borrowed_Left(HouseClass const *house)
{
    HouseClass::VictoryStruct const &v = house->Victory;
    if (v.BorrowedStart == -1)
        return v.BorrowedLeft;
    int left = v.BorrowedLeft - (Frame - v.BorrowedStart);
    return left > 0 ? left : 0;
}

void Borrowed_Set(HouseClass *house)
{
    // ftol(SavourDelay * 900.0): 90 frames. The rounding to a multiple of
    // ten for the network sessions (3, 4) is not ported.
    house->Victory.BorrowedStart = Frame;
    house->Victory.BorrowedLeft = Ftol_Int(SuperRules.SavourDelay * 900.0);
    RA2Log("Frame %d, BorrowedTime == %d", Frame, Borrowed_Left(house));
}

bool Is_Human_For_Win(HouseClass const *house)
{
    if (SessionType == 0)
        return house->IsHuman || house->IsPlayerControl;
    return house->IsHuman;
}

bool Passive(HouseClass const *house)
{
    return house->Type != 0 && house->Type->MultiplayPassive;
}

// game.exe 0x00491D10 on a unit type: the house's count of it.
int Unit_Count(HouseClass const *house, TypeList<UnitTypeClass *> const &list, int i)
{
    return i < list.Count() && list[i] != 0 ? house->Owned_Count(list[i]) : 0;
}

}  // namespace

// game.exe 0x004E7EE0
void HouseClass::Flag_To_Win(bool quiet)
{
    if (Victory.IsToWin || Victory.IsToDie || Victory.IsToLose)
        return;
    Read_Super_Rules();
    Victory.IsToWin = true;
    if (!quiet)
        Borrowed_Set(this);
    if (SessionType == 0 ? (IsHuman || IsPlayerControl) : this == PlayerPtr) {
        // The message (TXT_SCENARIO_WON / TXT_VICTORIOUS) is not ported.
        EVA_Speak("EVA_YouAreVictorious");
        RA2LogAlways("m5.9: %s Flag_To_Win at frame %d (BorrowedTime %d)", IniName, Frame,
                     Borrowed_Left(this));
    }
}

// game.exe 0x004E80D0
void HouseClass::Flag_To_Lose(bool quiet)
{
    Victory.IsToWin = false;
    if (Victory.IsToDie || Victory.IsToLose)
        return;
    Read_Super_Rules();
    Victory.IsToLose = true;
    if (!quiet)
        Borrowed_Set(this);
    if (SessionType == 0 ? (IsHuman || IsPlayerControl) : this == PlayerPtr) {
        EVA_Speak("EVA_YouHaveLost");
        RA2LogAlways("m5.9: %s Flag_To_Lose at frame %d (BorrowedTime %d)", IniName, Frame,
                     Borrowed_Left(this));
    }
}

// game.exe 0x004E7E80
void HouseClass::Flag_To_Die(void)
{
    if (Victory.IsToWin || Victory.IsToDie || Victory.IsToLose)
        return;
    Victory.IsToDie = true;
    Victory.BorrowedStart = Frame;
    Victory.BorrowedLeft = 0;
}

// game.exe 0x004E82C0 (trigger action 0x45)
void HouseClass::Flag_To_Win_Or_Time(void)
{
    if (!Victory.IsToLose && !Victory.IsToWin) {
        Flag_To_Win(false);
        return;
    }
    if (Victory.BorrowedStart == -1)
        Victory.BorrowedStart = Frame;
}

// game.exe 0x004E7DF0: every techno of the house (or in a transport of
// the house) takes its strength as forced damage of Rules +0xC74 (the
// C4Warhead, inferred). The port walks buildings, then the foot objects
// (the exe: the techno vector 0x00A40C24 in creation order).
void HouseClass::Blowup_All(void)
{
    int count = 0;
    for (int i = 0; i < Buildings.Count(); i++) {
        BuildingClass *b = Buildings[i];
        if (b->House != this || !b->IsActive || b->Strength <= 0)
            continue;
        int damage = b->Strength;
        b->Take_Damage(damage, 0, Rule.C4Warhead, 0, true, true);
        count++;
    }
    for (int i = 0; i < Foots.Count(); i++) {
        FootClass *f = Foots[i];
        if (f->House != this || !f->IsActive || f->Strength <= 0)
            continue;
        int damage = f->Strength;
        f->Take_Damage(damage, 0, Rule.C4Warhead, 0, true, true);
        count++;
    }
    RA2LogAlways("m5.9: %s blows up %d objects at frame %d", IniName, count, Frame);
}

// game.exe 0x004E77F0
void HouseClass::MPlayer_Defeated(void)
{
    IsDefeated = true;
    if (this == PlayerPtr) {
        PlayerObserving = 1;
        SuperTargeting = -1;
        EVA_Speak("EVA_PlayerDefeated");
        RA2LogAlways("MPlayer_Defeated: Player %s has been defeated", IniName);
    } else {
        if (!Passive(this))
            EVA_Speak("EVA_PlayerDefeated");
        RA2LogAlways("MPlayer_Defeated: Opponent %s has been defeated", IniName);
    }
    int alive = 0;
    int humans = 0;
    for (int i = 0; i < Houses.Count(); i++) {
        HouseClass *h = Houses[i];
        if (h == 0 || h->IsDefeated || Passive(h))
            continue;
        if (Is_Human_For_Win(h))
            humans++;
        alive++;
    }
    RA2Log("MPlayer_Defeated: Alive = %d, humans = %d", alive, humans);
    for (int i = 0; i < Houses.Count(); i++) {
        HouseClass *a = Houses[i];
        if (a == 0 || a->IsDefeated || (SessionType != 5 && Passive(a)))
            continue;
        for (int j = 0; j < Houses.Count(); j++) {
            HouseClass *b = Houses[j];
            if (b == 0 || b == a || b->IsDefeated || (SessionType != 5 && Passive(b)))
                continue;
            bool enemies = (b->ArrayIndex != a->ArrayIndex && (a->AllyMask & (1u << (b->ArrayIndex & 0x1F))) == 0) ||
                           (a->ArrayIndex != b->ArrayIndex && (b->AllyMask & (1u << (a->ArrayIndex & 0x1F))) == 0);
            if (enemies) {
                if (alive != 1 && humans != 0)
                    return;
                goto done;
            }
        }
    }
    RA2Log("MPlayer_Defeated: All remaining players are allied");
done:
    if (PlayerPtr == 0)
        return;
    if (!PlayerPtr->IsDefeated) {
        RA2Log("MPlayer_Defeated: Flag_To_Win");
        PlayerPtr->Flag_To_Win(false);
    } else {
        RA2Log("MPlayer_Defeated: Flag_To_Lose");
        PlayerPtr->Flag_To_Lose(false);
    }
}

// HouseClass::AI 0x004E4110: the win/lose/blow-up flags at its start,
// the supers loop and the defeat check before the trigger part (m5.6's
// House_Triggers_AI, which LogicClass::AI calls right after this).
void House_Victory_AI(HouseClass *house)
{
    HouseClass::VictoryStruct &v = house->Victory;
    if (v.IsToWin && Borrowed_Left(house) == 0 && (SessionType != 0 || house->AllowWinBlockers < 1)) {
        VoxClass::Wait(0x78);  // m6.2: 0x004E42B8, the victory line ends
        v.IsToWin = false;
        if (SessionType == 0) {
            if (house->IsHuman || house->IsPlayerControl)
                PlayerWins = true;
            else
                PlayerLoses = true;
        } else if (house == PlayerPtr) {
            PlayerWins = true;
        } else {
            PlayerLoses = true;
        }
    }
    if (v.IsToLose && Borrowed_Left(house) == 0) {
        VoxClass::Wait(0x78);  // m6.2: 0x004E43F4
        if (SessionType == 0) {
            if (house->IsHuman || house->IsPlayerControl)
                PlayerLoses = true;
            else
                PlayerWins = true;
        } else if (house == PlayerPtr) {
            PlayerLoses = true;
        } else {
            PlayerWins = true;
        }
    }
    if (v.IsToDie && Borrowed_Left(house) == 0) {
        v.IsToDie = false;
        house->Blowup_All();
    }
    House_Supers_AI(house);
    // The defeat check (multiplayer sessions only).
    if (SessionType == 0 || house->IsDefeated || Frame <= 0 || Passive(house))
        return;
    bool defeated;
#if RA2_YURI
    // gamemd.exe 0x004F8EBD (HouseClass::AI 0x004F8440). Long game: the
    // buildings, the owned units, infantry and aircraft (the counters at
    // +0x5564/+0x5578/+0x558C) and BuildRefinery's third entry (YAREFN,
    // the deployed slave miner; Rules +0x8E4) together; no harvester
    // flag. Short game: the three BaseUnits (AMCV, SMCV, PCV).
    if (!SessionShortGame) {
        int owned = house->CurrentBuildingCount + house->CurrentUnitCount + house->CurrentInfantryCount +
                    house->CurrentAircraftCount;
        TypeList<BuildingTypeClass *> const &refineries = Rule.AIBuildings[RulesClass::AI_BUILD_REFINERY];
        if (refineries.Count() > 2 && refineries[2] != 0)
            owned += house->Owned_Count(refineries[2]);
        defeated = owned == 0;
    } else {
        int mcvs = Unit_Count(house, Rule.BaseUnit, 1) + Unit_Count(house, Rule.BaseUnit, 2) +
                   Unit_Count(house, Rule.BaseUnit, 0);
        defeated = house->CurrentBuildingCount < 1 && mcvs < 1;
    }
#else
    if (!SessionShortGame) {
        defeated = house->CurrentBuildingCount == 0 && house->CurrentAircraftCount == 0 &&
                   house->CurrentInfantryCount == 0;
        if (defeated && house->CurrentUnitCount != 0) {
            int units = house->CurrentUnitCount;
            // Scenario flag 0x800 (harvesters do not count) is not read
            // by the port; it stays clear.
            defeated = units <= 0;
        }
    } else {
        int mcvs = Unit_Count(house, Rule.BaseUnit, 0) + Unit_Count(house, Rule.BaseUnit, 1);
#if RA2_YURI
        // gamemd.exe 0x004F8440 (HouseClass::AI): the third base unit (PCV) too.
        mcvs += Unit_Count(house, Rule.BaseUnit, 2);
#endif
        defeated = house->CurrentBuildingCount == 0 && mcvs < 1;
    }
#endif
    if (!defeated)
        return;
    RA2LogAlways("m5.9: %s is defeated at frame %d (%s game)", house->IniName, Frame,
                 SessionShortGame ? "short" : "long");
    house->Blowup_All();
    house->MPlayer_Defeated();
}

// ===================================================================
// The end of the game (MainLoop.CPP 0x0053F840, Scenario.CPP)
// ===================================================================

namespace {

// The score table (0x00A3F20C, 0x70 bytes per player; 0x005AABD0 fills it).
struct ScoreRow {
    wchar_t Name[0x15];
    int Color;
    int Wins;
    int Lost;     // +0x30 DestroyedBuildings + DestroyedUnits
    int Kills;    // +0x40
    int Built;    // +0x50
    int Score;    // +0x60
};
ScoreRow ScoreRows[8];
int ScoreCount = 0;
unsigned long GameSeconds = 0;

// game.exe 0x005AABD0
void Fill_Scores(void)
{
    ScoreCount = 0;
    for (int i = 0; i < Houses.Count() && ScoreCount < 8; i++) {
        HouseClass *h = Houses[i];
        if (h == 0 || Passive(h) || h == ObserverPtr)
            continue;
        ScoreRow &r = ScoreRows[ScoreCount++];
        memset(&r, 0, sizeof(r));
        Wide_Ncpy(r.Name, h->UIName, 0x14);
        r.Color = h->ColorSchemeIndex;
        if (!h->IsDefeated)
            r.Wins++;
        r.Kills = h->Victory.Kills;
        r.Lost = h->Victory.Losses;
        r.Built = h->Victory.Built;
        if (h->Economy.Harvested > 0)
            r.Score += h->Economy.Harvested;
        if (!h->IsDefeated) {
            int s = r.Score;
            int extra = Scen.Random.Random_Ranged(s / 2, s);
            r.Score = extra + s / 2 + s;
        }
        RA2LogAlways("Score: %s %s kills %d lost %d built %d score %d", h->IniName,
                     r.Wins > 0 ? "Winner" : "Loser", r.Kills, r.Lost, r.Built, r.Score);
    }
}

// The CRT's swprintf for the score's formats (16-bit wchar_t, Widestr.h):
// %d with a flag '0' and a width ("%02d"); other units copied as they are.
void Format_Ints(wchar_t *dest, int size, wchar_t const *format, int const *values, int count)
{
    int out = 0;
    int used = 0;
    for (int i = 0; format != 0 && format[i] != 0 && out < size - 1; i++) {
        if (format[i] != '%') {
            dest[out++] = format[i];
            continue;
        }
        int j = i + 1;
        char spec[8] = {'%', 0};
        int n = 1;
        while (n < 5 && format[j] >= '0' && format[j] <= '9')
            spec[n++] = (char)format[j++];
        if (format[j] != 'd' && format[j] != 'i') {
            dest[out++] = format[i];
            continue;
        }
        spec[n++] = 'd';
        spec[n] = 0;
        char digits[24];
        sprintf(digits, spec, used < count ? values[used] : 0);
        used++;
        for (int d = 0; digits[d] != 0 && out < size - 1; d++)
            dest[out++] = (unsigned char)digits[d];
        i = j;
    }
    dest[out] = 0;
}

void Set_Text(HWND dialog, int id, wchar_t const *text)
{
    HWND item = GetDlgItem(dialog, id);
    if (item != NULL && text != 0)
        SendMessageA(item, 0x4B2, 0, (LPARAM)text);
}

// game.exe 0x005AAE40
INT_PTR CALLBACK Score_Procedure(HWND dialog, UINT message, WPARAM wparam, LPARAM lparam)
{
    LRESULT handled = UI::StandardWndProc(dialog, message, wparam, lparam);
    if (handled != 0)
        return (INT_PTR)handled;
    if (message == WM_COMMAND && LOWORD(wparam) == 0x6D1) {
        int *result = (int *)GetWindowLongA(dialog, DWL_USER);
        if (result != 0)
            *result = 1;
        return 0;
    }
    if (message != 0x497)
        return 0;
    int song = Theme.Find_Index("SCORE");
    if (song >= 0)
        Theme.Play(song);
    wchar_t buffer[0x80];
    int one = 1;
    Format_Ints(buffer, 0x80, StringTable::LoadString("TXT_GAME"), &one, 1);
    Set_Text(dialog, 0x694,
             StringTable::LoadString(SessionType == 5 ? "GUI:SkirmishScore" : "GUI:MultiplayerScore"));
    Set_Text(dialog, 0x6D2, buffer);
    unsigned long s = GameSeconds;
    if (s / 3600 > 99)
        s = 359999;
    int hms[3] = {(int)(s / 3600), (int)(s % 3600 / 60), (int)(s % 3600 % 60)};
    Format_Ints(buffer, 0x80, StringTable::LoadString("TXT_TIME_FORMAT_HOURS"), hms, 3);
    Set_Text(dialog, 0x3EA, buffer);
    // 0x007E5518: per row the name and the four numbers (kills, lost,
    // built, score); sorted by 0x005AAE10 (winners first, then score).
    static int const ids[8][5] = {
        {0x411, 0x419, 0x6A3, 0x6A5, 0x6A6}, {0x412, 0x41A, 0x6A4, 0x6A7, 0x6A8},
        {0x413, 0x41B, 0x6A9, 0x6AA, 0x6AB}, {0x414, 0x41C, 0x6AC, 0x6AD, 0x6AE},
        {0x415, 0x41D, 0x6AF, 0x6B0, 0x6B1}, {0x416, 0x41E, 0x6B2, 0x6B3, 0x6B4},
        {0x417, 0x41F, 0x6B5, 0x6B6, 0x6B7}, {0x418, 0x420, 0x6B8, 0x6B9, 0x6BA}};
    int order[8];
    for (int i = 0; i < ScoreCount; i++)
        order[i] = i;
    for (int i = 1; i < ScoreCount; i++)
        for (int j = i; j > 0; j--) {
            ScoreRow const &a = ScoreRows[order[j - 1]];
            ScoreRow const &b = ScoreRows[order[j]];
            if (a.Wins > b.Wins || (a.Wins == b.Wins && a.Score >= b.Score))
                break;
            int t = order[j];
            order[j] = order[j - 1];
            order[j - 1] = t;
        }
    for (int i = 0; i < ScoreCount; i++) {
        ScoreRow const &r = ScoreRows[order[i]];
        Set_Text(dialog, ids[i][0], r.Name);
        int values[4] = {r.Kills, r.Lost, r.Built, r.Score};
        for (int k = 0; k < 4; k++) {
            Format_Ints(buffer, 0x80, L"%d", &values[k], 1);
            Set_Text(dialog, ids[i][k + 1], buffer);
        }
    }
    return 0;
}

// --- Phase 5 finishing pass (ui): the score screen's picture ---
// Shell.cpp's code range in the exe (0x006F2A30 / 0x006F3CD0 / 0x006F2AB0,
// names inferred); kept here because only the score screen uses it.
SHPStruct *ScoreScreen = 0;          // 0x00AC1104 MPASCRNS/L.SHP, MPSSCRNS/L.SHP
bool ScoreScreenAllocated = false;   // 0x00AC1217
unsigned char *ScorePalette = 0;     // 0x00AC116C MPASCRN.PAL / MPSSCRN.PAL
ConvertClass *ScoreConvert = 0;      // 0x00AC1170
bool ScoreScreenLoaded = false;      // 0x00AC1174

// game.exe 0x006F2A30 (inferred name, __fastcall soviet): the picture of
// the player's side, S at 640 pixels wide, else L, with its palette.
void Load_Score_Screen(bool soviet)
{
    if (ScoreScreenLoaded)
        return;
    char const *name = soviet ? (VideoWidth == 640 ? "MPSSCRNS.SHP" : "MPSSCRNL.SHP")
                              : (VideoWidth == 640 ? "MPASCRNS.SHP" : "MPASCRNL.SHP");
    ScoreScreen = (SHPStruct *)Load_Whole_File_Ex(name, &ScoreScreenAllocated);
    Create_Convert_From_File(soviet ? "MPSSCRN.PAL" : "MPASCRN.PAL", &ScorePalette, &ScoreConvert);
    ScoreScreenLoaded = true;
}

// game.exe 0x006F2AB0 (inferred name)
void Free_Score_Screen(void)
{
    if (!ScoreScreenLoaded)
        return;
    ScoreScreenLoaded = false;
    if (ScoreScreenAllocated) {
        operator delete(ScoreScreen);
        ScoreScreenAllocated = false;
    }
    ScoreScreen = 0;
    if (ScorePalette != 0) {
        operator delete(ScorePalette);
        ScorePalette = 0;
    }
    delete ScoreConvert;
    ScoreConvert = 0;
}

// game.exe 0x006F3CD0 (inferred name, __fastcall surface, window): the
// shell's frame (borders, top box, button backgrounds, column bottom,
// status bar) with the score picture in the main screen's place.
void Draw_Score_Screen(Surface *surface, Rect const &window)
{
    Draw_Shell_Frame(surface, window, false);
    if (ScoreScreen != 0 && ScoreConvert != 0)
        Draw_Shell_Screen(surface, window, ScoreConvert, ScoreScreen, ScoreScreen);
}

// 0x005AAA40's picture: drawn into the hidden surface and shown
// (GScreenClass::DoBlit with the mouse) before the dialog and after it.
void Show_Score_Screen(void)
{
    Rect window = Make_Rect(0, 0, VideoWidth, VideoHeight);
    Draw_Score_Screen(HiddenSurface, window);
    GScreenClass::DoBlit(true, HiddenSurface, 0);
}
// --- end of the score screen's picture ---

// game.exe 0x005AAA40 (through 0x005EAB60): dialog 0x108 until its
// button, over the side's picture (Phase 5 finishing pass, ui). Port
// only: ends with the autotest or the window.
void Score_Screen(void)
{
    Fill_Scores();
    Load_Score_Screen(!Scen.IsAllied);  // Phase 5 finishing pass (ui)
    Show_Score_Screen();
    int result = 0;
    HWND dialog = UI::BeginDialog(0x108, Score_Procedure, 0);
    if (dialog == NULL) {
        RA2LogAlways("m5.9: the score dialog 0x108 failed");
        Free_Score_Screen();  // Phase 5 finishing pass (ui)
        return;
    }
    SetWindowLongA(dialog, DWL_USER, (LONG)&result);
    UI::FocusOnWindow(dialog);
    while (WWMouse != 0 && WWMouse->Get_Mouse_State() != 0)
        WWMouse->Show_Mouse();
    RA2LogAlways("Score screen shown");
    while (result == 0 && UI::Updated() == 0) {
        Call_Back();
        if (MainWindow == NULL || RA2AutotestShouldQuit())
            break;
        Sleep(1);
    }
    if (MainWindow != NULL) {
        UI::EndDialog(dialog);
        Show_Score_Screen();  // Phase 5 finishing pass (ui)
    }
    Free_Score_Screen();
    RA2LogAlways("Score screen closed");
}

}  // namespace

// Main_Loop's end test (0x0053F840's first half).
bool Game_End_Pending(void)
{
    return PlayerWins || PlayerLoses || PlayerRestarts;
}


// ---------------------------------------------------------------------------
// Campaign pass 2: the campaign's end of a mission (Do_Win 0x0065D7F0 and
// Do_Lose 0x0065DEC0 for Session.Type 0; MapSel.CPP 0x0058F510).

namespace {

// game.exe 0x0058F900 / 0x0058FA20 (MapSel.CPP, inferred names): the
// side's stages from MAPSEL.INI ([GDI] for side 0, [Nod] for side 1:
// SideClass IDs; numbered entries naming the stage sections), the stage
// whose Scenario= is the current map (0x005B08A0, ignoring case), its
// first numbered link, the linked stage's Scenario= as the new map
// (0x0065E730) and its index in the side's list (Scen +0x2304). The
// screen 0x0058FA20 builds (the side's font, the map movie MapVQ and the
// overlays) chooses nothing: the exe takes the first link. False when the
// side, the stage or the link is missing ("MapSelect: ..." messages).
bool Map_Select_Next(void)
{
    int side = (PlayerPtr != 0 && PlayerPtr->Type != 0) ? PlayerPtr->Type->Side : -1;
    if (side < 0 || side >= SideClass::Array.Count()) {
        RA2Log("MapSelect: Invalid side!");
        return false;
    }
    char const *side_name = SideClass::Array[side]->ID;
    RA2Log("MapSelect: Side %s", side_name);
    CCFileClass file(MAPSEL_INI_NAME);
    CCINIClass ini;
    if (!file.Is_Available() || ini.Load(file, false, false) == 0 || ini.Entry_Count(side_name) <= 0) {
        RA2Log("MapSelect: Unable to initialize choices!");
        return false;
    }
    // The side's stages: the entries whose key is a number, in order.
    char current[0x40] = "";
    int count = ini.Entry_Count(side_name);
    int stage_number = 0;
    for (int i = 0; i < count && current[0] == 0; i++) {
        char const *key = ini.Get_Entry(side_name, i);
        if (key == 0 || *key < '0' || *key > '9')
            continue;
        char stage[0x40];
        char scenario[0x104];
        ini.Get_String(side_name, key, "", stage, sizeof(stage));
        ini.Get_String(stage, "Scenario", "", scenario, sizeof(scenario));
        if (scenario[0] != 0 && _stricmp(scenario, Scen.FileName) == 0)
            strcpy(current, stage);
    }
    if (current[0] == 0) {
        RA2Log("MapSelect: Invalid stage!");
        return false;
    }
    RA2Log("MapSelect: Stage: %s", current);
    RA2Log("unported: the map selection's screen (0x0058FA20: MapVQ, overlays, the side's font)");
    // 0x0058F96E: the loading theme, then the stage's first link.
    Theme.Play(Theme.Find_Index("LOADING"));
    char link[0x40] = "";
    int links = ini.Entry_Count(current);
    for (int i = 0; i < links && link[0] == 0; i++) {
        char const *key = ini.Get_Entry(current, i);
        if (key != 0 && *key >= '0' && *key <= '9')
            ini.Get_String(current, key, "", link, sizeof(link));
    }
    if (link[0] == 0) {
        RA2Log("MapSelect: Scenario - %s, Stage - %ld", Scen.FileName, 0L);
        return true;  // 0x0058FA0A: the map stays (the exe's path without a link)
    }
    RA2Log("Selected %s", link);
    char scenario[0x104];
    ini.Get_String(link, "Scenario", "", scenario, sizeof(scenario));
    if (scenario[0] != 0) {
        strncpy(Scen.FileName, scenario, sizeof(Scen.FileName) - 1);
        Scen.FileName[sizeof(Scen.FileName) - 1] = 0;
        for (int i = 0; i < count; i++) {
            char const *key = ini.Get_Entry(side_name, i);
            char stage[0x40];
            if (key == 0 || *key < '0' || *key > '9')
                continue;
            ini.Get_String(side_name, key, "", stage, sizeof(stage));
            if (_stricmp(stage, link) == 0)
                break;
            stage_number++;
        }
        Scen.Stage = stage_number;
    }
    RA2Log("MapSelect: Scenario - %s, Stage - %ld", Scen.FileName, (long)Scen.Stage);
    return true;
}

}  // namespace

// ---- campaign pass 3: the campaign score (stlscore.cpp) ----
namespace {

// The par time and the mission time as the score shows them
// ("%02d:%02d:%02d" of t / 216000, t / 3600 % 60, t / 60 % 60).
void Format_Score_Time(wchar_t *buffer, int size, int t)
{
    int hours = t / 60 / 60;
    int hms[3] = {hours / 60, hours % 60, t / 60 % 60};
    Format_Ints(buffer, size, L"%02d:%02d:%02d", hms, 3);
}

// The mission time so far (Scen +0x61C, plus the running part while
// +0x614 holds a start).
int Mission_Time(void)
{
    int t = Scen.ElapsedTimeTotal;
    if (Scen.ElapsedTimeStart != -1)
        t += (int)(GetTickCount() >> 4) - Scen.ElapsedTimeStart;
    return t;
}

// game.exe 0x0069A7D0: the campaign score dialog 0x103. On 0x497 the par
// time of the difficulty (0x6F1), the mission time (0x6F2), the under- or
// over-par title and message (0x6F3/0x6F4; over par when the mission's
// minutes exceed the par's), the kills of the human houses (0x6F6:
// their KilledAircraft/Infantry/Unit/BuildingTypes trackers, House
// +0x2288..+0x3AA0; the port counts HouseClass::Victory.Kills), the
// animation 0x72B told to report its frames, the SCORE theme. On 0x4EC
// (the transition is done) the animation starts (0x4D3); when it wraps
// (0x4D8 with frame 0) it goes on from frame 0x1D. Continue (0x423)
// closes. m6.4: the score's sound (Rules +0x1A8 ScoreAnimSound) plays
// with the animation through the controller 0x00ABD6A0 (set up on 0x497,
// flag 0x00ABD6D4) and ends with Continue or the dialog's end.
AudioController ScoreSound;   // 0x00ABD6A0
bool ScoreSoundSet = false;   // 0x00ABD6D4

INT_PTR CALLBACK Campaign_Score_Procedure(HWND dialog, UINT message, WPARAM wparam, LPARAM lparam)
{
    LRESULT handled = UI::StandardWndProc(dialog, message, wparam, lparam);
    if (handled != 0)
        return (INT_PTR)handled;
    int *result = (int *)GetWindowLongA(dialog, DWL_USER);
    switch (message) {
    case 0x497: {
        ScoreSound.Init();
        ScoreSoundSet = true;
        int par = 0;
        if (Scen.Difficulty >= 0 && Scen.Difficulty <= 2)
            par = Scen.ParTime[Scen.Difficulty];
        wchar_t buffer[0x40];
        Format_Score_Time(buffer, 0x40, par);
        Set_Text(dialog, 0x6F1, buffer);
        int t = Mission_Time();
        Format_Score_Time(buffer, 0x40, t);
        Set_Text(dialog, 0x6F2, buffer);
        bool over = t / 60 > par / 60;
        Set_Text(dialog, 0x6F3, StringTable::LoadString(over ? Scen.OverParTitle : Scen.UnderParTitle));
        Set_Text(dialog, 0x6F4, StringTable::LoadString(over ? Scen.OverParMessage : Scen.UnderParMessage));
        int kills = 0;
        for (int i = 0; i < Houses.Count(); i++)
            if (Houses[i] != 0 && Houses[i]->IsPlayerControl)
                kills += Houses[i]->Victory.Kills;
        HWND anim = GetDlgItem(dialog, 0x72B);
        if (anim != NULL)
            PostMessageA(anim, 0x4D7, 0, (LPARAM)dialog);
        Format_Ints(buffer, 0x40, L"%d", &kills, 1);
        Set_Text(dialog, 0x6F6, buffer);
        RA2LogAlways("Campaign score: par %d, time %d, %s par, kills %d", par, t, over ? "over" : "under", kills);
        RA2LogMemory("score open");  // campaign memory pass
        int song = Theme.Find_Index("SCORE");
        Theme.Play(song);
        return 0;
    }
    case WM_DESTROY:
        if (ScoreSoundSet) {
            ScoreSound.End();
            ScoreSound.Destroy();
            ScoreSoundSet = false;
        }
        return 0;
    case WM_COMMAND:
        if (LOWORD(wparam) == 0x423 && result != 0) {
            *result = 1;
            ScoreSound.End();
        }
        return 0;
    case 0x4D8:
        if (wparam == 0)
            SendDlgItemMessageA(dialog, 0x72B, 0x4D5, 0, 0x1D);
        return 0;
    case 0x4EC:
        ScoreSound.Stop();
        ScoreSound.Set_Event(VocClass::Play_Global(Rules_Sound(0x1A8), 0x2000, 1.0f), 0);
        SendDlgItemMessageA(dialog, 0x72B, 0x4D3, 0, 0);
        return 0;
    default:
        return 0;
    }
}

// game.exe 0x0069A650: the side's score art (0x006F2710), the shell's
// frame with the score background shown (0x006F3BF0, DoBlit), dialog
// 0x103 until Continue (0x005EAB60), the picture shown again, the art
// freed. Port only: the autotest's end closes it.
void Campaign_Score_Screen(void)
{
    Load_Campaign_Score_Art(!Scen.IsAllied);
    Rect window = Make_Rect(0, 0, VideoWidth, VideoHeight);
    Draw_Campaign_Score_Screen(HiddenSurface, window);
    GScreenClass::DoBlit(true, HiddenSurface, 0);
    while (WWMouse != 0 && WWMouse->Get_Mouse_State() != 0)
        WWMouse->Show_Mouse();
    RA2LogAlways("Campaign score shown");
    int result = UI::Run_Shell_Menu(0x103, Campaign_Score_Procedure, false);
    if (MainWindow != NULL) {
        Draw_Campaign_Score_Screen(HiddenSurface, window);
        GScreenClass::DoBlit(true, HiddenSurface, 0);
    }
    Free_Campaign_Score_Art();
    RA2LogAlways("Campaign score closed (%d)", result);
}

}  // namespace
// ---- end ----

namespace {

// ---- campaign pass 2 ----
// game.exe 0x0065D7F0 (Do_Win), the campaign branch (Session.Type 0).
// True when the next mission was started (the game loop goes on).
bool Campaign_Win(void)
{
    // m6.1 (0x0065DA52): the scenario's Win movie (+0x9C4; nothing when
    // -1).
    Play_Movie(Scen.WinMovie, true, true, true);
    // ---- campaign pass 3: the score (0x0069A650) unless SkipScore= ----
    RA2LogMemory("mission won");  // campaign memory pass
    if (!Scen.SkipScore)
        Campaign_Score_Screen();
    if (MainWindow == NULL)
        return false;
    RA2LogMemory("score closed");  // campaign memory pass
    // ---- end ----
    // m6.1 (0x0065DAA8): the PostScore movie (+0x9D0), then the
    // PreMapSelect movie (+0x9D4).
    if (Scen.PostScoreMovie != -1)
        Play_Movie(Scen.PostScoreMovie, true, true, true);
    if (Scen.PreMapSelectMovie != -1)
        Play_Movie(Scen.PreMapSelectMovie, true, true, true);
    // 0x00491A10 (the CD check) is not ported: it passes.
    if (Scen.OneTimeOnly) {
        RA2LogAlways("Do_Win: OneTimeOnly, back to the menu");
        return false;
    }
    if (Scen.EndOfGame) {
        // m6.1 (0x0065DB0A): the campaign's FinalMovie (+0x29C) when the
        // scenario belongs to one, then the credits (0x004B37C0), then the
        // menu.
        RA2LogAlways("Do_Win: EndOfGame, the final movie and the credits");
        if (Scen.ScenarioIndex != -1) {
            CampaignClass const *campaign = CampaignClass::Get(Scen.ScenarioIndex);
            if (campaign != 0)
                Play_Movie(campaign->FinalMovie, true, true, true);
        }
        Show_Credits();
        return false;
    }
    bool selected;
    if (!Scen.SkipMapSelect) {
        selected = Map_Select_Next();
        if (!selected) {
            // 0x0058F58F: the message box, then 0 (back to the menu).
            WWMessageBox box(" ");
            box.Process(StringTable::LoadString("MSG:UnableMapSelect"), StringTable::LoadString("TXT_OK"), 0, 0,
                        0);
        }
    } else {
        RA2LogAlways("unported: SkipMapSelect's next scenario (0x0058F620)");
        selected = false;
    }
    if (!selected)
        return false;
    // 0x004B5AB0 is not ported; Scen +0x834, the campaign's mission
    // number (THEME.INI Scenario=), counts the won mission (m6.4).
    Scen.MissionNumber++;
    RA2LogAlways("Do_Win: next mission %s (stage %d)", Scen.FileName, (int)Scen.Stage);
    if (!Start_Scenario(Scen.FileName, true, Scen.ScenarioIndex)) {
        RA2LogAlways("Do_Win: Start_Scenario failed for %s", Scen.FileName);
        return false;
    }
    return true;
}

// game.exe 0x0065DEC0 (Do_Lose), the campaign branch: the Lose movie
// (+0x9C8), the screen's fade (0x005159B0, not ported), then "replay this
// mission?" (TXT_TO_REPLAY, TXT_YES / TXT_NO): yes reads the scenario
// again (Start_Scenario 0x0065BC70 with the same name and index) and the
// game goes on; no goes back to the menu.
bool Campaign_Lose(void)
{
    Play_Movie(Scen.LoseMovie, true, true, true);  // m6.1 (0x0065E12A)
    RA2Log("unported: the fade 0x005159B0");
    WWMessageBox box(" ");
    int answer = box.Process(StringTable::LoadString("TXT_TO_REPLAY"), StringTable::LoadString("TXT_YES"),
                             StringTable::LoadString("TXT_NO"), 0, 0);
    RA2LogAlways("Do_Lose: replay box answer %d", answer);
    if (answer != 0)
        return false;
    if (!Start_Scenario(Scen.FileName, false, Scen.ScenarioIndex)) {
        RA2LogAlways("Do_Lose: Start_Scenario failed for %s", Scen.FileName);
        return false;
    }
    return true;
}
// ---- end ----

}  // namespace

// 0x0053F840's second half after the loop: Do_Win (0x0065D7F0) or Do_Lose
// (0x0065DEC0); for a skirmish / multiplayer game the score screen, then
// the menu; for the campaign the next mission or the replay (campaign
// pass 2). `seconds` is the game's time. True when a scenario was started
// and the game loop goes on.
bool Game_End_Run(unsigned long seconds)
{
    if (!Game_End_Pending())
        return false;
    bool win = PlayerWins;
    // m6.4: the restart (0x0065E590) sets Scen +0x834 back to 1, so the
    // themes of later missions (THEME.INI Scenario=) are locked again.
    if (PlayerRestarts && !win)
        Scen.MissionNumber = 1;
    PlayerWins = false;
    PlayerLoses = false;
    PlayerRestarts = false;
    GameSeconds = seconds;
    RA2LogAlways("m5.9: %s at frame %d", win ? "Do_Win" : "Do_Lose", Frame);
    // m6.1: both clear GameActive (0x00A40380) and drop the radar's
    // movies (0x005A09E0, 0x0065D850 / 0x0065DF20) first.
    GameActive = false;
    Stop_Radar_Movies();
    // ---- campaign pass 3: Do_Win (0x0065D7F0) stops the mission time ----
    if (win && Scen.ElapsedTimeStart != -1) {
        Scen.ElapsedTimeTotal += (int)(GetTickCount() >> 4) - Scen.ElapsedTimeStart;
        Scen.ElapsedTimeStart = -1;
    }
    // ---- end ----
    bool again = false;
    if (SessionType != 0)
        Score_Screen();
    else
        again = win ? Campaign_Win() : Campaign_Lose();  // campaign pass 2
    PlayerObserving = 0;
    SuperTargeting = -1;
    return again;
}

// Port: the score's counts (TechnoClass::Take_Damage's destroyed branch,
// House Add_Tracking).
void Score_Record_Kill(TechnoClass *victim, TechnoClass *killer)
{
    if (victim != 0 && victim->House != 0)
        victim->House->Victory.Losses++;
    if (killer != 0 && killer->House != 0 && (victim == 0 || killer->House != victim->House))
        killer->House->Victory.Kills++;
}
