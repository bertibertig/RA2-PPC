// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// SmudgeClass of game.exe 1.006 (Smudge.cpp): so far the map reader. In
// the exe a smudge is an ObjectClass (0x9C bytes) that lives only until
// its Unlimbo marks it down: SmudgeClass::Mark (vf47, 0x00687750) stamps
// its type into the cells (SmudgeTypeClass 0x00688B40) and the object
// removes itself. The port stamps the cells directly; the tile pass draws
// them (CellClass::Draw_Tile, SmudgeTypeClass::Draw_It).

#ifndef RA2_SMUDGE_H
#define RA2_SMUDGE_H

class CCINIClass;
struct CellStruct;
class SmudgeTypeClass;

class SmudgeClass
{
public:
    // game.exe 0x006877F0 (inferred name Read_INI): [Smudge] entries
    // "TYPE,x,y[,flag]" (a non-zero flag skips the entry); each is placed
    // as during the scenario's load (no placement test). Returns the
    // number placed (port).
    static int Read_INI(CCINIClass &ini);
    // game.exe 0x00688B40 (SmudgeTypeClass, inferred name Place): the
    // type's Width x Height cells from `cell` get its index and their
    // part's number (row * Width + column) as SmudgeData.
    static void Place(SmudgeTypeClass const &type, CellStruct const &cell);
};

#endif
