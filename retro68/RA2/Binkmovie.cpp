// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// The Bink movie player of game.exe 1.006 (see Binkmovie.h).

#include "Binkmovie.h"

#include "Audio.h"
#include "Options.h"

#include "Dsurface.h"
#include "Externs.h"
#include "Keyboard.h"
#include "Mixfile.h"
#include "Rawfile.h"

#include <dsound.h>

#include "ra2_platform.h"

float MovieVolume = 0.0f;  // 0x0084E9A8

namespace {

// Options.VoiceVolume (0x00A40B48)
float Voice_Volume(void)
{
    return Options.VoiceVolume;
}

// Open (0x0042FF30) hands Bink the game's IDirectSound (0x0040A6C0) when
// the audio device exists (0x00406F30); without it movies play silently,
// as in the exe.
IDirectSound *Sound_Direct_Sound(void)
{
    if (!Audio_Is_Available())
        return 0;
    return Audio_Direct_Sound();
}

// WWKeyboardClass (Keyboard.cpp): Clear 0x005329F0, Check 0x005322D0,
// Get 0x00532320.
void Keyboard_Clear(void)
{
    WWKeyboard->Clear();
}

int Keyboard_Check(void)
{
    return WWKeyboard->Check();
}

int Keyboard_Get(void)
{
    return WWKeyboard->Get();
}

const int KN_ESC = 0x081B;  // WWKeyboard: VK_ESCAPE with WWKEY_RLS_BIT (the release ends a movie)

LONG Bink_Volume(float volume)
{
    return (LONG)(volume * 32768.0f);  // ftol 0x0077F110
}

} // namespace

// game.exe 0x0042FE70
BinkMovie::BinkMovie(char const *name)
    : NoEscape(false), Bink(0), SurfaceType(0), Target(0), Subtitles(0), SubtitleTicks(0),
      Handle(INVALID_HANDLE_VALUE), Playing(true), FrameDue(false)
{
    Area = Make_Rect(0, 0, 0, 0);
    Open(name);
}

// game.exe 0x0042FEA0
BinkMovie::BinkMovie(char const *name, DSurface *surface)
    : NoEscape(false), Bink(0), SurfaceType(0), Target(surface), Subtitles(0), SubtitleTicks(0),
      Handle(INVALID_HANDLE_VALUE), Playing(true), FrameDue(false)
{
    Area = Make_Rect(0, 0, 0, 0);
    Open(name);
}

// game.exe 0x00430230 (and the destructor 0x0042FEE0).
void BinkMovie::Close(void)
{
    // Subtitles (0x0069B2A0 + delete) are never created in the port.
    Subtitles = 0;
    if (Bink != 0) {
        BinkClose(Bink);
        Bink = 0;
    }
    if (Handle != INVALID_HANDLE_VALUE) {
        CloseHandle(Handle);
        Handle = INVALID_HANDLE_VALUE;
    }
}

// The rectangle clip of Open and Set_Position: the movie at (x, y) against
// the target's rectangle; empty when nothing is visible.
void BinkMovie::Clip_Area(int x, int y)
{
    Rect window = Target->Get_Rect();
    int w = (int)Bink->Width;
    int h = (int)Bink->Height;
    Area = Make_Rect(0, 0, 0, 0);
    if (window.Width <= 0 || window.Height <= 0 || w <= 0 || h <= 0)
        return;
    if (x < window.X) {
        w = w - window.X + x;
        x = window.X;
    }
    if (w <= 0)
        return;
    if (y < window.Y) {
        h = h + y - window.Y;
        y = window.Y;
    }
    if (h <= 0)
        return;
    if (window.X + window.Width < x + w)
        w = window.X - x + window.Width;
    if (w <= 0)
        return;
    if (window.Y + window.Height < y + h)
        h = window.Y + window.Height - y;
    if (h <= 0)
        return;
    Area = Make_Rect(x, y, w, h);
}

// game.exe 0x0042FF30: open `name`, a loose file or a MIX member (the
// archive file is opened and positioned at the member for BinkOpen), set
// the volume, choose and centre the target.
bool BinkMovie::Open(char const *name)
{
    Close();

    IDirectSound *sound = Sound_Direct_Sound();
    if (sound != 0)
        BinkSetSoundSystem(BinkOpenDirectSound, (DWORD)sound);

    bool loose;
    {
        RawFileClass file(name);
        loose = file.Is_Available();
    }
    if (loose) {
        Bink = BinkOpen(name, 0);
    } else {
        MixFileClass *mix = 0;
        long offset = 0;
        if (MixFileClass::Offset(name, 0, &mix, &offset) && mix != 0) {
            Handle = CreateFileA(mix->Filename, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL,
                                 OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN | FILE_ATTRIBUTE_NORMAL, NULL);
            if (Handle != INVALID_HANDLE_VALUE) {
                SetFilePointer(Handle, offset, NULL, FILE_BEGIN);
                Bink = BinkOpen((char const *)Handle, BINKFILEHANDLE);
            }
        }
    }
    if (Bink == 0) {
        RA2Log("Bink Error: %s", BinkGetError());
        return false;
    }

    MovieVolume = Voice_Volume();
    BinkSetVolume(Bink, Bink_Volume(MovieVolume));
    SubtitleTicks = (int)(60u / (Bink->FrameRate / Bink->FrameRateDiv));
    // 0x0069B190 looks for the movie's lines in SUBTITLE.TXT; the German
    // data has none, and the port has no subtitle class yet.
    Subtitles = 0;

    int x = 0;
    int y = 0;
    if (Target == 0) {
        // Primary when there are no subtitles (the Hidden surface else).
        Target = PrimarySurface;
        RECT client;
        GetClientRect(MainWindow, &client);
        x = ((client.right - client.left) - (int)Bink->Width) / 2;
        y = ((client.bottom - client.top) - (int)Bink->Height) / 2;
    }
    Clip_Area(x, y);
    SurfaceType = (unsigned)BinkDDSurfaceType(PrimarySurface->Get_DD_Surface());
    return true;
}

// game.exe 0x00430280
void BinkMovie::Set_Position(int x, int y)
{
    Clip_Area(x, y);
}

// game.exe 0x004303A0
void BinkMovie::Goto(unsigned frame)
{
    BinkGoto(Bink, frame, BINKGOTOQUICK);
}

// game.exe 0x004303C0
int BinkMovie::Ms_Per_Frame(void) const
{
    return (int)(1000u / (Bink->FrameRate / Bink->FrameRateDiv));
}

// game.exe 0x00430400
void BinkMovie::Pause(bool pause)
{
    BinkPause(Bink, pause);
}

// game.exe 0x00430420
bool BinkMovie::Is_Finished(void) const
{
    return Bink->Frames <= Bink->FrameNum;
}

// game.exe 0x00430430: play to the end (or Escape unless NoEscape), with
// the messages pumped.
void BinkMovie::Play(void)
{
    if (Bink == 0) {
        RA2Log("Bink Error: %s", BinkGetError());
        return;
    }
    Keyboard_Clear();
    Playing = true;
    FrameDue = false;
    while (Bink->FrameNum < Bink->Frames) {
        // ++0x00A52298 (a frame counter of the message loop) left out
        MSG message;
        if (!PeekMessageA(&message, NULL, 0, 0, PM_NOREMOVE)) {
            if (!Playing)
                Sleep(33);
            if (Target == PrimarySurface) {
                RECT client;
                GetClientRect(MainWindow, &client);
                ClientToScreen(MainWindow, (LPPOINT)&client);
                Draw_Frame(Target, Area.X + client.left, Area.Y + client.top);
            } else if (Draw_Frame(Target, Area.X, Area.Y)) {
                RECT client;
                GetClientRect(MainWindow, &client);
                ClientToScreen(MainWindow, (LPPOINT)&client);
                Rect to = Make_Rect(Area.X + client.left, Area.Y + client.top, Area.Width, Area.Height);
                PrimarySurface->Copy_From(to, *Target, Area, false, true);
            }
            if (Keyboard_Check() != 0 && !NoEscape) {
                if (Keyboard_Get() == KN_ESC)
                    break;
            }
        } else {
            if (!PeekMessageA(&message, NULL, 0, 0, PM_REMOVE) || message.message == WM_QUIT)
                break;
            TranslateMessage(&message);
            DispatchMessageA(&message);
        }
    }
    Keyboard_Clear();
}

// game.exe 0x00430600: when the next frame is due, decode it and copy it
// onto `surface` at (x, y), and any further frames that are already late.
// Pauses while the game is out of focus.
bool BinkMovie::Draw_Frame(DSurface *surface, int x, int y)
{
    if (MovieVolume != Voice_Volume()) {
        MovieVolume = Voice_Volume();
        BinkSetVolume(Bink, Bink_Volume(MovieVolume));
    }
    if (!GameInFocus) {
        if (Playing) {
            RA2Log("Pause bink movie");
            Playing = false;
            BinkPause(Bink, 1);
        }
    } else if (!Playing) {
        RA2Log("Resume bink movie");
        Playing = true;
        BinkPause(Bink, 0);
        if (Target == PrimarySurface) {
            RECT client;
            GetClientRect(MainWindow, &client);
            ClientToScreen(MainWindow, (LPPOINT)&client);
            Copy_Frame(Target, Area.X + client.left, Area.Y + client.top, true);
        } else {
            Copy_Frame(Target, Area.X, Area.Y, true);
        }
    }
    if (!FrameDue && BinkWait(Bink) != 0)
        return false;
    do {
        BinkDoFrame(Bink);
        FrameDue = false;
        bool subtitle = false;  // 0x0069B420: no subtitles in the port
        if (subtitle)
            Clear_Subtitle(surface);
        void *bits = surface->Lock(0, 0);
        if (bits != 0) {
            unsigned flags = SurfaceType;
            if (subtitle)
                flags |= BINKCOPYALL;
            BinkCopyToBuffer(Bink, bits, surface->Get_Pitch(), (DWORD)surface->Get_Height(), (DWORD)x, (DWORD)y,
                             flags);
            surface->Unlock();
        }
        Draw_Subtitle(surface);
        BinkNextFrame(Bink);
    } while (BinkWait(Bink) == 0);
    return true;
}

// game.exe 0x004307E0
void BinkMovie::Pre_Wait(void)
{
    if (BinkWait(Bink) == 0)
        FrameDue = true;
}

// game.exe 0x00430800: true when a frame was drawn.
bool BinkMovie::Advance(void)
{
    return Draw_Frame(Target, Area.X, Area.Y);
}

// game.exe 0x00430820: the current frame again, whole.
void BinkMovie::Redraw(void)
{
    int x = Area.X;
    int y = Area.Y;
    if (Target == PrimarySurface) {
        RECT client;
        GetClientRect(MainWindow, &client);
        ClientToScreen(MainWindow, (LPPOINT)&client);
        x += client.left;
        y += client.top;
    }
    Copy_Frame(Target, x, y, true);
}

// game.exe 0x004309B0
void BinkMovie::Copy_Frame(DSurface *surface, int x, int y, bool all)
{
    if (all)
        Clear_Subtitle(surface);
    void *bits = surface->Lock(0, 0);
    if (bits != 0) {
        unsigned flags = SurfaceType;
        if (all)
            flags |= BINKCOPYALL;
        BinkCopyToBuffer(Bink, bits, surface->Get_Pitch(), (DWORD)surface->Get_Height(), (DWORD)x, (DWORD)y, flags);
        surface->Unlock();
    }
    Draw_Subtitle(surface);
}

// game.exe 0x00430A30: the subtitle line under the picture (needs the
// subtitle object; none in the port).
void BinkMovie::Draw_Subtitle(DSurface *surface)
{
    (void)surface;
}

// game.exe 0x00430AF0: clears the subtitle area (none in the port).
void BinkMovie::Clear_Subtitle(DSurface *surface)
{
    (void)surface;
}
