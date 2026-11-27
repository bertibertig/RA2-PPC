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

#include "Externs.h"

#include <stdlib.h>
#include <string.h>

#include <windows.h>

#include "Ccfile.h"
#include "Ccini.h"
#include "Ini.h"
#include "Mixfile.h"
#include "Pk.h"
#include "Ramfile.h"
#include "Rawfile.h"
#include "ra2_platform.h"

// RA2.INI [Video] (0x00A40B38, 0x00A40B3C; defaults 800x600).
int ScreenWidth = 800;
int ScreenHeight = 600;
bool VideoBackBuffer = true;    // 0x007F4CC4
bool AllowModeToggle = false;   // 0x00A40D0B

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
    (void)show;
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
        RawFileClass file("RA2.INI");
        CCINIClass ini;
        ini.Load(file, false, false);
        VideoBackBuffer = ini.Get_Bool("Video", "VideoBackBuffer", true);
        AllowModeToggle = ini.Get_Bool("Video", "AllowModeToggle", false);
        ScreenWidth = ini.Get_Int("Video", "ScreenWidth", ScreenWidth);
        ScreenHeight = ini.Get_Int("Video", "ScreenHeight", ScreenHeight);
        RA2Log("RA2.INI: %dx%d", ScreenWidth, ScreenHeight);
    }

    Init_Encryption_Keys();
    RA2Log("unported: CD refresh (0x0046E4D0)");
    LanguageMix = new MixFileClass("LANGUAGE.MIX", &FastKey);
    RA2Log("unported: mouse (0x007717E0), StringTable load of RA2.CSF (0x006F8E30)");
    {
        CCFileClass strings("RA2.CSF");
        if (!strings.Is_Available()) {
            MessageBoxA(NULL, "RA2.CSF not found.", "Red Alert 2", MB_ICONERROR);
            return 0;
        }
        RA2Log("RA2.CSF: %ld bytes", strings.Size());
    }

    RA2Log("Main_Game");
    Main_Game();
    RA2Log("WinMain done");
    return 0;
}
