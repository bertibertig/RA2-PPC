// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// Saving and loading games (Saveload.cpp; game.exe Scenario.CPP
// 0x006554A0 SaveGame, 0x00656890 LoadGame, 0x006558B0 Put_All,
// 0x00656B80 Get_All). Format: re/formats/save.md; oracle:
// tools/save_walk.py.

#ifndef RA2_SAVELOAD_H
#define RA2_SAVELOAD_H

class PersistStream;

// The CONTENTS stream's LZO blocks <-> the game state.
bool Saveload_Unpack_Contents(unsigned char const *data, unsigned size, PersistStream &stream);
bool Saveload_Pack_Contents(PersistStream const &stream, unsigned char **data, unsigned *size);

// game.exe 0x006558B0: the whole game state in the exe's order.
bool Put_All(PersistStream &stream);
// game.exe 0x00656B80: the mirror. The port keeps the scenario's types
// (re-created from the INI files; the save's types are matched by ID) and
// replaces the dynamic state. False (with a "Persist:"/"Get_All:" log line
// naming the class and the stream position) when the stream holds a class
// the port cannot load yet.
bool Get_All(PersistStream &stream);

// game.exe 0x006554A0 (ScenarioClass::SaveGame): the save game `file`
// (compound file: SavegameInformation's streams and summary property set,
// CONTENTS). `description` is the load list's text.
bool Save_Game(char const *file, wchar_t const *description);
// game.exe 0x00656890 (ScenarioClass::LoadGame): the scenario named in the
// save loaded as at its start (no movies), its dynamic objects removed, the
// state filled from the save, then the exe's post-load steps. On success
// the caller enters the game loop as after Start_Scenario; on failure the
// game state is undefined (the caller returns to the main menu).
bool Load_Game(char const *file);

// Port only (tests): called once per logic frame by the main loop.
// RA2_SAVE_AT_FRAME=N saves to RA2_SAVE_FILE (default RA2TEST.SAV) at
// frame N; RA2_LOAD_AT_FRAME=N loads RA2_LOAD_FILE (default RA2TEST.SAV)
// at frame N. Both log "Saveload: ..." lines. False after a failed load
// (the game state is undefined): the main loop ends the game.
bool Saveload_Autotest_Frame(int frame);

#endif
