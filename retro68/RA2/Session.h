// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// SessionClass of game.exe 1.006 (Session.CPP; the one object
// 0x00A3D298): the multiplayer settings. So far only what the network
// options dialog (MainOpt.cpp) needs: the two [MultiPlayer] values it
// shows and writes.

#ifndef RA2_SESSION_H
#define RA2_SESSION_H

extern bool SendDelay;           // 0x00A40188 (RA2.INI [MultiPlayer] SendDelay)
extern int PortNumberOverride;   // 0x00A4025C (RA2.INI [MultiPlayer] PortNumberOverride)

// game.exe 0x0066F3A0 (inferred name, __thiscall Session): the
// multiplayer settings from RA2.INI. Partial (see Session.cpp).
void Session_Read_MultiPlayer_Settings(void);

#endif
