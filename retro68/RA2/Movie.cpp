// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// Movie playback around the Bink player (see Movie.h).

#include "Movie.h"
#include "Mouse.h"

#include <string.h>

#include "Audio.h"
#include "Binkmovie.h"
#include "Ccfile.h"
#include "Ccini.h"
#include "Dsurface.h"
#include "Externs.h"
#include "Gscreen.h"
#include "Keyboard.h"
#include "Session.h"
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


// The sound around a movie, inlined twice in Play_Movie (0x005A02D0) and
// once (the resume) in Stop_Radar_Movies (0x005A09E0): the EVA speech
// stream is suspended, the streams are held and paused, and two of the
// category faders ramp to half; afterwards all of it in reverse.
static void Movie_Sound_Suspend(void)
{
    if (MovieSoundSuspended)
        return;
    // EVA hook (m6.2): VoxClass's speech stream is suspended here first
    // (game.exe 0x00716980, not ported in this file).
    Audio_Streams_Hold_All();   // 0x00408120
    Audio_Streams_Pause_All();  // 0x00408190
    if (Attribs8 != 0)
        Attribs8->Volume.Adjust(0x2000);  // 0x004070A0
    if (Attribs6 != 0)
        Attribs6->Volume.Adjust(0x2000);
    MovieSoundSuspended = true;
}

static void Movie_Sound_Resume(void)
{
    if (!MovieSoundSuspended)
        return;
    Audio_Streams_Unhold_All();           // 0x00408150
    Audio_Streams_Resume_All();           // 0x00408210
    Audio_Streams_Adjust_Volume(0x4000);  // 0x004082F0
    if (Attribs8 != 0)
        Attribs8->Volume.Adjust(0x4000);
    if (Attribs6 != 0)
        Attribs6->Volume.Adjust(0x4000);
    // EVA hook (m6.2): VoxClass's speech stream resumes here, last
    // (game.exe 0x007169F0, not ported in this file).
    MovieSoundSuspended = false;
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
    // Nothing plays in a multiplayer or skirmish session (Session.Type
    // 0x00A3D298 != 0).
    if (SessionType != 0)
        return;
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
    Movie_Sound_Suspend();
    // The device pauses, and the primary buffer plays 44.1 kHz 16-bit
    // stereo for the movie's sound.
    Audio_Pause();
    Audio_Set_Primary_Format(44100, 16, 2);
    movie.Play();
    Audio_Restore_Primary_Format();
    Audio_Resume();
    Movie_Sound_Resume();
    if (clear_after) {
        HiddenSurface->Fill(0);
        GScreenClass::DoBlit(false, HiddenSurface, 0);
    }
    WWKeyboard->Clear();
    WWMouse->Show_Mouse();
    // The map is redrawn completely on its next Render (in the front end
    // the flag waits for the next scenario, as in the exe).
    Map.Redraw_Sidebar(2);
}

// game.exe 0x005A02B0
void Play_Movie_No_Escape(char const *name, int theme, bool clear_after, bool stretch, bool clear_before)
{
    Play_Movie(name, theme, clear_after, stretch, clear_before, true);
}

// ---------------------------------------------------------------------------
// m6.1: the movie list and the movies of a mission.

// The list is a DynamicVectorClass<char *> at 0x00A71050 (vtable,
// +0x04 items 0x00A71054, +0x08 capacity 0x00A71058, +0x0D owns the
// storage 0x00A7105D, +0x10 count 0x00A71060, +0x14 growth 10
// 0x00A71064; set up by 0x005A0D40, freed by 0x005A0D80; WinMain
// 0x0068E280 and 0x006909E0 free the names).
char **MovieNames = 0;
int MovieCount = 0;
static int MovieCapacity = 0;
static int const MovieGrowth = 10;

bool GameActive = false;  // 0x00A40380 (inferred name)

// DynamicVectorClass::Add: grows by MovieGrowth when full.
static bool Movie_List_Add(char *name)
{
    if (MovieCount >= MovieCapacity) {
        int capacity = MovieCapacity + MovieGrowth;
        char **names = new char *[capacity];
        for (int i = 0; i < MovieCount; i++)
            names[i] = MovieNames[i];
        delete[] MovieNames;
        MovieNames = names;
        MovieCapacity = capacity;
    }
    MovieNames[MovieCount++] = name;
    return true;
}

// game.exe 0x00482E60
int Movie_Index(char const *name)
{
    if (name == 0 || _stricmp("<none>", name) == 0)
        return -1;
    for (int i = 0; i < MovieCount; i++)
        if (_stricmp(name, MovieNames[i]) == 0)
            return i;
    return -1;
}

char const *Movie_Name(int index)
{
    if (index < 0 || index >= MovieCount)
        return "<none>";
    return MovieNames[index];
}

// game.exe 0x0064DC90 (Ghidra's RulesClass::Read_Movies; Init_Rules
// 0x005129C0 passes ART.INI 0x008397F0 in ECX): every value of [Movies]
// (31 characters) that is not in the list yet, in the section's order.
// A value "<none>" would be added too (the lookup never finds it).
bool Read_Movies(CCINIClass &ini)
{
    static char const section[] = "Movies";
    if (ini.Find_Section(section) == 0)
        return false;
    int count = ini.Entry_Count(section);
    for (int i = 0; i < count; i++) {
        char name[0x20];
        char const *entry = ini.Get_Entry(section, i);
        if (ini.Get_String(section, entry, "<none>", name, sizeof(name)) == 0)
            continue;
        if (Movie_Index(name) != -1)
            continue;
        Movie_List_Add(strdup(name));
    }
    RA2Log("Read_Movies: %d movies in ART.INI [Movies]", MovieCount);
    return true;
}

// game.exe 0x0046AC10 (CCINIClass, inferred name Get_Movie): the movie
// named by the entry (128 characters), `defvalue` when it is empty or not
// in the list.
int Get_Movie(CCINIClass &ini, char const *section, char const *entry, int defvalue)
{
    char name[0x80];
    if (ini.Get_String(section, entry, "", name, sizeof(name)) == 0)
        return defvalue;
    int index = Movie_Index(name);
    if (index == -1)
        return defvalue;
    RA2Log("Get_Movie: [%s] %s=%s is movie %d", section, entry, name, index);
    return index;
}

// game.exe 0x005A07F0 (__fastcall index, unused EDX; stack clear_after,
// stretch, clear_before): Play_Movie(name, theme -1, ..., no_escape
// false) with GameActive cleared while it plays.
void Play_Movie(int index, bool clear_after, bool stretch, bool clear_before)
{
    bool active = GameActive;
    if (index >= 0 && index < MovieCount) {
        GameActive = false;
        RA2LogAlways("Play_Movie: movie %d %s", index, MovieNames[index]);
        Play_Movie(MovieNames[index], -1, clear_after, stretch, clear_before, false);
    }
    GameActive = active;
}

// The radar's movies: a DynamicVectorClass<MovieHandle *> at 0x00AF8FD8
// (+0x04 items 0x00AF8FDC, +0x08 capacity 0x00AF8FE0, +0x0D owns
// 0x00AF8FE5, +0x10 count 0x00AF8FE8, +0x14 growth 0x00AF8FEC). The
// radar (0x0062FCC0 switches to mode 4 when the list is not empty,
// 0x00633C40 announces it through EVA, 0x00633D30 plays the first and
// takes it out) is not ported: the handles wait in the list until
// Stop_Radar_Movies.
static MovieHandle **RadarMovies = 0;
static int RadarMovieCount = 0;
static int RadarMovieCapacity = 0;
static int const RadarMovieGrowth = 10;

// game.exe 0x005A0920 (__fastcall index, flag): only in the campaign; a
// handle on the sidebar surface at the radar's map corner (MapX - 3,
// MapY - 1), its subtitle callback 0x005A08F0 (a message with the
// subtitle's text; the port's handles have no subtitles), its flag
// (+0x04) set, appended to the radar's list.
void Play_Radar_Movie(int index, bool flag)
{
    if (index < 0 || index >= MovieCount || SessionType != 0)
        return;
    MovieHandle *movie = Create_Movie_Handle(MovieNames[index], SidebarSurface, 0);
    if (movie == 0)
        return;
    movie->Set_Position(Map.MapX - 3, Map.MapY - 1);
    movie->Flag = flag;
    if (RadarMovieCount >= RadarMovieCapacity) {
        int capacity = RadarMovieCapacity + RadarMovieGrowth;
        MovieHandle **movies = new MovieHandle *[capacity];
        for (int i = 0; i < RadarMovieCount; i++)
            movies[i] = RadarMovies[i];
        delete[] RadarMovies;
        RadarMovies = movies;
        RadarMovieCapacity = capacity;
    }
    RadarMovies[RadarMovieCount++] = movie;
    RA2LogAlways("Play_Radar_Movie: movie %d %s queued (%d); unported: the radar's movie mode "
                 "(0x0062FCC0, 0x00633C40, 0x00633D30)",
                 index, MovieNames[index], RadarMovieCount);
}

// game.exe 0x005A09E0: the radar's movies deleted, the list freed, and a
// movie's sound suspension undone (as after Play_Movie).
void Stop_Radar_Movies(void)
{
    for (int i = 0; i < RadarMovieCount; i++)
        delete RadarMovies[i];
    RadarMovieCount = 0;
    delete[] RadarMovies;
    RadarMovies = 0;
    RadarMovieCapacity = 0;
    Movie_Sound_Resume();
}
