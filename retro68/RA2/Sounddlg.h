// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// The sound controls dialog of game.exe 1.006 (0x00688CD0 and its
// procedure 0x00688DA0; SOUNDDLG.CPP's SoundControlsClass in Red Alert 1,
// file name inferred): in a game (0x00A40958 set) dialog 0xB8 with the
// music list, play/stop, shuffle and repeat; otherwise 0xD6 with the three
// volumes only.

#ifndef RA2_SOUNDDLG_H
#define RA2_SOUNDDLG_H

void Sound_Controls_Dialog(void);  // game.exe 0x00688CD0

#endif
