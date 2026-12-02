// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// Movie playback of game.exe 1.006 around the Bink player (Binkmovie.h):
// Play_Movie (0x005A02D0), the movie name lookup (0x005A1BB0) and the
// movie handles the owner-drawn controls use (MovieHandle 0x007A6654,
// BinkMovieHandle 0x007A6684; the VQA handle 0x007A6624 is not ported).
// The code sits between Mouse.cpp and MPCoop.cpp; file name inferred.
// docs/findings.md "Movies in the front end".

#ifndef RA2_MOVIE_H
#define RA2_MOVIE_H

#include "Surface.h"

class BinkMovie;
class DSurface;

class MovieHandle
{
public:
    MovieHandle(void) : Flag(false), Width(0), Height(0) {}
    virtual ~MovieHandle(void) {}                 // 0x00
    virtual bool Advance(void) = 0;               // 0x04 (a frame was drawn)
    virtual void Pre_Wait(void) = 0;              // 0x08
    virtual void Pause(bool pause) = 0;           // 0x0C
    virtual void Play(void) = 0;                  // 0x10
    virtual bool Is_Finished(void) const = 0;     // 0x14
    virtual void Set_Position(int x, int y) = 0;  // 0x18
    virtual void Goto(unsigned frame) = 0;        // 0x1C
    virtual void Subtitle(int value) = 0;         // 0x20
    virtual int Ms_Per_Frame(void) const = 0;     // 0x24
    virtual void Redraw(void) = 0;                // 0x28

    bool Flag;   // +0x04
    int Width;   // +0x08
    int Height;  // +0x0C
};

class BinkMovieHandle : public MovieHandle
{
public:
    explicit BinkMovieHandle(BinkMovie *movie);
    virtual ~BinkMovieHandle(void);               // 0x005A1F80 (0x005A1B70)
    virtual bool Advance(void);                   // 0x005A1AF0
    virtual void Pre_Wait(void);                  // 0x005A1B00
    virtual void Pause(bool pause);               // 0x005A1AB0
    virtual void Play(void);                      // 0x005A1AC0
    virtual bool Is_Finished(void) const;         // 0x005A1AE0
    virtual void Set_Position(int x, int y);      // 0x005A1B10
    virtual void Goto(unsigned frame);            // 0x005A1B40
    virtual void Subtitle(int value);             // 0x005A1B30
    virtual int Ms_Per_Frame(void) const;         // 0x005A1B50
    virtual void Redraw(void);                    // 0x005A1B60

    BinkMovie *Movie;  // +0x10
};

// game.exe 0x005A1BB0 (__fastcall name, out): the name with .BIK if the
// game's files have it, else .VQA; false when neither exists.
bool Resolve_Movie_Name(char const *name, char *found);
// game.exe 0x005A1D30 (YRpp OwnerDraw::InitMovieHandle): a handle playing
// `name` onto `surface` (rect: the area, NULL = the surface's rectangle).
MovieHandle *Create_Movie_Handle(char const *name, DSurface *surface, Rect const *rect);
// game.exe 0x005A02D0 (__fastcall name, theme; stack clear_after, stretch,
// clear_before, no_escape): play a movie full screen and wait for its end.
void Play_Movie(char const *name, int theme, bool clear_after, bool stretch, bool clear_before,
                bool no_escape);
// game.exe 0x005A02B0: the same with no_escape set.
void Play_Movie_No_Escape(char const *name, int theme, bool clear_after, bool stretch, bool clear_before);

extern MovieHandle *PlayingMovie;  // 0x00A710B0 (Game::BlitMovie redraws it)

// ---- m6.1: the movie list (docs/findings.md "Movies in the game") ----
class CCINIClass;

extern char **MovieNames;  // 0x00A71054 the names of ART.INI [Movies], in order
extern int MovieCount;     // 0x00A71060
extern bool GameActive;    // 0x00A40380 (inferred name; Start_Scenario sets it)

// game.exe 0x0064DC90: [Movies] of `ini` (ART.INI) into the list.
bool Read_Movies(CCINIClass &ini);
// game.exe 0x00482E60 (__fastcall name): the movie's index, -1 for
// "<none>" or a name not in the list (case-insensitive).
int Movie_Index(char const *name);
// Port: the name of a movie index ("<none>" when out of range).
char const *Movie_Name(int index);
// game.exe 0x0046AC10 (CCINIClass, inferred name): the entry as a movie
// index; `defvalue` when empty or not in the list.
int Get_Movie(CCINIClass &ini, char const *section, char const *entry, int defvalue);
// game.exe 0x005A07F0 (__fastcall index): the movie of the list full
// screen (theme -1, escape allowed); nothing for an index out of range.
void Play_Movie(int index, bool clear_after, bool stretch, bool clear_before);
// game.exe 0x005A0920 (__fastcall index, flag): a movie for the radar
// (trigger actions 100 and 117); the radar's movie mode is not ported.
void Play_Radar_Movie(int index, bool flag);
// game.exe 0x005A09E0: the radar's movies dropped (Do_Win, Do_Lose, the
// restart and the scenario's clear).
void Stop_Radar_Movies(void);

#endif
