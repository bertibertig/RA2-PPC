// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// The front-end shell art of game.exe 1.006: the dialog and main-menu
// shapes and palettes, the layout of the main-menu frame (the top-right
// box, the button column, the bottom bar) and the code that draws it.
// File name inferred (the exe places these functions among the dialog
// code at 0x006F1B60..0x006F3E70, without an assert string); function
// names are inferred too (re/symbols/functions.csv).

#include "Externs.h"
#include "Shell.h"

#include "Convert.h"
#include "Dsurface.h"
#include "Mixfile.h"
#include "Shape.h"
#include "Video.h"
#include "ra2_platform.h"

// Loaded by Init_Shell_Art (0x006F1B60); the flags say whether the data
// was allocated (else it lives in a cached archive).
SHPStruct *DialogBackgroundN;  // 0x00AC1218 PUDLGBGN.SHP
SHPStruct *DialogBackgroundA;  // 0x00AC121C PUDLGBGA.SHP
SHPStruct *DialogBackgroundS;  // 0x00AC1220 PUDLGBGS.SHP
SHPStruct *MainButton;                // 0x00AC10C0 MNBTTN.SHP
static bool DialogShapeAllocated[4];  // 0x00AC1224..0x00AC1227
static unsigned char *DialogPalette;  // 0x00AC1130 DIALOG.PAL
static ConvertClass *DialogConvert;   // 0x00AC1134
static unsigned char *MainButtonPalette;  // 0x00AC1138 MAINBTTN.PAL
#if RA2_YURI
// Yuri's Revenge's popup art (gamemd.exe 0x0072AA40, the names from the
// table at 0x00844B9C): Yuri's picture and two more palettes. Out of the
// game the popup is PUDLGBGN with DIALOGN.PAL (0x0072B030); in the game
// PUDLGBGA/S with DIALOG.PAL, the Yuri side PUDLGBGY with DIALOGY.PAL
// (0x006221E0).
SHPStruct *DialogBackgroundY;               // 0x00B0FC8C PUDLGBGY.SHP
static bool DialogBackgroundYAllocated;     // 0x00B0FC93
static unsigned char *DialogPaletteY;       // 0x00B0FB6C DIALOGY.PAL
static ConvertClass *DialogConvertY;        // 0x00B0FB70
static unsigned char *DialogPaletteN;       // 0x00B0FB5C DIALOGN.PAL
static ConvertClass *DialogConvertN;        // 0x00B0FB60
#endif
static ConvertClass *MainButtonConvert;   // 0x00AC113C (0x006F2250 returns it)

// The main-menu frame (Load_Shell_Shapes 0x006F3D50).
SHPStruct *SideButtonAnim;             // 0x00AC10B8 SDBTNANM.SHP
SHPStruct *SideMapButton;       // 0x00AC0FEC SDMPBTN.SHP
SHPStruct *SideWarning;         // 0x00AC10B4 SDWRNTMP.SHP
SHPStruct *MainScreenSmall;            // 0x00AC1128 MNSCRNS.SHP (640x480)
SHPStruct *MainScreenLarge;            // 0x00AC1010 MNSCRNL.SHP
SHPStruct *SideTop;             // 0x00AC10E8 SDTP.SHP
static SHPStruct *SideButtonBack;      // 0x00AC107C SDBTNBKGD.SHP
static SHPStruct *SideBottom;          // 0x00AC1044 SDBTM.SHP
static SHPStruct *LowerScreenSmall;    // 0x00AC10D8 LWSCRNS.SHP
static SHPStruct *LowerScreenLarge;    // 0x00AC1060 LWSCRNL.SHP
static bool ShellShapeAllocated[10];   // 0x00AC122C..0x00AC1235

static unsigned char *ShellPalette;       // 0x00AC1184 SHELL.PAL
static ConvertClass *ShellConvert;        // 0x00AC1188
static unsigned char *Shell2Palette;      // 0x00AC118C SHELL2.PAL
static ConvertClass *Shell2Convert;       // 0x00AC1190
static unsigned char *ButtonAnimPalette;  // 0x00AC1194 SDBTNANM.PAL
static ConvertClass *ButtonAnimConvert;   // 0x00AC1198

static bool ShellLoaded = false;  // 0x00AC119C

// The layout (Calc_Shell_Layout 0x006F3E70), each a `new Rect` in the exe.
Rect *ButtonAnimRect;    // 0x00AC11B4
Rect *MapButtonRect;     // 0x00AC11B8
Rect *WarningRect;       // 0x00AC11BC
Rect *MainScreenRect;    // 0x00AC11C0
Rect *SideTopRect;       // 0x00AC11C4
Rect *ButtonBackRect;           // 0x00AC11C8
Rect *SideBottomRect;           // 0x00AC11CC
static Rect *LowerScreenRect;   // 0x00AC11D0
static int ShellButtonCount;    // 0x00AC102C

int Shell_Button_Count(void)
{
    return ShellButtonCount;
}

// game.exe 0x006F3460, 0x006F3480, 0x006F34A0, 0x006F34C0, 0x006F2250
// (inferred names except YRpp's OwnerDraw::GetSmallButtonAnimConvert):
// getters the dialog code uses.
bool Shell_Loaded(void) { return ShellLoaded; }
ConvertClass *Shell_Convert(void) { return ShellConvert; }
ConvertClass *Shell2_Convert(void) { return Shell2Convert; }
ConvertClass *Small_Button_Anim_Convert(void) { return ButtonAnimConvert; }
ConvertClass *Main_Button_Convert(void) { return MainButtonConvert; }

// game.exe 0x006F1FA0 (inferred name): a palette file (6-bit) into a new
// 768-byte palette (<<2) and a ConvertClass for it on the Alternate
// surface.
void Create_Convert_From_File(char const *name, unsigned char **palette, ConvertClass **convert)
{
    bool allocated = false;
    unsigned char const *data = (unsigned char const *)Load_Whole_File_Ex(name, &allocated);

    unsigned char *pal = (unsigned char *)operator new(768);
    for (int i = 0; i < 768; i++) {
        pal[i] = 0;
    }
    *palette = pal;
    // The exe reads the file without checking it was found.
    if (data != 0) {
        for (int i = 0; i < 768; i++) {
            pal[i] = (unsigned char)(data[i] << 2);
        }
    } else {
        RA2Log("Create_Convert_From_File: %s not found", name);
    }
    if (allocated) {
        operator delete((void *)data);
    }
    *convert = new ConvertClass(pal, pal, AlternateSurface, 1, false);
}

// game.exe 0x006F3D50 (inferred name)
static void Load_Shell_Shapes(void)
{
    SideButtonAnim = (SHPStruct *)Load_Whole_File_Ex("SDBTNANM.SHP", &ShellShapeAllocated[0]);
    SideMapButton = (SHPStruct *)Load_Whole_File_Ex("SDMPBTN.SHP", &ShellShapeAllocated[1]);
    SideWarning = (SHPStruct *)Load_Whole_File_Ex("SDWRNTMP.SHP", &ShellShapeAllocated[2]);
    MainScreenSmall = (SHPStruct *)Load_Whole_File_Ex("MNSCRNS.SHP", &ShellShapeAllocated[3]);
    MainScreenLarge = (SHPStruct *)Load_Whole_File_Ex("MNSCRNL.SHP", &ShellShapeAllocated[4]);
    SideTop = (SHPStruct *)Load_Whole_File_Ex("SDTP.SHP", &ShellShapeAllocated[5]);
    SideButtonBack = (SHPStruct *)Load_Whole_File_Ex("SDBTNBKGD.SHP", &ShellShapeAllocated[6]);
    SideBottom = (SHPStruct *)Load_Whole_File_Ex("SDBTM.SHP", &ShellShapeAllocated[7]);
    LowerScreenSmall = (SHPStruct *)Load_Whole_File_Ex("LWSCRNS.SHP", &ShellShapeAllocated[8]);
    LowerScreenLarge = (SHPStruct *)Load_Whole_File_Ex("LWSCRNL.SHP", &ShellShapeAllocated[9]);
}

// game.exe 0x006F3E30 (inferred name)
static void Load_Shell_Palettes(void)
{
    Create_Convert_From_File("SHELL.PAL", &ShellPalette, &ShellConvert);
    Create_Convert_From_File("SHELL2.PAL", &Shell2Palette, &Shell2Convert);
    Create_Convert_From_File("SDBTNANM.PAL", &ButtonAnimPalette, &ButtonAnimConvert);
}

static Rect *New_Rect(int x, int y, int w, int h)
{
    Rect *rect = new Rect;
    *rect = Make_Rect(x, y, w, h);
    return rect;
}

// game.exe 0x006F3E70 (inferred name, __fastcall width, height): the
// main-menu frame for a screen size. From 1024x768 on the frame keeps its
// 800x600 layout, centred.
static void Calc_Shell_Layout(int width, int height)
{
    int offx = 0;
    int right = width;
    if (width >= 1024) {
        offx = (width - 800) / 2;
        right = width - offx;
    }
    int offy = 0;
    int inner = height;   // the frame's height
    int bottom = height;  // its bottom edge
    if (height >= 768) {
        offy = (height - 600) / 2;
        bottom = height - offy;
        inner = height - offy * 2;
    }

    int w = SHP_Get_Width(width != 640 ? MainScreenLarge : MainScreenSmall);
    int h = SHP_Get_Height(height != 480 ? MainScreenLarge : MainScreenSmall);
    MainScreenRect = New_Rect(offx, offy, w, h);

    int topw = SHP_Get_Width(SideTop);
    int topx = right - topw;
    SideTopRect = New_Rect(topx, offy, topw, SHP_Get_Height(SideTop));
    WarningRect = New_Rect(topx, offy, topw, SHP_Get_Height(SideWarning));
    ButtonBackRect = New_Rect(topx, SideTopRect->Height + offy, topw, SHP_Get_Height(SideButtonBack));

    int animw = SHP_Get_Width(SideButtonAnim);
    ButtonAnimRect = New_Rect(ButtonBackRect->X + ButtonBackRect->Width - animw, ButtonBackRect->Y,
                              animw, SHP_Get_Height(SideButtonAnim));

    int mapw = SHP_Get_Width(SideMapButton);
    int maph = SHP_Get_Height(SideMapButton);
    MapButtonRect = New_Rect(right - mapw, ButtonBackRect->Height + ButtonBackRect->Y - maph, mapw, maph);

    ShellButtonCount = (inner - SideTopRect->Height) / ButtonBackRect->Height;
    int buttons = ButtonBackRect->Height * ShellButtonCount;
    int bottomw = SHP_Get_Width(SideBottom);
    SideBottomRect = New_Rect(right - bottomw, ButtonBackRect->Y + buttons, bottomw,
                              inner - (SideTopRect->Height + buttons));

    int loww = SHP_Get_Width(width != 640 ? LowerScreenLarge : LowerScreenSmall);
    int lowh = SHP_Get_Height(height != 480 ? LowerScreenLarge : LowerScreenSmall);
    LowerScreenRect = New_Rect(offx, bottom - lowh, loww, lowh);
}

// game.exe 0x0051A2B0 (inferred name): (re)mount NEUTRAL.MIX, which holds
// the main-menu shapes.
static MixFileClass *NeutralMix = 0;  // 0x008374F0

#if RA2_YURI
static MixFileClass *NeutralMDMix = 0;  // gamemd.exe 0x00884E58

// gamemd.exe 0x00534E50: NTRLMD.MIX, then NEUTRAL.MIX (each released
// first, NEUTRAL's before NTRLMD's).
static bool Mount_Neutral_Mix(void)
{
    if (NeutralMix != 0) {
        RA2Log("Releasing %s", NeutralMix->Filename);
        delete NeutralMix;
        NeutralMix = 0;
    }
    if (NeutralMDMix != 0) {
        RA2Log("Releasing %s", NeutralMDMix->Filename);
        delete NeutralMDMix;
        NeutralMDMix = 0;
    }
    NeutralMDMix = new MixFileClass("NTRLMD.MIX", &FastKey);
    if (NeutralMDMix == 0)
        return false;
    RA2Log("LOADED NTRLMD.MIX");
    NeutralMix = new MixFileClass("NEUTRAL.MIX", &FastKey);
    if (NeutralMix == 0)
        return false;
    RA2Log("LOADED NEUTRAL.MIX");
    return true;
}
#else
static bool Mount_Neutral_Mix(void)
{
    if (NeutralMix != 0) {
        RA2Log("Releasing %s", NeutralMix->Filename);
        delete NeutralMix;
        NeutralMix = 0;
    }
    NeutralMix = new MixFileClass("NEUTRAL.MIX", &FastKey);
    if (NeutralMix == 0) {
        return false;
    }
    RA2Log("LOADED NEUTRAL.MIX");
    return true;
}
#endif

static void Load_Main_Menu_Art(void)
{
    Mount_Neutral_Mix();
    Load_Shell_Shapes();
    Load_Shell_Palettes();
    Calc_Shell_Layout(VideoWidth, VideoHeight);
    ShellLoaded = true;
}

// game.exe 0x006F1B60 (inferred name): called by Init_Game before the
// title screen; the dialog backgrounds and their palettes, then the
// main-menu frame once.
void Init_Shell_Art(void)
{
    DialogBackgroundN = (SHPStruct *)Load_Whole_File_Ex("PUDLGBGN.SHP", &DialogShapeAllocated[0]);
    DialogBackgroundA = (SHPStruct *)Load_Whole_File_Ex("PUDLGBGA.SHP", &DialogShapeAllocated[1]);
    DialogBackgroundS = (SHPStruct *)Load_Whole_File_Ex("PUDLGBGS.SHP", &DialogShapeAllocated[2]);
#if RA2_YURI
    DialogBackgroundY = (SHPStruct *)Load_Whole_File_Ex("PUDLGBGY.SHP", &DialogBackgroundYAllocated);
#endif
    MainButton = (SHPStruct *)Load_Whole_File_Ex("MNBTTN.SHP", &DialogShapeAllocated[3]);
    Create_Convert_From_File("DIALOG.PAL", &DialogPalette, &DialogConvert);
#if RA2_YURI
    Create_Convert_From_File("DIALOGY.PAL", &DialogPaletteY, &DialogConvertY);
    Create_Convert_From_File("DIALOGN.PAL", &DialogPaletteN, &DialogConvertN);
#endif
    Create_Convert_From_File("MAINBTTN.PAL", &MainButtonPalette, &MainButtonConvert);
    if (!ShellLoaded) {
        Load_Main_Menu_Art();
    }
}

// ---- campaign pass 3: the campaign score's art (dialogs 0x103/0xBC7) ----
// game.exe 0x006F2710..0x006F2840 (TextLabel.cpp's range in the exe,
// inferred names): the side's background, title and animation, "SM" at
// 640 pixels wide, else "MD" (names through 0x007F8750..0x007F877C), and
// ASCORE.PAL / SSCORE.PAL (0x007F8708 / 0x007F870C).
static SHPStruct *ScoreBackground;          // 0x00AC110C A/SSCRBKSM / A/SSCRBKMD.SHP
static SHPStruct *ScoreTitle;               // 0x00AC10F0 A/SSCRTSM / A/SSCRTMD.SHP
static SHPStruct *ScoreAnimation;           // 0x00AC1108 A/SSCRASM / A/SSCRAMD.SHP
static bool ScoreShapeAllocated[3];         // 0x00AC1214..0x00AC1216
static unsigned char *CampaignScorePalette; // 0x00AC1160
static ConvertClass *CampaignScoreConvert;  // 0x00AC1164
static bool CampaignScoreLoaded;            // 0x00AC1168

// game.exe 0x006F2710 (0x006F2840 the shapes)
void Load_Campaign_Score_Art(bool soviet)
{
    if (CampaignScoreLoaded)
        return;
    bool small = VideoWidth == 640;
    if (soviet) {
        ScoreBackground = (SHPStruct *)Load_Whole_File_Ex(small ? "SSCRBKSM.SHP" : "SSCRBKMD.SHP",
                                                          &ScoreShapeAllocated[0]);
        ScoreTitle = (SHPStruct *)Load_Whole_File_Ex(small ? "SSCRTSM.SHP" : "SSCRTMD.SHP", &ScoreShapeAllocated[1]);
        ScoreAnimation = (SHPStruct *)Load_Whole_File_Ex(small ? "SSCRASM.SHP" : "SSCRAMD.SHP",
                                                         &ScoreShapeAllocated[2]);
    } else {
        ScoreBackground = (SHPStruct *)Load_Whole_File_Ex(small ? "ASCRBKSM.SHP" : "ASCRBKMD.SHP",
                                                          &ScoreShapeAllocated[0]);
        ScoreTitle = (SHPStruct *)Load_Whole_File_Ex(small ? "ASCRTSM.SHP" : "ASCRTMD.SHP", &ScoreShapeAllocated[1]);
        ScoreAnimation = (SHPStruct *)Load_Whole_File_Ex(small ? "ASCRASM.SHP" : "ASCRAMD.SHP",
                                                         &ScoreShapeAllocated[2]);
    }
    Create_Convert_From_File(soviet ? "SSCORE.PAL" : "ASCORE.PAL", &CampaignScorePalette, &CampaignScoreConvert);
    CampaignScoreLoaded = true;
}

// game.exe 0x006F2750
void Free_Campaign_Score_Art(void)
{
    if (!CampaignScoreLoaded)
        return;
    CampaignScoreLoaded = false;
    SHPStruct **shapes[3] = {&ScoreBackground, &ScoreTitle, &ScoreAnimation};
    for (int i = 0; i < 3; i++) {
        if (ScoreShapeAllocated[i]) {
            operator delete(*shapes[i]);
            ScoreShapeAllocated[i] = false;
        }
        *shapes[i] = 0;
    }
    if (CampaignScorePalette != 0) {
        operator delete(CampaignScorePalette);
        CampaignScorePalette = 0;
    }
    delete CampaignScoreConvert;
    CampaignScoreConvert = 0;
}

// game.exe 0x006F2830
ConvertClass *Campaign_Score_Convert(void) { return CampaignScoreConvert; }
SHPStruct *Campaign_Score_Background(void) { return ScoreBackground; }  // 0x00AC110C
SHPStruct *Campaign_Score_Animation(void) { return ScoreAnimation; }    // 0x00AC1108 (part of 0x005E1A80)
// ---- end ----

// The faction choice (campaign dialog 0x94): the three emblems, the
// background and their palette, loaded while the dialog is open.
static SHPStruct *FactionAllied;            // 0x00AC1120 FSASM.SHP / FSALG.SHP
static SHPStruct *FactionBootCamp;          // 0x00AC1040 FSBCSM.SHP / FSBCLG.SHP
static SHPStruct *FactionSoviet;            // 0x00AC10FC FSSSM.SHP / FSSLG.SHP
SHPStruct *FactionBackground;               // 0x00AC1074 FSBKGDSM.SHP / FSBKGDLG.SHP
static bool FactionShapeAllocated[4];       // 0x00AC1228..0x00AC122B
static unsigned char *FactionPalette;       // 0x00AC1178 FSSCRN.PAL
static ConvertClass *FactionConvert;        // 0x00AC117C
#if RA2_YURI
static unsigned char *FactionAlliedPalette;       // gamemd.exe 0x00B0FCB0 FSALG.PAL
static ConvertClass *FactionAlliedConvert;        // 0x00B0FCB4
static unsigned char *FactionSovietPalette;       // 0x00B0FCB8 FSSLG.PAL
static ConvertClass *FactionSovietConvert;        // 0x00B0FCBC
static unsigned char *FactionBackgroundPalette;   // 0x00B0FCC0 FSBKGDLG.PAL
static ConvertClass *FactionBackgroundConvert;    // 0x00B0FCC4

static void Free_Palette_Convert(unsigned char **palette, ConvertClass **convert)
{
    if (*palette != 0) {
        operator delete(*palette);
        *palette = 0;
    }
    delete *convert;
    *convert = 0;
}
#endif

// game.exe 0x006F2C40 (inferred name): the 640x480 ("SM") or larger
// ("LG") art (names through the pointers 0x007F8790..0x007F87AC) and
// FSSCRN.PAL (0x007F8718).
void Load_Faction_Art(void)
{
    bool small = VideoWidth == 640;
#if RA2_YURI
    // gamemd.exe 0x0072D9A0: no boot camp; its slot gets the Soviet
    // emblem a second time. Each large picture has its own palette
    // (also used at 640x480).
    FactionAllied = (SHPStruct *)Load_Whole_File_Ex(small ? "FSASM.SHP" : "FSALG.SHP", &FactionShapeAllocated[0]);
    FactionBootCamp = (SHPStruct *)Load_Whole_File_Ex(small ? "FSSSM.SHP" : "FSSLG.SHP",
                                                      &FactionShapeAllocated[1]);
    FactionSoviet = (SHPStruct *)Load_Whole_File_Ex(small ? "FSSSM.SHP" : "FSSLG.SHP", &FactionShapeAllocated[2]);
    FactionBackground = (SHPStruct *)Load_Whole_File_Ex(small ? "FSBKGDSM.SHP" : "FSBKGDLG.SHP",
                                                        &FactionShapeAllocated[3]);
    Create_Convert_From_File("FSSCRN.PAL", &FactionPalette, &FactionConvert);
    Create_Convert_From_File("FSALG.PAL", &FactionAlliedPalette, &FactionAlliedConvert);
    Create_Convert_From_File("FSSLG.PAL", &FactionSovietPalette, &FactionSovietConvert);
    Create_Convert_From_File("FSBKGDLG.PAL", &FactionBackgroundPalette, &FactionBackgroundConvert);
#else
    FactionAllied = (SHPStruct *)Load_Whole_File_Ex(small ? "FSASM.SHP" : "FSALG.SHP", &FactionShapeAllocated[0]);
    FactionBootCamp = (SHPStruct *)Load_Whole_File_Ex(small ? "FSBCSM.SHP" : "FSBCLG.SHP",
                                                      &FactionShapeAllocated[1]);
    FactionSoviet = (SHPStruct *)Load_Whole_File_Ex(small ? "FSSSM.SHP" : "FSSLG.SHP", &FactionShapeAllocated[2]);
    FactionBackground = (SHPStruct *)Load_Whole_File_Ex(small ? "FSBKGDSM.SHP" : "FSBKGDLG.SHP",
                                                        &FactionShapeAllocated[3]);
    Create_Convert_From_File("FSSCRN.PAL", &FactionPalette, &FactionConvert);
#endif
}

// game.exe 0x006F2D00 (inferred name)
void Free_Faction_Art(void)
{
    SHPStruct **shapes[4] = {&FactionAllied, &FactionBootCamp, &FactionSoviet, &FactionBackground};
    for (int i = 0; i < 4; i++) {
        if (FactionShapeAllocated[i]) {
            operator delete(*shapes[i]);
            FactionShapeAllocated[i] = false;
        }
        *shapes[i] = 0;
    }
    if (FactionPalette != 0) {
        operator delete(FactionPalette);
        FactionPalette = 0;
    }
    delete FactionConvert;
    FactionConvert = 0;
#if RA2_YURI
    Free_Palette_Convert(&FactionAlliedPalette, &FactionAlliedConvert);  // gamemd.exe 0x0072DCF0
    Free_Palette_Convert(&FactionSovietPalette, &FactionSovietConvert);
    Free_Palette_Convert(&FactionBackgroundPalette, &FactionBackgroundConvert);
#endif
}

// game.exe 0x006F2DE0 (inferred name)
ConvertClass *Faction_Convert(void) { return FactionConvert; }

#if RA2_YURI
ConvertClass *Faction_Allied_Convert(void) { return FactionAlliedConvert; }          // gamemd.exe 0x0072DAC0
ConvertClass *Faction_Soviet_Convert(void) { return FactionSovietConvert; }          // gamemd.exe 0x0072DAD0
ConvertClass *Faction_Background_Convert(void) { return FactionBackgroundConvert; }  // gamemd.exe 0x0072DAE0

// A shell screen of Yuri's Revenge with its own palette: the large
// picture (loaded at 800x600 only) and the palette's convert, loaded
// while its dialog is open.
struct Screen_Art
{
    char Shape[32];    // writable: MixFileClass::Offset upper-cases the name
    char Palette[32];  // (the table 0x00844D64.. points into .data)
    SHPStruct *Large;
    bool LargeAllocated;
    bool Loaded;
    unsigned char *PaletteData;
    ConvertClass *Convert;
};

static Screen_Art CoopSetupArt = {"MnScrnLCoopGameSetup.shp", "MnScrnLCoopGameSetup.PAL", 0, false, false, 0, 0};
static Screen_Art CustomizeBattleArt = {"MnScrnLCustomizeBattle.shp", "MnScrnLCustomizeBattle.PAL", 0, false, false,
                                        0, 0};

// gamemd.exe 0x0072CF40 / 0x0072D120 (one pattern): once until freed.
static void Load_Screen_Art(Screen_Art &art)
{
    if (art.Loaded)
        return;
    if (VideoWidth == 800)
        art.Large = (SHPStruct *)Load_Whole_File_Ex(art.Shape, &art.LargeAllocated);
    Create_Convert_From_File(art.Palette, &art.PaletteData, &art.Convert);
    art.Loaded = true;
}

// gamemd.exe 0x0072CF90 / 0x0072D170
static void Free_Screen_Art(Screen_Art &art)
{
    if (art.Loaded) {
        if (art.LargeAllocated && art.Large != 0)
            operator delete(art.Large);
        art.LargeAllocated = false;
        art.Large = 0;
        Free_Palette_Convert(&art.PaletteData, &art.Convert);
    }
    art.Loaded = false;
}

void Load_Coop_Setup_Art(void) { Load_Screen_Art(CoopSetupArt); }                   // 0x0072CF40
void Free_Coop_Setup_Art(void) { Free_Screen_Art(CoopSetupArt); }                   // 0x0072CF90
ConvertClass *Coop_Setup_Convert(void) { return CoopSetupArt.Convert; }             // 0x0072D030
SHPStruct *Coop_Setup_Screen(void) { return CoopSetupArt.Large; }                   // 0x00B0FA18
void Load_Customize_Battle_Art(void) { Load_Screen_Art(CustomizeBattleArt); }       // 0x0072D120
void Free_Customize_Battle_Art(void) { Free_Screen_Art(CustomizeBattleArt); }       // 0x0072D170
ConvertClass *Customize_Battle_Convert(void) { return CustomizeBattleArt.Convert; } // 0x0072D210
SHPStruct *Customize_Battle_Screen(void) { return CustomizeBattleArt.Large; }       // 0x00B0FAB8
#endif

// The emblem of a faction control of dialog 0x94 (0x6EA allied, 0x6EB boot
// camp, 0x6EC soviet; part of 0x005E1A80), else NULL.
SHPStruct *Faction_Shape(int control)
{
    switch (control) {
    case 0x6EA: return FactionAllied;
    case 0x6EB: return FactionBootCamp;
    case 0x6EC: return FactionSoviet;
    }
    return 0;
}

// game.exe 0x006F2230 (inferred name): the DIALOG.PAL convert of the
// popup backgrounds.
ConvertClass *Dialog_Convert(void)
{
    return DialogConvert;
}

#if RA2_YURI
// gamemd.exe 0x0072B010 (inferred name): the DIALOGY.PAL convert.
ConvertClass *Dialog_Convert_Yuri(void)
{
    return DialogConvertY;
}

// gamemd.exe 0x0072B030 (inferred name): the DIALOGN.PAL convert, the
// front end's popups.
ConvertClass *Dialog_Convert_Neutral(void)
{
    return DialogConvertN;
}
#endif

// The area the frame pieces are clipped to: `window`, with a width/height
// beyond 800x600 cut to the centred 800x600 part's far edge.
static Rect Shell_Window(Rect const &window)
{
    Rect clip = window;
    if (clip.Width > 800) {
        clip.Width = (clip.Width - 800) / 2 + 800;
    }
    if (clip.Height > 600) {
        clip.Height = (clip.Height - 600) / 2 + 600;
    }
    return clip;
}

static void Draw_Piece(Surface *surface, ConvertClass *convert, SHPStruct const *shape, int frame,
                       int x, int y, Rect const &clip)
{
    Point2D pt;
    pt.X = x;
    pt.Y = y;
    CC_Draw_Shape(surface, convert, shape, frame, pt, clip, SHAPE_0x400, 0, 0, 0, 1000, 0, 0, 0, 0);
}

// game.exe 0x006F34D0 (inferred name, __fastcall surface, window): from
// 1024 pixels wide on, the eight black areas around the centred 800x600
// frame, clockwise from the top left corner. The frame's left/top offset
// is the main screen's position, its right edge the top box's, its bottom
// the lower status bar's. Each area goes to Fill_Rect(area, window, 0)
// (Surface vtable 0x10); the side and corner heights are 600 or the
// offset, as the exe passes them (the surface clips).
static void Fill_Shell_Borders(Surface *surface, Rect const &window)
{
    if (VideoWidth < 1024) {
        return;
    }
    int offx = MainScreenRect->X;
    int offy = MainScreenRect->Y;
    int right = SideTopRect->X + SideTopRect->Width;
    int bottom = LowerScreenRect->Y + LowerScreenRect->Height;
    surface->Fill_Rect(Make_Rect(0, 0, offx, offy), window, 0);
    surface->Fill_Rect(Make_Rect(offx, 0, 800, offy), window, 0);
    surface->Fill_Rect(Make_Rect(right, 0, offx, offy), window, 0);
    surface->Fill_Rect(Make_Rect(right, offy, offx, 600), window, 0);
    surface->Fill_Rect(Make_Rect(right, bottom, offx, 600), window, 0);
    surface->Fill_Rect(Make_Rect(offx, bottom, 800, offy), window, 0);
    surface->Fill_Rect(Make_Rect(0, bottom, offx, offy), window, 0);
    surface->Fill_Rect(Make_Rect(0, offy, offx, 600), window, 0);
}

// game.exe 0x006F3650 (inferred name, __fastcall surface, window; stack
// no_buttons): the top-right box, the button backgrounds, the idle frame
// of the button animation (unless `no_buttons`), the bottom of the column
// and the lower status bar.
void Draw_Shell_Frame(Surface *surface, Rect const &window, bool no_buttons)
{
    if (!ShellLoaded) {
        Load_Main_Menu_Art();
    }
    Fill_Shell_Borders(surface, window);
    Rect clip = Shell_Window(window);

    Draw_Piece(surface, ShellConvert, SideTop, 0, SideTopRect->X, SideTopRect->Y, clip);

    int y = ButtonBackRect->Y;
    for (int i = 0; i < ShellButtonCount; i++) {
        Draw_Piece(surface, Shell2Convert, SideButtonBack, 0, ButtonBackRect->X, y, clip);
        y += ButtonBackRect->Height;
    }
    if (!no_buttons) {
        y = ButtonAnimRect->Y;
        for (int i = 0; i < ShellButtonCount; i++) {
            Draw_Piece(surface, ButtonAnimConvert, SideButtonAnim, 10, ButtonAnimRect->X, y, clip);
            y += ButtonAnimRect->Height;
        }
    }
    Draw_Piece(surface, ShellConvert, SideBottom, 0, SideBottomRect->X, SideBottomRect->Y, clip);
    Draw_Piece(surface, ShellConvert, VideoWidth == 640 ? LowerScreenSmall : LowerScreenLarge, 0,
               LowerScreenRect->X, LowerScreenRect->Y, clip);
}

// game.exe 0x006F3930 (inferred name, __fastcall surface, window; stack
// convert, small, large): the main screen (the radar picture).
void Draw_Shell_Screen(Surface *surface, Rect const &window, ConvertClass *convert,
                       SHPStruct const *small, SHPStruct const *large)
{
    Rect clip = Shell_Window(window);
    Draw_Piece(surface, convert, VideoWidth == 640 ? small : large, 0, MainScreenRect->X,
               MainScreenRect->Y, clip);
}

// game.exe 0x006F3A20 (inferred name, __fastcall surface, window; stack
// no_buttons)
void Draw_Shell(Surface *surface, Rect const &window, bool no_buttons)
{
    Draw_Shell_Frame(surface, window, no_buttons);
    Draw_Shell_Screen(surface, window, ShellConvert, MainScreenSmall, MainScreenLarge);
}

// game.exe 0x006F3AC0 (inferred name, __fastcall surface, clip): frame 1
// of the top-right box (the dialogs with a top-panel animation, flag
// +0xD5 of the dialog's owner-draw data).
void Draw_Shell_Top_Panel(Surface *surface, Rect const &clip)
{
    Draw_Piece(surface, ShellConvert, SideTop, 1, SideTopRect->X, SideTopRect->Y, clip);
}

// game.exe 0x006F3A60 (inferred name, __fastcall surface, clip): frame 0
// of the map button (flag +0xD6).
void Draw_Shell_Map_Button(Surface *surface, Rect const &clip)
{
    Draw_Piece(surface, ShellConvert, SideMapButton, 0, MapButtonRect->X, MapButtonRect->Y, clip);
}

// game.exe 0x006F3B20 (inferred name, __fastcall surface, clip): the
// shape 0x00AC10F0 with the convert 0x00AC1164 at the main screen's
// position, 0x50 further right from 800 pixels wide on (flag +0xD7,
// dialogs 0x103/0xBC7).
// ---- campaign pass 3: the campaign score's title ----
void Draw_Shell_Main_Screen_Anim(Surface *surface, Rect const &clip)
{
    if (ScoreTitle == 0 || CampaignScoreConvert == 0)
        return;
    int x = MainScreenRect->X;
    if (VideoWidth >= 800)
        x += 0x50;
    Draw_Piece(surface, CampaignScoreConvert, ScoreTitle, 0, x, MainScreenRect->Y, clip);
}

// game.exe 0x006F3BF0 (inferred name, __fastcall surface, window): the
// shell's borders and frame with the buttons, then the campaign score's
// background at the main screen's position (the window as the clip).
void Draw_Campaign_Score_Screen(Surface *surface, Rect const &window)
{
    // 0x006F34D0, the borders: inside Draw_Shell_Frame in the port.
    Draw_Shell_Frame(surface, window, false);
    if (ScoreBackground != 0 && CampaignScoreConvert != 0)
        Draw_Piece(surface, CampaignScoreConvert, ScoreBackground, 0, MainScreenRect->X, MainScreenRect->Y, window);
}
// ---- end ----
