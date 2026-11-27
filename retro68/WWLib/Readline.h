// RA2 PPC, GNU General Public License version 3 (LICENSE).

#ifndef WWLIB_READLINE_H
#define WWLIB_READLINE_H

class Straw;

// game.exe 0x00639670 (__fastcall straw, buffer; size, &eof). Reads up to
// the next '\n' (not stored), drops every '\r', keeps at most size-1
// characters of the line (the rest of the line is read and discarded),
// sets eof when the straw runs dry. Returns strlen(buffer).
int Read_Line(Straw &file, char *buffer, int size, bool &eof);

// game.exe 0x006EEF10 (__fastcall). Removes leading bytes 0x01-0x20 and
// then trailing bytes <= 0x20, with the exe's quirk: trailing trimming
// stops as soon as the byte at the old position of the first non-blank
// character is (or becomes) 0. Returns buffer.
char *strtrim(char *buffer);

#endif
