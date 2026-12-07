// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// Startup.cpp of game.exe 1.006 (assert path D:\Ra2\Startup.CPP): WinMain.
//
// Left out on purpose: the launcher handshake (0x004918F0/0x00491930; the
// retail exe refuses to start without Westwood's launcher), the single
// instance and AutoPlay mutexes, the COM class registrations
// (CoRegisterClassObject for the ~70 Westwood Online objects) and the
// network settings from RA2.INI ([Network] Socket, DestNet); Phase 10
// decides about the network part.

#include "FileNames.h"
#include "Externs.h"

#include <stdlib.h>
#include <string.h>

#include <windows.h>

#include "Ccfile.h"
#include "Ccini.h"
#include "Ini.h"
#include "Mixfile.h"
#include "Options.h"
#include "Pk.h"
#include "Dsurface.h"
#include "Gscreen.h"
#include "Video.h"
#include "Stringtable.h"
#include "Ramfile.h"
#include "Rawfile.h"
#include "Wwmous.h"
#include "ra2_platform.h"
#if RA2_YURI
#include "ddraw.h"
#endif

// The RA2.INI database (WinMain loads it; OptionsClass saves it).
CCINIClass RA2INI;              // 0x00839740 (inferred name)
// RA2.INI [Video]; the resolution is OptionsClass's (Options.h).
bool VideoBackBuffer = true;    // 0x007F4CC4
bool AllowModeToggle = false;   // 0x00A40D0B
bool HighColor = true;          // 0x007CE008 (16 bits per pixel; inferred name)

HINSTANCE ProgramInstance;

namespace {

// The public key the exe decrypts MIX headers with. It is part of the
// program (a string literal in WinMain), not of the game data.
const char kPublicKey[] =
    "[PublicKey]\n1=AihRvNoIbTn85FZRYNZRcT+i6KpU+maCsEqr3Q5q+LDB5tH7Tz2qQ38V\n\n";

void Init_Encryption_Keys(void)
{
    RA2Log("Init Encryption Keys.");
    RA2Log("Init_Keys - declarations");
    RAMFileClass file((void *)kPublicKey, (int)strlen(kPublicKey));
    INIClass ini;
    RA2Log("Init_Keys - Load");
    ini.Load(file, false);
    RA2Log("Init_Keys - Init fast key");
    FastKey = ini.Get_PKey(true);
}

// The exe splits the command line with strtok on " " into at most 20
// words, argv[0] being the module name.
int Split_Command_Line(char *commandLine, char *argv[], int capacity, char *moduleName)
{
    int argc = 0;
    argv[argc++] = moduleName;
    for (char *word = strtok(commandLine, " "); word != 0 && argc < capacity; word = strtok(0, " "))
        argv[argc++] = word;
    return argc;
}

} // namespace

// game.exe 0x0068E280
int WINAPI WinMain(HINSTANCE instance, HINSTANCE previous, LPSTR commandLine, int show)
{
    (void)previous;
    ProgramInstance = instance;
    RA2LogAlways("RA2 PPC start (command line \"%s\")", commandLine ? commandLine : "");

    // The working directory becomes the program's directory.
    char moduleName[0x84];
    GetModuleFileNameA(instance, moduleName, sizeof(moduleName));
    char *argv[20];
    static char words[512];
    strncpy(words, commandLine ? commandLine : "", sizeof(words) - 1);
    int argc = Split_Command_Line(words, argv, 20, moduleName);

    char directory[MAX_PATH];
    strcpy(directory, moduleName);
    char *slash = strrchr(directory, '\\');
    if (slash != 0) {
        slash[1] = '\0';
        SetCurrentDirectoryA(directory);
    }

    if (!Parse_Command_Line(argc, argv))
        return 0;

    {
        // 0x0068E984: RA2.INI into the database that stays loaded
        // (OptionsClass reads and writes it); the exe keeps the
        // RawFileClass it news here.
        RawFileClass file(RA2_INI_NAME);
        RA2INI.Load(file, false, false);
        VideoBackBuffer = RA2INI.Get_Bool("Video", "VideoBackBuffer", true);
        AllowModeToggle = RA2INI.Get_Bool("Video", "AllowModeToggle", false);
        Options.ScreenWidth = RA2INI.Get_Int("Video", "ScreenWidth", Options.ScreenWidth);
        Options.ScreenHeight = RA2INI.Get_Int("Video", "ScreenHeight", Options.ScreenHeight);
        RA2Log("RA2.INI: %dx%d", Options.ScreenWidth, Options.ScreenHeight);
    }

    Init_Encryption_Keys();
    RA2Log("unported: CD refresh (0x0046E4D0)");
#if RA2_YURI
    // gamemd.exe 0x006BD7E8: LANGMD.MIX first (Yuri's Revenge's texts,
    // voices and AUDIOMD.MIX), then Red Alert 2's LANGUAGE.MIX.
    LangMDMix = new MixFileClass("LANGMD.MIX", &FastKey);
#endif
    LanguageMix = new MixFileClass("LANGUAGE.MIX", &FastKey);
    Start_Mouse_Thread();
    if (!StringTable::LoadFile(STRING_TABLE_NAME)) {
        MessageBoxA(NULL, "Error loading the string table (RA2.CSF).", "Red Alert 2", MB_ICONERROR);
        return 0;
    }
    // Unported between the string table and the video mode: the mouse
    // and system metrics checks, the global heaps and objects created
    // here, the comctl32 version check and the WOL/IME set-up.
#if RA2_YURI
    // gamemd.exe 0x006BD947 (partial): without a mode in RA2MD.INI,
    // 800x600 when the card has more than 2 MB (0x004A4130: DirectDraw
    // GetCaps' total video memory; the port's DirectDraw reports 4 MB),
    // else 640x480. The flag test before it (0x00887625, 0x00887598 < 5)
    // also chooses 800x600 and is not ported.
    if (Options.ScreenWidth == -1 || Options.ScreenHeight == -1) {
        DWORD total = 0;
        IDirectDraw *dd = 0;
        if (DirectDrawCreate(0, &dd, 0) == DD_OK && dd != 0) {
            DDSCAPS caps;
            caps.dwCaps = DDSCAPS_VIDEOMEMORY;
            dd->GetAvailableVidMem(&caps, &total, 0);
            dd->Release();
        }
        if (total > 0x200000) {
            Options.ScreenWidth = 800;
            Options.ScreenHeight = 600;
        } else {
            Options.ScreenWidth = 640;
            Options.ScreenHeight = 480;
        }
    }
#else
    if (Options.ScreenWidth == -1 || Options.ScreenHeight == -1) {
        Options.ScreenWidth = 640;
        Options.ScreenHeight = 480;
    }
#endif
    if (AllowModeToggle)
        RA2Log("unported: AllowModeToggle (640x400 start mode)");
    Create_Main_Window(instance, show, Options.ScreenWidth, Options.ScreenHeight);
    Prep_Direct_Draw();
    int bits = HighColor ? 16 : 8;
    ScreenRect = Make_Rect(0, 0, Options.ScreenWidth, Options.ScreenHeight);
    if (Windowed) {
        VideoWidth = Options.ScreenWidth;
        VideoHeight = Options.ScreenHeight;
        VideoBitsPerPixel = bits;
    } else if (!Set_Video_Mode(MainWindow, Options.ScreenWidth, Options.ScreenHeight, bits)) {
        bool ok = false;
        if (Options.ScreenWidth != 640 || Options.ScreenHeight != 480) {
            Options.ScreenWidth = 640;
            Options.ScreenHeight = 480;
            ok = Set_Video_Mode(MainWindow, Options.ScreenWidth, Options.ScreenHeight, bits);
        }
        ScreenRect = Make_Rect(0, 0, Options.ScreenWidth, Options.ScreenHeight);
        if (!ok) {
            Reset_Video_Mode();
            MessageBoxA(NULL, "Unable to set the video mode.", "Red Alert 2", MB_ICONWARNING);
            return 0;
        }
    }

    PrimarySurface = DSurface::Create_Primary();
    HighColor = PrimarySurface != 0 && PrimarySurface->Get_Bytes_Per_Pixel() == 2;
    if (!HighColor) {
        MessageBoxA(NULL, "Red Alert 2 needs thousands of colours.", "Red Alert 2", MB_ICONWARNING);
        return 0;
    }
    do {
        Process_Windows_Messages();
    } while (!GameInFocus);
    if (!Windowed)
        PrimarySurface->Fill(0);
    RA2Log("unported: keyboard/mouse set-up (0x0059D780, 0x00613E10)");

    Rect tactical = Make_Rect(0, 0, ScreenRect.Width - SidebarWidth, ScreenRect.Height);
    Rect sidebar = Make_Rect(0, 0, SidebarWidth, ScreenRect.Height);
    Allocate_Surfaces(ScreenRect, tactical, tactical, sidebar, false);
    TempSurface = HiddenSurface;
    GScreenClass::DoBlit(true, HiddenSurface, 0);
    RA2Log("unported: logic and anim surfaces (0x00775B80, 0x00410A60)");
    WWMouse = new WWMouseClass(PrimarySurface, MainWindow);
    WWMouse->Hide_Mouse();

    RA2Log("Main_Game");
    Main_Game();
    // The exe hides the cursor, clears the screen and ends through
    // 0x00691320 (releases and deletes the mouse, frees MOUSE.SHP) and
    // 0x006909E0 (stops the mouse thread); the port keeps the mouse part.
    WWMouse->Hide_Mouse();
    WWMouse->Release_Mouse();
    delete WWMouse;
    WWMouse = 0;
    Stop_Mouse_Thread();
    StringTable::Unload();
    RA2Log("WinMain done");
    return 0;
}
