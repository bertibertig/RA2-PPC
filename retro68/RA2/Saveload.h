// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// Saving and loading games (Saveload.cpp; game.exe Scenario.CPP
// 0x006554A0 SaveGame, 0x00656890 LoadGame).

#ifndef RA2_SAVELOAD_H
#define RA2_SAVELOAD_H

class PersistStream;

// The CONTENTS stream's LZO blocks <-> the game state.
bool Saveload_Unpack_Contents(unsigned char const *data, unsigned size, PersistStream &stream);
bool Saveload_Pack_Contents(PersistStream const &stream, unsigned char **data, unsigned *size);

#endif
