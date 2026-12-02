// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// Movie playback around the Bink player (see Movie.h).

#include "Movie.h"
#include "Mouse.h"

#include <string.h>

#include "Audio.h"
#include "Binkmovie.h"
#include "Ccfile.h"
#include "Dsurface.h"
#include "Externs.h"
#include "Gscreen.h"
#include "Keyboard.h"
#include "Vox.h"
#include "Wwmous.h"

#include "ra2_platform.h"

MovieHandle *PlayingMovie = 0;  // 0x00A710B0
static bool MovieSoundSuspended = false;  // 0x00A7101C (inferred name)

BinkMovieHandle::BinkMovieHandle(BinkMovie *movie)
    : Movie(movie)
{
    Width = (int)movie->Bink->Width;
    Height = (int)movie->Bink->Height;
}

BinkMovieHandle::~BinkMovieHandle(void)
{
    delete Movie;
}

bool BinkMovieHandle::Advance(void) { return Movie->Advance(); }
void BinkMovieHandle::Pre_Wait(void) { Movie->Pre_Wait(); }
void BinkMovieHandle::Pause(bool pause) { Movie->Pause(pause); }

void BinkMovieHandle::Play(void)
{
    PlayingMovie = this;
    Movie->Play();
    PlayingMovie = 0;
}

bool BinkMovieHandle::Is_Finished(void) const { return Movie->Is_Finished(); }
void BinkMovieHandle::Set_Position(int x, int y) { Movie->Set_Position(x, y); }
void BinkMovieHandle::Goto(unsigned frame) { Movie->Goto(frame); }
void BinkMovieHandle::Subtitle(int value) { (void)value; }  // 0x004303E0: needs subtitles
int BinkMovieHandle::Ms_Per_Frame(void) const { return Movie->Ms_Per_Frame(); }
void BinkMovieHandle::Redraw(void) { Movie->Redraw(); }

static bool File_Exists(char const *name)
{
    CCFileClass file(name);
    return file.Is_Available();
}

// game.exe 0x005A1BB0
bool Resolve_Movie_Name(char const *name, char *found)
{
    char buffer[200];
    strncpy(buffer, name, sizeof(buffer) - 5);
    buffer[sizeof(buffer) - 5] = '\0';
    char *end = buffer;
    while (*end != '\0' && *end != '.')
        end++;
    *end = '\0';
    _strupr(buffer);  // 0x005DA3F0
    strcpy(end, ".BIK");
    if (!File_Exists(buffer)) {
        strcpy(end, ".VQA");
        if (!File_Exists(buffer))
            return false;
    }
    if (found != 0)
        strcpy(found, buffer);
    return true;
}

static bool Is_Bink_Name(char const *name)
{
    char const *dot = strrchr(name, '.');
    return dot != 0 && _stricmp(dot, ".BIK") == 0;
}

// game.exe 0x005A1D30
MovieHandle *Create_Movie_Handle(char const *name, DSurface *surface, Rect const *rect)
{
    char found[200];
    if (surface == 0 || !Resolve_Movie_Name(name, found))
        return 0;
    // the rectangle is only used by the VQA handle
    (void)rect;
    if (Is_Bink_Name(found)) {
        RA2Log("Play_Movie: %s as Bink!", found);
        BinkMovie *movie = new BinkMovie(found, surface);
        if (movie->Bink == 0) {
            // The exe wraps the failed player anyway and reads its BINK;
            // the port gives no handle instead.
            delete movie;
            return 0;
        }
        return new BinkMovieHandle(movie);
    }
    RA2Log("unported: VQA movie handle (0x005A1010) for %s", found);
    return 0;
}

// game.exe 0x005A02D0 (Bink path; the VQA player 0x005A1010 is not
// ported).
void Play_Movie(char const *name, int theme, bool clear_after, bool stretch, bool clear_before, bool no_escape)
{
    char found[256];
    (void)theme;
    (void)stretch;  // VQA only
    if (!Resolve_Movie_Name(name, found))
        return;
    // Nothing plays in a multiplayer session (0x00A3D298 != 0); the port
    // has no sessions yet.
    WWKeyboard->Clear();
    if (!Is_Bink_Name(found)) {
        RA2Log("unported: VQA movie %s (0x005A1010)", found);
        return;
    }
    RA2Log("Play_Movie: %s as Bink!", found);
    WWMouse->Hide_Mouse();
    if (clear_before) {
        HiddenSurface->Fill(0);
        GScreenClass::DoBlit(false, HiddenSurface, 0);
    }
    BinkMovie movie(found);
    movie.NoEscape = no_escape;
    if (!MovieSoundSuspended) {
        // The EVA speech stream is suspended (0x00716980), the streams
        // are held and paused, and two of the category faders ramp to
        // half.
        VoxClass::Suspend();
        Audio_Streams_Hold_All();
        Audio_Streams_Pause_All();
        if (Attribs8 != 0)
            Attribs8->Volume.Adjust(0x2000);
        if (Attribs6 != 0)
            Attribs6->Volume.Adjust(0x2000);
        MovieSoundSuspended = true;
    }
    // The device pauses, and the primary buffer plays 44.1 kHz 16-bit
    // stereo for the movie's sound.
    Audio_Pause();
    Audio_Set_Primary_Format(44100, 16, 2);
    movie.Play();
    Audio_Restore_Primary_Format();
    Audio_Resume();
    if (MovieSoundSuspended) {
        Audio_Streams_Unhold_All();
        Audio_Streams_Resume_All();
        Audio_Streams_Adjust_Volume(0x4000);
        if (Attribs8 != 0)
            Attribs8->Volume.Adjust(0x4000);
        if (Attribs6 != 0)
            Attribs6->Volume.Adjust(0x4000);
        VoxClass::Resume();  // 0x007169F0: the EVA speech stream resumes
        MovieSoundSuspended = false;
    }
    if (clear_after) {
        HiddenSurface->Fill(0);
        GScreenClass::DoBlit(false, HiddenSurface, 0);
    }
    WWKeyboard->Clear();
    WWMouse->Show_Mouse();
    // Map.RedrawSidebar(2): no map yet.
}

// game.exe 0x005A02B0
void Play_Movie_No_Escape(char const *name, int theme, bool clear_after, bool stretch, bool clear_before)
{
    Play_Movie(name, theme, clear_after, stretch, clear_before, true);
}
