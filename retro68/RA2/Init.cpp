// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// Init.cpp of game.exe 1.006 (assert path D:\Ra2\Init.CPP): the game's
// start-up. Phase 1 reconstructs the archive and rules part; every step
// that is not ported yet is a logged stand-in ("unported: ...") so the
// order stays visible in RA2PPC-Debug.log.
//
// The exe logs through two functions: 0x004068F0 (a debug printf that is
// a bare "ret" in the retail build) and 0x00496460 (the start-up progress
// lines " %s"). Both go to RA2Log here.

#include "FileNames.h"
#include "Externs.h"
#include "Mouse.h"
#include "Tactical.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <windows.h>

#include "Ccfile.h"
#include "Ccini.h"
#include "ColorScheme.h"
#include "Audio.h"
#include "Bitfont.h"
#include "Campaign.h"
#include "CampaignPlay.h"  // Phase 7 m7.4: RA2_START_MISSION
#include "Convert.h"
#include "Dialog.h"
#include "Dsurface.h"
#include "Egos.h"
#include "Gscreen.h"
#include "Hdata.h"
#include "Keyboard.h"
#include "Loaddlg.h"
#include "Rules.h"
#include "Movie.h"
#include "Mschoice.h"
#include "Multiplayer.h"
#include "Options.h"
#include "Video.h"
#include "Mixfile.h"
#include "Ownrdraw.h"
#include "Pk.h"
#include "Random.h"
#include "Rawfile.h"
#include "Shape.h"
#include "Scenario.h"
#include "Session.h"
#include "Shell.h"
#include "Skirmish.h"
#include "Stringtable.h"
#include "Theme.h"
#include "Theater.h"
#include "Mouse.h"
#include "UICmnds.h"
#include "Vocclass.h"
#include "Vox.h"
#include "Voxel.h"
#include "Wwmous.h"
#include "ra2_autotest.h"
#include "ra2_platform.h"

PKey FastKey;
MixFileClass *RA2Mix;
MixFileClass *LanguageMix;
#if RA2_YURI
// Yuri's Revenge's archives beside Red Alert 2's (gamemd.exe addresses).
MixFileClass *LangMDMix;      // 0x00884E04 LANGMD.MIX
MixFileClass *RA2MDMix;       // 0x00884DF8 RA2MD.MIX
MixFileClass *CacheMDMix;     // 0x00884E48 CACHEMD.MIX
MixFileClass *LocalMDMix;     // 0x00884E50 LOCALMD.MIX
MixFileClass *ConquerMDMix;   // 0x00884E38 CONQMD.MIX
MixFileClass *CameoMDMix;     // 0x00884E40 CAMEOMD.MIX
MixFileClass *GenericMDMix;   // 0x00884E18 GENERMD.MIX
MixFileClass *IsoGenericMDMix;  // 0x00884E28 ISOGENMD.MIX
#endif
MixFileClass *ConquerMix;
MixFileClass *CameoMix;
MixFileClass *CacheMix;
MixFileClass *LocalMix;
MixFileClass *MapsMix;
MixFileClass *MultiMix;
MixFileClass *ThemeMix;
MixFileClass *MoviesMix;
CCINIClass *RuleINI;
CCINIClass *ArtINI;
CCINIClass *AIINI;
// The theater archives Init_Theater mounts (inferred names).
MixFileClass *TheaterMix;        // 0x008374C0 <Root>.MIX
MixFileClass *TheaterSuffixMix;  // 0x008374C4 <Suffix>.MIX
MixFileClass *GenericMix;        // 0x008374C8 GENERIC.MIX
MixFileClass *IsoTheaterMix;     // 0x008374CC <IsoRoot>.MIX
MixFileClass *IsoGenericMix;     // 0x008374D0 ISOGEN.MIX
// 0x00838110: the copy of the theater palette FUN_00603080 makes
// (inferred name; its users are the renderer's).
unsigned char TheaterPaletteCopy[768];
int SinglePlayerChoice;  // 0x00A72C68 (inferred name; Select_Game clears it before the single-player menu)

namespace {

// The CD the game data belongs to (CD.CPP 0x0046E4C0 returns it; 0 is the
// Allied disc). The port has no discs: the install holds both discs'
// archives and the start-up takes the first, as the exe does with the
// Allied disc in the drive. (Stand-in until CD.CPP is ported.)
int Get_CD_Index(void)
{
    return 0;
}

// Mounts an archive if the file exists (the exe asks CCFileClass or
// RawFileClass::Is_Available first, then news a MixFileClass with the
// fast key).
MixFileClass *Mount(char const *name, bool raw)
{
    bool available;
    if (raw) {
        RawFileClass file(name);
        available = file.Is_Available();
    } else {
        CCFileClass file(name);
        available = file.Is_Available();
    }
    if (!available)
        return 0;
    return new MixFileClass(name, &FastKey);
}

} // namespace

// 0x007F4CC8: the audio may start (Audio_Init's argument).
bool AudioAllowed = true;

// game.exe 0x00515110. Partial: "-noaudio" (0x005151BA, strcmpi) clears
// AudioAllowed; the other switches (-CD, -SPEEDCONTROL, -LOG, ...) are
// logged, not interpreted yet.
bool Parse_Command_Line(int argc, char *argv[])
{
    for (int index = 1; index < argc; ++index) {
        if (_stricmp(argv[index], "-noaudio") == 0) {
            AudioAllowed = false;
            continue;
        }
        RA2Log("unported: Parse_Command_Line \"%s\"", argv[index]);
    }
    return true;
}

#if RA2_YURI
// gamemd.exe 0x005301A0 (game.exe 0x00515C90): EXPANDMD99..00.MIX, then
// each of Yuri's Revenge's archives before Red Alert 2's: RA2MD, RA2,
// CACHEMD, CACHE, LOCALMD, LOCAL. The exe's log names " CACHE.MIX" for
// both cache archives. The patch archives go into the expansion vector
// 0x00884D90 (the port keeps them mounted; MixFileClass lists them).
bool Init_Bootstrap_Mixfiles(void)
{
    char name[64];

    RA2Log("unported: CD refresh (0x004790B0)");
    for (int number = 99; number >= 0; --number) {
        sprintf(name, "EXPANDMD%02d.MIX", number);
        if (Mount(name, true) != 0)
            RA2Log(" %s", name);
    }

    RA2MDMix = new MixFileClass("RA2MD.MIX", &FastKey);
    if (RA2MDMix == 0)
        return false;
    RA2Mix = new MixFileClass("RA2.MIX", &FastKey);
    if (RA2Mix == 0)
        return false;
    RA2Log(" CACHE.MIX");

    CacheMDMix = new MixFileClass("CACHEMD.MIX", &FastKey);
    if (CacheMDMix == 0 || !CacheMDMix->Cache())
        return false;
    RA2Log(" CACHE.MIX");
    CacheMix = new MixFileClass("CACHE.MIX", &FastKey);
    if (CacheMix == 0 || !CacheMix->Cache())
        return false;
    RA2Log(" CACHE.MIX");

    LocalMDMix = new MixFileClass("LOCALMD.MIX", &FastKey);
    if (LocalMDMix == 0)
        return false;
    LocalMix = new MixFileClass("LOCAL.MIX", &FastKey);
    if (LocalMix == 0)
        return false;
    RA2Log(" LOCAL.MIX");
    RA2Log("unported: CD refresh (0x004790B0)");
    return true;
}
#else
// game.exe 0x00515C90
bool Init_Bootstrap_Mixfiles(void)
{
    char name[64];

    RA2Log("unported: CD refresh (0x0046E4D0)");
    // Patch archives EXPAND99.MIX down to EXPAND00.MIX: higher numbers
    // win, as they are searched first.
    for (int number = 99; number >= 0; --number) {
        sprintf(name, "EXPAND%02d.MIX", number);
        if (Mount(name, true) != 0)
            RA2Log(" %s", name);
    }

    RA2Mix = new MixFileClass("RA2.MIX", &FastKey);
    if (RA2Mix == 0)
        return false;
    RA2Log(" RA2.MIX");

    CacheMix = new MixFileClass("CACHE.MIX", &FastKey);
    if (CacheMix == 0 || !CacheMix->Cache())
        return false;
    RA2Log(" CACHE.MIX");

    LocalMix = new MixFileClass("LOCAL.MIX", &FastKey);
    if (LocalMix == 0)
        return false;
    RA2Log(" LOCAL.MIX");
    RA2Log("unported: CD refresh (0x0046E4D0)");
    return true;
}
#endif

// game.exe 0x00515AF0. ECACHE*.MIX are cached, ELOCAL*.MIX are not.
bool Init_Expansion_Mixfiles(void)
{
    static char const *const patterns[2] = {"ECACHE*.MIX", "ELOCAL*.MIX"};
    WIN32_FIND_DATAA found;

    for (int pass = 0; pass < 2; ++pass) {
        HANDLE search = FindFirstFileA(patterns[pass], &found);
        if (search == INVALID_HANDLE_VALUE)
            continue;
        do {
            // FILE_ATTRIBUTE_HIDDEN | SYSTEM | DIRECTORY | TEMPORARY (0x116)
            if ((found.dwFileAttributes & 0x116) != 0)
                continue;
            MixFileClass *mix = new MixFileClass(found.cFileName, &FastKey);
            if (mix == 0)
                continue;
            RA2Log(" %s", found.cFileName);
            if (pass == 0)
                mix->Cache();
        } while (FindNextFileA(search, &found));
        FindClose(search);
    }
    return true;
}

// ---- campaign pass 2: every MAPS / MOVIES archive ----
// game.exe 0x00515E70's branch for 0x00850828 == 1 (the game run without
// discs: the whole install on disk, as the port's is). 0x004702B0 /
// 0x00470400 / 0x00470470 (FindFirstFile / FindNextFile / FindClose over
// the pattern, skipping attributes 0x116): the first archive found becomes
// MapsMix / MoviesMix, the others stay mounted in a vector (0x00837468
// for the maps, 0x008374A0 for the movies). The campaign's next mission
// needs it (SOV02T.MAP is only in MAPS02.MIX).
namespace {
enum { MAX_EXTRA_MIX = 16 };
MixFileClass *ExtraMaps[MAX_EXTRA_MIX];    // 0x00837468 (inferred)
int ExtraMapsCount;
MixFileClass *ExtraMovies[MAX_EXTRA_MIX];  // 0x008374A0 (inferred)
int ExtraMoviesCount;

MixFileClass *Mount_All(char const *pattern, MixFileClass **extra, int &extra_count)
{
    WIN32_FIND_DATAA found;
    MixFileClass *first = 0;
    HANDLE search = FindFirstFileA(pattern, &found);
    if (search == INVALID_HANDLE_VALUE)
        return 0;
    do {
        if ((found.dwFileAttributes & 0x116) != 0)
            continue;
        MixFileClass *mix = new MixFileClass(found.cFileName, &FastKey);
        RA2Log(" %s", found.cFileName);
        if (first == 0)
            first = mix;
        else if (mix != 0 && extra_count < MAX_EXTRA_MIX)
            extra[extra_count++] = mix;
    } while (FindNextFileA(search, &found));
    FindClose(search);
    return first;
}
}  // namespace
// ---- end ----

#if RA2_YURI
// gamemd.exe 0x00530460 (game.exe 0x00515E70). The exe's branch without
// discs (0x0089E3A0 == 1), as in Red Alert 2. Differences: CONQMD before
// CONQUER, CAMEOMD before CAMEO; GENERMD/GENERIC (cached) and
// ISOGENMD/ISOGEN are mounted here, not per theater; the maps are every
// MAPSMD*.MIX (MAPS*.MIX only when there is none), so Red Alert 2's
// campaign maps are not mounted; MULTIMD.MIX only; THEMEMD.MIX, else
// THEME.MIX. The movies: the pattern of the last of MOVIES01, MOVMD01 and
// MOVMD03 (each also under MIXFILES\) that exists, MOVMD*.MIX with the
// install's MOVMD03.MIX; MOVIES*.MIX when it finds nothing.
bool Init_Secondary_Mixfiles(void)
{
    ConquerMDMix = Mount("CONQMD.MIX", false);
    RA2Log(" CONQMD.MIX");
    if (ConquerMDMix == 0)
        return false;

    delete GenericMDMix;
    GenericMDMix = new MixFileClass("GENERMD.MIX", &FastKey);
    GenericMDMix->Cache();
    delete GenericMix;
    GenericMix = new MixFileClass("GENERIC.MIX", &FastKey);
    GenericMix->Cache();
    delete IsoGenericMDMix;
    IsoGenericMDMix = new MixFileClass("ISOGENMD.MIX", &FastKey);
    delete IsoGenericMix;
    IsoGenericMix = new MixFileClass("ISOGEN.MIX", &FastKey);

    ConquerMix = Mount("CONQUER.MIX", false);
    RA2Log(" CONQUER.MIX");
    if (ConquerMix == 0)
        return false;

    CameoMDMix = Mount("CAMEOMD.MIX", false);
    RA2Log(" CAMEOMD.MIX");
    if (CameoMDMix == 0)
        return false;
    CameoMix = Mount("CAMEO.MIX", false);
    RA2Log(" CAMEO.MIX");
    if (CameoMix == 0)
        return false;

    RA2Log("unported: CD index (0x004790A0)");
    MapsMix = Mount_All("MAPSMD*.MIX", ExtraMaps, ExtraMapsCount);
    if (MapsMix == 0)
        MapsMix = Mount_All("MAPS*.MIX", ExtraMaps, ExtraMapsCount);
    if (MapsMix == 0)
        return false;

    MultiMix = Mount("MULTIMD.MIX", false);
    RA2Log(" MULTIMD.MIX");
    if (MultiMix == 0)
        return false;

    ThemeMix = Mount("THEMEMD.MIX", false);
    if (ThemeMix != 0) {
        RA2Log("Initializing ThemesMD.MIX");
    } else {
        ThemeMix = Mount("THEME.MIX", false);
        if (ThemeMix != 0)
            RA2Log("Initializing Themes.MIX");
    }
    RA2Log(" THEME.MIX");
    MusicAllowed = true;  // 0x00A8EC74
    Theme.Scan();         // 0x007207F0

    static char const *const probes[6][2] = {
        {"MOVIES01.MIX", "MOVIES*.MIX"},
        {"MIXFILES\\MOVIES01.MIX", "MIXFILES\\MOVIES*.MIX"},
        {"MOVMD01.MIX", "MOVMD*.MIX"},
        {"MIXFILES\\MOVMD01.MIX", "MIXFILES\\MOVMD*.MIX"},
        {"MOVMD03.MIX", "MOVMD*.MIX"},
        {"MIXFILES\\MOVMD03.MIX", "MIXFILES\\MOVMD*.MIX"},
    };
    char const *pattern = "MOVMD*.MIX";
    for (int probe = 0; probe < 6; ++probe) {
        RawFileClass file(probes[probe][0]);  // 0x0065CA80
        if (file.Is_Available())
            pattern = probes[probe][1];
    }
    MoviesMix = Mount_All(pattern, ExtraMovies, ExtraMoviesCount);
    if (MoviesMix == 0)
        MoviesMix = Mount_All("MOVIES*.MIX", ExtraMovies, ExtraMoviesCount);
    return MoviesMix != 0;
}
#else
// game.exe 0x00515E70. The port takes the exe's branch without discs
// (0x00850828 == 1, campaign pass 2) for the MAPS and MOVIES archives; the
// build server's u:\mixfiles\ paths are left out.
bool Init_Secondary_Mixfiles(void)
{
    ConquerMix = Mount("CONQUER.MIX", false);
    RA2Log(" CONQUER.MIX");
    if (ConquerMix == 0)
        return false;

    CameoMix = Mount("CAMEO.MIX", false);
    RA2Log(" CAMEO.MIX");
    if (CameoMix == 0)
        return false;

    MapsMix = Mount_All("MAPS*.MIX", ExtraMaps, ExtraMapsCount);  // campaign pass 2
    if (MapsMix == 0)
        return false;

    MultiMix = Mount("MULTI.MIX", false);
    RA2Log(" MULTI.MIX");
    if (MultiMix == 0)
        return false;

    // THEME.MIX is optional (no music without it).
    ThemeMix = Mount("THEME.MIX", false);
    RA2Log(" THEME.MIX");
    // 0x005162B0: music is allowed whether THEME.MIX was found or not;
    // the scan finds no WAVs without it.
    MusicAllowed = true;
    Theme.Scan();

    MoviesMix = Mount_All("MOVIES*.MIX", ExtraMovies, ExtraMoviesCount);  // campaign pass 2
    return MoviesMix != 0;
}
#endif

namespace {

// The exe compares file names with _stricmp (0x00781F20).
bool Same_Name(char const *left, char const *right)
{
    for (; *left != '\0' && *right != '\0'; ++left, ++right) {
        if (toupper((unsigned char)*left) != toupper((unsigned char)*right))
            return false;
    }
    return *left == *right;
}

// Loads one INI file from the archives into a new database.
CCINIClass *Load_INI(char const *name)
{
    CCFileClass file(name);
    CCINIClass *ini = new CCINIClass;
    int result = ini->Load(file, false, false);
    int sections = ini->Section_Count();
    RA2Log("%s: result %d, %d sections", name, result, sections);
    if (result == 0) {
        delete ini;
        return 0;
    }
    return ini;
}

} // namespace

// game.exe 0x005129C0. The exe first loads every RULE*.INI it finds next to
// it (mod rules, the last one wins over RULES.INI, then sorts them); then
// RULES.INI and ART.INI, processes the rules, then LANGRULE.INI and AI.INI.
bool Init_Rules(void)
{
    WIN32_FIND_DATAA found;
    HANDLE search = FindFirstFileA(RULES_PATTERN, &found);
    if (search != INVALID_HANDLE_VALUE) {
        do {
            if (!Same_Name(found.cFileName, RULES_INI_NAME))
                RA2Log("unported: override rules %s", found.cFileName);
        } while (FindNextFileA(search, &found));
        FindClose(search);
    }

    RuleINI = Load_INI(RULES_INI_NAME);
    if (RuleINI == 0)
        return false;
    ArtINI = Load_INI(ART_INI_NAME);
    if (ArtINI == 0) {
        RA2Log("Failed to load " ART_INI_NAME "!");
        return false;
    }
    // 0x00512D2F: the colours, the movie list of ART.INI (m6.1),
    // [AudioVisual] and [MultiplayerDialogSettings]; the full Process
    // runs per scenario (RulesClass::Initialize from Read_Scenario).
    Rule.Read_Colors(*RuleINI);
    Read_Movies(*ArtINI);  // 0x0064DC90
    RA2Log("unported: the 18 session defaults Init_Rules copies from the rules");
    Rule.Audio_Visual(*RuleINI);
    Rules_Read_Audio_Visual(*RuleINI);
    Rules_Read_Multiplayer_Dialog_Settings(*RuleINI);
    // The port's own: the skirmish dialog lists the countries before any
    // scenario is read (where the exe has them from at that point is not
    // traced yet).
    Rules_Read_Countries(*RuleINI);

    CCFileClass langrule("LANGRULE.INI");
    if (langrule.Is_Available()) {
        CCINIClass *ini = Load_INI("LANGRULE.INI");
        if (ini == 0)
            return false;
        Rule.Process(*ini);
        delete ini;
    }

    // The port's own check (Rules.h); RA2_RULES_CHECK=exit ends the
    // program after it.
    char const *check = getenv("RA2_RULES_CHECK");
    if (check != 0) {
        Rules_Check();
        if (strcmp(check, "exit") == 0)
            exit(0);
    }

    AIINI = Load_INI(AI_INI_NAME);
    return true;
}

Rect ScreenRect = {0, 0, 800, 600};   // 0x00839640
Rect TacticalRect = {0, 0, 0, 0};     // 0x00839630 the tactical view (Set_View_Dimensions)
int SidebarWidth = 168;                // 0x007ADD80
DSurface *PrimarySurface = 0;          // 0x00839950
DSurface *HiddenSurface = 0;           // 0x00839954
DSurface *AlternateSurface = 0;        // 0x00839958
DSurface *TempSurface = 0;             // 0x0083995C
DSurface *CompositeSurface = 0;        // 0x00839964
DSurface *TileSurface = 0;             // 0x00839944
DSurface *SidebarSurface = 0;          // 0x00839948
bool CompositeInVideoRam = false;      // 0x00A40B42 (inferred name)

extern bool VideoBackBuffer;

namespace {

void Delete_Surface(DSurface *&surface, char const *message)
{
    if (surface != 0) {
        RA2Log("%s", message);
        delete surface;
    }
    surface = 0;
}

DSurface *New_Surface(Rect const &rect, bool system, char const *name)
{
    DSurface *surface = new DSurface(rect.Width, rect.Height, system);
    surface->Fill(0);
    RA2Log("%s = %dx%d (%s)", name, rect.Width, rect.Height,
           surface->Is_Video_Memory() ? "VIDEO MEMORY" : "SYSTEM MEMORY");
    return surface;
}

} // namespace

// game.exe 0x00519500: (re)create the off-screen surfaces. The hidden
// surface is the whole screen, composite and tile the tactical view
// (screen minus the sidebar), the sidebar its strip, the alternate
// another whole-screen surface in system memory.
bool Allocate_Surfaces(Rect const &hidden, Rect const &composite, Rect const &tile, Rect const &sidebar,
                       bool keephidden)
{
    RA2Log("Allocating new surfaces");
    Delete_Surface(AlternateSurface, "Deleting AlternateSurface");
    Delete_Surface(HiddenSurface, "Deleting HiddenSurface");
    Delete_Surface(CompositeSurface, "Deleting CompositeSurface");
    Delete_Surface(TileSurface, "Deleting TileSurface");
    Delete_Surface(SidebarSurface, "Deleting SidebarSurface");

    bool compositesystem = !VideoBackBuffer;
    bool sidebarsystem = !CompositeInVideoRam;
    if (keephidden && hidden.Is_Valid())
        HiddenSurface = New_Surface(hidden, false, "HiddenSurface");
    if (composite.Is_Valid())
        CompositeSurface = New_Surface(composite, compositesystem, "CompositeSurface");
    if (tile.Is_Valid())
        TileSurface = New_Surface(tile, compositesystem, "TileSurface");
    if (CompositeSurface != 0 && TileSurface != 0
        && TileSurface->Is_Video_Memory() != CompositeSurface->Is_Video_Memory()) {
        // Both must be in the same memory for the tile blits: move them
        // to system memory (the exe does not fill them again).
        delete CompositeSurface;
        delete TileSurface;
        RA2Log("Moving TileSurface and CompositeSurface to system memory");
        CompositeSurface = new DSurface(composite.Width, composite.Height, true);
        TileSurface = new DSurface(tile.Width, tile.Height, true);
    }
    if (sidebar.Is_Valid())
        SidebarSurface = New_Surface(sidebar, sidebarsystem, "SidebarSurface");
    if (!keephidden) {
        if (hidden.Width < 1)
            return true;
        if (hidden.Height > 0)
            HiddenSurface = New_Surface(hidden, false, "HiddenSurface");
    }
    if (hidden.Is_Valid())
        AlternateSurface = New_Surface(hidden, true, "AlternateSurface");
    return true;
}

// game.exe 0x00495230 (inferred name, Westwood's Load_Alloc_Data): the
// whole of an open file in a new block, or NULL.
void *Load_Alloc_Data(FileClass &file)
{
    void *data = 0;
    if (file.Is_Available()) {
        long size = file.Size();
        data = operator new(size);
        if (data != 0) {
            file.Read(data, size);
        }
    }
    return data;
}

// game.exe 0x00495270 (FileSystem::LoadWholeFileEx in YRpp): a file's data,
// straight from a cached archive when it is in one, else read into a new
// block (`*allocated` then says the caller frees it).
void *Load_Whole_File_Ex(char const *name, bool *allocated)
{
    *allocated = false;
    void *data = const_cast<void *>(MixFileClass::Retrieve(name));
    if (data != 0) {
        return data;
    }
    CCFileClass file(name);
    data = 0;
    if (file.Is_Available()) {
        long size = file.Size();
        data = operator new(size);
        if (data != 0) {
            file.Read(data, size);
        }
    }
    *allocated = data != 0;
    return data;
}

// game.exe 0x005159B0 (inferred name, __fastcall surface, DL blit): the
// main-menu frame and screen into `surface` (Hidden when NULL), drawn
// through a full-size 16-bit buffer surface, then shown when `blit`.
void Draw_Shell_Background(Surface *surface, bool blit)
{
    if (surface == 0) {
        surface = HiddenSurface;
    }
    surface->Fill(0);
    int width = surface->Get_Width();
    int height = surface->Get_Height();
    Rect window = Make_Rect(0, 0, width, height);
    BSurface *buffer = new BSurface(width, height, 2);
    Draw_Shell(buffer, window, false);
    surface->Copy_From(*buffer, false, true);
    delete buffer;
    if (blit) {
        GScreenClass::DoBlit(false, surface, 0);
    }
}

// Time (AudioGetTime, ms) until which the title screen stays up.
long long TitleScreenEndTime = 0;  // 0x00A41668 (inferred name)

// game.exe 0x00516560 (inferred name): the "loading" title screen. GLSS.SHP
// (640x480) or GLSL.SHP centred in the window with GLS.PAL, the copyright
// and Westwood lines bottom right, "Loading" top left, then shown.
void Load_Title_Screen(void)
{
    unsigned char *palette = 0;
    SHPStruct *shape = 0;
    ConvertClass *convert = 0;

    CCFileClass palfile("GLS.PAL");
    if (palfile.Open()) {
        palette = (unsigned char *)Load_Alloc_Data(palfile);
        palfile.Close();
        if (palette != 0) {
            for (int i = 0; i < 256 * 3; i++) {
                palette[i] = (unsigned char)(palette[i] << 2);
            }
        }
    }
    if (palette != 0) {
        // 0x00837E10 is the game palette the 8-bit path matches against;
        // the port only runs in 16 bits, so the title palette stands in.
        convert = new ConvertClass(palette, palette, PrimarySurface, 1, false);
        if (convert != 0) {
            CCFileClass shapefile(VideoWidth == 640 ? "GLSS.SHP" : "GLSL.SHP");
            if (shapefile.Open()) {
                shape = (SHPStruct *)Load_Alloc_Data(shapefile);
                shapefile.Close();
            }
        }
    }

    RECT client;
    GetClientRect(MainWindow, &client);
    Rect window = Make_Rect(0, 0, client.right - client.left, client.bottom - client.top);

    if (shape != 0) {
        Point2D pt;
        pt.X = (window.Width - SHP_Get_Width(shape)) / 2;
        pt.Y = (window.Height - SHP_Get_Height(shape)) / 2;
        CC_Draw_Shape(HiddenSurface, convert, shape, 0, pt, window, SHAPE_NORMAL, 0, 0, 0, 1000,
                      0, 0, 0, 0);
    }

    BitFont *font = Font_Ptr(TPF_TEXT);
    Point2D pt;
    wchar_t const *text = StringTable::LoadString("TXT_COPYRIGHT");
    pt.X = 0;
    pt.Y = window.Height - 60;
    if (font != 0) {
        pt.X = window.Width - font->Get_Text_Width(text, 0) - 50;
    }
    Fancy_Text_Print_Wide(text, HiddenSurface, window, pt, 0xFFFF, 0, TPF_TEXT);

    text = StringTable::LoadString("GUI:WWBrand");
    if (font != 0) {
        pt.X = window.Width - font->Get_Text_Width(text, 0) - 50;
        pt.Y = pt.Y + font->Get_Line_Height() + 3;
    }
    Fancy_Text_Print_Wide(text, HiddenSurface, window, pt, 0xFFFF, 0, TPF_TEXT);

    text = StringTable::LoadString("GUI:LoadingEx");
    pt.X = 10;
    pt.Y = 10;
    Fancy_Text_Print_Wide(text, HiddenSurface, window, pt, 0xFFFF, 0, TPF_TEXT);

    GScreenClass::DoBlit(true, HiddenSurface, 0);
    TitleScreenEndTime = Audio_Get_Time() + 5000;
    RA2Log("Load_Title_Screen: %s", shape != 0 ? "shown" : "no title shape");

    operator delete(palette);
    operator delete(shape);
    delete convert;
}

ConvertClass *MouseDrawer = 0;  // 0x008323C8
SHPStruct *MouseShape = 0;      // 0x00ABD488
static bool MouseShapeAllocated = false;  // 0x00ABD48C

// Part of Init_Game (game.exe 0x00511D63..0x00511E15): the software
// cursor's palette. MOUSEPAL.PAL is taken from the cached archives
// (MixFileClass::Retrieve; the exe copies 0x300 bytes without checking it
// was found), each 6-bit component << 2 (through the colour struct
// constructor 0x00432D70), into a ConvertClass with one shade on the
// primary surface. 0x00837E10, the game palette the 8-bit path matches
// against, is not ported (16 bits only); the mouse palette stands in.
static void Init_Mouse_Palette(void)
{
    unsigned char palette[768];
    unsigned char const *data = (unsigned char const *)MixFileClass::Retrieve("MOUSEPAL.PAL");
    if (data == 0) {
        RA2Log("Init_Mouse_Palette: MOUSEPAL.PAL not found");
        memset(palette, 0, sizeof(palette));
    } else {
        for (int i = 0; i < 768; i++) {
            palette[i] = (unsigned char)(data[i] << 2);
        }
    }
    MouseDrawer = new ConvertClass(palette, palette, PrimarySurface, 1, false);
}

// Part of Init_Game (game.exe 0x00511F63..0x00511FC4, "Init Mouse"): the
// software cursor's shape, MOUSE.SHP frame 0 with the hot spot at its top
// left corner, set while the cursor is hidden once more. Then the exe sets
// the game's default cursor (MouseClass::Set_Default_Mouse 0x0059F060 on
// the map 0x008324E0: MOUSE_NORMAL, which MouseClass draws from its own
// copy of MOUSE.SHP 0x00A70F64 loaded by Init_Bulk_Data; still NULL here,
// so Set_Cursor ignores it) and calls Game::CallBack (0x00481FB0).
static void Init_Mouse(void)
{
    RA2Log("Init Mouse");
    MouseShape = (SHPStruct *)Load_Whole_File_Ex("MOUSE.SHP", &MouseShapeAllocated);
    if (MouseShape != 0) {
        WWMouse->Hide_Mouse();
        Point2D hotspot;
        hotspot.X = 0;
        hotspot.Y = 0;
        WWMouse->Set_Cursor(hotspot, MouseShape, 0);
    }
    RA2Log("unported: MouseClass::Set_Default_Mouse (0x0059F060)");
    Call_Back();
}

// game.exe 0x005116A0. Returns 0 when the game is ready, -1 on failure.
unsigned StartupFlags = 0;  // 0x00A40920 (inferred name; bit 2 first-time intro, bit 3 WOLAPI)

// Part of Init_Game (game.exe 0x0051263C): wait until the title screen has
// been up for its 5 seconds (TitleScreenEndTime). The exe spins without
// pumping messages; the port pumps them, so the Mac stays responsive.
static void Wait_For_Title(void)
{
    MSG message;
    while (Audio_Get_Time() < TitleScreenEndTime) {
        while (PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) {
            if (message.message == WM_QUIT)
                return;
            TranslateMessage(&message);
            DispatchMessageA(&message);
        }
        if (MainWindow == NULL || RA2AutotestShouldQuit())
            return;
        Sleep(10);
    }
}

// Part of Init_Game (game.exe 0x00512651..0x0051277F): the start-up flags
// and movies. Bit 2 of 0x00A40920 (the first-time intro) comes from an
// obfuscated command-line switch (not ported) or, when the CD is known,
// from RA2.INI [Intro] Play (default yes), which is then set to no; bit 3
// from the WOLAPI registry options (bits 0, 1 and 2 all set). The exe
// does the [Intro] part at 0x00512138..0x00512222 through the RA2.INI
// database (RA2INI) and writes it with CCINIClass::Save.
static void Play_Startup_Movies(void)
{
    if (Get_CD_Index() > -1) {
        if (RA2INI.Get_Bool("Intro", "Play", true))
            StartupFlags |= 4;
    }
    HKEY key;
    if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, "SOFTWARE\\Westwood\\WOLAPI", 0, KEY_READ, &key) == ERROR_SUCCESS) {
        DWORD value = 0, size = sizeof(value), type = 0;
        if (RegQueryValueExA(key, "Options", NULL, &type, (BYTE *)&value, &size) == ERROR_SUCCESS &&
            (value & 7) == 7)
            StartupFlags |= 8;
        RegCloseKey(key);
    }
    if (StartupFlags & 4) {
        CCFileClass file(RA2_INI_NAME);
        if (Get_CD_Index() > -1)
            RA2INI.Put_Bool("Intro", "Play", false);
        RA2INI.Save(file, false);
        if (StartupFlags & 8) {
            RA2Log("Playing first time intro sequence.");
            Play_Movie("WESTLOGO", -1, true, true, true, false);
            Play_Movie("A00_F00E", -1, false, true, true, false);
        } else {
            Play_Movie_No_Escape("WESTLOGO", -1, true, true, true);
            Play_Movie_No_Escape("A00_F00E", -1, false, true, true);
        }
    } else {
        RA2Log("Playing startup movie.");
        Play_Movie("WESTLOGO", -1, true, true, true, false);
    }
}

// Part of Init_Game (game.exe 0x005123C1..0x005125B1): SOUND.INI into
// the VocClass list, EVA.INI into the VoxClass list (0x00716590/
// 0x007163F0) and THEME.INI into the theme list, then the theme scan.
// A missing or unloadable file ends Init_Game, as in the exe.
static bool Init_Sound_Lists(void)
{
    RA2Log("Reading SOUND.INI");
    CCFileClass sound(SOUND_INI_NAME);
    if (!sound.Is_Available()) {
        RA2Log("Failed to find SOUND.INI!");
        return false;
    }
    CCINIClass sound_ini;
    if (sound_ini.Load(sound, false) == 0) {
        RA2Log("Failed to load SOUND.INI!");
        return false;
    }
    VocClass::Clear();
    VocClass::Init(sound_ini);

    RA2Log("Reading EVA.INI");
    CCFileClass eva(EVA_INI_NAME);
    if (!eva.Is_Available()) {
        RA2Log("Failed to find EVA.INI!");
        return false;
    }
    CCINIClass eva_ini;
    if (eva_ini.Load(eva, false) == 0) {
        RA2Log("Failed to load EVA.INI!");
        return false;
    }
    VoxClass::Clear();
    VoxClass::Init(eva_ini);

    RA2Log("Reading THEME.INI");
    CCFileClass theme(THEME_INI_NAME);
    if (!theme.Is_Available()) {
        RA2Log("Failed to find THEME.INI!");
        return false;
    }
    CCINIClass theme_ini;
    if (theme_ini.Load(theme, false) == 0) {
        RA2Log("Failed to load THEME.INI!");
        return false;
    }
    Theme.Clear();
    Theme.Init(theme_ini);
    Theme.Scan();
    return true;
}

int Init_Game(void)
{
    RA2Log("Init_Game");
    RA2Log("unported: Scenario and Rules objects (0x0065B4F0, 0x00640B80)");
    RA2Log("Bootstrap...");
    // 0x00511774..0x0051178D: wait until the game has the focus (the
    // keyboard check 0x005322D0 pumps the messages), then forget the focus
    // change, so the first dialog loop does not redraw the shell over its
    // dialog. Port only: also leave when the window is gone.
    while (!GameInFocus && MainWindow != NULL)
        Process_Windows_Messages();
    FocusChanged = false;
    if (!Init_Bootstrap_Mixfiles()) {
        RA2Log("Failed to initialize bootstrap mixfiles!");
        RA2Log(" ...Failed to bootstrap!");
        return -1;
    }
    // Port only: the voxel library's host test (Voxtest.cpp).
    if (getenv("RA2_VOXEL_TEST") != NULL) {
        Voxel_Host_Test();
        exit(0);
    }
    BitText::Instance = new BitText;
    RA2Log("unported: palettes (0x005EAC10)");
    Init_Shell_Art();
    // 0x00511803: the audio, enabled unless "-noaudio" (0x007F4CC8).
    Audio_Init(AudioAllowed);
    Load_Title_Screen();
    RA2Log("unported: the game palettes and converts (0x00511822..0x00511D5C)");
    // 0x00511A18: the voxel library's palette, normal tables, light and camera.
    Voxel_Init();
    Init_Mouse_Palette();
    RA2Log("unported: GRFXTXT.PAL/.SHP (0x00511E21..0x00511EF0)");
    Init_Expansion_Mixfiles();
    RA2Log(" ...OK");
    Init_Mouse();
    RA2Log("unported: Init_CDROM");

    RA2Log("Init Secondary Mixfiles.....");
    if (!Init_Secondary_Mixfiles()) {
        RA2Log(" ...Failed!");
        return -1;
    }
    RA2Log(" ...OK");
    Init_Campaigns();
    // 0x00512325: the options of RA2.INI (only the [Audio] part so far)
    Options.Load_Settings();
    RA2Log("unported: heaps, threads, game settings");
    RA2Log("unported: anim system, color remap tables");
    // 0x0051238E: the tactical view, then the display's one-time set-up
    // (the tactical rect, Z and alpha buffers; 0x0062F170 -> 0x00498B70).
    TacticalMap = new TacticalClass;
    TempSurface = HiddenSurface;
    Map.One_Time();
    if (!Init_Sound_Lists())
        return -1;
    // Init_Bulk_Data (0x00516900) starts by caching CONQUER.MIX and
    // CAMEO.MIX (0x00595810; the game's shapes, SHROUD.SHP among them,
    // come from there through MixFileClass::Retrieve) and fails without
    // them.
#if RA2_YURI
    // gamemd.exe 0x00531680: CONQMD, CONQUER, CAMEOMD and CAMEO, each
    // required. Without CAMEOMD.MIX (in LANGMD.MIX) cached, Retrieve finds
    // none of YR's cameos (the GGI's GDGIICON.SHP and the rest show the
    // "missing cameo" XXICON.SHP).
    if (ConquerMDMix == 0 || !ConquerMDMix->Cache() || ConquerMix == 0 || !ConquerMix->Cache()
        || CameoMDMix == 0 || !CameoMDMix->Cache() || CameoMix == 0 || !CameoMix->Cache()) {
        RA2Log("Init_Bulk_Data: CONQMD/CONQUER/CAMEOMD/CAMEO.MIX could not be cached");
        return -1;
    }
#else
    if (ConquerMix == 0 || !ConquerMix->Cache() || CameoMix == 0 || !CameoMix->Cache()) {
        RA2Log("Init_Bulk_Data: CONQUER.MIX or CAMEO.MIX could not be cached");
        return -1;
    }
#endif
    // 0x00516964: Init_Bulk_Data's session one-time set-up (the maps).
    Session_One_Time_Init();
    RA2Log("unported: Init_Bulk_Data (0x00516900) but the caches, the session's one-time set-up");
    RA2Log("Init_Rules");
    if (!Init_Rules()) {
        RA2Log("Failed to initialize Rules!");
        return -1;
    }
    // 0x0051278D
    Init_MP_Game_Modes();
    Wait_For_Title();
    Play_Startup_Movies();
    Draw_Shell_Background(0, true);
    return 0;
}

// game.exe 0x00712ED0 (YRpp VersionClass::Version_Name, this = 0x00A40C88):
// "major.minor" with three minor digits ("%d.%3.3d"; the exe first drops
// trailing zero nibbles of the minor). Stand-in until VersionClass is
// ported: patch 1.006's numbers; Yuri's Revenge (gamemd.exe 0x0074FAE0)
// shows 1.001 (ra2ref, main menu).
static char const *Version_Name(void)
{
    static char buffer[32];
#if RA2_YURI
    sprintf(buffer, "%d.%3.3d", 1, 1);
#else
    sprintf(buffer, "%d.%3.3d", 1, 6);
#endif
    return buffer;
}

// game.exe 0x006FA180 (inferred name): `text` widened into one of eight
// rotating 0x400-character buffers.
static wchar_t const *Widen(char const *text)
{
    static wchar_t buffers[8][0x400];
    static int next = 0;
    wchar_t *buffer = buffers[next];
    next = (next + 1) & 7;
    int i = 0;
    for (; text[i] != 0 && i < 0x3FF; i++)
        buffer[i] = (unsigned char)text[i];
    buffer[i] = 0;
    return buffer;
}

static void Append_Wide(wchar_t *buffer, int &length, int size, wchar_t const *text)
{
    for (int i = 0; text != 0 && text[i] != 0 && length < size - 1; i++)
        buffer[length++] = text[i];
    buffer[length] = 0;
}

// game.exe 0x005115F0 (inferred name Start_Menu_TV): the TV screen 0x71A of
// a shell dialog at the 800x600 frame's origin, looping Ra2ts_s (640x480)
// or Ra2ts_l. The main menu does the same inline.
void Start_Menu_TV(HWND dialog)
{
    HWND tv = GetDlgItem(dialog, 0x71A);
    if (tv == NULL)
        return;
    int x = ScreenRect.Width > 800 ? (ScreenRect.Width - 800) / 2 : 0;
    int y = ScreenRect.Height > 600 ? (ScreenRect.Height - 600) / 2 : 0;
    SetWindowPos(tv, NULL, x, y, -1, -1, SWP_NOSIZE | SWP_NOZORDER | SWP_NOREDRAW);
    SendMessageA(tv, 0x4E3, 1, 0);
    SendMessageA(tv, 0x4E4, 0, (LPARAM)(ScreenRect.Width == 640 ? "Ra2ts_s" : "Ra2ts_l"));
}

// game.exe 0x005171D0 (inferred name Main_Menu_Procedure): the main
// menu's dialog procedure. Each button ends the menu with its number in
// the caller's result (DWL_USER points at it).
static INT_PTR CALLBACK Main_Menu_Procedure(HWND dialog, UINT message, WPARAM wparam, LPARAM lparam)
{
    LRESULT handled = UI::StandardWndProc(dialog, message, wparam, lparam);
    if (handled != 0)
        return (INT_PTR)handled;
    switch (message) {
    case WM_PAINT: {
        HWND tv = GetDlgItem(dialog, 0x71A);
        if (tv != NULL)
            SendMessageA(tv, 0x4F0, 0, 0);
        break;
    }
    case WM_COMMAND: {
        int value = 0;
        switch (LOWORD(wparam)) {
        case 0x683: value = 1; break;  // Einzelspieler
        case 0x684: value = 2; break;  // Internet (WOL)
        case 0x578: value = 3; break;  // Netzwerk
        case 0x686: value = 4; break;  // Videos & Team
        case 0x55C: value = 5; break;  // Optionen
        case 0x3EE: value = 6; break;  // Spiel beenden
        default: break;
        }
        if (value != 0) {
            int *result = (int *)GetWindowLongA(dialog, DWL_USER);
            if (result != 0)
                *result = value;
            return 0;
        }
        break;
    }
    case 0x497: {
        // The version line: "<GUI:Version> <Version_Name>".
        wchar_t buffer[0x100];
        int length = 0;
        buffer[0] = 0;
        Append_Wide(buffer, length, 0x100,
                    StringTable::LoadString("GUI:Version", 0, "D:\\Ra2\\Init.CPP", 0x165B));
        Append_Wide(buffer, length, 0x100, L" ");
        Append_Wide(buffer, length, 0x100, Widen(Version_Name()));
        HWND line = GetDlgItem(dialog, 0x71D);
        if (line != NULL)
            SendMessageA(line, 0x4B2, 0, (LPARAM)buffer);
        break;
    }
    default:
        break;
    }
    return 0;
}

// game.exe 0x00516F00 (inferred name Main_Menu): open the main menu
// (dialog 0xE2) with the TV screen and run it until a button sets the
// result; returns it (1 single player, 2 WOL, 3 network, 4 movies and
// credits, 5 options, 6 exit; 7 when the menu cannot run).
// Partial: the CD check, the keyboard cheat strings (table 0x007DB500) and
// the time stamp after the loop (GetSystemTime, 0x0063D470) are not
// ported. Port only: the loop also ends (with 7) when the autotest ends or
// the window is gone, and sleeps 1 ms per pass.
int Main_Menu(void)
{
    static int result;  // the exe's local; DWL_USER points at it
    result = 0x12;
    RA2Log("unported: CD check of the main menu (0x00516F00)");
    HWND dialog = UI::BeginDialog(0xE2, Main_Menu_Procedure, 0);
    if (dialog == NULL) {
        RA2Log("Main menu dialog failed");
        return 7;
    }
    SetWindowLongA(dialog, DWL_USER, (LONG)&result);
    Center_Window_In(dialog, MainWindow);
    UI::FocusOnWindow(dialog);
    SetFocus(MainWindow);
    Start_Menu_TV(dialog);
    RA2Log("Main menu shown");

    while (result == 0x12) {
        if (UI::Updated() != 0)
            result = 7;
        if (FocusChanged) {
            FocusChanged = false;
            Draw_Shell_Background(0, true);
        }
        // Port only (see above).
        if (MainWindow == NULL || RA2AutotestShouldQuit())
            result = 7;
        Sleep(1);
    }
    if (MainWindow != NULL)
        UI::EndDialog(dialog);
    SetFocus(MainWindow);
    return result;
}

// The single-player menu's 0x497 (0x00513290): a LoadOptionsClass asked
// whether there are saved games (0x0053C5C0).
static bool Has_Saved_Games(void)
{
    LoadOptionsClass options;
    return options.Has_Saved_Games();
}

// game.exe 0x005127F0 (inferred name Init_Campaigns): the campaigns of
// every BATTLE*.INI next to the game (mods), then BATTLE.INI from the
// MIX files unless one of them was BATTLE.INI itself.
void Init_Campaigns(void)
{
    bool found_battle = false;
    WIN32_FIND_DATAA found;
    HANDLE search = FindFirstFileA(BATTLE_PATTERN, &found);
    if (search != INVALID_HANDLE_VALUE) {
        do {
            if ((found.dwFileAttributes & 0x116) != 0)
                continue;
            char const *name = found.cAlternateFileName[0] != 0 ? found.cAlternateFileName : found.cFileName;
            CCFileClass file(name);
            CCINIClass ini;
            ini.Load(file, false, false);
            if (_stricmp(name, BATTLE_INI_NAME) == 0)
                found_battle = true;
            CampaignClass::Read_Campaigns(ini);
        } while (FindNextFileA(search, &found));
        FindClose(search);
        if (found_battle)
            return;
    }
    CCFileClass file(BATTLE_INI_NAME);
    CCINIClass ini;
    ini.Load(file, false, false);
    CampaignClass::Read_Campaigns(ini);
}

namespace {

// The faction choice's state (Init.CPP globals).
long long FactionVoiceTime = 0;  // 0x00A41680 when the hovered emblem's voice plays
int FactionHovered = 0;          // 0x00A41688 the emblem under the pointer (control ID)
HWND FactionPressed = NULL;      // 0x00A41690 the emblem the button went down on
int FactionVoice = -1;           // 0x007DB4F8 the voice to play, -1 none
int SovietVoice = -1;            // 0x007DB54C SovietCampaignSelect
int AlliedVoice = -1;            // 0x007DB550 AlliedCampaignSelect
int BootCampVoice = -1;          // 0x007DB554 BootCampSelect
bool CampaignDebug = false;      // 0x00A4168D the debug campaign list (never set in the front end)

// The answer of the faction choice (the stack pair of Select_Game).
struct Campaign_Choice
{
    int Result;  // the campaign's index, -1 back
    bool Done;
};

bool Is_Emblem(int id)
{
    return id == 0x6EA || id == 0x6EC || id == 0x6EB;
}

// The emblem's animation stopped at its first frame.
void Reset_Emblem(HWND dialog, int id)
{
    SendDlgItemMessageA(dialog, id, 0x4D5, 0, 0);
    SendDlgItemMessageA(dialog, id, 0x4D4, 0, 0);
}

HWND Child_At(HWND dialog, LPARAM lparam)
{
    RECT rect;
    GetWindowRect(dialog, &rect);
    POINT point;
    point.x = (int)(lparam & 0xFFFF) - rect.left;
    point.y = (int)((unsigned)lparam >> 16) - rect.top;
    return ChildWindowFromPointEx(dialog, point, CWP_SKIPINVISIBLE);
}

// The pending voice played now (AudioController::Stop, VocClass::
// PlayGlobal into the controller 0x00A411E8). Partial: the controller
// is not ported; the earlier voice is not stopped.
void Play_Faction_Voice(void)
{
    VocClass::Play_Global(FactionVoice, 0x2000, 1.0f);
    FactionVoice = -1;
}

// game.exe 0x005147A0 (inferred name Campaign_Procedure): the faction
// choice (dialog 0x94). The pointer over an emblem runs its animation
// (0x4D3) and, after 500 ms, its voice; a click on an emblem chooses its
// first mission's campaign (all1, sov1, tut1), with the difficulty of
// the slider (0x50F, its text 0x670 Leicht/Normal/Schwer). The debug
// list (0x455) and its button (0x40E) are hidden unless 0x00A4168D.
INT_PTR CALLBACK Campaign_Procedure(HWND dialog, UINT message, WPARAM wparam, LPARAM lparam)
{
    LRESULT handled = UI::StandardWndProc(dialog, message, wparam, lparam);
    if (handled != 0)
        return (INT_PTR)handled;
    switch (message) {
    case WM_LBUTTONDOWN: {
        HWND child = Child_At(dialog, lparam);
        if (child != NULL && Is_Emblem(GetDlgCtrlID(child))) {
            FactionPressed = child;
            SetCapture(dialog);
            return 0;
        }
        break;
    }
    case WM_NCHITTEST: {
        if (FactionPressed != NULL)
            break;
        HWND child = Child_At(dialog, lparam);
        if (child == NULL) {
            if (FactionHovered != 0) {
                Reset_Emblem(dialog, FactionHovered);
                return 0;
            }
            break;
        }
        int id = GetDlgCtrlID(child);
        if (FactionHovered != id) {
            Reset_Emblem(dialog, FactionHovered);
            FactionVoiceTime = Audio_Get_Time() + 500;
            FactionVoice = -1;
            FactionHovered = 0;
        }
        if (Is_Emblem(id)) {
            if (FactionHovered != id)
                FactionVoice = id == 0x6EA ? AlliedVoice : id == 0x6EC ? SovietVoice : BootCampVoice;
            SendDlgItemMessageA(dialog, id, 0x4D3, 0, 0);
            FactionHovered = id;
            return 0;
        }
        break;
    }
    case WM_COMMAND: {
        Campaign_Choice *choice = (Campaign_Choice *)GetWindowLongA(dialog, DWL_USER);
        if (LOWORD(wparam) == 0x40E) {
            if (HIWORD(wparam) == BN_CLICKED) {
                HWND list = GetDlgItem(dialog, 0x455);
                if (choice != 0 && list != NULL) {
                    choice->Result = (int)SendMessageA(list, LB_GETCURSEL, 0, 0);
                    choice->Done = true;
                }
                HWND slider = GetDlgItem(dialog, 0x50F);
                if (slider != NULL)
                    Options.Difficulty = (int)SendMessageA(slider, TBM_GETPOS, 0, 0);
                return 0;
            }
        } else if (LOWORD(wparam) == 0x686 && choice != 0) {
            choice->Result = -1;
            choice->Done = true;
            return 0;
        }
        break;
    }
    case WM_HSCROLL:
        if ((HWND)lparam == GetDlgItem(dialog, 0x50F)) {
            static char const *const labels[3] = {"TXT_EASY", "TXT_NORMAL", "TXT_HARD"};  // 0x007D8404
            int position = HIWORD(wparam);
            if (position < 0 || position > 2)
                position = 0;
            SendMessageA(GetDlgItem(dialog, 0x670), 0x4B2, 0,
                         (LPARAM)StringTable::LoadString(labels[position], 0, "D:\\Ra2\\Init.CPP", 0x4A9));
            return 0;
        }
        break;
    case WM_LBUTTONUP: {
        HWND child = Child_At(dialog, lparam);
        if (child == NULL) {
            if (FactionHovered != 0) {
                Reset_Emblem(dialog, FactionHovered);
                FactionHovered = 0;
            }
        } else {
            int id = GetDlgCtrlID(child);
            if (child == FactionPressed) {
                Campaign_Choice *choice = (Campaign_Choice *)GetWindowLongA(dialog, DWL_USER);
                if (choice != 0) {
                    if (Is_Emblem(id)) {
                        // 0x007DB540: the first missions' campaigns.
                        choice->Result = CampaignClass::Find_Index(id == 0x6EA ? "all1" : id == 0x6EC ? "sov1" : "tut1");
                        choice->Done = true;
                    }
                    if (choice->Done) {
                        RA2Log("unported: 0x00A6EBD0 = 0 (faction choice)");
                        Reset_Emblem(dialog, FactionHovered);
                        HWND slider = GetDlgItem(dialog, 0x50F);
                        if (slider != NULL)
                            Options.Difficulty = (int)SendMessageA(slider, TBM_GETPOS, 0, 0);
                        if (FactionVoice != -1)
                            Play_Faction_Voice();
                    }
                }
            } else if (Is_Emblem(id)) {
                if (FactionHovered != 0)
                    Reset_Emblem(dialog, FactionHovered);
                Reset_Emblem(dialog, id);
                FactionHovered = id;
            } else if (FactionHovered != 0) {
                Reset_Emblem(dialog, FactionHovered);
                FactionHovered = 0;
            }
        }
        if (GetCapture() == dialog)
            ReleaseCapture();
        FactionPressed = NULL;
        break;
    }
    case 0x497: {
        SovietVoice = VocClass::Find_Index("SovietCampaignSelect");
        AlliedVoice = VocClass::Find_Index("AlliedCampaignSelect");
        BootCampVoice = VocClass::Find_Index("BootCampSelect");
        HWND list = GetDlgItem(dialog, 0x455);
        if (!CampaignDebug) {
            ShowWindow(list, SW_HIDE);
            HWND load = GetDlgItem(dialog, 0x40E);
            ShowWindow(load, SW_HIDE);
            EnableWindow(load, FALSE);
        } else if (list != NULL) {
            for (int i = 0; i < CampaignClass::Count(); i++)
                SendMessageA(list, 0x4CD, 0, (LPARAM)CampaignClass::Get(i)->Description);
            SendMessageA(list, LB_SETCURSEL, 0, 0);
        }
#if RA2_YURI
        // gamemd.exe 0x0052F07F: the hints under the two emblems.
        HWND hint = GetDlgItem(dialog, 0x7A7);
        if (hint != NULL)
            SendMessageA(hint, 0x4B2, 0,
                         (LPARAM)StringTable::LoadString("STT:AlliedCampaignIcon", 0, "D:\\ra2mdpost\\Init.CPP", 0x4A6));
        hint = GetDlgItem(dialog, 0x7A8);
        if (hint != NULL)
            SendMessageA(hint, 0x4B2, 0,
                         (LPARAM)StringTable::LoadString("STT:SovietCampaignIcon", 0, "D:\\ra2mdpost\\Init.CPP", 0x4AB));
#endif
        HWND slider = GetDlgItem(dialog, 0x50F);
        if (slider != NULL) {
            PostMessageA(slider, 0x4AC, 0, 0);
            PostMessageA(slider, TBM_SETRANGE, 1, MAKELONG(0, 2));
            PostMessageA(slider, TBM_SETPOS, 1, Options.Difficulty);
        }
        Reset_Emblem(dialog, 0x6EA);
        Reset_Emblem(dialog, 0x6EC);
        Reset_Emblem(dialog, 0x6EB);
#if RA2_YURI
        // gamemd.exe 0x0052F1A0: the emblems report each frame (0x4D8);
        // an emblem stops when its animation comes round to frame 0.
        HWND emblem = GetDlgItem(dialog, 0x6EA);
        if (emblem != NULL)
            PostMessageA(emblem, 0x4D7, 0, (LPARAM)dialog);
        emblem = GetDlgItem(dialog, 0x6EC);
        if (emblem != NULL)
            PostMessageA(emblem, 0x4D7, 0, (LPARAM)dialog);
#endif
        return 0;
    }
#if RA2_YURI
    case 0x4D8:
        if (wparam == 0) {
            SendDlgItemMessageA(dialog, FactionHovered, 0x4D4, 0, 0);
            return 0;
        }
        break;
#endif
    default:
        break;
    }
    return 0;
}

// Select_Game case 8 (game.exe 0x00513B0E..0x00513CC5): the faction
// choice; the campaign's index, -1 back. Partial: 0x004B5A70 (on
// 0x00855A90) before it, and the wait for the voice after it (the
// AudioController is not ported).
int Choose_Campaign(void)
{
    RA2Log("unported: 0x004B5A70 before the faction choice");
    Campaign_Choice choice;
    choice.Result = -1;
    choice.Done = false;
    if (CampaignClass::Count() == 0) {
        Init_Campaigns();
        if (CampaignClass::Count() == 0)
            return -1;
    }
    Load_Faction_Art();
    RA2Log("unported: AudioController init (0x00405BF0)");
    FactionVoiceTime = 0;
    FactionHovered = 0;
    HWND dialog = UI::BeginDialog(0x94, Campaign_Procedure, 0);
    if (dialog != NULL) {
        SetWindowLongA(dialog, DWL_USER, (LONG)&choice);
        Center_Window_In(dialog, MainWindow);
        UI::FocusOnWindow(dialog);
        while (!choice.Done && UI::Updated() != 1) {
            if (FactionVoice != -1 && Audio_Get_Time() > FactionVoiceTime)
                Play_Faction_Voice();
            if (FocusChanged) {
                FocusChanged = false;
                Draw_Shell_Background(0, true);
                GScreenClass::DoBlit(false, HiddenSurface, 0);
            }
            // Port only: the window is gone or the autotest ends.
            if (MainWindow == NULL || RA2AutotestShouldQuit())
                break;
            Sleep(1);
        }
        if (MainWindow != NULL)
            UI::EndDialog(dialog);
    }
    Free_Faction_Art();
    return choice.Result;
}

} // namespace

// game.exe 0x00513290 (inferred name Single_Player_Procedure): the
// single-player menu's dialog procedure (dialog 0x100). The buttons set
// the caller's result: 8 new campaign, 0xB skirmish, 0x12 back to the
// main menu, 9 load, 10 (0x68A, not in the template); 0x497 enables
// "Einsatz laden" only when there are saved games.
static INT_PTR CALLBACK Single_Player_Procedure(HWND dialog, UINT message, WPARAM wparam, LPARAM lparam)
{
    LRESULT handled = UI::StandardWndProc(dialog, message, wparam, lparam);
    if (handled != 0)
        return (INT_PTR)handled;
    int *result = (int *)GetWindowLongA(dialog, DWL_USER);
    switch (message) {
    case WM_PAINT: {
        HWND tv = GetDlgItem(dialog, 0x71A);
        SendMessageA(tv, 0x4F0, 0, 0);
        break;
    }
    case WM_COMMAND: {
        int value = 0;
        switch (LOWORD(wparam)) {
        case 0x688: value = 8; break;     // Neue Kampagne
        case 0x579: value = 0xB; break;   // Gefecht
        case 0x686: value = 0x12; break;  // Hauptmenü
        case 0x689: value = 9; break;     // Einsatz laden
        case 0x68A: value = 10; break;
        default: break;
        }
        if (value != 0) {
            *result = value;
            return 0;
        }
        break;
    }
    case 0x497: {
        HWND load = GetDlgItem(dialog, 0x689);
        if (load != NULL) {
            EnableWindow(load, Has_Saved_Games());
            return 0;
        }
        break;
    }
    default:
        break;
    }
    return 0;
}

// game.exe 0x005133E0 (inferred name Movies_Credits_Procedure): the
// Videos & Team menu (dialog 0x101): Kurzvorschau 0xD, Videos abspielen
// 0xE, Team ansehen 0xF, Hauptmenü 0x12.
static INT_PTR CALLBACK Movies_Credits_Procedure(HWND dialog, UINT message, WPARAM wparam, LPARAM lparam)
{
    LRESULT handled = UI::StandardWndProc(dialog, message, wparam, lparam);
    if (handled != 0)
        return (INT_PTR)handled;
    int *result = (int *)GetWindowLongA(dialog, DWL_USER);
    if (message == WM_PAINT) {
        SendMessageA(GetDlgItem(dialog, 0x71A), 0x4F0, 0, 0);
    } else if (message == WM_COMMAND) {
        switch (LOWORD(wparam)) {
        case 0x68D: *result = 0xD; break;   // Kurzvorschau
        case 0x68E: *result = 0xE; break;   // Videos abspielen
        case 0x68F: *result = 0xF; break;   // Team ansehen
        case 0x686: *result = 0x12; break;  // Hauptmenü
        default: break;
        }
    }
    return 0;
}

static int MovieListSelection = -1;  // 0x007DB558

// game.exe 0x005134C0 (inferred name Movie_List_Procedure): the movie
// list (dialog 0x129): "Video abspielen" (0x745) or a click into the list
// box 0x744 answers the selected line's MovieListEntry, Zurück (0x686)
// -1; 0x497 fills the list (0x005DA470) and selects the line chosen last.
static INT_PTR CALLBACK Movie_List_Procedure(HWND dialog, UINT message, WPARAM wparam, LPARAM lparam)
{
    bool play = false;
    HWND list = GetDlgItem(dialog, 0x744);
    LRESULT handled = UI::StandardWndProc(dialog, message, wparam, lparam);
    if (handled != 0)
        return (INT_PTR)handled;
    int *result = (int *)GetWindowLongA(dialog, DWL_USER);
    if (message == WM_COMMAND) {
        switch (LOWORD(wparam)) {
        case 0x686:
            if (result != 0)
                *result = -1;
            break;
        case 0x744:
            if (HIWORD(wparam) == 0)
                play = true;
            break;
        case 0x745:
            play = true;
            break;
        default:
            break;
        }
    } else if (message == 0x497) {
        if (list == NULL) {
            if (result != 0)
                *result = -1;
            return 0;
        }
        Options.Fill_Movie_List(list);
        if (SendMessageA(list, LB_SETCURSEL, (WPARAM)MovieListSelection, 0) == -1)
            SendMessageA(list, LB_SETCURSEL, 0, 0);
    }
    if (list != NULL && play) {
        MovieListSelection = (int)SendMessageA(list, LB_GETCURSEL, 0, 0);
        if (MovieListSelection != -1) {
            LRESULT entry = SendMessageA(list, LB_GETITEMDATA, (WPARAM)MovieListSelection, 0);
            if (entry != 0 && result != 0)
                *result = (int)entry;
        }
    }
    return 0;
}

// game.exe 0x00517370 (inferred name, __fastcall force): after a focus
// change (or when forced) the shell background drawn and shown again;
// the dialog loops of the front end call it every pass.
void Shell_Focus_Redraw(bool force)
{
    if (FocusChanged || force) {
        FocusChanged = false;
        Draw_Shell_Background(0, true);
        GScreenClass::DoBlit(false, HiddenSurface, 0);
    }
}

// game.exe 0x005135F0 (inferred name Select_Game): the front end's loop
// over the menus until the player starts a game or quits; 0 = quit.
// Partial: what the front end has so far: the main menu, the
// single-player menu, the options (5), the exit question, Videos & Team
// (4, 0xD..0xF) and the music (the INTRO theme, stopped on quitting).
// Not ported: the per-game resets before the loop, the recording, the
// attract mode; WOL (2) and network (3) are logged and lead back to the
// menu they came from, as when their dialogs are cancelled. New campaign
// (8), load (9) and skirmish (0xB) start their game.

// Part of Select_Game (game.exe 0x0051431F..0x005143AA, the quit path):
// the theme fades; while it and an EVA line still play, at most 3000
// timer units (0x00839980: timeGetTime >> 4) pass with Game::CallBack;
// then the theme stops (the EVA test is VoxClass::Is_Speaking,
// 0x00715E20).
static void Quit_Music(void)
{
    Theme.Stop(true);
    DWORD end = (timeGetTime() >> 4) + 3000;
    while (Theme.Still_Playing() && VoxClass::Is_Speaking() && (timeGetTime() >> 4) < end) {
        Call_Back();
        Sleep(1);  // port only: the exe's audio threads run by themselves
    }
    Theme.Stop(false);
}

int Select_Game(void)
{
    // 0x005135FF: the menu music.
    Theme.Play(Theme.Find_Index("INTRO"));
    RA2Log("unported: Select_Game set-up (0x00513614: game resets, recording)");
    // 0x0051379E: the main menu, or after a game of another session type
    // its set-up (0x10, 0x11 online; Phase 5 finishing pass (ui)).
    int choice = SessionType == 0 ? 0x12 : (SessionType == 4 ? 0x11 : 0x10);
    for (;;) {
        FrontEndMenus = true;  // 0x00513616
        if (choice == 0x12)
            choice = Main_Menu();
        switch (choice) {
        case 1:
            SinglePlayerChoice = 0;
            choice = UI::Run_Shell_Menu(0x100, Single_Player_Procedure, true);
            break;
        case 2:
            // The exe opens the Westwood Online menu (Session 4,
            // 0x00523950, case 0x10: 0x0073A300); its online choices need
            // the WOL support library.
            RA2Log("unported: Westwood Online (Select_Game case 2, 0x00523950, 0x0073A300)");
            choice = 0x12;
            break;
        case 3:
            // Session 3, 0x00523950, case 0x10: the IPX manager and the
            // LAN dialogs (0x005BC460, 0x005BD070). Without a network
            // 0x005BC460 fails (0x005251C0) and the exe returns to the
            // main menu, as here.
            RA2Log("unported: network game (Select_Game case 3, 0x00523950, 0x005BC460, 0x005BD070)");
            choice = 0x12;
            break;
        case 4:
            choice = UI::Run_Shell_Menu(0x101, Movies_Credits_Procedure, true);
            break;
        case 0xD:
            // 0x00513A95: the sneak preview. Its other path (0x00A40D10,
            // never set: the movies of Rules [Movies], 0x005A07F0) is
            // left out.
            choice = 4;
            Play_Movie("EMPRTRLR.BIK", -1, true, true, true, false);
            Draw_Shell_Background(0, true);
            break;
        case 0xE: {
            // 0x00513AF7: the movie list again after each movie.
            int entry = UI::Run_Shell_Menu(0x129, Movie_List_Procedure, true);
            // Port: a quit while the list is open (Run_Shell_Menu's 7) is
            // no entry; the exe's loop ends with the window instead.
            if (entry == -1 || entry == 0 || MainWindow == NULL || RA2AutotestShouldQuit()) {
                choice = 4;
            } else {
                MovieListEntry const *movie = (MovieListEntry const *)entry;
                RA2Log("unported: CD check for movie CD %d (0x0046E4F0), assumed present", movie->CD);
                Play_Movie(movie->Name, -1, true, true, true, false);
                Draw_Shell_Background(0, true);
            }
            break;
        }
        case 0xF:
            // 0x00513B58: the credits, then the menu music again.
            choice = 4;
            Show_Credits();
            Theme.Queue(Theme.Find_Index("INTRO"));
            Draw_Shell_Background(0, true);
            break;
        case 5:
            // 0x005139F4
            Options_Dialog();
            choice = 0x12;
            break;
        case 6: {
            wchar_t const *question = StringTable::LoadString("GUI:ExitAreYouSure", 0, "D:\\Ra2\\Init.CPP", 0x96B);
            wchar_t const *ok = StringTable::LoadString("GUI:Ok", 0, "D:\\Ra2\\Init.CPP", 0x96C);
            wchar_t const *cancel = StringTable::LoadString("GUI:Cancel", 0, "D:\\Ra2\\Init.CPP", 0x96D);
            Draw_Shell_Background(0, true);
            WWMessageBox box(" ");
            if (box.Process(question, ok, cancel, 0, 0) == 0) {
                choice = 7;
                Options.Save_Settings();
            } else {
                Draw_Shell_Background(0, true);
                choice = 0x12;
            }
            break;
        }
        case 7:
            Quit_Music();
            return 0;
        case 8: {
            // 0x00513B0E: the faction choice; with a campaign the
            // scenario's difficulties follow Options.Difficulty
            // (0x00513C0A..) and the campaign starts (case 1 of the
            // game start switch).
            int campaign = Choose_Campaign();
            if (campaign != -1) {
                static int const player[5] = {2, 2, 1, 0, 0};    // Scenario +0x610
                static int const computer[5] = {0, 1, 1, 1, 2};  // Scenario +0x60C
                int difficulty = Options.Difficulty;
                if (difficulty >= 0 && difficulty < 5) {
                    Scen.CDifficulty = player[difficulty];
                    Scen.Difficulty = computer[difficulty];
                }
                SessionType = 0;
                // m5.6: case 1 of the start switch (0x0051452x): Init_Random,
                // then Start_Scenario(0, campaign), whose empty name is the
                // campaign's Scenario= (0x0065BC9B). Read_Scenario_Data sets
                // the difficulties anew from Options.Difficulty.
                Init_Random();
                CampaignClass const *entry = CampaignClass::Get(campaign);
                RA2Log("Starting the campaign %s (%s), difficulty %d", entry->ID, entry->Scenario, difficulty);
                // Port-only test switch RA2_START_MISSION (CampaignPlay.cpp).
                char const *first = Campaign_Play_Start_Mission();
                if (first == 0)
                    first = entry->Scenario;
                if (Start_Scenario(first, true, campaign))
                    return 1;  // into Main_Game's game loop (Conquer.cpp)
                RA2Log("Start_Scenario failed for %s", entry->Scenario);
            }
            Draw_Shell_Background(0, true);
            choice = 1;
            break;
        }
        case 9: {
            // 0x00513D06: the campaigns (0x005127F0, inside a counter
            // 0x00A40774 nothing here reads), the load dialog, whose "Laden"
            // loads the save (LoadOptionsClass::Load_Mission -> Load_Game,
            // Saveload.cpp: the scenario, the state, the theme of the save).
            Init_Campaigns();
            bool loaded;
            {
                LoadOptionsClass options;
                loaded = options.LoadDialog();
            }  // 0x0053B130: the dialog object goes
            if (!loaded) {
                choice = 1;
                break;
            }
            // A loaded game goes to the start of every game (0x00514520..):
            // the keyboard emptied (WWKeyboardClass::Clear 0x005329F0),
            // Init_Random (0x00515710: a new seed outside recordings, so a
            // game loaded from the menu draws other numbers than the
            // save's; as in the exe), the planning manager's reset
            // (0x00613E50, not ported: no planning mode). The start of a
            // new scenario (0x0065BC70) is skipped for it (the load flag,
            // the exe's local at 0x00514527). The screen part of the tail
            // (palette fade-in 0x004955D0, the hidden page black and
            // shown, the pointer shape 0x13, the tab (TabClass vf36) and
            // the sidebar redrawn) is Run_Game's set-up in the port
            // (Conquer.cpp), as for the in-game load (Load_Game).
            if (WWKeyboard != 0)
                WWKeyboard->Clear();
            Init_Random();
            RA2Log("unported: the planning manager's reset (0x00613E50)");
            RA2Log("Select_Game: the loaded game %s starts (session type %d)", Scen.FileName, SessionType);
            return 1;  // into Main_Game's game loop (Conquer.cpp)
        }
        case 10:
            choice = 1;
            break;
        case 0xB:
        case 0x10:
            // 0x00513F7A..: Session.Type 5, the session's settings, the
            // houses' vtable +0x64 on the rules (not ported), then the
            // setup; "Zurück" goes back to the single-player menu.
            // Phase 5 finishing pass (ui): 0x10 (case 0xB falls into it)
            // is where Select_Game starts after a skirmish (SessionType
            // still 5): the set-up again. Its other session kinds (modem,
            // network, online) are not ported: the main menu.
            if (choice == 0x10 && SessionType != 5) {
                RA2Log("unported: Select_Game choice 0x10 for session type %d", SessionType);
                SessionType = 0;
                choice = 0x12;
                break;
            }
            SessionType = 5;
            Session_Read_MultiPlayer_Settings();
            if (Skirmish_Dialog()) {
                // 0x005141D2: Init_Random (the game's seed; RA2_SEED in the
                // port).
                Init_Random();
                // 0x005142F1: Start_Scenario(Scen.FileName, true, -1); the
                // session set-up put the map's name there (a success
                // returns into Main_Game).
                strncpy(Scen.FileName, ScenarioFile, sizeof(Scen.FileName) - 1);
                Scen.FileName[sizeof(Scen.FileName) - 1] = 0;
                bool started = Start_Scenario(Scen.FileName, true, -1);
                // Port only: the sidebar's host test (Sidetest.cpp).
                if (started && getenv("RA2_SIDEBAR_TEST") != NULL) {
                    Sidebar_Host_Test();
                    exit(0);
                }
                if (started) {
                    // Into Main_Game's game loop (Conquer.cpp).
                    RA2Log("unported: the skirmish's houses and objects after the load");
                    return 1;
                }
                RA2Log("Start_Scenario failed for %s", ScenarioFile);
                Draw_Shell_Background(0, true);
            }
            SessionType = 0;
            choice = 1;
            break;
        default:
            RA2Log("unported: Select_Game choice %d", choice);
            choice = 0x12;
            break;
        }
        // Port only: the window is gone.
        if (MainWindow == NULL)
            return 0;
    }
}

// The side's archives (0x0051A330). 0x008374F8 is released there too but
// set nowhere the port reaches (inferred: an older side archive).
MixFileClass *SideMix = 0;      // 0x00837500 SIDEC%02d.MIX (inferred name)
MixFileClass *SideNCMix = 0;    // 0x00837504 SIDENC%02d.MIX (inferred name)

// game.exe 0x0051A330 (__fastcall side; inferred name Init_Side_Art):
// the player's side's archives SIDEC%02d.MIX (cached) and SIDENC%02d.MIX
// (side + 1: 01 Allied, 02 Soviet), the interface art from them, the
// text colour, UI.INI's command bar and the sidebar's shapes (TabClass
// vtable +0xD4, Init_For_House). Side -1 asks the CD for its number
// (not ported: the port's data has no CDs).
#if RA2_YURI
MixFileClass *SideMDMix = 0;    // gamemd.exe 0x00884E70 SIDEC%02dMD.MIX (inferred name)

// gamemd.exe 0x00534FA0: game.exe's function with the Yuri side. EVA gets
// the side as it is (0x007534E0: 2 is Yuri's voice); the archives map the
// Yuri side 2 to 1 (SIDEC02MD/SIDEC02/SIDENC02, the Soviet ones: Yuri's
// own art is in them under other names, picked by Init_UI_Art through
// Scen +0x34B8). SIDEC%02dMD.MIX (cached, optional) comes before
// SIDEC%02d.MIX; the command bar is UIMD.INI's. The exe releases a fourth
// archive (0x00884E68) that nothing the port reaches sets.
bool Init_Side_Art(int side)
{
    VoxClass::Set_Side(side == -1 ? 0 : side);  // 0x007534E0
    if (side == 2)
        side = 1;
    if (side == -1) {
        RA2Log("unported: Init_Side_Art(-1), the side from the CD number");
        side = 0;
    }
    RA2Log("Preparing Mixfiles for Side %02d", side);
    if (SideMDMix != 0) {
        RA2Log("Releasing %s", SideMDMix->Filename);
        delete SideMDMix;
        SideMDMix = 0;
    }
    if (SideMix != 0) {
        RA2Log("Releasing %s", SideMix->Filename);
        delete SideMix;
        SideMix = 0;
    }
    if (SideNCMix != 0) {
        RA2Log("Releasing %s", SideNCMix->Filename);
        delete SideNCMix;
        SideNCMix = 0;
    }
    char name[0x20];
    wsprintfA(name, "SIDEC%02dMD.MIX", side + 1);
    RA2Log("Initilizing %s", name);
    {
        CCFileClass file(name);
        if (file.Is_Available())
            SideMDMix = new MixFileClass(name, &FastKey);
    }
    if (SideMDMix != 0)
        SideMDMix->Cache();
    wsprintfA(name, "SIDEC%02d.MIX", side + 1);
    RA2Log("Initilizing %s", name);
    {
        CCFileClass file(name);
        if (file.Is_Available())
            SideMix = new MixFileClass(name, &FastKey);
    }
    if (SideMix == 0) {
        RA2Log("FAILED!");
        return false;
    }
    SideMix->Cache();
    wsprintfA(name, "SIDENC%02d.MIX", side + 1);
    RA2Log("Initilizing %s", name);
    {
        CCFileClass file(name);
        if (file.Is_Available())
            SideNCMix = new MixFileClass(name, &FastKey);
    }
    Init_UI_Art();            // 0x0072F350
    Set_UI_Text_Color(side);  // 0x0072F440 with the mapped side (Yuri: 1)
    CCFileClass uifile(UI_INI_NAME);
    CCINIClass ui;
    if (ui.Load(uifile, false) == 0) {
        RA2Log("Failed to load UIMD.INI!");
        return false;
    }
    Rule.Read_AdvancedCommandBar(ui, SessionType != 0 && SessionType != 5);
    Map.Init_For_House();
    return true;
}
#else
bool Init_Side_Art(int side)
{
    if (side == -1) {
        RA2Log("unported: Init_Side_Art(-1), the side from the CD number");
        side = 0;
    }
    RA2Log("Preparing Mixfiles for Side %02d", side);
    if (SideMix != 0) {
        RA2Log("Releasing %s", SideMix->Filename);
        delete SideMix;
        SideMix = 0;
    }
    if (SideNCMix != 0) {
        RA2Log("Releasing %s", SideNCMix->Filename);
        delete SideNCMix;
        SideNCMix = 0;
    }
    VoxClass::Set_Side(side);  // 0x007168C0: EVA speaks with the side's voice
    char name[0x20];
    wsprintfA(name, "SIDEC%02d.MIX", side + 1);
    RA2Log("Initilizing %s", name);
    {
        CCFileClass file(name);
        if (file.Is_Available())
            SideMix = new MixFileClass(name, &FastKey);
    }
    if (SideMix == 0) {
        RA2Log("FAILED!");
        return false;
    }
    SideMix->Cache();
    wsprintfA(name, "SIDENC%02d.MIX", side + 1);
    RA2Log("Initilizing %s", name);
    {
        CCFileClass file(name);
        if (file.Is_Available())
            SideNCMix = new MixFileClass(name, &FastKey);
    }
    Init_UI_Art();
    Set_UI_Text_Color(side);
    CCFileClass uifile(UI_INI_NAME);
    CCINIClass ui;
    if (ui.Load(uifile, false) == 0) {
        RA2Log("Failed to load UI.INI!");
        return false;
    }
    Rule.Read_AdvancedCommandBar(ui, SessionType != 0 && SessionType != 5);
    Map.Init_For_House();
    return true;
}
#endif

// game.exe 0x00519E70 (__fastcall theater): the theater's archives and
// palettes. GENERIC.MIX is mounted for every theater but SNOW when the one
// before was SNOW or none (the exe's test); the rest only when the theater
// changes. Partial: the colour schemes' remaps (0x00663B40 per scheme of
// rules [Colors]), 0x00603750 and 0x006DF640 are not ported.
void Init_Theater(TheaterType theater)
{
    TheaterDataType const &data = Theaters[theater];
    char root[16];
    char iso[16];
    char suffix[16];
    wsprintfA(root, "%s.MIX", data.Root);
    wsprintfA(iso, "%s.MIX", data.IsoRoot);
    wsprintfA(suffix, "%s.MIX", data.Suffix);
    RA2Log("Init theater %s", data.Name);
    Scen.Theater = theater;
    Session_Loading_Progress(8);
    if (theater != THEATER_SNOW && (LastTheater == THEATER_SNOW || LastTheater == THEATER_NONE)) {
        delete GenericMix;
        GenericMix = new MixFileClass("GENERIC.MIX", &FastKey);
        GenericMix->Cache();
    }
    // ---- campaign memory pass: port deviation. The exe keeps GENERIC.MIX
    // (15.8 MB, cached) when a snow scenario follows another theater's;
    // a snow scenario started first never has it. The port drops it, as at
    // a fresh snow start: with SNOW.MIX (18.4 MB) beside it, ALL01 -> ALL02
    // does not fit the PowerBook's partition (docs/findings.md). ----
    if (theater == THEATER_SNOW && GenericMix != 0) {
        delete GenericMix;
        GenericMix = 0;
        RA2Log("Init_Theater: GENERIC.MIX dropped for the snow theater (port)");
    }
    // ---- end ----
    if (theater == LastTheater)
        return;
    delete TheaterMix;
    TheaterMix = new MixFileClass(root, &FastKey);
    delete TheaterSuffixMix;
    TheaterSuffixMix = new MixFileClass(suffix, &FastKey);
    TheaterMix->Cache();
    TheaterSuffixMix->Cache();
    Session_Loading_Progress(6);
    delete IsoTheaterMix;
    IsoTheaterMix = new MixFileClass(iso, &FastKey);
    delete IsoGenericMix;
    IsoGenericMix = new MixFileClass("ISOGEN.MIX", &FastKey);
    Session_Loading_Progress(12);

    // <Root>.PAL (6-bit components), else a grey ramp.
    wsprintfA(root, "%s.PAL", data.Root);
    unsigned char const *pal = (unsigned char const *)MixFileClass::Retrieve(root);
    for (int i = 0; i < 256; i++) {
        if (pal != 0) {
            TheaterPalette[i * 3] = (unsigned char)(pal[i * 3] << 2);
            TheaterPalette[i * 3 + 1] = (unsigned char)(pal[i * 3 + 1] << 2);
            TheaterPalette[i * 3 + 2] = (unsigned char)(pal[i * 3 + 2] << 2);
        } else {
            TheaterPalette[i * 3] = (unsigned char)i;
            TheaterPalette[i * 3 + 1] = (unsigned char)(255 - i);
            TheaterPalette[i * 3 + 2] = (unsigned char)(i << 2);
        }
    }
    memcpy(TheaterPaletteCopy, TheaterPalette, sizeof(TheaterPaletteCopy));
    // UNIT<Suffix>.PAL; the shift by two runs on whatever the buffer holds.
    wsprintfA(root, "UNIT%s.PAL", data.Suffix);
    pal = (unsigned char const *)MixFileClass::Retrieve(root);
    Call_Back();
    if (pal != 0)
        memcpy(UnitPalette, pal, sizeof(UnitPalette));
    for (int i = 0; i < 768; i++)
        UnitPalette[i] = (unsigned char)(UnitPalette[i] << 2);
    Color_Schemes_Init_Theater();  // 0x00663B40 per scheme
    RA2Log("unported: Init_Theater 0x00603750, 0x006DF640");
    Session_Loading_Progress(0x19);
    if (pal == 0)
        RA2Log("Init_Theater: %s missing", root);
}
