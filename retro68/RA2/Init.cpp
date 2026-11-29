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

#include "Externs.h"

#include <ctype.h>
#include <stdio.h>
#include <string.h>

#include <windows.h>

#include "Ccfile.h"
#include "Ccini.h"
#include "Audio.h"
#include "Bitfont.h"
#include "Convert.h"
#include "Dialog.h"
#include "Dsurface.h"
#include "Gscreen.h"
#include "Movie.h"
#include "Mschoice.h"
#include "Options.h"
#include "Video.h"
#include "Mixfile.h"
#include "Ownrdraw.h"
#include "Pk.h"
#include "Rawfile.h"
#include "Shape.h"
#include "Shell.h"
#include "Stringtable.h"
#include "Theme.h"
#include "Vocclass.h"
#include "Wwmous.h"
#include "ra2_autotest.h"
#include "ra2_platform.h"

PKey FastKey;
MixFileClass *RA2Mix;
MixFileClass *LanguageMix;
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

// game.exe 0x00515E70. The exe's branch for running from the build server
// (u:\mixfiles\..., every MAPS and MOVIES archive) is left out.
bool Init_Secondary_Mixfiles(void)
{
    char name[64];

    ConquerMix = Mount("CONQUER.MIX", false);
    RA2Log(" CONQUER.MIX");
    if (ConquerMix == 0)
        return false;

    CameoMix = Mount("CAMEO.MIX", false);
    RA2Log(" CAMEO.MIX");
    if (CameoMix == 0)
        return false;

    int cd = Get_CD_Index();
    sprintf(name, "MAPS%02d.MIX", cd + 1);
    MapsMix = Mount(name, false);
    RA2Log(" %s", name);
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

    sprintf(name, "MOVIES%02d.MIX", cd + 1);
    MoviesMix = Mount(name, false);
    RA2Log(" %s", name);
    return MoviesMix != 0;
}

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
    HANDLE search = FindFirstFileA("RULE*.INI", &found);
    if (search != INVALID_HANDLE_VALUE) {
        do {
            if (!Same_Name(found.cFileName, "RULES.INI"))
                RA2Log("unported: override rules %s", found.cFileName);
        } while (FindNextFileA(search, &found));
        FindClose(search);
    }

    RuleINI = Load_INI("RULES.INI");
    if (RuleINI == 0)
        return false;
    ArtINI = Load_INI("ART.INI");
    if (ArtINI == 0) {
        RA2Log("Failed to load ART.INI!");
        return false;
    }
    RA2Log("unported: Rules->Process (0x00647E60) and the rules readers (but [AudioVisual]'s sounds)");
    Rules_Read_Audio_Visual(*RuleINI);

    CCFileClass langrule("LANGRULE.INI");
    if (langrule.Is_Available()) {
        CCINIClass *ini = Load_INI("LANGRULE.INI");
        if (ini == 0)
            return false;
        RA2Log("unported: LANGRULE.INI processing (0x006437F0)");
        delete ini;
    }

    AIINI = Load_INI("AI.INI");
    return true;
}

Rect ScreenRect = {0, 0, 800, 600};   // 0x00839640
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
// from the WOLAPI registry options (bits 0, 1 and 2 all set).
static void Play_Startup_Movies(void)
{
    if (Get_CD_Index() > -1) {
        RawFileClass file("RA2.INI");
        CCINIClass ini;
        ini.Load(file, false);
        if (ini.Get_Bool("Intro", "Play", true))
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
        if (Get_CD_Index() > -1) {
            RawFileClass file("RA2.INI");
            CCINIClass ini;
            ini.Load(file, false, true);
            ini.Put_Bool("Intro", "Play", false);
            ini.Save(file);
        }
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
// the VocClass list, EVA.INI (VoxClass 0x00716590/0x007163F0, not ported:
// only checked) and THEME.INI into the theme list, then the theme scan.
// A missing or unloadable file ends Init_Game, as in the exe.
static bool Init_Sound_Lists(void)
{
    RA2Log("Reading SOUND.INI");
    CCFileClass sound("SOUND.INI");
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
    CCFileClass eva("EVA.INI");
    if (!eva.Is_Available()) {
        RA2Log("Failed to find EVA.INI!");
        return false;
    }
    RA2Log("unported: VoxClass EVA.INI (0x00716590, 0x007163F0)");

    RA2Log("Reading THEME.INI");
    CCFileClass theme("THEME.INI");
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
    BitText::Instance = new BitText;
    RA2Log("unported: palettes (0x005EAC10)");
    Init_Shell_Art();
    // 0x00511803: the audio, enabled unless "-noaudio" (0x007F4CC8).
    Audio_Init(AudioAllowed);
    Load_Title_Screen();
    RA2Log("unported: the game palettes and converts (0x00511822..0x00511D5C)");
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
    RA2Log("unported: Init_Campaigns (0x005127F0)");
    // 0x00512325: the options of RA2.INI (only the [Audio] part so far)
    Options.Load_Settings();
    RA2Log("unported: heaps, threads, game settings");
    RA2Log("unported: anim system, color remap tables, TacticalMap");
    if (!Init_Sound_Lists())
        return -1;
    RA2Log("unported: Init_Bulk_Data (0x00516900)");
    RA2Log("Init_Rules");
    if (!Init_Rules()) {
        RA2Log("Failed to initialize Rules!");
        return -1;
    }
    Wait_For_Title();
    Play_Startup_Movies();
    Draw_Shell_Background(0, true);
    return 0;
}

// game.exe 0x00712ED0 (YRpp VersionClass::Version_Name, this = 0x00A40C88):
// "major.minor" with three minor digits ("%d.%3.3d"; the exe first drops
// trailing zero nibbles of the minor). Stand-in until VersionClass is
// ported: patch 1.006's numbers.
static char const *Version_Name(void)
{
    static char buffer[32];
    sprintf(buffer, "%d.%3.3d", 1, 6);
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

// game.exe 0x0053C5C0 (inferred name, LoadDlg.CPP; a LoadOptionsClass
// method between its constructor and destructor 0x0053B130): whether
// there are saved games to load. Stub: the port has no saved games yet,
// as a fresh install.
static bool Has_Saved_Games(void)
{
    static bool logged = false;
    if (!logged) {
        RA2Log("unported: LoadOptionsClass save-game scan (0x0053C5C0): none");
        logged = true;
    }
    return false;
}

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

// ======================================================================
// PORT-ONLY TEST CODE (not in game.exe): a stand-in for the options
// dialog procedure 0x00542590 until it is reconstructed (m3.4 step 2),
// so that dialog 0xD5 opens and its owner-drawn controls (Ownrctrl.cpp)
// can be tried: the controls get the ranges and positions the real
// procedure gives them (fixed values instead of OptionsClass), the
// resolution list comes from IDirectDraw::EnumDisplayModes, and every
// change is only logged. "Hauptmenü" (0x686) closes it. Remove it with
// the real procedure.
namespace {

HRESULT Options_Stand_In_Mode(LPDDSURFACEDESC desc, LPVOID context)
{
    HWND combo = (HWND)context;
    if (desc->ddpfPixelFormat.dwRGBBitCount != 16)
        return DDENUMRET_OK;
    char text[32];
    sprintf(text, "%d x %d x 16", (int)desc->dwWidth, (int)desc->dwHeight);
    int index = (int)SendMessageA(combo, 0x4BC, 0, (LPARAM)text);
    SendMessageA(combo, CB_SETITEMDATA, (WPARAM)index, (LPARAM)index);
    return DDENUMRET_OK;
}

// The network options dialog 0xD7 (procedure 0x00542D60): group boxes,
// three NewEdits, a combo box and a check box. The stand-in fills the
// card list with a placeholder (the exe enumerates the IPX cards) and
// limits the edits as the real procedure does; OK and Cancel close it.
INT_PTR CALLBACK Network_Stand_In_Procedure(HWND dialog, UINT message, WPARAM wparam, LPARAM lparam)
{
    LRESULT handled = UI::StandardWndProc(dialog, message, wparam, lparam);
    if (handled != 0)
        return (INT_PTR)handled;
    int *result = (int *)GetWindowLongA(dialog, DWL_USER);
    switch (message) {
    case 0x497: {
        HWND combo = GetDlgItem(dialog, 0x5D4);
        SendMessageA(combo, 0x4BC, 0, (LPARAM) "IPX (port test)");
        SendMessageA(combo, CB_SETCURSEL, 0, 0);
        SendDlgItemMessageA(dialog, 0x5D1, EM_LIMITTEXT, 5, 0);
        SendDlgItemMessageA(dialog, 0x5D3, EM_LIMITTEXT, 0xB, 0);
        SendDlgItemMessageA(dialog, 0x5D7, EM_LIMITTEXT, 5, 0);
        return 0;
    }
    case WM_COMMAND:
        if (LOWORD(wparam) == 1 || LOWORD(wparam) == 2) {
            char text[16];
            SendDlgItemMessageA(dialog, 0x5D7, 0x4B5, sizeof(text), (LPARAM)text);
            RA2Log("network stand-in: closed with %d, port field \"%s\", send delay %d", LOWORD(wparam), text,
                   (int)SendDlgItemMessageA(dialog, 0x762, BM_GETCHECK, 0, 0));
            *result = 2;
            return 0;
        }
        RA2Log("network stand-in: WM_COMMAND 0x%X code 0x%X", LOWORD(wparam), HIWORD(wparam));
        return 0;
    default:
        break;
    }
    return 0;
}

INT_PTR CALLBACK Options_Stand_In_Procedure(HWND dialog, UINT message, WPARAM wparam, LPARAM lparam)
{
    LRESULT handled = UI::StandardWndProc(dialog, message, wparam, lparam);
    if (handled != 0)
        return (INT_PTR)handled;
    int *result = (int *)GetWindowLongA(dialog, DWL_USER);
    switch (message) {
    case 0x497: {
        // Detail 0..1, difficulty 0..2, scroll rate 0..6 without value
        // boxes; the volumes 0..10 with (as 0x00542590 sets them up).
        static int const plain[][3] = {{0x52B, 1, 1}, {0x50F, 2, 0}, {0x52A, 6, 3}};
        for (int i = 0; i < 3; i++) {
            HWND bar = GetDlgItem(dialog, plain[i][0]);
            SendMessageA(bar, 0x4AC, 0, 0);
            SendMessageA(bar, TBM_SETRANGE, 1, MAKELPARAM(0, plain[i][1]));
            SendMessageA(bar, TBM_SETPOS, 1, plain[i][2]);
        }
        static int const volumes[][2] = {{0x52F, 3}, {0x532, 7}, {0x536, 7}};
        for (int i = 0; i < 3; i++) {
            HWND bar = GetDlgItem(dialog, volumes[i][0]);
            SendMessageA(bar, 0x4AE, 0, 0);
            SendMessageA(bar, TBM_SETRANGE, 1, MAKELPARAM(0, 10));
            SendMessageA(bar, TBM_SETPOS, 1, volumes[i][1]);
            SendMessageA(bar, 0x4AE, 1, 0);
        }
        SendDlgItemMessageA(dialog, 0x601, BM_SETCHECK, 1, 0);
        SendDlgItemMessageA(dialog, 0x602, BM_SETCHECK, 1, 0);
        SendDlgItemMessageA(dialog, 0x604, BM_SETCHECK, 0, 0);
        HWND combo = GetDlgItem(dialog, 0x6ED);
        if (combo != NULL && DirectDrawObject != 0) {
            DirectDrawObject->EnumDisplayModes(0, 0, (LPVOID)combo, (void *)Options_Stand_In_Mode);
            SendMessageA(combo, CB_SETCURSEL, 0, 0);
        }
        return 0;
    }
    case WM_HSCROLL:
        if (LOWORD(wparam) == TB_THUMBTRACK)
            RA2Log("options stand-in: trackbar 0x%X at %d", GetDlgCtrlID((HWND)lparam), (int)(short)HIWORD(wparam));
        break;
    case WM_COMMAND:
        switch (LOWORD(wparam)) {
        case 0x686:
            *result = 0x5CB;
            return 0;
        case 0x5CD:
        case 0x5CE:
            *result = LOWORD(wparam);
            return 0;
        case 0x6ED:
            if (HIWORD(wparam) == CBN_SELCHANGE)
                RA2Log("options stand-in: resolution item %d",
                       (int)SendDlgItemMessageA(dialog, 0x6ED, CB_GETCURSEL, 0, 0));
            return 0;
        default:
            RA2Log("options stand-in: WM_COMMAND 0x%X code %d", LOWORD(wparam), HIWORD(wparam));
            return 0;
        }
    default:
        break;
    }
    return 0;
}

} // namespace
// ======================================================================

// game.exe 0x005135F0 (inferred name Select_Game): the front end's loop
// over the menus until the player starts a game or quits; 0 = quit.
// Partial: what the front end has so far: the main menu, the
// single-player menu, the exit question and the music (the INTRO theme,
// stopped on quitting). Not ported: the per-game resets before the loop,
// the recording, the attract mode; WOL (2), network (3), Movies & Credits (4,
// dialog 0x101 with 0x005133E0), options (5, 0x00542460), new campaign
// (8), load (9) and skirmish (0xB) are logged and lead back to the menu
// they came from, as when their dialogs are cancelled.
// Part of Select_Game (game.exe 0x0051431F..0x005143AA, the quit path):
// the theme fades; while it and an EVA line still play, at most 3000
// timer units (0x00839980: timeGetTime >> 4) pass with Game::CallBack;
// then the theme stops. The EVA test (0x00715E20) is the speech stream's
// here (the speech AI is not ported), so the theme stops at once, as in
// the exe without speech.
static void Quit_Music(void)
{
    Theme.Stop(true);
    DWORD end = (timeGetTime() >> 4) + 3000;
    while (Theme.Still_Playing() && SpeechStream != 0 && Audio_Stream_Is_Playing(SpeechStream) &&
           (timeGetTime() >> 4) < end) {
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
    int choice = 0x12;
    for (;;) {
        if (choice == 0x12)
            choice = Main_Menu();
        switch (choice) {
        case 1:
            SinglePlayerChoice = 0;
            choice = UI::Run_Shell_Menu(0x100, Single_Player_Procedure, true);
            break;
        case 2:
            RA2Log("unported: Westwood Online (Select_Game case 2, 0x00523950)");
            choice = 0x12;
            break;
        case 3:
            RA2Log("unported: network game (Select_Game case 3, 0x00523950)");
            choice = 0x12;
            break;
        case 4:
            RA2Log("unported: Movies & Credits (Select_Game case 4, dialog 0x101, 0x005133E0)");
            choice = 0x12;
            break;
        case 5:
            // PORT-ONLY TEST CODE: dialog 0xD5 with the stand-in above.
            RA2Log("unported: options runner (Select_Game case 5, 0x00542460); port-only stand-in procedure");
            for (;;) {
                int button = UI::Run_Shell_Menu(0xD5, Options_Stand_In_Procedure, false);
                if (button == 0x5CD)
                    UI::Run_Shell_Menu(0xD7, Network_Stand_In_Procedure, false);
                else if (button == 0x5CE)
                    RA2Log("unported: keyboard dialog 0xA3 (0x005DA360)");
                else
                    break;
            }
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
                RA2Log("unported: options save on exit (0x005D91B0)");
            } else {
                Draw_Shell_Background(0, true);
                choice = 0x12;
            }
            break;
        }
        case 7:
            Quit_Music();
            return 0;
        case 8:
            RA2Log("unported: new campaign (Select_Game case 8)");
            choice = 1;
            break;
        case 9:
            RA2Log("unported: load a saved game (Select_Game case 9, LoadOptionsClass)");
            choice = 1;
            break;
        case 10:
            choice = 1;
            break;
        case 0xB:
            RA2Log("unported: skirmish (Select_Game case 0xB, 0x00683BF0)");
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
